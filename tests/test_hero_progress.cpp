#include <cstdio>
#include <filesystem>

#include "HeroProgress.hpp"

using namespace wargstone;

#define CHECK(condition)                                   \
    do {                                                   \
        if (!(condition)) {                                \
            std::printf("fallito, riga %d: %s\n", __LINE__, #condition); \
            return 1;                                      \
        }                                                  \
    } while (0)

int main() {
    ProfessionData knight;
    knight.code = "TEST";
    knight.start_skills = {0, 0, 1, 2, 2, 1, 3};
    knight.skill_cost = {3, 2, 2, 2, 1, 3, 1};
    knight.start_gold = 100;
    for (int level = 2; level <= kMaxLevel; ++level) knight.xp[level] = level * 100;
    knight.spells = {{1, "S001"}, {2, "S002"}, {3, "S003"}, {4, "S004"}, {5, "S005"}, {6, "S006"}, {7, "S007"}};

    HeroProgress hero = NewHero(knight);
    CHECK(hero.level == 1 && hero.gold == 100 && hero.base_life == 50 && hero.skills[6] == 3);
    CHECK(hero.spells[0].equipped && !hero.spells[1].unlocked);
    CHECK(LevelUp(hero, knight) == 0);

    hero.xp = 699;  // soglia del livello 6 superata, non quella del 7
    CHECK(LevelUp(hero, knight) == 5 && hero.level == 6 && hero.skill_points == 20);
    hero.xp = 700;
    CHECK(LevelUp(hero, knight) == 1);
    CHECK(hero.spells[6].unlocked && !hero.spells[6].equipped);  // sei slot già occupati
    CHECK(hero.State().spells.size() == 6 && hero.State().learned_spells.size() == 7);

    CHECK(RaiseSkill(hero, knight, 0) && hero.skills[0] == 1 && hero.skill_points == 21);
    hero.skills[5] = SkillCap(hero.level, 3);
    CHECK(!RaiseSkill(hero, knight, 5));  // al massimo
    hero.skill_points = 1;
    CHECK(!RaiseSkill(hero, knight, 0) && RaiseSkill(hero, knight, 4));

    hero.xp = 1000000;
    LevelUp(hero, knight);
    CHECK(hero.level == kMaxLevel && XpForLevel(knight, kMaxLevel + 1) == -1);

    // Con i file del gioco (non versionati): il cavaliere delle registrazioni, livello 30 con 21134 punti.
    const char* path = "analysis/pak/Assets/Professions/PKNI.xml";
    if (std::filesystem::exists(path)) {
        const auto data = LoadProfessionData(path);
        CHECK(data && data->skill_cost[0] == 3 && data->start_skills[6] == 3 && data->life_per_level == 2);
        HeroProgress real = NewHero(*data);
        real.xp = 21134;
        LevelUp(real, *data);
        CHECK(real.level == 30 && real.spells.size() == 14 && real.State().spells.size() == 6);
        // Tempio: prezzo 450 + 50 * valore, due acquisti per livello.
        CHECK(TemplePrice(0) == 450 && TemplePrice(19) == 1400 && TemplePurchasesLeft(real) == 60);
        real.gold = 1000;
        real.skills[0] = 11;
        CHECK(BuySkill(real, *data, 0) && real.gold == 0 && real.skills[0] == 12 && TemplePurchasesLeft(real) == 59);
        CHECK(!BuySkill(real, *data, 0));
    }
    // Handicap: livello 1 contro 11, senza punti spesi oltre i 4 per livello del primo.
    ProfessionData duel = knight;
    duel.life_per_level = 2;
    const std::array<int, 7> start = duel.start_skills;
    auto trained = start;
    trained[4] += 40;  // 40 punti di costo 1: pari ai 4 per livello di 10 livelli
    auto bonus = Handicap({HandicapHero{1, start, &duel}, HandicapHero{11, trained, &duel}});
    CHECK(bonus[0].life == 20 && bonus[1].life == 0);
    CHECK(bonus[0].skills[4] == 10 && bonus[0].skills[1] == 5 && bonus[0].skills[0] == 3);
    CHECK((bonus[1].skills == std::array<int, 7>{}));
    // Stesso livello, il secondo ha speso 9 punti in più: vanno al primo, con i resti riportati.
    auto spent = start;
    spent[4] += 9;
    bonus = Handicap({HandicapHero{1, start, &duel}, HandicapHero{1, spent, &duel}});
    CHECK(bonus[0].life == 0 && bonus[0].skills[0] == 0 && bonus[0].skills[6] > 0);
    // Addestramento del lupo di livello 4 (base 4): avversario di livello 8, 13 secondi a turno.
    CHECK(TrainingOpponentLevel(4, 4) == 8 && TrainingTurnSeconds(4) == 13 && TrainingTurnSeconds(30) == 3);
    return 0;
}
