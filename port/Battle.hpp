// Una battaglia sul tabellone: le regole sono di `BattleLoop`, i comandi di `cGameMenu`; qui i combattenti, la
// riproduzione dei passi di ogni mossa e il disegno.
#pragma once

#include <algorithm>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Banner.hpp"
#include "BattleLoop.hpp"
#include "BattleSetup.hpp"
#include "Effects.hpp"
#include "Graphics.hpp"
#include "cGemMovement.hpp"
#include "cHiScoreTable.hpp"
#include "menus/cGameMenu.hpp"
#include "menus/cVictoryMenu.hpp"

namespace wargstone::port {

// Le parti del fondo in 16:9 comuni a battaglia e minigiochi.
void DrawWideFrame(Graphics& graphics, const std::string& sides);
void DrawWideGrid(Graphics& graphics, const std::string& back);
// Una gemma nella cella con l'angolo in (x, y); le celle vuote non disegnano nulla.
void DrawGem(Graphics& graphics, Gem gem, float x, float y);
// Il tabellone (angolo 312,196, caselle di 50) con gli scostamenti delle gemme in movimento.
void DrawGems(Graphics& graphics, const cGridManager& grid, const cGemMovementManager& movements);
// Le cadute che portano da un tabellone al successivo.
void AddFalls(cGemMovementManager& movements, const cGridManager& before, const cGridManager& after);
// [Letta] 0x001ad920: l'anello del cursore sulla casella (x, y da 1), che gira; con la gemma scelta gira al doppio e
// cambia colore; `waiting` nel turno del mostro.
void DrawRing(Graphics& graphics, int x, int y, bool picking, bool waiting, double clock, bool red = false,
              bool centred = false);

class Battle : public BattleControl {
public:
    // Come si costruisce l'avversario (mostro qualunque, di missione, difensori di una città).
    using Opponent = std::function<std::optional<Combatant>(BattleSetup&)>;
    // Le funzioni di battaglia di una missione (QUEST_BATTLE_CUSTOM), col suo script.
    struct Lesson {
        BattleScript script;
        std::string file;
        bool tutorials = false;  // TUTORIAL_ACTIVE
    };
    // nullptr se i dati dei combattenti non si caricano.
    // `monster` è il codice per nome, ritratto e conteggi; `name` sostituisce il nome se non è vuoto.
    static std::unique_ptr<Battle> Create(const std::filesystem::path& data, const MenuGame& game,
                                          const SaveHero& hero, const std::string& monster, const Opponent& opponent,
                                          const std::string& name, std::uint32_t seed,
                                          const SaveHero* handicap = nullptr,  // sfida a due con «Handicap»
                                          const Lesson* lesson = nullptr,
                                          int first = -1);  // porting: chi comincia; -1 = la regola del gioco

    bool Over() const override { return loop_->Over(); }
    int Current() const override { return loop_->Current(); }
    int Turn() const override { return loop_->Turn(); }
    bool Duel() const override { return duel_; }
    int Spells() const override { return static_cast<int>(Mover().spells.size()); }
    bool CanCast(int slot) override { return loop_->CanCast(slot); }
    SpellInput InputOf(int slot) const override;
    int SpellCount(bool enemy) const override { return static_cast<int>(Panel(enemy).spells.size()); }
    bool HasItem(bool enemy, int slot) const override { return !Panel(enemy).items.at(static_cast<std::size_t>(slot)).empty(); }
    int EffectCount(bool enemy) const override {
        return static_cast<int>(std::min<std::size_t>(Panel(enemy).effects.size(), 16));  // quanti il pannello ne mostra
    }
    Action Suggest() override { return loop_->Suggest(); }
    void ShowEnemyMove(const Action& action) override;
    bool Play(const Action& action) override;

