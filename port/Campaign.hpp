// La campagna: la mappa con il cursore, il menu del luogo, il viaggio con gli incontri, le missioni e gli assedi.
// Le regole sono di `decomp/` (WorldMap, QuestWorld, QuestHost, Quests); qui il collegamento e il disegno.
#pragma once

#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Audio.hpp"
#include "Battle.hpp"
#include "CityMenu.hpp"
#include "Graphics.hpp"
#include "MapView.hpp"
#include "Remaster.hpp"
#include "QuestHost.hpp"
#include "Scene.hpp"
#include "WorldMap.hpp"
#include "cConversation.hpp"
#include "menus/cSageMenu.hpp"

namespace wargstone {
class cCampaignPopupMenu;
}

namespace wargstone::port {

class Campaign {
public:
    struct Program {
        cMenuStack& stack;
        MenuGame& game;
        std::filesystem::path data;  // la cartella con pak/ e lua_src/
        const WorldMap& map;
        TextLibrary& texts;  // vi si aggiungono quelli di missioni e dialoghi
        std::function<void()> save;
        // Avvia una battaglia; a schermata di fine chiusa chiama `done` con l'esito.
        std::function<void(int hero, const std::string& monster, Battle::Opponent opponent, const std::string& name,
                           std::function<void(bool)> done, const std::string& title)>
            fight;
        // La prova di cattura; alla fine si torna alla mappa e arriva `done`.
        std::function<void(int hero, const std::string& monster, std::function<void(bool)> done)> capture;
        std::function<void(const std::string& file)> voice;  // voce di una scena
        std::function<void(const std::string& tag)> sound;
        // Le funzioni di battaglia della missione (le lezioni) per il prossimo `fight`.
        std::function<void(const BattleScript& script, const std::string& file)> lesson;
        std::function<bool(const std::string& name)> tutorial;  // apre il suggerimento; falso se non compare
        std::function<bool()> tutorial_visible;                 // la missione aspetta che si chiuda
    };

    explicit Campaign(Program program);

    bool active() const { return hero_ >= 0; }
    void Start(int hero);  // «Missione»: apre la mappa
    // Scena illustrata in corso: la mappa e la missione aspettano.
    bool playing_scene() const { return slides_ != nullptr; }
    void PlayScene(const std::string& file);  // `Assets\CutScenes\X.xml`
    // Per le prove senza finestra: sposta l'eroe in un luogo della mappa.
    void Teleport(const std::string& place);
    // L'incontro su strada con un dato nemico; senza viaggio in corso serve per le prove.
    void Meet(const std::string& monster, bool scale);
    // Per le prove senza finestra: fa comparire o sparire il mostro `code` sulla sua strada.
    void SetExperience(int value);  // prove: un passo dal livello successivo
    void ToggleEncounter(const std::string& code);
    void Stop();           // uscita verso i menu
    void Resume();         // dopo una battaglia, di nuovo sulla mappa
    void CompleteQuest(const std::string& code);  // QUEST_COMPLETE dei suggerimenti

    // Le richieste delle schermate che riguardano la campagna; falso se non è sua.
    bool Handle(const MenuRequest& request);
    // Tasti sulla mappa, sul menu del luogo e nei dialoghi; falso se vanno alle schermate.
    bool Key(const std::string& key);
    // La spinta di croce e leva sulla mappa, finché tenuta (6 = la croce a fondo).
    void Steer(float x, float y) { steer_x_ = x, steer_y_ = y; }
    void Update(double seconds);
    // Disegno sotto le schermate (mappa) e sopra (menu del luogo, dialogo).
    void DrawMap(Graphics& graphics);
    void SetWide(bool wide) { view_.SetWide(wide); }
    void SetGlowPath(bool glow) { view_.SetGlowPath(glow); }  // porting: «Percorso migliorato»
    // Porting: il dialogo a tutta la larghezza del 16:9; con `remaster` i fondi ingranditi, se ci sono.
    void SetWideDialogs(bool wide, const Remaster* remaster) { wide_dialogs_ = wide, remaster_ = remaster; }
    // Se il riquadro in alto (`right`: quello delle missioni) deve lasciar vedere la mappa sotto.
    bool MapUnder(const SDL_FRect& area, bool right) const {
        return !(right && quest_focus_ >= 0) && view_.Under(area);  // mentre si scelgono le missioni resta pieno
    }
    void DrawOverlay(Graphics& graphics);
    // `img_questpic`: la data e le missioni in corso.
    void DrawQuests(Graphics& graphics, const SDL_FRect& area);
    void DrawPopup(Graphics& graphics, const cCampaignPopupMenu& popup);  // il menu del luogo

