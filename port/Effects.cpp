#include "Effects.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace wargstone::port {

Effects::Effects(const std::filesystem::path& data)
    : particles_([this](float low, float high) { return std::uniform_real_distribution<float>(low, high)(random_); }) {
    effects_.LoadDirectory((data / "pak/Assets/Effects").string());
    particles_.LoadDirectory((data / "pak/Assets/Particles").string());
    // Porting: per il secondo giocatore della sfida gli anelli sono rossi (lo stesso ritaglio di `SwapGemAI`).
    for (const char* name : {"SpellSelectGem0", "SpellSelectGem1", "SpellDeselectGem", "SwapGem"}) {
        effects_.Variant(name, std::string(name) + "P2", 91);
    }
}

void Effects::Start(const std::string& name, int x, int y) {
    const int now = static_cast<int>(time_ * 1000);
    if (effects_.Find(name)) {
        effects_.Start(name, x, y, now);
    } else if (const int handle = particles_.Create(name, x, y, now)) {
        loose_.emplace_back(handle, time_ + 1.0);
    }
}

int Effects::Roll(int spread) { return std::uniform_int_distribution<int>(-spread, spread)(random_); }

void Effects::Trail(const std::string& name, float x1, float y1, float x2, float y2, double seconds) {
    trails_.push_back({name, x1, y1, x2, y2, time_, seconds, time_});
}

// [Letto] 0x00115440: punti = clamp(max(|dx|, |dy|) / 50, 3, 24); gli intermedi di ogni spezzata g spostati di
// ±(4+g) in x e ±2 in y, poi ogni 60 ms di x ±1 e y ±(4 + g/2), cumulativo.
void Effects::Lightning(int x1, int y1, int x2, int y2, float seconds) {
    Bolt bolt;
    const int count = std::clamp(std::max(std::abs(x2 - x1), std::abs(y2 - y1)) / 50, 3, 24);
    for (int g = 0; g < 5; ++g) {
        for (int i = 0; i < count; ++i) {
            const float along = static_cast<float>(i) / static_cast<float>(count - 1);
            const bool end = i == 0 || i == count - 1;
            bolt.lines[static_cast<std::size_t>(g)].emplace_back(
                static_cast<float>(x1) + static_cast<float>(x2 - x1) * along + (end ? 0 : static_cast<float>(Roll(4 + g))),
                static_cast<float>(y1) + static_cast<float>(y2 - y1) * along + (end ? 0 : static_cast<float>(Roll(2))));
        }
    }
    bolt.end = time_ + seconds;
    bolt.next = time_ + 0.06;
    bolts_.push_back(std::move(bolt));
    Start("MessageWhite", x2, y2);
}

void Effects::Update(double seconds) {
    time_ += seconds;
    std::erase_if(bolts_, [this](const Bolt& bolt) { return time_ >= bolt.end; });
    for (Bolt& bolt : bolts_) {
        if (time_ < bolt.next) continue;
        bolt.next += 0.06;
        for (int g = 0; g < 5; ++g) {
            auto& line = bolt.lines[static_cast<std::size_t>(g)];
            for (std::size_t i = 1; i + 1 < line.size(); ++i) {
                line[i].first += static_cast<float>(Roll(1));
                line[i].second += static_cast<float>(Roll(4 + g / 2));
            }
        }
    }
    std::erase_if(loose_, [this](const auto& emitter) {
        if (time_ < emitter.second) return false;
        particles_.Stop(emitter.first);
        return true;
    });
    // Fa partire i figli anche fra un disegno e l'altro (i rettangoli qui non si disegnano).
    effects_.Update(static_cast<int>(time_ * 1000), 0, 0, *this);
    // [Letto] 0x00115440: nel punto raggiunto nasce una particella `Message<Colore>`, che resta e sfuma.
    // [Ipotesi] un fotogramma del gioco = 20 ms (PAL, 50 al secondo).
    std::erase_if(trails_, [this](Moving& trail) {
        const double end = trail.start + trail.seconds;
        for (; trail.next <= std::min(time_, end); trail.next += 0.02) {
            const float along = static_cast<float>((trail.next - trail.start) / trail.seconds);
            particles_.Create(trail.name, static_cast<int>(trail.x1 + (trail.x2 - trail.x1) * along),
                              static_cast<int>(trail.y1 + (trail.y2 - trail.y1) * along),
                              static_cast<int>(trail.next * 1000));
        }
        return time_ >= end;
    });
    particles_.Update(static_cast<int>(time_ * 1000));
}

void Effects::Draw(Graphics& graphics) {
    graphics_ = &graphics;
    effects_.Update(static_cast<int>(time_ * 1000), 0, 0, *this);
    // [Letto] 0x00115800: ogni segmento è una striscia verticale di Skin_Buttons_Misc alta 80, lunga 1,4 volte il
    // segmento; strisce, colori e posizione come in tools/battle_screen.py (verificato in gioco).
    static const int kStrips[5] = {2, 1, 1, 0, 0};
    int variant = 0;
    for (const Bolt& bolt : bolts_) {
        for (int g = 0; g < 5; ++g) {
            const auto& line = bolt.lines[static_cast<std::size_t>(g)];
            const int kind = kStrips[g];
            const float width = kind == 0 ? 10.0f : kind == 1 ? 20.0f : 32.0f;
            const SDL_Color tint{0xf0, 0xf0, static_cast<Uint8>(0xdc - 16 * g), static_cast<Uint8>(0xff - 20 * g)};
            for (std::size_t i = 0; i + 1 < line.size(); ++i, ++variant) {
                const auto [ax, ay] = line[i];
                const auto [bx, by] = line[i + 1];
                const float length = 1.4f * std::hypot(ax - bx, ay - by);
                if (length < 1) continue;
                const float v = static_cast<float>(variant & 3);
                const SDL_FRect source = kind == 0 ? SDL_FRect{438 + 11 * v, 312, width, 80}
                                         : kind == 1 ? SDL_FRect{350 + 21 * v, 312, width, 80}
                                                     : SDL_FRect{350 + 33 * v, 231, width, 80};
                const SDL_FRect target{ax + (bx - ax) / 2 - width / 2 - (bx - ax) / 5,
                                       ay + (by - ay) / 2 - 40 - (by - ay) / 5, width, length};
                const double angle = 1.5707963 - std::atan2(ay - by, ax - bx);
                graphics.Tinted("bmp_skin_buttmisc", source, target, tint, -angle * 57.29578);
            }
        }
    }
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
