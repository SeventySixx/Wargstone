// Le schermate: cSageMenu (nome originale, RTTI), base di tutte le `c...Menu`, e la pila che le apre e le chiude.
// Metodi e campi nostri. Qui c'è la logica (cosa mostrano e cosa fanno); il disegno è di `cMenu`.
// Evidenze: docs/analysis/screens.md
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../CityMenu.hpp"
#include "../GameData.hpp"
#include "../HeroSave.hpp"
#include "../QuestWorld.hpp"
#include "../Quests.hpp"
#include "../RuneKeeper.hpp"
#include "../RuneTable.hpp"
#include "../Shop.hpp"
#include "../Spells.hpp"
#include "../TextLibrary.hpp"
#include "../cHiScoreTable.hpp"
#include "../cMenu.hpp"
#include "../cDice.hpp"
#include "../cOptionsManager.hpp"

namespace wargstone {

// Cose che una schermata chiede al resto del programma (battaglia, mappa, uscita...).
struct MenuRequest {
    // OpenScreen: una schermata non ancora ricostruita, con il nome del suo file.
    enum class Kind { Quit, InstantBattle, StartQuest, SaveHeroes, SaveSettings, OpenScreen, RescanHeroes, LeaveGame, QuestAccepted, QuestAbandoned,
                      ChosenBattle, CaptureBattle,
                      StudySpell, TrainMount, ForgeItem,
                      Travel, Siege, QuestStep, SeekRune, AbandonBattle, StartDuel };
    Kind kind;
    int hero = -1;
    std::string screen{};  // schermata, missione o mostro
    bool scale = false;   // avversario al livello dell'eroe
    int opponent = -1;    // StartDuel: l'eroe del secondo giocatore
    std::string quest{};  // QuestStep: la missione della voce scelta
};

// Quello che lo script di una missione sa dire di sé.
struct QuestStatus {
    std::string progress;  // OnQueryProgress
    int percentage = 0;    // OnQueryPercentage
    int difficulty = 0;    // 0..4
};

// L'azione che una missione in corso ha in un luogo.
struct PlaceQuest {
    std::string quest, label;
};

// Stato comune a tutte le schermate.
struct MenuGame {
    const TextLibrary* texts = nullptr;
    const cTextMetrics* metrics = nullptr;  // le larghezze dei caratteri, per i testi che scelgono la casella
    std::vector<SaveHero> heroes;
    std::map<std::string, ProfessionData> professions;  // per codice
    const WorldMap* map = nullptr;
    const std::vector<Rumor>* rumors = nullptr;
    const std::vector<QuestData>* quests = nullptr;
    const ItemTable* items = nullptr;
    const std::vector<CompanionData>* companions = nullptr;
    const std::vector<MonsterData>* monsters = nullptr;  // nell'ordine della tabella del gioco
    const SpellTable* spells = nullptr;
    const RuneTable* runes = nullptr;
    const cHiScoreTable* records[2] = {nullptr, nullptr};  // giocatore singolo, multigiocatore
    // [Pianificato] il generatore di nomi (0x001a4428, file `.nam`) non è ricostruito.
    std::function<std::u16string(bool female)> random_name;
    cDice dice{1};
    int hero_tab = 0;  // [Verificato in gioco] l'inventario si riapre sull'ultima scheda vista
    const std::vector<RuneSite>* rune_sites = nullptr;
    // Chiesti agli script: lo stato di una missione in corso e l'azione che ha in un luogo (una voce per missione).
    std::function<QuestStatus(int hero, const std::string& quest)> quest_status;
    std::function<std::vector<PlaceQuest>(int hero, const std::string& place)> quest_actions;
    std::vector<bool> damaged;  // cHero+0x1f1: file rovinato; vuoto = nessuno
    cOptionsManager options;
    bool tutorials = true;  // cTutorialMgr +0x10
    std::u16string last_hero;       // impostazione «Last Hero»
    int time_limit = 0;             // «Time Limit», 0..4
    int duel_time_limit = 0;        // porting: quello della sfida a due, 0..7 (5..7 = 20, 25, 30 secondi)
    int difficulty = 1;             // «Difficulty», 0..2
    bool instant_text = false;      // porting: nei dialoghi ogni pagina compare intera
    // Il premio di ogni codice (script Awards/*.lua, QUEST_ADD_SKILL): abilità 0..6 e punti.
    std::map<std::string, std::pair<int, int>> awards;

    std::string Text(const std::string& key) const { return texts ? texts->Get(key) : key; }
};

class cMenuStack;

std::string Utf8(const std::u16string& text);

class cSageMenu {
public:
    explicit cSageMenu(std::string name) : name_(std::move(name)) {}
    virtual ~cSageMenu() = default;

