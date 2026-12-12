// Diapositive e testi delle scene illustrate (cCutScene).
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "cCutScene.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

int main() {
    const std::vector<SlideKey> keys = {{0, 0}, {100, 10}, {200, 30}};
    CHECK(SlideValue(keys, 0) == 0 && SlideValue(keys, 50) == 5 && SlideValue(keys, 100) == 10);
    CHECK(SlideValue(keys, 150) == 20 && SlideValue(keys, 200) == 0);
    CHECK(cCutScene::LineAlpha(500) == 127 && cCutScene::LineAlpha(2000) == 255);

    const std::filesystem::path pak = "analysis/pak";
    if (!std::filesystem::exists(pak)) {
        std::printf("dati non estratti: controllo dei file saltato\n");
        return 0;
    }
    int scenes = 0;
    for (const auto& entry : std::filesystem::directory_iterator(pak / "Italian/CutScenes")) {
        if (entry.path().extension() != ".xml" || entry.path().stem().string().rfind("Chap", 0) != 0) continue;
        const std::string name = entry.path().filename().string();
        const auto slides = LoadBinaryXml((pak / "Assets/CutScenes" / name).string());
        const auto texts = LoadBinaryXml(entry.path().string());
        CHECK(slides && texts);
        cCutScene scene;
        CHECK(scene.Load(*slides, *texts));
        CHECK(!scene.Lines().empty() && !scene.Voice().empty() && scene.Duration() > 0);
        CHECK(!scene.Draws(5000).empty());
        CHECK(!scene.Finished(0) && scene.Finished(scene.Duration() + 5000));
        ++scenes;
    }
    cCutScene intro;
    CHECK(intro.Load(*LoadBinaryXml((pak / "Assets/CutScenes/Chap1_Intro.xml").string()),
                     *LoadBinaryXml((pak / "Italian/CutScenes/Chap1_Intro.xml").string())));
    const auto draws = intro.Draws(14500);
    CHECK(draws.size() == 1 && draws[0].x == 0 && draws[0].y == 128 - 59 && draws[0].width == 1024 &&
          draws[0].height == 630 && draws[0].alpha == 1);
    CHECK(intro.Line(14500) == 1 && intro.Line(500) == -1);
    CHECK(intro.Draws(1500).size() == 2);  // icona e immagine che compare
    CHECK(intro.Draws(1500)[0].width == 1024 && intro.Draws(1500)[0].height == 512);
    std::printf("scene %d\n", scenes);
    return 0;
}
