#include "Scene.hpp"
#include "Language.hpp"
#include "Remaster.hpp"
#include "WideLayout.hpp"

#include <algorithm>
#include <sstream>
#include <vector>

namespace wargstone::port {

bool Scene::Load(const std::filesystem::path& data, std::string file) {
    std::replace(file.begin(), file.end(), '\\', '/');
    // The scripts give the path inside Assets (`CutScenes\X.xml`).
    if (file.rfind("Assets/", 0) != 0) file = "Assets/" + file;
    const std::filesystem::path relative = file;
    const auto slides = LoadBinaryXml((data / "pak" / relative).string());
    const auto texts = LoadBinaryXml((data / "pak" / LanguageFolder() / "CutScenes" / relative.filename()).string());
    return slides && texts && scene_.Load(*slides, *texts);
}

bool Scene::VoiceDue(std::string& path) {
    if (voiced_ || scene_.Voice().empty() || time_ < scene_.VoiceDelay()) return false;
    voiced_ = true;
    // [Hypothesis] the voices are only in English.
    path = "English/" + scene_.Voice();
    std::replace(path.begin(), path.end(), '\\', '/');
    return true;
}

void Scene::Draw(Graphics& graphics, bool wide, const Remaster* remaster) const {
    const int time = static_cast<int>(time_);
    // In 16:9 the page starts this far left of the 4:3 screen.
    const float side = wide ? wide::kShift / 2 : 0;
    graphics.Fill({-side, 0, 1024 + 2 * side, 768}, {0, 0, 0, 255});
    // [Read] the scenes show their painting in a window from height 128 to 640, scrolling it upwards. In 16:9 the window
    // starts at the top and the painting, as wide as the page, goes through the same scroll.
    constexpr float kWindowTop = 128, kWindowBottom = 640, kWindow = kWindowBottom - kWindowTop;
    for (const SlideDraw& draw : scene_.Draws(time)) {
        // [Unclear] image 0 is the final icon.
        if (!draw.image || draw.image->id == 0) continue;
        const SlideRect& part = draw.image->source;
        const SDL_FRect source{part.x / 2.0f, part.y / 2.0f, part.width / 2.0f, part.height / 2.0f};
        SDL_FRect target{static_cast<float>(draw.x), static_cast<float>(draw.y), static_cast<float>(draw.width),
                         static_cast<float>(draw.height)};
        if (wide) {
            const float grow = (1024 + 2 * side) / 1024, travel = target.h - kWindow;
            const float scrolled = travel > 0 ? std::clamp((kWindowTop - target.y) / travel, 0.0f, 1.0f) : 0.0f;
            target = {target.x * grow - side, -scrolled * (target.h * grow - kWindowBottom), target.w * grow,
                      target.h * grow};
        }
        const float alpha = std::clamp(draw.alpha, 0.0f, 1.0f);
        graphics.Sheet(draw.image->file, source, target, false, alpha, draw.angle * 57.29578);
        if (!wide || !remaster) continue;
        std::string name = draw.image->file.substr(draw.image->file.find_last_of("/\\") + 1) + ".png";
        if (const auto better = remaster->Find(name); !better.empty()) {
            graphics.Enlarged(better, source, graphics.SheetWidth(draw.image->file), target, alpha * Remaster::kShare);
        }
    }
    if (wide) {
        graphics.Fill({-side, kWindowBottom, 1024 + 2 * side, 768 - kWindowBottom}, {0, 0, 0, 255});
    } else {
        for (const SlideRect& clear : scene_.Clears()) {
            graphics.Fill({static_cast<float>(clear.x), static_cast<float>(clear.y), static_cast<float>(clear.width),
                           static_cast<float>(clear.height)},
                          {0, 0, 0, 255});
        }
    }
    const int line = scene_.Line(time);
    if (line < 0) return;
    // [Read] 0x001e0430: wraps at 800 points.
    std::istringstream words(scene_.Lines()[static_cast<std::size_t>(line)].text);
    std::vector<std::string> rows(1);
    for (std::string word; words >> word;) {
        const std::string trial = rows.back().empty() ? word : rows.back() + " " + word;
        if (graphics.Width(scene_.Font(), trial) > cCutScene::kTextWidth && !rows.back().empty()) rows.push_back(word);
        else rows.back() = trial;
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        graphics.Text(scene_.Font(), rows[i], scene_.TextX(), scene_.TextY() + 20 * static_cast<int>(i), kTextCenter);
    }
}

}  // namespace wargstone::port
