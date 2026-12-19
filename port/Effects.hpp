// The effects requested by the scripts (particles and special effects of `decomp/`), drawn over the battle.
#pragma once

#include <filesystem>
#include <random>
#include <string>

#include "Graphics.hpp"
#include "cParticleSystem.hpp"
#include "cSpecialEffect.hpp"

namespace wargstone::port {

class Effects : private cEffectRenderer {
public:
    explicit Effects(const std::filesystem::path& data);
    // An effect of `Assets/Effects`, otherwise the particle system with that name, at (x, y) of the screen.
    void Start(const std::string& name, int x, int y);
    // A bolt between two points, as in 0x00114808 / 0x00115440 / 0x00115800.
    void Lightning(int x1, int y1, int x2, int y2, float seconds);
    // The trail of a match: at every frame a new emitter is born a little further on (0x00115440).
    void Trail(const std::string& name, float x1, float y1, float x2, float y2, double seconds);
    void Update(double seconds);
    void Draw(Graphics& graphics);

private:
    void Draw(const EffectQuad& quad) override;
    int CreateParticles(const std::string& name, int x, int y) override;
    void MoveParticles(int handle, int x, int y) override;
    void StopParticles(int handle) override;

    struct Bolt {
        std::array<std::vector<std::pair<float, float>>, 5> lines;
        double end = 0, next = 0;
    };
    struct Moving {
        std::string name;
        float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        double start = 0, seconds = 0, next = 0;
    };
    int Roll(int spread);  // integer between -spread and spread

    std::mt19937 random_{1};
    std::vector<Bolt> bolts_;
    std::vector<Moving> trails_;
    cSpecialEffectManager effects_;
    cParticleSystem particles_;
    Graphics* graphics_ = nullptr;  // only during drawing
    double time_ = 0;
    // An emitter without expiry started by itself (not by an effect) stops after one second ([Hypothesis]).
    std::vector<std::pair<int, double>> loose_;
};

}  // namespace wargstone::port
