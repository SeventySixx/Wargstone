#include "cSprite.hpp"

#include <cstdlib>
#include <cstring>

namespace wargstone {

namespace {

constexpr const char* kTypeNames[] = {"walk", "stand", "wait", "effect1", "effect2", "icon", "ride"};

int Number(const XmlElement& element, const char* key) { return std::atoi(element.Attribute(key).c_str()); }

}  // namespace

int cSpriteAnimation::TotalDuration() const {
    int total = 0;
    for (const SpriteFrame& frame : frames) total += frame.duration;
    return total;
}

const cSpriteAnimation* cSpriteData::Find(SpriteAnimationType type) const {
    for (const cSpriteAnimation& animation : animations) {
        if (animation.type == type) return &animation;
    }
    return nullptr;
}

int SpriteDirection(float angle, int directions) {
    int degrees = static_cast<int>(angle * 180.0f / 3.1415927f) % 360;
    if (degrees < 0) degrees += 360;
    switch (directions) {
        case 2: return (degrees + 90) / 180 % 2;
        case 4: return (degrees + 45) / 90 % 4;
        case 8: return (degrees + 22) / 45 % 8;
        default: return 0;
    }
}

int SpriteFrameAt(const cSpriteAnimation& animation, int elapsed) {
    const int total = animation.TotalDuration();
    if (total <= 0) return 0;
    int reached = 0;
    for (std::size_t i = 0; i < animation.frames.size(); ++i) {
        reached += animation.frames[i].duration;
        if (elapsed % total <= reached) return static_cast<int>(i);
    }
    return 0;
}

SpriteQuad SpriteQuadAt(const cSpriteAnimation& animation, float angle, int elapsed) {
    SpriteQuad quad;
    if (animation.frames.empty()) return quad;
    const SpriteFrame& frame = animation.frames[SpriteFrameAt(animation, elapsed)];
    const int turn = SpriteDirection(angle, animation.directions);
    const int column = animation.flip_xy ? frame.index : turn;
    const int row = animation.flip_xy ? turn : frame.index;
    quad.source_x = animation.x + column * animation.space_x;
    quad.source_y = animation.y + row * animation.space_y;
    quad.source_w = animation.width;
    quad.source_h = animation.height;
    // The scale enlarges around the centre; the integer parts are truncated towards zero.
    const float grow_x = animation.width * frame.scale - animation.width;
    const float grow_y = animation.height * frame.scale - animation.height;
    quad.width = animation.width + static_cast<int>(grow_x);
    quad.height = animation.height + static_cast<int>(grow_y);
    quad.off_x = frame.off_x - animation.origin_x - static_cast<int>(grow_x * 0.5f);
    quad.off_y = frame.off_y - animation.origin_y - static_cast<int>(grow_y * 0.5f);
    return quad;
}

void cSprite::Restart(int now) {
    elapsed_ = 0;
    last_ = now;
}

void cSprite::SetAnimation(SpriteAnimationType type) {
    if (data_) animation_ = data_->Find(type);
}

std::optional<SpriteQuad> cSprite::Draw(int now, float angle) {
    elapsed_ += now - last_;
    last_ = now;
    if (!data_ || !animation_) return std::nullopt;
    return SpriteQuadAt(*animation_, angle, elapsed_);
}

std::optional<cSpriteData> LoadSprite(const XmlElement& document) {
    const XmlElement* root = document.Child("Sprite");
    if (!root) return std::nullopt;
    cSpriteData data;
    data.id = root->Attribute("id");
    data.file = root->Attribute("file");
    for (const XmlElement& node : root->children) {
        if (node.name != "Animation") continue;
        cSpriteAnimation animation;
        const std::string& type = node.Attribute("type");
        for (int i = 0; i < 7; ++i) {
            if (type == kTypeNames[i]) animation.type = static_cast<SpriteAnimationType>(i);
        }
        animation.directions = Number(node, "directions");
        animation.flip_xy = Number(node, "flipxy") != 0;
        for (const XmlElement& child : node.children) {
            if (child.name == "Position") {
                animation.x = Number(child, "x");
                animation.y = Number(child, "y");
                animation.width = Number(child, "width");
                animation.height = Number(child, "height");
                animation.space_x = Number(child, "spacex");
                animation.space_y = Number(child, "spacey");
                animation.origin_x = Number(child, "originx");
                animation.origin_y = Number(child, "originy");
            } else if (child.name == "Frame") {
                SpriteFrame frame{Number(child, "index"), Number(child, "duration"), Number(child, "offx"),
                                  Number(child, "offy"), 1.0f};
                const std::string& scale = child.Attribute("scale");
                if (!scale.empty()) frame.scale = static_cast<float>(std::atof(scale.c_str()));
                animation.frames.push_back(frame);
            }
        }
        data.animations.push_back(std::move(animation));
    }
    return data;
}

}  // namespace wargstone
