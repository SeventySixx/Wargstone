// Salvataggio per PC (port/PcSave, D-014): scrittura, rilettura, copie di sicurezza e cancellazione.
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "PcSave.hpp"

using namespace wargstone;
namespace fs = std::filesystem;

namespace {

int failures = 0;

#define CHECK(condition)                                               \
    do {                                                               \
        if (!(condition)) {                                            \
            std::printf("fallito a riga %d: %s\n", __LINE__, #condition); \
            ++failures;                                                \
        }                                                              \
    } while (0)

SaveHero Hero(const char16_t* name, int gold) {
    SaveHero hero;
    hero.name = name;
    hero.gold = gold;
    hero.profession = "PKNI";
    hero.location = "C000";
    hero.last_encounter = "0000";
    return hero;
}

void Spoil(const fs::path& path) { std::ofstream(path, std::ios::binary) << "rotto"; }

}  // namespace

int main() {
    const fs::path folder = fs::temp_directory_path() / "wargstone_pc_save";
    fs::remove_all(folder);
    const std::vector<std::uint8_t> records(kSaveRecordsSize, 7);
    std::string error;

    port::PcSave save(folder);
    CHECK(!save.HasData() && save.Load().heroes.empty());
    CHECK(save.Write({Hero(u"Uno", 1), Hero(u"Due", 2)}, records, error));
    CHECK(save.HasData());
    CHECK(fs::exists(folder / "hero-1.wshero") && !fs::exists(folder / "hero-1.wshero.bak"));

    // Riletti nello stesso ordine; il record è quello del gioco.
    auto content = port::PcSave(folder).Load();
    CHECK(content.problems.empty() && content.records == records && content.heroes.size() == 2);
    CHECK(WriteHero(content.heroes[0]) == WriteHero(Hero(u"Uno", 1)) && content.heroes[1].name == u"Due");

    // La copia è la versione di prima, e riscrivere senza cambiamenti non la tocca.
    CHECK(save.Write({Hero(u"Uno", 10), Hero(u"Due", 2)}, records, error));
    CHECK(save.Write({Hero(u"Uno", 10), Hero(u"Due", 2)}, records, error));
    CHECK(fs::exists(folder / "hero-1.wshero.bak") && !fs::exists(folder / "hero-2.wshero.bak"));

    // File rovinato: si usa la copia, e la scrittura dopo non la sostituisce con quello rotto.
    Spoil(folder / "hero-1.wshero");
    port::PcSave damaged(folder);
    content = damaged.Load();
    CHECK(content.problems.size() == 1 && content.heroes.size() == 2 && content.heroes[0].gold == 1);
    CHECK(damaged.Write(content.heroes, records, error));
    CHECK(fs::exists(folder / "hero-1.wshero.bad") && port::PcSave(folder).Load().problems.empty());
    Spoil(folder / "hero-1.wshero");
    CHECK(port::PcSave(folder).Load().heroes.at(0).gold == 1);

    // Cancellato: non ricompare, resta da parte, e il suo nome di file non si riusa.
    port::PcSave erase(folder);
    content = erase.Load();
    CHECK(erase.Write({content.heroes[1]}, records, error));
    content = erase.Load();
    CHECK(content.heroes.size() == 1 && content.heroes[0].name == u"Due");
    CHECK(fs::exists(folder / "hero-1.wshero.deleted"));
    CHECK(erase.Write({content.heroes[0], Hero(u"Tre", 3)}, records, error));
    CHECK(fs::exists(folder / "hero-3.wshero") && !fs::exists(folder / "hero-1.wshero"));

    // Un file senza copia e illeggibile resta dov'è.
    Spoil(folder / "hero-9.wshero");
    port::PcSave other(folder);
    content = other.Load();
    CHECK(content.problems.size() == 1 && other.Write(content.heroes, records, error));
    CHECK(fs::exists(folder / "hero-9.wshero"));

    fs::remove_all(folder);
    if (failures) return 1;
    std::printf("salvataggio PC: tutto a posto\n");
    return 0;
}
