// Animated figures (`Assets/Sprites/*.xml`): definition, choice of animation and frame. The original classes (RTTI) are
// cSpriteData (definition), cSpriteAnimation and cSprite (instance); method and field names are ours.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone {

// [Read] 0x001dc6e8: the `type` attribute of <Animation> becomes this number.
enum class SpriteAnimationType { Walk, Stand, Wait, Effect1, Effect2, Icon, Ride };

struct SpriteFrame {
    int index = 0;
    int duration = 0;  // milliseconds
    int off_x = 0;
    int off_y = 0;
    float scale = 1.0f;  // 1 if the attribute is missing
};

struct cSpriteAnimation {
    SpriteAnimationType type = SpriteAnimationType::Walk;
    int directions = 1;  // 1, 2, 4 or 8
    bool flip_xy = false;  // `flipxy` attribute: the frame chooses the column, the direction the row
    int x = 0, y = 0, width = 0, height = 0, space_x = 0, space_y = 0, origin_x = 0, origin_y = 0;  // <Position>
    std::vector<SpriteFrame> frames;

    int TotalDuration() const;
};

struct cSpriteData {
    std::string id;
    std::string file;  // path of the image, as in the file (separator `\`)
    std::vector<cSpriteAnimation> animations;

    // [Read] 0x001dc690: the first animation of that type, or nullptr.
    const cSpriteAnimation* Find(SpriteAnimationType type) const;
};

// Crop of the image and destination rectangle relative to the figure's point.
struct SpriteQuad {
    int source_x = 0, source_y = 0, source_w = 0, source_h = 0;
    int off_x = 0, off_y = 0, width = 0, height = 0;
};

// [Read] 0x001dc108: direction (0 .. directions-1) from the angle in radians.
int SpriteDirection(float angle, int directions);
// [Read] 0x001dc108: first frame whose cumulative duration reaches `elapsed % total` (bound included).
int SpriteFrameAt(const cSpriteAnimation& animation, int elapsed);
// [Read] 0x001dc108 and 0x001dbbf8.
SpriteQuad SpriteQuadAt(const cSpriteAnimation& animation, float angle, int elapsed);

// Instance: [Read] 0x001dbb10 / 0x001dbb28 / 0x001dbbc0. Changing animation does not reset the time.
class cSprite {
public:
    explicit cSprite(const cSpriteData* data) : data_(data) {}

    void Restart(int now);
    void SetAnimation(SpriteAnimationType type);
    // Advances the time up to `now` (milliseconds) and returns what is to be drawn; empty without an animation.
    std::optional<SpriteQuad> Draw(int now, float angle);

private:
    const cSpriteData* data_;
    const cSpriteAnimation* animation_ = nullptr;
    int elapsed_ = 0;
    int last_ = 0;
};

// Reads <Sprite> (root child of the document); no value if the file is not a sprite.
std::optional<cSpriteData> LoadSprite(const XmlElement& document);

}  // namespace wargstone
