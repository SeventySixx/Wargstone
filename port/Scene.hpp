// Le scene illustrate (`cCutScene` di `decomp/`): immagini che scorrono, rettangoli neri e testo.
// Disegno come `tools/cutscene.py`: le immagini hanno 1024x1024 punti logici e sul disco sono a metà.
#pragma once

#include <filesystem>
#include <string>

#include "Graphics.hpp"
#include "cCutScene.hpp"

namespace wargstone::port {

class Scene {
public:
    // `file` è il percorso chiesto dallo script (`Assets\CutScenes\X.xml`).
    bool Load(const std::filesystem::path& data, std::string file);
    void Update(double seconds) { time_ += seconds * 1000; }
    bool Finished() const { return scene_.Finished(static_cast<int>(time_)); }
    // Il file della voce, relativo a `pak/`, e se è il momento di avviarla (vero una volta sola).
    bool VoiceDue(std::string& path);
    void Draw(Graphics& graphics) const;

private:
    cCutScene scene_;
    double time_ = 0;
    bool voiced_ = false;
};

}  // namespace wargstone::port
