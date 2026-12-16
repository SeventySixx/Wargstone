// Esegue lo script Lua di una missione: eventi del motore (0x001a0368) e funzioni QUEST_*. Il nome è nostro.
// Quello che nel gioco apre una schermata diventa una richiesta, che chi chiama esaurisce nell'ordine.
#pragma once

#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "BattleScript.hpp"
#include "HeroSave.hpp"
#include "QuestWorld.hpp"
#include "Shop.hpp"
#include "TextLibrary.hpp"
#include "cDice.hpp"

struct lua_State;

namespace wargstone {

enum class QuestRequestKind { Conversation, Battle, Message, RewardMenu, CompanionMessage, Move, Cutscene, Credits, Tutorial };

struct QuestRequest {
    QuestRequestKind kind = QuestRequestKind::Message;
    std::string file;      // conversazione
    std::string title, text;
    std::string location;  // conversazione, messaggio
    std::string callback;  // funzione dello script chiamata alla chiusura (menu delle ricompense, messaggio)
    int battle = 0;        // indice dell'elemento Battle della missione
    bool scale = false;    // il mostro sale al livello dell'eroe, se è più basso
    bool capture = false;
    BattleScript script;   // QUEST_BATTLE_CUSTOM; tabella vuota = nessuno
    std::string companion;
};

// Quello che serve agli script oltre all'eroe. Tutto è facoltativo.
struct QuestContext {
    const TextLibrary* texts = nullptr;
    std::string script_dir;  // "analysis/lua_src/Assets": costanti, funzioni comuni e script dei premi
    EncounterTable encounters;
    ItemTable items;  // per indossare subito gli oggetti ricevuti
    unsigned seed = 1;
    std::optional<ProfessionData> profession;  // quella dell'eroe: per salire di livello
    bool tutorials = false;                    // TUTORIAL_ACTIVE
};

// Una voce della schermata delle ricompense; `code` vale per premi e oggetti.
struct QuestReward {
    enum class Kind { Gold, Experience, Award, Item };
    Kind kind = Kind::Gold;
    std::string code;
};

class QuestHost {
public:
    QuestHost(SaveHero& hero, const QuestContext& context);
    ~QuestHost();
    QuestHost(const QuestHost&) = delete;
    QuestHost& operator=(const QuestHost&) = delete;

    // Carica lo script (sorgente decompilato, non versionato) della missione `code`.
    bool Load(const std::string& code, const std::string& source_path);

    void Begin();                                                // OnBegin
    // OnLoad: legge i valori di `QUEST_LOAD_INT` dal flusso di tutte le missioni, a partire da `cursor`, e lo avanza.
    void Restore(const std::vector<int>& stream, std::size_t& cursor);
    void Restore(int value);                                     // OnLoad con un solo valore
    std::vector<int> State();                                    // OnSave: i valori di `QUEST_SAVE_INT`, in ordine
    std::size_t consumed() const { return consumed_; }           // valori letti dall'ultimo Restore
    std::string Action(const std::string& location);             // OnQueryAction: vuoto = niente da fare qui
    void Execute(const std::string& location);                   // OnExecuteAction
    void CompleteAction(const std::string& location, bool won);  // OnCompleteAction
    void EnterLocation(const std::string& location);             // OnEnterLocation
    bool ResumePart();  // da chiamare quando non restano richieste: la parte di QUEST_COMPLETE_PART
    std::string ProgressText();                                  // OnQueryProgress
    int Percentage();                                            // OnQueryPercentage
    int Difficulty();                                            // OnQueryDifficulty, 0..4
    void CancelAction(const std::string& location);              // OnCancelAction
    void Callback(const std::string& function);                  // scriptcall delle conversazioni e dei menu

    bool completed() const { return completed_; }
    bool abandoned() const { return abandoned_; }
    int reward_xp() const { return reward_xp_; }
    int reward_gold() const { return reward_gold_; }
    int levels_gained() const { return levels_gained_; }
    // Nell'ordine in cui lo script li ha dati ([Verificato in gioco]: nella prima missione l'oggetto poi l'esperienza).
    const std::vector<QuestReward>& rewards() const { return rewards_; }

    // Gli incontri sulle strade usano le stesse funzioni QUEST_*. Chiama una funzione dello script dell'incontro e
    // torna: il numero restituito, oppure per OnComplete 1 = proseguire, -1 = tornare indietro.
    int CallEncounter(const std::string& code, const char* function, std::optional<int> argument);
    const std::string& encounter_monster() const { return encounter_monster_; }
    bool encounter_scale() const { return encounter_scale_; }  // il mostro sale al livello dell'eroe
    void EncounterBattle(const std::string& monster, bool scale) {
        encounter_monster_ = monster;
        encounter_scale_ = scale;
    }
    void EncounterChoice(int choice) { encounter_choice_ = choice; }
    std::deque<QuestRequest>& requests() { return requests_; }
    const std::string& error() const { return error_; }

    // Per le funzioni QUEST_*.
    SaveHero& hero() { return hero_; }
    const QuestContext& context() const { return context_; }
    cDice& dice() { return dice_; }
    void Complete(const std::string& code);
    void Abandon(const std::string& code);
    void AddAward(const std::string& code);
    void RewardXp(int value);
    void RewardGold(int value);
    void RewardItem(const std::string& code) { rewards_.push_back({QuestReward::Kind::Item, code}); }
    void Store(int value) { stored_.push_back(value); }
    int loaded() {
        if (!stream_ || *cursor_ >= stream_->size()) return 0;
        ++consumed_;
        return (*stream_)[(*cursor_)++];
    }

private:
    bool Call(const char* function, const std::vector<std::string>& strings, std::optional<int> number, int results);
    bool RunFile(const std::string& path, const std::string& name);
    void CallObject(const std::string& object, const char* function);
    int ModifyReward(const char* function, int value);  // gli oggetti indossati

    lua_State* state_;
    SaveHero& hero_;
    QuestContext context_;
    cDice dice_;
    std::string code_, error_;
    std::deque<QuestRequest> requests_;
    void Listed(QuestReward::Kind kind);  // oro ed esperienza hanno una sola riga
    std::vector<QuestReward> rewards_;
    int reward_xp_ = 0, reward_gold_ = 0, levels_gained_ = 0;
    std::vector<int> stored_;
    const std::vector<int>* stream_ = nullptr;  // flusso letto da Restore
    std::size_t* cursor_ = nullptr;
    std::size_t consumed_ = 0;
    bool completed_ = false, abandoned_ = false;
    std::string encounter_monster_;
    bool encounter_scale_ = false;
    int encounter_choice_ = 0;
};

}  // namespace wargstone
