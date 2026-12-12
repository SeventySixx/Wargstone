// Gli effetti chiesti dagli script (particelle ed effetti speciali di `decomp/`), disegnati sopra la battaglia.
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
    // Un effetto di `Assets/Effects`, altrimenti il sistema di particelle con quel nome, in (x, y) dello schermo.
    void Start(const std::string& name, int x, int y);
    void Update(double seconds);
    void Draw(Graphics& graphics);

private:
    void Draw(const EffectQuad& quad) override;
    int CreateParticles(const std::string& name, int x, int y) override;
    void MoveParticles(int handle, int x, int y) override;
    void StopParticles(int handle) override;

    std::mt19937 random_{1};
    cSpecialEffectManager effects_;
    cParticleSystem particles_;
    Graphics* graphics_ = nullptr;  // solo durante il disegno
    double time_ = 0;
    // Un emettitore senza scadenza avviato da solo (non da un effetto) si ferma dopo un secondo ([Ipotesi]).
    std::vector<std::pair<int, double>> loose_;
};

}  // namespace wargstone::port
