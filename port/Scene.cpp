#include "Scene.hpp"
#include "Language.hpp"

#include <algorithm>
#include <sstream>
#include <vector>

namespace wargstone::port {

bool Scene::Load(const std::filesystem::path& data, std::string file) {
    std::replace(file.begin(), file.end(), '\\', '/');
    // Gli script danno il percorso dentro Assets (`CutScenes\X.xml`).
    if (file.rfind("Assets/", 0) != 0) file = "Assets/" + file;
    const std::filesystem::path relative = file;
    const auto slides = LoadBinaryXml((data / "pak" / relative).string());
    const auto texts = LoadBinaryXml((data / "pak" / LanguageFolder() / "CutScenes" / relative.filename()).string());
    return slides && texts && scene_.Load(*slides, *texts);
}

bool Scene::VoiceDue(std::string& path) {
    if (voiced_ || scene_.Voice().empty() || time_ < scene_.VoiceDelay()) return false;
    voiced_ = true;
    // [Ipotesi] le voci ci sono solo in inglese.
    path = "English/" + scene_.Voice();
    std::replace(path.begin(), path.end(), '\\', '/');
    return true;
}

void Scene::Draw(Graphics& graphics) const {
    const int time = static_cast<int>(time_);
    graphics.Fill({0, 0, 1024, 768}, {0, 0, 0, 255});
    for (const SlideDraw& draw : scene_.Draws(time)) {
        // [Da chiarire] l'immagine 0 è l'icona finale.
        if (!draw.image || draw.image->id == 0) continue;
        const SlideRect& part = draw.image->source;
        graphics.Sheet(draw.image->file, {part.x / 2.0f, part.y / 2.0f, part.width / 2.0f, part.height / 2.0f},
                       {static_cast<float>(draw.x), static_cast<float>(draw.y), static_cast<float>(draw.width),
                        static_cast<float>(draw.height)},
                       false, std::clamp(draw.alpha, 0.0f, 1.0f), draw.angle * 57.29578);
    }
    for (const SlideRect& clear : scene_.Clears()) {
        graphics.Fill({static_cast<float>(clear.x), static_cast<float>(clear.y), static_cast<float>(clear.width),
                       static_cast<float>(clear.height)},
                      {0, 0, 0, 255});
    }
    const int line = scene_.Line(time);
    if (line < 0) return;
    // [Letta] 0x001e0430: a capo a 800 punti.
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