    QuestStatus Status(int hero, const std::string& quest);
    std::vector<PlaceQuest> QuestActions(int hero, const std::string& place);

private:
    SaveHero& Hero() { return program_.game.heroes.at(static_cast<std::size_t>(hero_)); }
    std::unique_ptr<QuestHost> Host(const std::string& code, int hero);  // caricato e con il suo stato
    QuestContext Context(int hero) const;
    std::unique_ptr<QuestHost> Spare(const std::string& code, int hero);  // caricato, senza stato
    void StoreState(QuestHost& host, const std::string& code);
    void DropState(const std::string& code);
    void Rebuild(const std::string& code, QuestHost* host, bool keep);  // riscrive il flusso dello stato
    std::vector<std::string> ActiveQuests(const SaveHero& hero) const;
    void Run(const std::string& code, const std::function<void(QuestHost&)>& event);
    void Siege(const std::string& city);
    void SeekRune(const std::string& place);
    void Meet();  // il nemico che sbarra la strada
    void Pump();                      // la prossima richiesta dello script o il prossimo tratto di viaggio
    void Serve(const QuestRequest& request);
    void Converse(const QuestRequest& request);
    void Travel(const std::string& destination);
    void Walk();
    void Head();
    void Point(const std::string& place);
    void Mark();  // ricalcola segnali e mete di missione
    void UpdateProgress();  // la percentuale salvata di ogni missione in corso
    std::string PlaceName(const std::string& code) const;
    std::string DateText(int date) const;  // «Di del sole, 1° di Stella ardente, 3900»

    Program program_;
    cMenuStack& stack_;
    int hero_ = -1;
    std::string pointed_;
    MapView view_;
    bool wide_dialogs_ = false;
    const Remaster* remaster_ = nullptr;
    MapMarks marks_;
    bool marked_ = false;
    std::vector<Rumor> rumors_;
    float steer_x_ = 0, steer_y_ = 0;
    float angle_ = 3.14159265f;  // dell'eroe in cammino
    std::map<std::string, QuestData> quests_;
    EncounterTable encounters_;
    ItemTable items_;

    // La missione che sta parlando; `order_` sono le missioni in corso nell'ordine dei valori salvati.
    std::unique_ptr<QuestHost> quest_;
    std::string quest_code_, location_;
    std::string fresh_;  // la missione appena accettata: ancora senza valori nel flusso dello stato
    std::vector<std::string> order_;

    // Il viaggio in corso: il segnalino va da (x0, y0) a (x1, y1).
    std::unique_ptr<QuestHost> road_;
    std::unique_ptr<Journey> journey_;
    float x0_ = 0, y0_ = 0, x1_ = 0, y1_ = 0;
    double walk_ = 1;  // 0..1
    double leg_seconds_ = 0.5;
    bool meeting_ = false;  // arrivati a metà tratta c'è un incontro
    std::string revolt_;    // città ribellata da annunciare col messaggio
    double revolt_wait_ = 0;
    // Lo stemma che precede uno scontro: scorre per 2,4 secondi, poi `intro_then_` apre la scheda del nemico.
    std::function<void()> intro_then_;
    double intro_time_ = 0;
    void Intro(std::function<void()> then);
    void DrawIntro(Graphics& graphics);
    std::deque<std::string> entered_;  // missioni da avvisare dell'arrivo

    // Menu del luogo e dialogo.
    int popup_choice_ = 0;
    // Modalità missioni della mappa (R1): riga scelta, o -1; `arrows_` sono le direzioni da indicare.
    int quest_focus_ = -1;
    std::vector<float> arrows_;
    void ShowArrows(int focus);
    std::unique_ptr<Scene> slides_;
    std::unique_ptr<cConversation> scene_;  // copia per sfondo e ritratti
    std::string scene_place_;               // il luogo scritto in alto
};

}  // namespace wargstone::port
