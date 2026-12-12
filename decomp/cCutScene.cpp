#include "cCutScene.hpp"

#include <cstdlib>

namespace wargstone {

namespace {

constexpr float kPi = 3.1415927f;

int Integer(const XmlElement& element, const char* key) { return std::atoi(element.Attribute(key).c_str()); }

float Real(const XmlElement& element, const char* key) {
    return static_cast<float>(std::atof(element.Attribute(key).c_str()));
}

SlideRect Rect(const XmlElement& element) {
    return {Integer(element, "x"), Integer(element, "y"), Integer(element, "width"), Integer(element, "height")};
}

void Set(std::vector<SlideKey>& keys, int time, float value) {  // 0x001e29c8
    for (SlideKey& key : keys) {
        if (key.time == time) {
            key.value = value;
            return;
        }
    }
    keys.push_back({time, value});
}

SlideDisplay ReadDisplay(const XmlElement& node, const std::vector<SlideImage>& images) {
    SlideDisplay display;
    display.image = Integer(node, "image");
    display.start = Integer(node, "start");
    display.duration = Integer(node, "duration");
    for (const SlideImage& image : images) {
        if (image.id != display.image) continue;
        display.width = image.source.width;
        display.height = image.source.height;
        break;
    }
    if (!node.Attribute("width").empty()) display.width = Integer(node, "width");
    if (!node.Attribute("height").empty()) display.height = Integer(node, "height");

    struct Channel {
        const char* name;
        std::vector<SlideKey> SlideDisplay::*keys;
        float value;
    };
    Channel channels[] = {{"x", &SlideDisplay::x, 0},
                          {"y", &SlideDisplay::y, 0},
                          {"scale", &SlideDisplay::scale, 1},
                          {"angle", &SlideDisplay::angle, 0},
                          {"alpha", &SlideDisplay::alpha, 1}};
    for (Channel& channel : channels) Set(display.*channel.keys, 0, channel.value);
    for (const XmlElement& key : node.children) {
        if (key.name != "Key") continue;
        for (Channel& channel : channels) {
            if (key.Attribute("parameter") != channel.name) continue;
            channel.value = Real(key, "value");
            Set(display.*channel.keys, Integer(key, "time"), channel.value);
        }
    }
    for (Channel& channel : channels) Set(display.*channel.keys, display.duration, channel.value);
    return display;
}

}  // namespace

float SlideValue(const std::vector<SlideKey>& keys, int time) {
    const SlideKey* before = nullptr;
    const SlideKey* after = nullptr;
    for (const SlideKey& key : keys) {
        (time < key.time ? after : before) = &key;
        if (before && after) break;
    }
    if (!before || !after) return 0;
    return before->value + static_cast<float>(time - before->time) * (after->value - before->value) /
                               static_cast<float>(after->time - before->time);
}

bool cCutScene::Load(const XmlElement& slides, const XmlElement& texts) {
    const XmlElement* show = slides.Child("SlideShow");
    const XmlElement* scene = texts.Child("CutScene");
    if (!show || !scene) return false;
    area_ = Rect(*show);
    std::vector<std::pair<int, std::string>> bitmaps;
    for (const XmlElement& node : show->children) {
        if (node.name == "Bitmap") {
            bitmaps.emplace_back(Integer(node, "id"), node.Attribute("file"));
        } else if (node.name == "Clear") {
            clears_.push_back(Rect(node));
        } else if (node.name == "Image") {
            SlideImage image{Integer(node, "id"), "", Rect(node)};
            for (const auto& [id, file] : bitmaps) {
                if (id == Integer(node, "bitmap")) image.file = file;
            }
            images_.push_back(std::move(image));
        } else if (node.name == "Display") {
            displays_.push_back(ReadDisplay(node, images_));
        }
    }
    voice_ = scene->Attribute("voice");
    font_ = scene->Attribute("font");
    voice_delay_ = Integer(*scene, "voicedelay");
    duration_ = Integer(*scene, "duration");
    text_x_ = Integer(*scene, "textx");
    text_y_ = Integer(*scene, "texty");
    for (const XmlElement& node : scene->children) {
        if (node.name != "Text") continue;
        const int time = Integer(node, "time");
        if (!lines_.empty()) lines_.back().duration = time - lines_.back().time;
        lines_.push_back({time, 0, node.text});
    }
    if (!lines_.empty()) lines_.back().duration = duration_ - lines_.back().time;
    return true;
}

std::vector<SlideDraw> cCutScene::Draws(int time) const {
    std::vector<SlideDraw> draws;
    for (const SlideDisplay& display : displays_) {
        const int local = time - display.start;
        if (local < 0 || local > display.duration - 1) continue;
        const SlideImage* image = nullptr;
        for (const SlideImage& candidate : images_) {
            if (candidate.id == display.image) {
                image = &candidate;
                break;
            }
        }
        if (!image) continue;
        const float scale = SlideValue(display.scale, local);
        const int width = static_cast<int>(static_cast<float>(display.width) * scale);
        const int height = static_cast<int>(static_cast<float>(display.height) * scale);
        draws.push_back({image,
                         area_.x + static_cast<int>(SlideValue(display.x, local)) + display.width / 2 - width / 2,
                         area_.y + static_cast<int>(SlideValue(display.y, local)) + display.height / 2 - height / 2,
                         width, height, SlideValue(display.angle, local) * kPi / 180.0f,
                         SlideValue(display.alpha, local)});
    }
    return draws;
}

int cCutScene::Line(int time) const {
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].time <= time && time <= lines_[i].time + lines_[i].duration) return static_cast<int>(i);
    }
    return -1;
}

bool cCutScene::Finished(int time) const {
    if (time < duration_) return false;
    for (const SlideDisplay& display : displays_) {
        const int local = time - display.start;
        if (local >= 0 && local <= display.duration - 1) return false;
    }
    return true;
}

}  // namespace wargstone
