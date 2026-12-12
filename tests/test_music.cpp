// Scelta della musica e registro dei suoni (cMusicManager, cSoundRegistry).
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "cMusicManager.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

int main() {
    MusicSituation situation;
    CHECK(cMusicManager::Choose(situation) == MusicState::Background);
    situation.battle = MusicBattle{false, 0.2f, 0.2f};
    CHECK(cMusicManager::Choose(situation) == MusicState::AboutToLose);
    situation.battle = MusicBattle{false, 0.5f, 0.2f};
    CHECK(cMusicManager::Choose(situation) == MusicState::AboutToWin);
    situation.battle = MusicBattle{false, 0.25f, 0.5f};
    CHECK(cMusicManager::Choose(situation) == MusicState::Background);
    situation.battle->boss = true;
    situation.conversation = true;
    CHECK(cMusicManager::Choose(situation) == MusicState::Boss);

    cDice dice(1);
    cMusicManager manager;
    MusicSituation map;
    map.map_or_city = true;
    CHECK(manager.Request(MusicState::Map, dice) == "music_map");
    CHECK(manager.Request(MusicState::Background, dice).empty());  // priorità più bassa: aspetta la fine
    CHECK(manager.Request(MusicState::Victory, dice) == "music_victory");
    CHECK(manager.Request(MusicState::Map, dice).empty());
    CHECK(manager.TrackFinished(map, dice) == "music_map");
    manager.Disable();
    CHECK(manager.TrackFinished(map, dice).empty());
    CHECK(manager.Enable(map, dice) == "music_map");
    const std::string background = manager.TrackFinished({}, dice);
    CHECK(background.size() == 17 && background.back() >= '0' && background.back() <= '4');

    const std::filesystem::path pak = "analysis/pak/Assets";
    if (!std::filesystem::exists(pak)) {
        std::printf("dati non estratti: controllo dei file saltato\n");
        return 0;
    }
    cSoundRegistry sounds;
    const auto assets = LoadBinaryXml((pak / "ps2/Assets.xml").string());
    CHECK(assets && sounds.Load(*assets));
    CHECK(sounds.Size() == 82);
    CHECK(sounds.Find("music_theme") && sounds.Find("music_background4")->type == "music");
    const auto themes = LoadBinaryXml((pak / "Music/StandardThemes.xml").string());
    CHECK(themes && manager.LoadThemes(*themes));
    CHECK(manager.ThemeFile({"", "Assets\\Portraits\\Portrait_NPC_QueenGwendholyn.png"}) ==
          "Assets\\Music\\Theme_QueenOfBartonia.ogg");
    CHECK(manager.ThemeFile({"", "Assets\\Portraits\\Portrait_NPC_Nobody.png"}) ==
          "Assets\\Music\\Theme_Selentia.ogg");
    CHECK(std::filesystem::exists(pak / "Music/Theme_QueenOfBartonia.ogg"));
    std::printf("suoni %zu\n", sounds.Size());
    return 0;
}
