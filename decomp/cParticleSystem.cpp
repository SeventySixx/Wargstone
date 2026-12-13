#include "cParticleSystem.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>

namespace wargstone {

namespace {

constexpr float kPi = 3.1415927f;

float Real(const XmlElement* element, const char* key, float missing = 0) {
    if (!element || element->Attribute(key).empty()) return missing;
    return static_cast<float>(std::atof(element->Attribute(key).c_str()));
}

int Integer(const XmlElement* element, const char* key, int missing = 0) {
    return static_cast<int>(Real(element, key, static_cast<float>(missing)));
}

bool Is(const XmlElement* element, const char* key, const char* value) {
    return element && element->Attribute(key) == value;
}

ParticleVector Vector(const XmlElement* element) {
    return {Real(element, "x"), Real(element, "y"), Real(element, "z")};
}

std::array<float, 4> Colour(const XmlElement* element) {
    return {Real(element, "r"), Real(element, "g"), Real(element, "b"), Real(element, "a")};
}

std::array<bool, 3> Planes(const XmlElement* element) {
    std::array<bool, 3> planes{};
    const std::string text = element ? element->Attribute("planes") : "";
    for (std::size_t i = 0; i < 3 && i < text.size(); ++i) planes[i] = text[i] != '0';
    return planes;
}

float Lerp(float a, float b, float f) { return a + (b - a) * f; }

// [Letta] 0x00209b50: 0 prima di `from`, 1 da `to` in poi.
float Ramp(float time, float from, float to) {
    if (time < from) return 0;
    if (time >= to) return 1;
    return (time - from) / (to - from);
}

void AddScaled(ParticleVector& target, const ParticleVector& source, float scale) {
    target.x += source.x * scale;
    target.y += source.y * scale;
    target.z += source.z * scale;
}

}  // namespace

bool cParticleSystem::Add(const std::string& name, const XmlElement& document) {
    const XmlElement* root = document.Child("Particle");
    if (!root) return false;
    const XmlElement* number = root->Child("Number");
    const XmlElement* graphics = root->Child("Graphics");
    const XmlElement* animation = root->Child("Animation");
    const XmlElement* position = root->Child("Position");
    const XmlElement* velocity = root->Child("Velocity");
    const XmlElement* forces = root->Child("Forces");
    const XmlElement* move = root->Child("AnimPosition");
    ParticleDefinition d;
    d.name = name;
    d.texture = root->Attribute("texture");
    d.lifetime = Real(root, "lifetime") / 1000.0f;
    // [Verificato in memoria] la versione PS2 tiene un quarto delle particelle del file (almeno una se non zero):
    // le 51 definizioni caricate dal gioco hanno tutte max, release e total divisi per 4.
    const auto quarter = [](int value) { return value > 0 ? std::max(1, value / 4) : 0; };
    d.max = quarter(Integer(number, "max"));
    d.release = quarter(Integer(number, "release"));
    d.total = quarter(Integer(number, "total"));
    d.interval = Real(number, "interval");
    d.life = Real(number, "life");
    d.additive = !Is(graphics, "blend", "alpha");
    d.size = Real(graphics, "size");
    d.color = Colour(graphics);
    d.target_size = Real(animation, "size");
    d.target_start = Real(animation, "start");
    d.target_color = Colour(animation);
    d.position = Vector(position);
    d.position_var = Real(position, "var");
    d.position_perimeter = Is(position, "perimeter", "on");
    d.position_planar = Is(position, "planar", "on");
    d.position_planes = Planes(position);
    d.velocity = Vector(velocity);
    d.velocity_var = Real(velocity, "var");
    d.velocity_planar = Is(velocity, "planar", "on");
    d.velocity_planes = Planes(velocity);
    d.gravity = Vector(root->Child("Gravity"));
    d.air_resistance = !Is(forces, "airresistance", "off");
    d.wind = Is(forces, "wind", "on");
    d.steps = Integer(root->Child("Shape"), "steps", 1);
    if (move) {
        d.moves = true;
        d.move = Vector(move);
        d.move_var = Real(move, "var");
        d.move_start = Real(move, "start");
        d.move_end = Real(move, "end");
    }
    definitions_.push_back(std::move(d));
    return true;
}

int cParticleSystem::LoadDirectory(const std::string& directory) {
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (entry.path().extension() == ".xml") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    int count = 0;
    for (const auto& file : files) {
        const auto document = LoadBinaryXml(file.string());
        if (document && Add(file.stem().string(), *document)) ++count;
    }
    return count;
}

const ParticleDefinition* cParticleSystem::Find(const std::string& name) const {
    for (const ParticleDefinition& definition : definitions_) {
        if (definition.name == name) return &definition;
    }
    return nullptr;
}

int cParticleSystem::Create(const std::string& name, int x, int y, int now) {
    const ParticleDefinition* definition = Find(name);
    if (!definition) return 0;
    std::size_t index = 0;
    while (index < emitters_.size() && emitters_[index].definition) ++index;
    if (index == emitters_.size()) emitters_.emplace_back();
    ParticleEmitter& emitter = emitters_[index];
    emitter = {};
    emitter.definition = definition;
    emitter.position = {static_cast<float>(x) / 100.0f, (screen_height_ - static_cast<float>(y)) / 100.0f, 0};
    AddScaled(emitter.position, definition->position, 1.0f);
    emitter.anchor = emitter.position;
    emitter.var = definition->position_var;
    if (definition->lifetime > 0) emitter.expires = now + static_cast<int>(definition->lifetime * 1000.0f);
    return static_cast<int>(index) + 1;
}

const ParticleEmitter* cParticleSystem::Emitter(int handle) const {
    if (handle < 1 || static_cast<std::size_t>(handle) > emitters_.size()) return nullptr;
    const ParticleEmitter& emitter = emitters_[handle - 1];
    return emitter.definition ? &emitter : nullptr;
}

void cParticleSystem::Move(int handle, int x, int y) {
    if (!Emitter(handle)) return;
    ParticleEmitter& emitter = emitters_[handle - 1];
    emitter.position = {static_cast<float>(x) / 100.0f, (screen_height_ - static_cast<float>(y)) / 100.0f, 0};
}

void cParticleSystem::Stop(int handle) {
    if (Emitter(handle)) emitters_[handle - 1] = {};
}

ParticleVector cParticleSystem::OnSphere() {  // [Letta] 0x0020aab0
    const float z = random_(-1, 1);
    const float angle = random_(-kPi, kPi);
    const float radius = std::sqrt(1 - z * z);
    return {std::cos(angle) * radius, std::sin(angle) * radius, z};
}

ParticleVector cParticleSystem::InBall() {  // [Letta] 0x0020ab88
    ParticleVector v = OnSphere();
    const float k = random_(0, 1);
    return {v.x * k, v.y * k, v.z * k};
}

ParticleVector cParticleSystem::InPlanes(const std::array<bool, 3>& planes) {  // [Letta] 0x0020ac18
    ParticleVector v;
    float* parts[3] = {&v.x, &v.y, &v.z};
    bool any = false;
    for (int i = 0; i < 3; ++i) {
        if (!planes[i]) continue;
        *parts[i] = random_(-1, 1);
        any = true;
    }
    const float length = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (!any || length == 0) return v;
    return {v.x / length, v.y / length, v.z / length};
}

ParticleVector cParticleSystem::InDisc(const std::array<bool, 3>& planes) {  // [Letta] 0x0020ae80
    ParticleVector v = InPlanes(planes);
    const float k = random_(0, 1);
    return {v.x * k, v.y * k, v.z * k};
}

void cParticleSystem::Gust() {  // [Letta] 0x0020d738: ogni tanto il vento va verso un nuovo valore in 40 fotogrammi
    if (gust_frames_ == 0) {
        if (random_(0, 100) <= 0.8f) {
            gust_step_ = (random_(0, 1) - wind_.x) / 40.0f;
            gust_frames_ = 40;
        }
        return;
    }
    wind_.x += gust_step_;
    --gust_frames_;
}

void cParticleSystem::Step(ParticleEmitter& emitter, float seconds) {
    const ParticleDefinition& d = *emitter.definition;
    emitter.time += seconds;
    if (d.moves) {  // [Letta] 0x0020b6a0
        const float f = Ramp(emitter.time, d.move_start, d.move_end);
        emitter.position = emitter.anchor;
        AddScaled(emitter.position, d.move, f);
        emitter.var = Lerp(d.position_var, d.move_var, f);
    }
    auto& particles = emitter.particles;
    for (std::size_t i = 0; i < particles.size();) {
        Particle& p = particles[i];
        const float age = emitter.time - p.birth;
        if (d.life <= age) {
            particles.erase(particles.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        AddScaled(p.velocity, d.gravity, seconds);
        if (d.air_resistance) {
            const ParticleVector target = d.wind ? wind_ : ParticleVector{};
            p.velocity.x += (target.x - p.velocity.x) * seconds;
            p.velocity.y += (target.y - p.velocity.y) * seconds;
            p.velocity.z += (target.z - p.velocity.z) * seconds;
        }
        AddScaled(p.position, p.velocity, seconds);
        const float f = Ramp(age, d.target_start, d.life);
        p.size = Lerp(d.size, d.target_size, f);
        for (int c = 0; c < 4; ++c) p.color[c] = Lerp(d.color[c], d.target_color[c], f);
        ++i;
    }
    if (d.interval >= emitter.time - emitter.last_release) return;
    if (d.total && d.total <= emitter.emitted) return;  // controllato una volta per raffica
    emitter.last_release = emitter.time;
    for (int n = 0; n < d.release; ++n) {
        if (d.total) ++emitter.emitted;
        if (static_cast<int>(particles.size()) >= d.max) continue;
        Particle p;
        p.position = emitter.position;
        if (emitter.var != 0) {
            const ParticleVector direction =
                d.position_planar ? (d.position_perimeter ? InPlanes(d.position_planes) : InDisc(d.position_planes))
                                  : (d.position_perimeter ? OnSphere() : InBall());
            AddScaled(p.position, direction, emitter.var);
        }
        p.velocity = d.velocity;
        if (d.velocity_var != 0) {
            AddScaled(p.velocity, d.velocity_planar ? InDisc(d.velocity_planes) : OnSphere(), d.velocity_var);
        }
        p.birth = emitter.time;
        p.size = d.size;
        p.color = d.color;
        particles.push_back(p);
    }
}

void cParticleSystem::Update(int now) {
    Gust();
    const float seconds = static_cast<float>(now - last_update_) * 0.001f;
    last_update_ = now;
    if (seconds < 0.001f) return;
    for (ParticleEmitter& emitter : emitters_) {
        if (!emitter.definition) continue;
        Step(emitter, seconds);
        // Allo scadere l'emettitore non è più aggiornato né disegnato ([Letta] 0x0020d510, 0x0020c9a0).
        if (emitter.expires && emitter.expires < now) emitter = {};
    }
}

std::vector<ParticleQuad> cParticleSystem::Quads() const {
    std::vector<ParticleQuad> quads;
    for (const ParticleEmitter& emitter : emitters_) {
        if (!emitter.definition) continue;
        const ParticleDefinition& d = *emitter.definition;
        for (const Particle& p : emitter.particles) {
            for (int s = 0; s < std::max(d.steps, 1); ++s) {  // scia: copie 0,04 s indietro e più piccole di 0,05
                const float back = static_cast<float>(s) * 0.04f;
                quads.push_back({&d, (p.position.x - back * p.velocity.x) * 100.0f,
                                 screen_height_ - (p.position.y - back * p.velocity.y) * 100.0f,
                                 (p.size - static_cast<float>(s) * 0.05f) * 100.0f, p.color});
            }
        }
    }
    return quads;
}

}  // namespace wargstone