    const std::string& Name() const { return name_; }  // nome del file in Screens/
    cMenu& Layout() { return layout_; }
    void HideTwinButtons();  // toglie i TextButton che ripetono un pulsante del pad
    const std::string& Focus() const { return focus_; }
    void SetFocus(const std::string& widget) { focus_ = widget; }

    virtual void OnOpen() {}                       // vf19
    virtual void OnCommand(int /*id*/) {}          // vf11: pulsante premuto
    virtual void OnSelect(int /*id*/, int /*index*/) {}  // vf18: voce di una tendina
    virtual void OnFocusBack() {}                  // torna in cima alla pila
    // Porting: la lingua è cambiata; si riscrivono i testi composti (`before`: quelli di prima). Vedi Retext.cpp.
    virtual void Retext(const TextLibrary& /*before*/) {}
    virtual void OnFocusMoved() {}                 // il pad ha scelto un altro pulsante
    virtual bool HasLayout() const { return true; }  // falso: la schermata non ha un file

protected:
    cMenuStack& Stack() { return *stack_; }
    MenuGame& Game();
    // Aiuti sui widget; un nome assente non fa nulla, come nel gioco.
    // [Verificato] un widget nascosto è anche spento (0x00218790 mostra, 0x002187c8 nasconde).
    void Show(const std::string& widget, bool shown);
    void Enable(const std::string& widget, bool enabled);
    void SetText(const std::string& widget, const std::string& text);
    void SetItems(const std::string& widget, const std::vector<std::string>& keys, int selection);
    void Close();
    // Il testo di `key` usato come formato con un intero.
    std::string Format(const std::string& key, int value);

private:
    friend class cMenuStack;
    std::string name_, focus_;
    cMenu layout_;
    cMenuStack* stack_ = nullptr;
};

class cMenuStack {
public:
    // Carica il file di disposizione di una schermata (nome senza estensione).
    using Loader = std::function<bool(const std::string& name, cMenu& menu)>;
    cMenuStack(MenuGame& game, Loader loader) : game_(game), loader_(std::move(loader)) {}

    // [Letta] 0x00213950: una schermata già aperta non si apre di nuovo; il fuoco va a `gp_entry`.
    void Retranslate(const TextLibrary& before);
    cSageMenu* Open(std::unique_ptr<cSageMenu> menu);
    void Close(const std::string& name);  // [Letta] 0x00213c98
    cSageMenu* Top() { return menus_.empty() ? nullptr : menus_.back().get(); }
    cSageMenu* Find(const std::string& name);
    std::vector<std::string> Names() const {  // dalla più in basso a quella in cima
        std::vector<std::string> names;
        for (const auto& menu : menus_) names.push_back(menu->Name());
        return names;
    }
    std::size_t size() const { return menus_.size(); }

    // Pad: sposta il fuoco (`up`, `down`, `left`, `right`), preme il widget col fuoco, o ne preme uno per nome.
    void Move(const std::string& direction);
    void Activate();
    // La voce scelta in una tendina della schermata in cima: aggiorna il widget e chiama `vf18`.
    void Select(const std::string& widget, int index);
    // Esegue un'azione sulla schermata in cima (cursore della mappa, voci senza widget): può chiuderla.
    void Run(const std::function<void(cSageMenu&)>& action);
    bool Press(const std::string& widget);  // falso se assente, nascosto o spento
    // Preme il pulsante del pad di un widget `GamepadButton` (`gp_button`: `y`, `start`, `left_bumper`...).
    bool Button(const std::string& button);

    void Ask(const MenuRequest& request) { requests_.push_back(request); }
    // Suoni chiesti dalle schermate (tag del registro); li suona il programma.
    void Sound(std::string tag) { sounds_.push_back(std::move(tag)); }
    std::vector<std::string> TakeSounds() { return std::exchange(sounds_, {}); }
    std::vector<MenuRequest> TakeRequests();
    MenuGame& Game() { return game_; }

private:
    void Collect();  // distrugge le schermate chiuse, fuori dalle loro chiamate

    MenuGame& game_;
    Loader loader_;
    std::vector<std::unique_ptr<cSageMenu>> menus_, closed_;
    std::vector<MenuRequest> requests_;
    std::vector<std::string> sounds_;
    int depth_ = 0;
};

// Loader che legge `<cartella>/<nome>.xml`.
cMenuStack::Loader LoadFrom(const std::string& directory);

}  // namespace wargstone
