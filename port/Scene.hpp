// The illustrated scenes (`cCutScene` of `decomp/`): scrolling images, black rectangles and text. Drawing as in
// `tools/cutscene.py`: the images have 1024x1024 logical points and on disc are half.
#pragma once

#include <filesystem>
#include <string>

#include "Graphics.hpp"
#include "cCutScene.hpp"

namespace wargstone::port {

class Remaster;

class Scene {
public:
    // `file` is the path asked by the script (`Assets\CutScenes\X.xml`).
    bool Load(const std::filesystem::path& data, std::string file);
    void Update(double seconds) { time_ += seconds * 1000; }
    bool Finished() const { return scene_.Finished(static_cast<int>(time_)); }
    // The voice file, relative to `pak/`, and whether it is time to start it (true only once).
    bool VoiceDue(std::string& path);
    // `wide` (port, 16:9): the painting takes the whole width, above the words; with `remaster` the enlarged one is
    // laid over it, if present.
    void Draw(Graphics& graphics, bool wide, const Remaster* remaster) const;

private:
    cCutScene scene_;
    double time_ = 0;
    bool voiced_ = false;
};

}  // namespace wargstone::port
