// Rune table (Assets/Runes/Runes.xml) and computation of the data read by the scripts with
// GET_CURRENT_RUNE_BASEDATA (0x001beba8) and GET_CURRENT_RUNE_POWERDATA (0x001bedd0).
// A rune is an item with a 4-character code: 'J', base, modifier, power ([Read] 0x00199948, 0x001c6d60: word = c0 |
// c1<<8 | c2<<16 | c3<<24). All 'J' items use the Lua table `JXXX`.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace wargstone {

class RuneTable {
public:
    struct Base {
        char code = 0;
        int data = 0;
        std::string id;
        float diff_add = 0, diff_mult = 1;
        int location = 0;  // 0 head, 1 body, 2 weapon, 3 misc
    };
    struct Modifier {
        char code = 0;
        float data_add = 0, data_mult = 1, power_add = 0, power_mult = 1;
        std::string id;
        float diff_add = 0, diff_mult = 1;
    };
    struct Power {
        char code = 0;
        int data = 0;
        std::string id;
        float diff_add = 0, diff_mult = 1;
    };
    // A forgeable item: the code, the three runes and the icon of the base-modifier pair (<BaseModifier>).
    struct Forged {
        std::string code, base, modifier, power;
        int location = 0, icon = 0;
    };
    std::vector<Forged> AllForged() const;
    // The number of a rune by itself, for its description (bases and powers; 0 for modifiers).
    int DataOf(const std::string& id) const {
        for (const Base& rune : bases_) if (rune.id == id) return rune.data;
        for (const Power& rune : powers_) if (rune.id == id) return rune.data;
        return 0;
    }

    struct Recipe {
        std::string item;  // item code: 'J' and the characters of the three runes
        int difficulty = 0;
    };

    // Reads the game's binary file. Returns false if the format is not the expected one.
    // [Verified] on the file: zero-terminated UTF-16LE strings after 8 + the first u32, in name/value pairs per
    // element; the file contains two copies of the same set (the first is read).
    bool Load(const std::string& path);
    bool LoadFromBytes(const std::string& bytes);

    // For the tests: direct construction.
    void Add(Base base) { bases_.push_back(base); }
    void Add(Modifier modifier) { modifiers_.push_back(modifier); }
    void Add(Power power) { powers_.push_back(power); }

    // [Read] 0x001beba8: int((base datum + modifier's addition) * multiplier + 0.5). [Read] 0x00146830 and 0x001476a0:
    // item and difficulty of one base rune, one modifier and one power (identifiers as in the save). Empty if one is
    // not of the required type.
    std::optional<Recipe> Craft(const std::string& base, const std::string& modifier, const std::string& power) const;
    int BaseData(const std::string& item_code) const;
    // The type of a rune by identifier: 0 base, 1 modifier, 2 power, -1 unknown.
    int KindOf(const std::string& id) const {
        for (const Base& rune : bases_) if (rune.id == id) return 0;
        for (const Modifier& rune : modifiers_) if (rune.id == id) return 1;
        for (const Power& rune : powers_) if (rune.id == id) return 2;
        return -1;
    }
    // [Read] 0x001bedd0: as above with the power's datum and the `power_*` fields of the modifier.
    int PowerData(const std::string& item_code) const;

private:
    // [Read] 0x0017f5e0: an unknown code gives the first record.
    const Base& FindBase(char code) const;
    const Modifier& FindModifier(char code) const;
    const Power& FindPower(char code) const;

    std::vector<Base> bases_;
    std::vector<Modifier> modifiers_;
    std::vector<Power> powers_;
    std::map<std::string, int> icons_;  // base and modifier identifiers -> icon
};

}  // namespace wargstone
