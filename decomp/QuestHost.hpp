// Esegue lo script Lua di una missione: eventi del motore (0x001a0368) e funzioni QUEST_*. Il nome è nostro.
// Quello che nel gioco apre una schermata diventa una richiesta, che chi chiama esaurisce nell'ordine.
#pragma once

#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "HeroSave.hpp"
#include "TextLibrary.hpp"

struct lua_State;

namespace wargstone {

enum class QuestRequestKind { Conversation, Battle, Message, RewardMenu, CompanionMessage };

struct QuestRequest {
    QuestRequestKind kind = QuestRequestKind::Message;
    std::string file;      // conversazione
    std::string title, text;
    std::string location;  // conversazione, messaggio
    std::string callback;  // funzione dello script chiamata alla chiusura (menu delle ricompense, messaggio)
    int battle = 0;        // indice dell'elemento Battle della missione
    bool scale = false;    // il mostro sale al livello dell'eroe, se è più basso
    bool capture = false;
    std::string companion;
};

class QuestHost {
public:
    QuestHost(SaveHero& hero, const TextLibrary* texts);
    ~QuestHost();
    QuestHost(const QuestHost&) = delete;
    QuestHost& operator=(const QuestHost&) = delete;

    // Carica lo script (sorgente decompilato, non versionato) della missione `code`.
    bool Load(const std::string& code, const std::string& source_path);

    void Begin();                                                // OnBegin
    void Restore(int value);                                     // OnLoad
    std::optional<int> State();                                  // OnSave
    std::string Action(const std::string& location);             // OnQueryAction: vuoto = niente da fare qui
    void Execute(const std::string& location);                   // OnExecuteAction
    void CompleteAction(const std::string& location, bool won);  // OnCompleteAction
    std::string ProgressText();                                  // OnQueryProgress
    int Percentage();                                            // OnQueryPercentage
    void Callback(const std::string& function);                  // scriptcall delle conversazioni e dei menu

    bool completed() const { return completed_; }
    int reward_xp() const { return reward_xp_; }
    int reward_gold() const { return reward_gold_; }
    std::deque<QuestRequest>& requests() { return requests_; }
    const std::string& error() const { return error_; }

    // Per le funzioni QUEST_*.
    SaveHero& hero() { return hero_; }
    const TextLibrary* texts() const { return texts_; }
    void Complete(const std::string& code);
    void RewardXp(int value);
    void RewardGold(int value);
    void AddCompanion(const std::string& code);
    void Store(int value) { stored_ = value; }
    int loaded() const { return loaded_value_; }

private:
    bool Call(const char* function, const std::vector<std::string>& strings, std::optional<int> number, int results);

    lua_State* state_;
    SaveHero& hero_;
    const TextLibrary* texts_;
    std::string code_, error_;
    std::deque<QuestRequest> requests_;
    int loaded_value_ = 0, reward_xp_ = 0, reward_gold_ = 0;
    std::optional<int> stored_;
    bool completed_ = false;
};

}  // namespace wargstone
