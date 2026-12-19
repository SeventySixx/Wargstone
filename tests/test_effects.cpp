// Interpolation and life of the effects (cSpecialEffectManager); with the extracted data it reads and walks all
// effects.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "cSpecialEffect.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

namespace {

struct Recorder : cEffectRenderer {
    std::vector<EffectQuad> quads;
    int created = 0, moved = 0, stopped = 0, last_x = 0, last_y = 0;
    void Draw(const EffectQuad& quad) override { quads.push_back(quad); }
    int CreateParticles(const std::string&, int x, int y) override {
        last_x = x;
        last_y = y;
        return ++created;
    }
    void MoveParticles(int, int x, int y) override {
        ++moved;
        last_x = x;
        last_y = y;
    }
    void StopParticles(int) override { ++stopped; }
};

XmlElement Node(std::string name, std::vector<std::pair<std::string, std::string>> attributes,
                std::vector<XmlElement> children = {}) {
    return {std::move(name), std::move(attributes), "", std::move(children)};
}

XmlElement Initialize(const char* parameter, const char* value) {
    return Node("Initialize", {{"parameter", parameter}, {"value", value}});
}

XmlElement Animate(const char* parameter, const char* value, const char* time, const char* method) {
    return Node("Animate", {{"parameter", parameter}, {"value", value}, {"time", time}, {"method", method}});
}

}  // namespace

int main() {
    cSpecialEffectManager manager;
    CHECK(manager.Add(Node("", {}, {Node("Effect", {{"name", "a"}, {"bitmap", "bmp_x"}, {"duration", "1.0"}},
        {Initialize("dest_x", "10"), Animate("dest_x", "20", "0.5", "linear"), Animate("dest_x", "0", "0.8", "discrete"),
         Initialize("alpha", "1.0"),
         Node("Child", {{"name", "p"}, {"type", "particle"}, {"time", "0.2"}, {"duration", "0.3"}, {"x", "5"},
                        {"y", "6"}, {"position", ""}})})})));
    const cSpecialEffect& effect = *manager.Find("a");
    CHECK(effect.ValueAt(kDestX, 0.25f) == 15);
    CHECK(effect.ValueAt(kDestX, 0.5f) == 20);
    CHECK(effect.ValueAt(kDestX, 0.7f) == 20);  // discrete: changes only at its time
    CHECK(effect.ValueAt(kDestX, 0.9f) == 0);
    CHECK(effect.ValueAt(kAlpha, 0.0f) == 255);

    Recorder recorder;
    const int index = manager.Start("a", 100, 200, 1000);
    CHECK(index == 0 && manager.Start("a", 0, 0, 1000) == 1);
    manager.Stop(1, recorder);
    manager.Update(1250, 0, 0, recorder);
    CHECK(recorder.quads.size() == 1 && recorder.quads[0].x == 115 && recorder.quads[0].y == 200);
    CHECK(recorder.created == 1 && recorder.last_x == 115 && recorder.last_y == 200 && recorder.moved == 1);
    manager.Update(1500, 0, 0, recorder);
    CHECK(recorder.stopped == 1 && recorder.moved == 1);
    manager.Update(2000, 0, 0, recorder);
    CHECK(!manager.Active(index));
    CHECK(manager.Start("b", 0, 0, 0) == -1);

    const std::filesystem::path folder = "analysis/pak/Assets/Effects";
    if (!std::filesystem::exists(folder)) {
        std::printf("dati non estratti: controllo dei file saltato\n");
        return 0;
    }
    cSpecialEffectManager game;
    CHECK(game.LoadDirectory(folder.string()) == 48);
    Recorder all;
    int started = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        const auto document = LoadBinaryXml(entry.path().string());
        if (!document) continue;
        const std::string name = document->Child("Effect")->Attribute("name");
        const cSpecialEffect* item = game.Find(name);
        CHECK(item && item->duration > 0);
        for (const EffectChild& child : item->children) CHECK(child.particle || game.Find(child.name));
        CHECK(game.Start(name, 0, 0, 0) >= 0);
        ++started;
    }
    for (int now = 0; now <= 20000; now += 16) game.Update(now, 0, 0, all);
    for (int i = 0; i < started; ++i) CHECK(!game.Active(i));
    CHECK(all.created == all.stopped);
    std::printf("effetti %d, rettangoli %zu, emettitori %d\n", started, all.quads.size(), all.created);
    return 0;
}
