// Simulazione di un emettitore (cParticleSystem); con i dati estratti percorre tutti i file delle particelle.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>

#include "cParticleSystem.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

namespace {

XmlElement Node(std::string name, std::vector<std::pair<std::string, std::string>> attributes,
                std::vector<XmlElement> children = {}) {
    return {std::move(name), std::move(attributes), "", std::move(children)};
}

bool Near(float a, float b) { return a - b < 0.001f && b - a < 0.001f; }

}  // namespace

int main() {
    cParticleSystem system([](float low, float high) { return (low + high) / 2 + 1e-3f; });
    CHECK(system.Add("t", Node("", {}, {Node("Particle", {{"texture", "Star"}, {"lifetime", "1000"}}, {
        // Nel gioco un quarto: 3 e 2.
        Node("Number", {{"max", "12"}, {"release", "8"}, {"interval", "0.05"}, {"life", "0.25"}, {"total", "0"}}),
        Node("Graphics", {{"size", "1"}, {"r", "1"}, {"a", "1"}}),
        Node("Animation", {{"size", "0"}, {"a", "0"}, {"start", "0"}}),
        Node("Velocity", {{"x", "1"}}), Node("Forces", {{"airresistance", "off"}})})})));
    CHECK(system.Create("x", 0, 0, 0) == 0);
    const int handle = system.Create("t", 100, 668, 0);
    system.Update(100);  // prima raffica
    const ParticleEmitter* emitter = system.Emitter(handle);
    CHECK(emitter && emitter->particles.size() == 2);
    CHECK(Near(emitter->position.x, 1) && Near(emitter->position.y, 1));
    system.Update(200);
    CHECK(emitter->particles.size() == 3);  // mai più di `max`
    CHECK(Near(emitter->particles[0].position.x, 1.1f) && Near(emitter->particles[0].size, 0.6f));
    const auto quads = system.Quads();
    CHECK(quads.size() == 3 && Near(quads[0].x, 110) && Near(quads[0].y, 668) && Near(quads[0].side, 60));
    system.Update(1001);
    CHECK(!system.Emitter(handle));  // scaduto

    const std::filesystem::path folder = "analysis/pak/Assets/Particles";
    if (!std::filesystem::exists(folder)) {
        std::printf("dati non estratti: controllo dei file saltato\n");
        return 0;
    }
    std::mt19937 engine(1);
    cParticleSystem game([&engine](float low, float high) {
        return std::uniform_real_distribution<float>(low, high)(engine);
    });
    CHECK(game.LoadDirectory(folder.string()) == 51);
    std::size_t most = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() == ".xml") CHECK(game.Create(entry.path().stem().string(), 512, 384, 0) != 0);
    }
    for (int now = 16; now <= 10000; now += 16) {
        game.Update(now);
        const auto live = game.Quads();
        most = std::max(most, live.size());
        for (const ParticleQuad& quad : live) CHECK(quad.x == quad.x && quad.y == quad.y);
    }
    std::printf("emettitori 51, al massimo %zu quadrati, %zu ancora vivi dopo 10 s\n", most, game.Quads().size());
    return 0;
}