    void Update(double seconds);
    // Porting: il suggerimento di mossa, due caselle che pulsano sul tabellone finché resta acceso.
    void SetHint(bool shown);
    bool Starting() const { return intro_ > 0; }  // «Avvio della partita...»
    // I suggerimenti chiesti dallo script, a mosse finite di mostrare (`NOME arg,arg,...`).
    std::vector<std::string> TakeTutorialCalls() {
        if (Busy() || scripts_.tutorial_calls().empty()) return {};
        shown_.grid = loop_->grid();  // lo script può averla scritta dopo l'ultimo passo
        std::vector<std::string> calls = scripts_.tutorial_calls();
        scripts_.ClearTutorialCalls();
        return calls;
    }
    void FillLife() {  // le barre subito al loro valore, coi bonus di partenza (assedio)
        const Combatant* now[2] = {&*hero_, &*monster_};
        for (int side = 0; side < 2; ++side) {
            shown_.fighters[side].life = now[side]->life;
            shown_.fighters[side].max_life = now[side]->max_life;
            shown_life_[side] = std::max(now[side]->life, 0);
        }
    }
    void DrawBanners(Graphics& graphics) const;   // sopra la schermata
    // Suona un tag del registro (`snd_...`).
    void SetSound(std::function<void(const std::string&)> sound) { sound_ = std::move(sound); }
    // Sfida a due: l'avversario è un eroe mosso dal secondo giocatore, con nome e ritratto suoi.
    void SetDuel(const SaveHero& other, const std::string& class_name);
    // Il titolo sotto il tabellone, per tipo di scontro (0x00110918).
    void SetTitle(std::string title) { title_ = std::move(title); }
    // Porting: la lingua è cambiata (`before`: i testi di prima).
    void Retranslate(const TextLibrary& before);
    bool Boss() const { return boss_; }
    // Secondi per ogni turno dell'eroe; 0 = senza limite.
    void SetTurnSeconds(int seconds) { turn_seconds_ = seconds, time_left_ = seconds; }
    int turn_seconds() const { return turn_seconds_; }
    double time_left() const { return time_left_; }
    // Fa scorrere il conto quando tocca all'eroe; vero se è appena scaduto e il turno è passato.
    bool CountDown(double seconds);
    // Per le prove senza finestra.
    void ShowEffect(const std::string& name, int x, int y) { StartEffect(name, x, y); }
    void ShowLightning(int x1, int y1, int x2, int y2) { Lightning(x1, y1, x2, y2, 1.2f); }
    // Aggiunta del porting: la disposizione 16:9 (WideLayout.hpp).
    void SetWide(bool wide) { wide_ = wide; }
    void SetBoss(bool boss) { boss_ = boss; }
    float LifeFraction(int side) const {
        const Combatant& c = shown_.fighters[side];
        return static_cast<float>(c.life) / static_cast<float>(std::max(c.max_life, 1));
    }
    // Vero finché ci sono passi da mostrare.
    bool Busy() const { return !frames_.empty() || movements_.Busy() || wait_ > 0 || intro_ > 0; }
    void Draw(Graphics& graphics, const cGameMenu* menu);
    // [Verificato in gioco] uscire dalla battaglia la conta fra quelle combattute.
    void Abandon(SaveHero& hero) const;
    // A battaglia finita: applica premi e conteggi all'eroe e restituisce il riassunto.
    BattleSummary Apply(SaveHero& hero, const ProfessionData* profession) const;
    // La voce di classifica per l'eroe (il primo giocatore), col punteggio di 0x001598c0.
    HiScoreEntry ScoreEntry(int difficulty) const;
    BattleSummary DuelSummary() const;  // la fine della sfida a due: gli eroi non cambiano

private:
    struct Floating {
        std::string text, font;
        float x = 0, y = 0;
        double age = 0;
        float rise = 50;       // punti al secondo, verso il basso
        double life = 1.6;     // secondi
        bool fades = false;    // svanisce nella seconda metà
    };

    struct PendingBolt {
        std::pair<int, int> from, to;
        float seconds = 0;
    };
    struct Frame {
        BattleStep step = BattleStep::Settled;
        cGridManager grid;
        Combatant fighters[2];
        int current = 0;
        Action action;
        std::string banner;
        std::vector<std::string> sounds;
        std::vector<std::pair<std::string, std::pair<int, int>>> effects;  // nome e punto dello schermo
        std::vector<Floating> messages;
        std::vector<PendingBolt> bolts;
        std::vector<LineGain> gains;
        bool destroyed = false;  // fra i premi ci sono gemme distrutte da uno script
        std::vector<std::pair<int, int>> items;  // lato e posto degli oggetti attivati
        int missed[2] = {};  // turni da saltare
        int resisted = 0;    // elemento (1..4) che ha contrastato l'incantesimo
    };
    void ShowItems(const Frame& frame);
    void DrawResisted(Graphics& graphics) const;
    void RewardTexts(const Frame& frame);
    Battle(const MenuGame& game, std::uint32_t seed);
    // Il banner dei compagni che si attivano (0x00107c00, 0x00108030, 0x001082a8).
    struct CompanionBanner {
        std::string name, description, speech, portrait;
    };
    void DrawCompanions(Graphics& graphics);
    void Record(BattleStep step);
    int cascade_ = 0;
    bool near_death_ = false;
    Uint64 item_sound_until_ = 0;  // [Letto] 0x00114688: `snd_useitem` al massimo ogni 500 ms
    void Sound(const std::string& tag) const {
        if (sound_) sound_(tag);
    }
    void SoundsFor(const Frame& frame);
    void SparkCleared(const Frame& frame);  // scintille e scie delle gemme tolte
    void Show(const Frame& frame);
    void DrawPanel(Graphics& graphics, int side);
    void DrawFocus(Graphics& graphics, int side);  // il bagliore sulla voce scelta che non è un incantesimo
    // «Altre info» sulle voci del pannello diverse dagli incantesimi (0x00117938, 0x00119858).
    void DrawInfoBox(Graphics& graphics, const cGameMenu& menu, int side);
    void DrawSkillsBox(Graphics& graphics, int side);
    void DrawBoard(Graphics& graphics, const cGameMenu* menu);
    void DrawCursor(Graphics& graphics, const cGameMenu& menu);
    void DrawHint(Graphics& graphics) const;
    // Gli anelli che si allargano alla scelta e all'annullamento (seguono lo stato del cursore).
    void FollowCursor(const cGameMenu& menu);
    void CellEffect(const std::string& name, int x, int y);  // x, y da 1
    int cursor_mode_ = 0, cursor_x_ = 0, cursor_y_ = 0;
    std::string SpellName(const std::string& code) const { return game_.Text("[SPELL_" + code + "_NAME]"); }

