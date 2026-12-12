#include "Effects.hpp"

namespace wargstone::port {

Effects::Effects(const std::filesystem::path& data)
    : particles_([this](float low, float high) { return std::uniform_real_distribution<float>(low, high)(random_); }) {
    effects_.LoadDirectory((data / "pak/Assets/Effects").string());
    particles_.LoadDirectory((data / "pak/Assets/Particles").string());
}

void Effects::Start(const std::string& name, int x, int y) {
    const int now = static_cast<int>(time_ * 1000);
    if (effects_.Find(name)) {
        effects_.Start(name, x, y, now);
    } else if (const int handle = particles_.Create(name, x, y, now)) {
        loose_.emplace_back(handle, time_ + 1.0);
    }
}

void Effects::Update(double seconds) {
    time_ += seconds;
    std::erase_if(loose_, [this](const auto& emitter) {
        if (time_ < emitter.second) return false;
        particles_.Stop(emitter.first);
        return true;
    });
    // Fa partire i figli anche fra un disegno e l'altro (i rettangoli qui non si disegnano).
    effects_.Update(static_cast<int>(time_ * 1000), 0, 0, *this);
    particles_.Update(static_cast<int>(time_ * 1000));
}

void Effects::Draw(Graphics& graphics) {
    graphics_ = &graphics;
    effects_.Update(static_cast<int>(time_ * 1000), 0, 0, *this);
    for (const ParticleQuad& quad : particles_.Quads()) {
        // Il file dà il solo nome dell'immagine, nella cartella delle particelle.
        graphics.Glow("Assets/Particles/" + quad.definition->texture, {quad.x - quad.side / 2, quad.y - quad.side / 2, quad.side, quad.side},
                      quad.color, quad.definition->additive);
    }
    graphics_ = nullptr;
}

void Effects::Draw(const EffectQuad& quad) {
    if (!graphics_ || !quad.effect) return;
    graphics_->Tinted(quad.effect->bitmap,
                      {static_cast<float>(quad.source_x), static_cast<float>(quad.source_y),
                       static_cast<float>(quad.source_w), static_cast<float>(quad.source_h)},
                      {static_cast<float>(quad.x), static_cast<float>(quad.y), static_cast<float>(quad.width),
                       static_cast<float>(quad.height)},
                      {static_cast<Uint8>(quad.red), static_cast<Uint8>(quad.green), static_cast<Uint8>(quad.blue),
                       static_cast<Uint8>(quad.alpha)},
                      quad.angle * 57.29578);
}

int Effects::CreateParticles(const std::string& name, int x, int y) {
    return particles_.Create(name, x, y, static_cast<int>(time_ * 1000));
}

void Effects::MoveParticles(int handle, int x, int y) { particles_.Move(handle, x, y); }
void Effects::StopParticles(int handle) { particles_.Stop(handle); }

}  // namespace wargstone::port
