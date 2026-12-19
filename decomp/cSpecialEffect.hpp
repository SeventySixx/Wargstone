// Special effects (`Assets/Effects/*.xml`), handled by cSpecialEffectManager (RTTI). Method and field names are ours.
// The module computes what to draw: the actual drawing and the particles are left to whoever uses it.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone {

// [Read] 0x001b0140: order of the parameters of `Initialize` and `Animate`.
enum EffectParameter {
    kSourceX, kSourceY, kSourceW, kSourceH, kDestX, kDestY, kDestW, kDestH, kAlpha, kRotation, kColorR, kColorG,
    kColorB, kEffectParameters
};

struct EffectKey {
    int value = 0;     // alpha and colours in 0..255
    float angle = 0;   // only for `rotation`, in radians
    float time = 0;    // seconds from the start of the effect
    bool linear = false;  // otherwise `discrete`: the value changes when the time expires
};

struct EffectChild {
    std::string name;
    bool particle = false;
    bool global = false;  // position="global": stays where it was born
    int x = 0, y = 0;
    float time = 0, duration = 0;
};

struct cSpecialEffect {
    std::string name;
    std::string bitmap;  // `bmp_...` identifier, empty if the effect does not draw
    float duration = 0;
    std::array<EffectKey, kEffectParameters> initial{};
    std::array<std::vector<EffectKey>, kEffectParameters> keys;
    std::vector<EffectChild> children;

    // [Read] 0x001b0e70 / 0x001b0f18: value of a parameter after `seconds` seconds.
    int ValueAt(int parameter, float seconds) const;
    float AngleAt(float seconds) const;
};

// A rectangle to draw: [Read] 0x001b0fa8.
struct EffectQuad {
    const cSpecialEffect* effect = nullptr;
    int source_x = 0, source_y = 0, source_w = 0, source_h = 0;
    int x = 0, y = 0, width = 0, height = 0;
    float angle = 0;
    int red = 0, green = 0, blue = 0, alpha = 0;
};

class cEffectRenderer {
public:
    virtual ~cEffectRenderer() = default;
    virtual void Draw(const EffectQuad& quad) = 0;
    // Particle system: creates an emitter (returns a non-null identifier), moves it, stops it.
    virtual int CreateParticles(const std::string& name, int x, int y) = 0;
    virtual void MoveParticles(int handle, int x, int y) = 0;
    virtual void StopParticles(int handle) = 0;
};

class cSpecialEffectManager {
public:
    // Adds an effect from the XML document; returns false if it is not an effect.
    bool Add(const XmlElement& document);
    // All the `.xml` files of a folder (0x001b1690). Returns how many it read.
    int LoadDirectory(const std::string& directory);
    const cSpecialEffect* Find(const std::string& name) const;
    // Port addition: a copy of `name`, called `as`, that crops the sheet from `source_x`. Before `Start`.
    void Variant(const std::string& name, const std::string& as, int source_x);

    // [Read] 0x001b1c78 / 0x001b1cd8: starts an effect at (x, y); slot taken by the instance, or -1.
    int Start(const std::string& name, int x, int y, int now);
    // [Read] 0x001b23f8.
    void Stop(int index, cEffectRenderer& renderer);
    // [Read] 0x001b2510: advances and draws all the active instances; (origin_x, origin_y) moves everything.
    void Update(int now, int origin_x, int origin_y, cEffectRenderer& renderer);
    bool Active(int index) const;

private:
    struct Child {
        const EffectChild* definition = nullptr;
        const cSpecialEffect* effect = nullptr;
        int state = 0;  // 0 waiting, 1 running, 2 finished
        int x = 0, y = 0;
        int particles = 0;
    };
    struct Instance {
        const cSpecialEffect* effect = nullptr;  // nullptr: free slot
        int start = 0;
        int x = 0, y = 0;
        std::vector<Child> children;
    };

    static void Release(Instance& instance, cEffectRenderer& renderer);
    static void Emit(const cSpecialEffect& effect, float seconds, int x, int y, cEffectRenderer& renderer);

    std::vector<cSpecialEffect> effects_;
    std::vector<Instance> instances_;
};

}  // namespace wargstone