    const MenuGame& game_;
    cDice dice_;
    ScriptHost scripts_;
    SpellTable spells_;
    std::optional<Combatant> hero_, monster_;
    std::unique_ptr<BattleLoop> loop_;
    std::string names_[2], portraits_[2], class_name_, monster_code_, pending_banner_, banner_;
    std::map<std::string, int> item_icons_, effect_icons_;
    std::map<std::string, std::pair<std::string, std::string>> effect_texts_;  // chiavi di nome e descrizione
    int start_gold_ = 0, start_xp_ = 0;

    std::vector<CompanionBanner> companions_;
    double companion_time_ = 0;
    std::deque<Frame> frames_;
    Frame shown_;
    cGemMovementManager movements_;
    std::vector<Floating> floating_;
    Action last_action_;
    std::function<void(const std::string&)> sound_;
    std::vector<std::string> pending_sounds_;
    std::vector<std::pair<std::string, std::pair<int, int>>> pending_effects_;
    std::vector<Floating> pending_messages_;
    std::vector<LineGain> pending_gains_;  // premi di DESTROY_GEM, per il prossimo fotogramma
    std::vector<PendingBolt> pending_bolts_;
    std::unique_ptr<Effects> effects_;
    std::unique_ptr<Effects> grid_effects_;  // in 16:9, quelli sul tabellone: si ingrandiscono con lui
    bool wide_ = false;
    // Effetti chiesti in coordinate 4:3.
    void StartEffect(const std::string& name, int x, int y);
    void Lightning(int x1, int y1, int x2, int y2, float seconds);
    void Trail(const std::string& name, float x1, float y1, float x2, float y2, double seconds);
    SDL_FPoint Placed(float x, float y) const;
    void DrawWideBackdrop(Graphics& graphics) const;
    int turn_owner_ = -1;
    double landing_ = 0;  // per non sovrapporre i tonfi delle gemme
    // Chi comanda ora i tasti: nella sfida a due il lato di turno, altrimenti l'eroe.
    const Combatant& Mover() const { return duel_ && loop_->Current() == 1 ? *monster_ : *hero_; }
    int MoverSide() const { return duel_ && shown_.current == 1 ? 1 : 0; }
    // Il combattente di chi muove o il suo avversario.
    const Combatant& Panel(bool enemy) const {
        return enemy != (duel_ && loop_->Current() == 1) ? *monster_ : *hero_;
    }
    bool duel_ = false;
    int rival_gold_ = 0, rival_xp_ = 0;  // quelli del secondo eroe a inizio sfida
    int selected_side_ = -1, selected_slot_ = -1;  // la riga scelta negli elenchi
    std::optional<cGameMenu::Part> focus_part_;  // o l'altra voce del pannello col fuoco, con il suo indice
    int focus_index_ = 0;
    std::string title_;
    std::string second_class_;
    bool boss_ = false;
    int turn_seconds_ = 0;
    double time_left_ = 0;
    double wait_ = 0, banner_time_ = 0, clock_ = 0;
    std::vector<Banner> banners_;
    std::optional<BestMove> hint_;
    struct Resisted {
        int element = 0, side = 0;
        double age = 0;
    };
    std::vector<Resisted> resisted_;
    int resisted_frame_ = 0;  // da mettere nel prossimo passo
    double intro_ = 0;
    double shown_life_[2] = {};  // la barra insegue il valore vero
    std::vector<std::pair<int, int>> pending_items_;
};

}  // namespace wargstone::port
