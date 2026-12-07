#include <cstdio>
#include <filesystem>

#include "HeroSave.hpp"

using namespace wargstone;

#define CHECK(condition)                                                 \
    do {                                                                 \
        if (!(condition)) {                                              \
            std::printf("fallito, riga %d: %s\n", __LINE__, #condition); \
            return 1;                                                    \
        }                                                                \
    } while (0)

int main() {
    CHECK(Crc32(reinterpret_cast<const std::uint8_t*>("123456789"), 9) == 0xcbf43926u);

    // Record inventato: scrittura, rilettura, stessi byte.
    SaveHero hero;
    hero.name = u"Test";
    hero.profession = "PKNI";
    hero.level = 7;
    hero.skills = {1, 2, 3, 4, 5, 6, 7};
    hero.class_spells = {{"STHR", 1, true, true, 0}, {"SPAU", 50, false, false, 0}};
    hero.inventory = {{"IMSH", 1}, {"IBSH", 0}};
    hero.mounts = {{"MRAT", 1}, {"MWLF", 4}};
    hero.mount = 1;
    hero.companions = {{"NDKH", 0x10001}};
    const auto bytes = WriteHero(hero);
    const auto again = ParseHero(bytes);
    CHECK(again && WriteHero(*again) == bytes && again->name == u"Test");
    auto longer = bytes;
    longer.push_back(0);
    CHECK(!ParseHero(longer));
    CHECK(!ParseHero({bytes.begin(), bytes.end() - 1}));

    const HeroSetup setup = again->Setup();
    CHECK(setup.mount == "MWLF" && setup.state.mount_level == 4);
    CHECK(setup.items.size() == 1 && setup.items[0] == "IMSH" && setup.companions.size() == 1);
    CHECK(setup.state.spells.size() == 1 && setup.state.learned_spells.size() == 2 && setup.state.base_life == 50);

    // Cattura: Segreta, 3 vittorie, non un boss, non già presa.
    SaveHero hunter;
    hunter.monster_record = {{"MWLF", (3u << 16) | 4u}, {"MRAT", (2u << 16) | 9u}};
    MonsterData wolf, rat;
    wolf.code = "MWLF";
    wolf.rideable = true;
    rat.code = "MRAT";
    CHECK(!hunter.CanCapture(wolf));
    hunter.buildings[0] = 1;
    CHECK(hunter.CanCapture(wolf) && !hunter.CanCapture(rat));
    hunter.AddCaptured(wolf);
    CHECK(!hunter.CanCapture(wolf) && hunter.mounts.size() == 1 && hunter.captured.empty());

    // Salvataggio vero (non versionato): ogni record si rilegge e si riscrive identico.
    const char* path = "analysis/save/pq/BESLES-54995/BESLES-54995";
    if (std::filesystem::exists(path)) {
        const auto records = ReadSaveRecords(path);
        CHECK(records && !records->empty());
        for (const auto& record : *records) {
            const auto real = ParseHero(record);
            CHECK(real && WriteHero(*real) == record);
        }
    }
    return 0;
}
