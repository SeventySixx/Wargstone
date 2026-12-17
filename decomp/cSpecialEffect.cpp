#include "cSpecialEffect.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>

namespace wargstone {

namespace {

constexpr const char* kParameterNames[kEffectParameters] = {
    "source_x", "source_y", "source_w", "source_h", "dest_x", "dest_y", "dest_w",
    "dest_h",   "alpha",    "rotation", "color_r",  "color_g", "color_b"};

int Parameter(const std::string& name) {
    for (int i = 0; i < kEffectParameters; ++i) {
        if (name == kParameterNames[i]) return i;
    }
    return -1;
}

float Real(const XmlElement& element, const char* key) {
    return static_cast<float>(std::atof(element.Attribute(key).c_str()));
}

int Integer(const XmlElement& element, const char* key) { return std::atoi(element.Attribute(key).c_str()); }

// [Letta] 0x001b03a0: alfa e colori sono scritti in 0..1 e tenuti in 0..255; `rotation` resta reale.
EffectKey ReadKey(const XmlElement& element, int parameter) {
    EffectKey key;
    if (parameter == kRotation) {
        key.angle = Real(element, "value");
    } else if (parameter == kAlpha || parameter >= kColorR) {
        key.value = static_cast<int>(Real(element, "value") * 255.0f);
    } else {
        key.value = Integer(element, "value");
    }
    return key;
}

}  // namespace

int cSpecialEffect::ValueAt(int parameter, float seconds) const {
    int value = initial[parameter].value;
    float previous = 0;
    for (const EffectKey& key : keys[parameter]) {
        if (seconds < key.time) {
            if (!key.linear) return value;
            return value + static_cast<int>(static_cast<float>(key.value - value) *
                                            ((seconds - previous) / (key.time - previous)));
        }
        value = key.value;
        previous = key.time;
    }
    return value;
}

float cSpecialEffect::AngleAt(float seconds) const {
    float value = initial[kRotation].angle;
    float previous = 0;
    for (const EffectKey& key : keys[kRotation]) {
        if (seconds < key.time) {
            if (!key.linear) return value;
            return value + (key.angle - value) * ((seconds - previous) / (key.time - previous));
        }
        value = key.angle;
        previous = key.time;
    }
    return value;
}

bool cSpecialEffectManager::Add(const XmlElement& document) {
    const XmlElement* root = document.Child("Effect");
    if (!root) return false;
    cSpecialEffect effect;
    effect.name = root->Attribute("name");
    effect.bitmap = root->Attribute("bitmap");
    effect.duration = Real(*root, "duration");
    for (const XmlElement& node : root->children) {
        if (node.name == "Child") {
            effect.children.push_back({node.Attribute("name"), node.Attribute("type") == "particle",
                                       node.Attribute("position") == "global", Integer(node, "x"), Integer(node, "y"),
                                       Real(node, "time"), Real(node, "duration")});
            continue;
        }
        const int parameter = Parameter(node.Attribute("parameter"));
        if (parameter < 0) continue;
        if (node.name == "Initialize") {
            effect.initial[parameter] = ReadKey(node, parameter);
        } else if (node.name == "Animate") {
            EffectKey key = ReadKey(node, parameter);
            key.time = Real(node, "time");
            key.linear = node.Attribute("method") == "linear";
            effect.keys[parameter].push_back(key);
        }
    }
    effects_.push_back(std::move(effect));
    return true;
}

int cSpecialEffectManager::LoadDirectory(const std::string& directory) {
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (entry.path().extension() == ".xml") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    int count = 0;
    for (const auto& file : files) {
        const auto document = LoadBinaryXml(file.string());
        if (document && Add(*document)) ++count;
    }
    return count;
}

const cSpecialEffect* cSpecialEffectManager::Find(const std::string& name) const {
    for (const cSpecialEffect& effect : effects_) {
        if (effect.name == name) return &effect;
    }
    return nullptr;
}

void cSpecialEffectManager::Variant(const std::string& name, const std::string& as, int source_x) {
    const cSpecialEffect* found = Find(name);
    if (!found) return;
    cSpecialEffect copy = *found;
    copy.name = as;
    copy.initial[kSourceX].value = source_x;
    effects_.push_back(std::move(copy));
}

int cSpecialEffectManager::Start(const std::string& name, int x, int y, int now) {
    const cSpecialEffect* effect = Find(name);
    if (!effect) return -1;
    std::size_t index = 0;
    while (index < instances_.size() && instances_[index].effect) ++index;
    if (index == instances_.size()) instances_.emplace_back();
    Instance& instance = instances_[index];
    instance = {effect, now, x, y, {}};
    for (const EffectChild& child : effect->children) instance.children.push_back({&child});
    return static_cast<int>(index);
}

void cSpecialEffectManager::Release(Instance& instance, cEffectRenderer& renderer) {
    for (Child& child : instance.children) {
        if (child.state == 1 && child.definition->particle) renderer.StopParticles(child.particles);
        child.particles = 0;
    }
    instance.effect = nullptr;
}

void cSpecialEffectManager::Stop(int index, cEffectRenderer& renderer) {
    if (Active(index)) Release(instances_[index], renderer);
}

bool cSpecialEffectManager::Active(int index) const {
    return index >= 0 && static_cast<std::size_t>(index) < instances_.size() && instances_[index].effect;
}

void cSpecialEffectManager::Emit(const cSpecialEffect& effect, float seconds, int x, int y,
                                 cEffectRenderer& renderer) {
    if (effect.bitmap.empty()) return;
    renderer.Draw({&effect, effect.ValueAt(kSourceX, seconds), effect.ValueAt(kSourceY, seconds),
                   effect.ValueAt(kSourceW, seconds), effect.ValueAt(kSourceH, seconds),
                   x + effect.ValueAt(kDestX, seconds), y + effect.ValueAt(kDestY, seconds),
                   effect.ValueAt(kDestW, seconds), effect.ValueAt(kDestH, seconds), effect.AngleAt(seconds),
                   effect.ValueAt(kColorR, seconds), effect.ValueAt(kColorG, seconds),
                   effect.ValueAt(kColorB, seconds), effect.ValueAt(kAlpha, seconds)});
}

void cSpecialEffectManager::Update(int now, int origin_x, int origin_y, cEffectRenderer& renderer) {
    for (Instance& instance : instances_) {
        const cSpecialEffect* effect = instance.effect;
        if (!effect) continue;
        if (instance.start + static_cast<int>(effect->duration * 1000.0f) <= now) {
            Release(instance, renderer);
            continue;
        }
        const float seconds = static_cast<float>(now - instance.start) / 1000.0f;
        const int x = origin_x + instance.x;
        const int y = origin_y + instance.y;
        Emit(*effect, seconds, x, y, renderer);
        const int moved_x = x + effect->ValueAt(kDestX, seconds);
        const int moved_y = y + effect->ValueAt(kDestY, seconds);
        for (Child& child : instance.children) {
            const EffectChild& definition = *child.definition;
            if (child.state != 2 && definition.time + definition.duration <= seconds) {
                child.state = 2;
                if (definition.particle) {
                    renderer.StopParticles(child.particles);
                    child.particles = 0;
                }
            } else if (child.state == 0 && definition.time <= seconds) {
                child.state = 1;
                child.x = moved_x + definition.x;
                child.y = moved_y + definition.y;
                if (definition.particle) {
                    child.particles = renderer.CreateParticles(definition.name, child.x, child.y);
                } else {
                    child.effect = Find(definition.name);
                }
            }
        }
        for (const Child& child : instance.children) {
            if (child.state != 1) continue;
            // Il figlio di tipo effetto è disegnato da solo: i suoi figli non partono.
            if (child.effect) {
                const bool fixed = child.definition->global;
                Emit(*child.effect, seconds - child.definition->time, fixed ? child.x : moved_x,
                     fixed ? child.y : moved_y, renderer);
            } else if (child.particles && !child.definition->global) {
                renderer.MoveParticles(child.particles, moved_x, moved_y);
            }
        }
    }
}

}  // namespace wargstone
