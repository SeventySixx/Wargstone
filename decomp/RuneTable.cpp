#include "RuneTable.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>

namespace wargstone {
namespace {

char CodeOf(const std::map<std::string, std::string>& fields) {
    const auto found = fields.find("code");
    return found == fields.end() || found->second.empty() ? char{0} : found->second[0];
}

int IntOf(const std::map<std::string, std::string>& fields, const char* name) {
    const auto found = fields.find(name);
    return found == fields.end() ? 0 : std::atoi(found->second.c_str());
}

float FloatOf(const std::map<std::string, std::string>& fields, const char* name, float fallback) {
    const auto found = fields.find(name);
    return found == fields.end() ? fallback : static_cast<float>(std::atof(found->second.c_str()));
}

}  // namespace

bool RuneTable::Load(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    return LoadFromBytes(std::string(std::istreambuf_iterator<char>(in), {}));
}

bool RuneTable::LoadFromBytes(const std::string& bytes) {
    if (bytes.size() < 8) return false;
    std::uint32_t nodes = 0;
    std::memcpy(&nodes, bytes.data(), 4);
    const std::size_t start = 8 + static_cast<std::size_t>(nodes);
    if (start >= bytes.size()) return false;
    // UTF-16LE strings: the only ones used are ASCII, so the low byte is enough.
    std::vector<std::string> tokens(1);
    for (std::size_t i = start; i + 1 < bytes.size(); i += 2) {
        const unsigned char low = static_cast<unsigned char>(bytes[i]), high = static_cast<unsigned char>(bytes[i + 1]);
        if (low == 0 && high == 0) tokens.emplace_back();
        else tokens.back() += high ? '?' : static_cast<char>(low);
    }
    bases_.clear();
    modifiers_.clear();
    powers_.clear();
    icons_.clear();
    int roots = 0;
    for (std::size_t i = 0; i + 1 < tokens.size() && roots < 2;) {
        const std::string& name = tokens[i];
        if (name == "Runes") {
            if (++roots == 2) break;
            ++i;
            continue;
        }
        if (name == "BaseModifier") {
            std::map<std::string, std::string> fields;
            for (i += 1; i + 1 < tokens.size() && !tokens[i].empty() && tokens[i] != "Base" && tokens[i] != "Power" &&
                         tokens[i] != "Modifier" && tokens[i] != "BaseModifier";
                 i += 2) {
                fields[tokens[i]] = tokens[i + 1];
            }
            icons_[fields["base"] + fields["modifier"]] = IntOf(fields, "icon");
            continue;
        }
        const bool element = name == "Base" || name == "Power" || name == "Modifier";
        if (!element || (tokens[i + 1] != "id")) {
            ++i;
            continue;
        }
        std::map<std::string, std::string> fields;
        for (i += 1; i + 1 < tokens.size() && !tokens[i].empty() && tokens[i] != "Base" && tokens[i] != "Power" &&
                     tokens[i] != "Modifier" && tokens[i] != "BaseModifier";
             i += 2) {
            fields[tokens[i]] = tokens[i + 1];
        }
        if (name == "Base") {
            const std::string& where = fields["position"];
            bases_.push_back({CodeOf(fields), IntOf(fields, "data"), fields["id"], FloatOf(fields, "diff_add", 0),
                              FloatOf(fields, "diff_mult", 1),
                              where == "head" ? 0 : where == "body" ? 1 : where == "weapon" ? 2 : 3});
        } else if (name == "Power") {
            powers_.push_back({CodeOf(fields), IntOf(fields, "data"), fields["id"], FloatOf(fields, "diff_add", 0),
                               FloatOf(fields, "diff_mult", 1)});
        } else {
            modifiers_.push_back({CodeOf(fields), FloatOf(fields, "data_add", 0), FloatOf(fields, "data_mult", 1),
                                  FloatOf(fields, "power_add", 0), FloatOf(fields, "power_mult", 1), fields["id"],
                                  FloatOf(fields, "diff_add", 0), FloatOf(fields, "diff_mult", 1)});
        }
    }
    return !bases_.empty() && !modifiers_.empty() && !powers_.empty();
}

std::optional<RuneTable::Recipe> RuneTable::Craft(const std::string& base, const std::string& modifier,
                                                  const std::string& power) const {
    const auto find = [](const auto& list, const std::string& id) -> decltype(list.data()) {
        for (const auto& rune : list) {
            if (rune.id == id) return &rune;
        }
        return nullptr;
    };
    const Base* b = find(bases_, base);
    const Modifier* m = find(modifiers_, modifier);
    const Power* p = find(powers_, power);
    if (!b || !m || !p) return std::nullopt;
    const float difficulty = (b->diff_add + m->diff_add + p->diff_add) * b->diff_mult * m->diff_mult * p->diff_mult;
    return Recipe{{'J', b->code, m->code, p->code}, static_cast<int>(difficulty + 0.5f)};
}

std::vector<RuneTable::Forged> RuneTable::AllForged() const {
    std::vector<Forged> all;
    for (const Base& base : bases_) {
        for (const Modifier& modifier : modifiers_) {
            const auto icon = icons_.find(base.id + modifier.id);
            for (const Power& power : powers_) {
                all.push_back({{'J', base.code, modifier.code, power.code}, base.id, modifier.id, power.id,
                               base.location, icon == icons_.end() ? 0 : icon->second});
            }
        }
    }
    return all;
}

const RuneTable::Base& RuneTable::FindBase(char code) const {
    for (const Base& base : bases_) {
        if (base.code == code) return base;
    }
    static const Base none;
    return bases_.empty() ? none : bases_.front();
}

const RuneTable::Modifier& RuneTable::FindModifier(char code) const {
    for (const Modifier& modifier : modifiers_) {
        if (modifier.code == code) return modifier;
    }
    static const Modifier none;
    return modifiers_.empty() ? none : modifiers_.front();
}

const RuneTable::Power& RuneTable::FindPower(char code) const {
    for (const Power& power : powers_) {
        if (power.code == code) return power;
    }
    static const Power none;
    return powers_.empty() ? none : powers_.front();
}

int RuneTable::BaseData(const std::string& item_code) const {
    const char base = item_code.size() > 1 ? item_code[1] : 0, modifier = item_code.size() > 2 ? item_code[2] : 0;
    const Modifier& m = FindModifier(modifier);
    return static_cast<int>((static_cast<float>(FindBase(base).data) + m.data_add) * m.data_mult + 0.5f);
}

int RuneTable::PowerData(const std::string& item_code) const {
    const char modifier = item_code.size() > 2 ? item_code[2] : 0, power = item_code.size() > 3 ? item_code[3] : 0;
    const Modifier& m = FindModifier(modifier);
    return static_cast<int>((static_cast<float>(FindPower(power).data) + m.power_add) * m.power_mult + 0.5f);
}

}  // namespace wargstone
