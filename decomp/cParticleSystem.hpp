// Particelle (`Assets/Particles/*.xml`), classe originale cParticleSystem (RTTI); nomi di metodi e campi nostri.
// Unità: 1 unità del mondo = 100 punti dello schermo, y verso l'alto ([Letta] 0x0020da70).
#pragma once

#include <array>
#include <functional>
#include <string>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone {

struct ParticleVector {
    float x = 0, y = 0, z = 0;
};

// [Letta] 0x0020e1f8: i valori di un file, con i nomi dei tag.
struct ParticleDefinition {
    std::string name, texture;
    float lifetime = 0;  // secondi; 0 = l'emettitore non scade
    int max = 0, release = 0, total = 0;  // total 0 = nessun limite
    float interval = 0, life = 0;
    bool additive = true;
    float size = 0;
    std::array<float, 4> color{};
    float target_size = 0, target_start = 0;
    std::array<float, 4> target_color{};
    ParticleVector position, velocity, gravity;
    float position_var = 0, velocity_var = 0;
    bool position_perimeter = false, position_planar = false, velocity_planar = false;
    std::array<bool, 3> position_planes{}, velocity_planes{};
    bool air_resistance = true, wind = false;
    int steps = 1;  // copie della scia
    bool moves = false;  // <AnimPosition>
    ParticleVector move;
    float move_var = 0, move_start = 0, move_end = 0;
};

struct Particle {
    ParticleVector position, velocity;
    float birth = 0, size = 0;
    std::array<float, 4> color{};
};

struct ParticleEmitter {
    const ParticleDefinition* definition = nullptr;  // nullptr: posto libero
    ParticleVector position;
    ParticleVector anchor;  // punto di creazione, da cui parte <AnimPosition>
    float var = 0;
    float time = 0, last_release = 0;
    int emitted = 0;
    int expires = 0;  // millisecondi; 0 = mai
    std::vector<Particle> particles;
};

// Un quadrato da disegnare, in punti dello schermo: [Letta] 0x001e6dc8.
struct ParticleQuad {
    const ParticleDefinition* definition = nullptr;
    float x = 0, y = 0;  // centro
    float side = 0;
    std::array<float, 4> color{};
};

class cParticleSystem {
public:
    // Numero casuale uniforme fra i due estremi ([Letta] 0x0020aa58).
    using Random = std::function<float(float, float)>;

    cParticleSystem(Random random, float screen_height = 768.0f)
        : random_(std::move(random)), screen_height_(screen_height) {}

    bool Add(const std::string& name, const XmlElement& document);
    int LoadDirectory(const std::string& directory);  // il nome è quello del file, senza estensione
    const ParticleDefinition* Find(const std::string& name) const;

    // [Letta] 0x0020da70 / 0x0020d010: identificatore non nullo, o 0.
    int Create(const std::string& name, int x, int y, int now);
    void Move(int handle, int x, int y);  // [Letta] 0x0020dfa8: lo scostamento del file non è riaggiunto
    void Stop(int handle);                // [Letta] 0x0020e168
    // [Letta] 0x0020d510 / 0x0020bb40: avanza tutti gli emettitori fino a `now` millisecondi.
    void Update(int now);
    std::vector<ParticleQuad> Quads() const;
    const ParticleEmitter* Emitter(int handle) const;
    const ParticleVector& Wind() const { return wind_; }

private:
    ParticleVector OnSphere();
    ParticleVector InBall();
    ParticleVector InPlanes(const std::array<bool, 3>& planes);
    ParticleVector InDisc(const std::array<bool, 3>& planes);
    void Step(ParticleEmitter& emitter, float seconds);
    void Gust();

    Random random_;
    float screen_height_;
    std::vector<ParticleDefinition> definitions_;
    std::vector<ParticleEmitter> emitters_;
    int last_update_ = 0;
    ParticleVector wind_{0.5f, 0, 0};  // [Letta] 0x0020ca28
    float gust_step_ = 0;
    int gust_frames_ = 0;
};

}  // namespace wargstone
