// Reads the original XMLs of the spells (not versioned, in analysis/) and compares values known from PCSX2 memory
// (0x30-byte records of the spell table, see docs/public/TECHNICAL_NOTES.md). Usage: check_spells [Assets/Spells folder]
#include <cstdio>
#include <string>

#include "Spells.hpp"

using namespace wargstone;

namespace {
int failures = 0;
#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("failed, line %d: %s%c", __LINE__, #condition, 10);      \
            ++failures;                                                           \
        }                                                                         \
    } while (0)
}  // namespace

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : "analysis/pak/Assets/Spells";
    SpellTable table;
    for (const char* code : {"STHR", "SDIV", "SSTU", "SCHG", "SFAV", "STRM", "SHWL", "STHU", "SFBA"}) {
        CHECK(table.LoadXmlFile(dir + "/" + code + ".xml"));
    }
    // Values read from the table in memory (costs at +0x10, type at +0x18, cooldown at +0x28).
    struct Known {
        const char* code;
        std::array<int, 4> cost;
        SpellInput input;
        int cooldown;
    };
    const Known known[] = {
        {"STHR", {0, 6, 0, 6}, SpellInput::Grid, 0}, {"SDIV", {0, 0, 6, 6}, SpellInput::None, 0},
        {"SSTU", {6, 5, 0, 0}, SpellInput::None, 2}, {"SCHG", {6, 6, 6, 6}, SpellInput::Row, 0},
        {"SFAV", {0, 0, 6, 8}, SpellInput::None, 0}, {"STRM", {7, 7, 0, 0}, SpellInput::None, 0},
        {"SHWL", {0, 6, 8, 0}, SpellInput::None, 0}, {"STHU", {0, 15, 0, 0}, SpellInput::None, 0},
    };
    for (const Known& k : known) {
        const Spell* spell = table.Find(k.code);
        CHECK(spell != nullptr);
        if (!spell) continue;
        CHECK(spell->cost == k.cost && spell->input == k.input && spell->cooldown == k.cooldown);
    }
    const Spell* fireball = table.Find("SFBA");
    CHECK(fireball && fireball->cost == (std::array<int, 4>{0, 9, 6, 0}) && fireball->input == SpellInput::Grid &&
          fireball->cooldown == 1);
    std::printf("%s%c", failures ? "ERRORS" : "all good", 10);
    return failures ? 1 : 0;
}
