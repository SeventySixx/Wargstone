// Scelta della musica (classe originale cMusicManager, RTTI) e registro dei suoni (`Assets/ps2/Assets.xml`).
// I nomi di metodi e campi sono nostri. La riproduzione resta a chi usa il modulo.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "BinaryXml.hpp"
#include "cDice.hpp"

namespace wargstone {

// [Letta] 0x0013a748: gli stati sono anche priorità, il numero più basso vince.
enum class MusicState {
    ConversationTheme = 0, Victory, Defeat, AboutToWin, AboutToLose, Boss, Intro, Map, Background, None = 999
};

struct SoundEntry {
    std::string tag, file, type;
    int priority = 0;
    float fade = 0;  // secondi
};

struct MusicTheme {
    std::string owner, music;
};

struct MusicBattle {
    bool boss = false;  // avversario guidato dal gioco con il segno di capo (+0x24a)
    float own_life = 1, enemy_life = 1;  // frazioni del massimo
};

// Che cosa è aperto, per la scelta della musica.
struct MusicSituation {
    bool conversation = false, map_or_city = false, main_menu = false;
    std::optional<MusicBattle> battle;
};

class cSoundRegistry {
public:
    bool Load(const XmlElement& assets);
    const SoundEntry* Find(const std::string& tag) const;
    std::size_t Size() const { return entries_.size(); }

private:
    std::vector<SoundEntry> entries_;
};

class cMusicManager {
public:
    // [Letta] 0x0013ac28: `<Themes default>` con righe `<Theme owner music>`.
    bool LoadThemes(const XmlElement& document);
    // [Letta] 0x0013a8a0: tema del primo interlocutore il cui file di ritratto contiene un `owner` (senza
    // distinguere le maiuscole), altrimenti quello predefinito. Percorso del file.
    std::string ThemeFile(const std::vector<std::string>& portraits) const;
    // [Letta] 0x0013a430 / 0x0013a518: lo stato che la situazione richiede.
    static MusicState Choose(const MusicSituation& situation);
    // [Letta] 0x0013a2c0: parte solo se la priorità non è inferiore a quella in corso. Restituisce il tag del suono
    // da avviare (`music_theme` per il tema di conversazione), o vuoto.
    std::string Request(MusicState state, cDice& dice);
    // [Letta] 0x0013a240: a brano finito si ricalcola da capo.
    std::string TrackFinished(const MusicSituation& situation, cDice& dice);
    // [Letta] 0x0013a348 / 0x0013a3a8.
    void Disable();
    std::string Enable(const MusicSituation& situation, cDice& dice);

    MusicState Current() const { return current_; }

private:
    MusicState current_ = MusicState::None;
    bool disabled_ = false;
    std::string default_theme_;
    std::vector<MusicTheme> themes_;
};

}  // namespace wargstone
