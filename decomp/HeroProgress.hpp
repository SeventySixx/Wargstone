// Crescita dell'eroe fra una battaglia e l'altra: livello, punti abilità e incantesimi di classe.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "GameData.hpp"

namespace wargstone {

// Voce dell'elenco +0xd0 del personaggio (12 byte): codice, +4 negli slot di battaglia, +5 sbloccato, +6 livello.
struct ClassSpell {
    std::string code;
    int level = 0;
    bool equipped = false;
    bool unlocked = false;
};

struct HeroProgress {
    std::string profession;
    int level = 1;                 // +0x54
    int xp = 0;                    // +0x58
    int gold = 0;                  // +0x80
    int base_life = 50;            // +0x84
    int skill_points = 0;          // +0x1b4
    std::array<int, 7> skills{};   // +0x34
    std::vector<ClassSpell> spells;  // +0xd0, tutti quelli della classe

    // I valori che servono a preparare la battaglia (BattleSetup).
    HeroState State() const;
};

constexpr int kMaxLevel = 50;
constexpr int kSkillPointsPerLevel = 4;
constexpr int kSpellSlots = 6;

// [Letta] cHero::vf21 (0x00189d00): esperienza richiesta per un livello; -1 oltre il 50.
int XpForLevel(const ProfessionData& profession, int level);
// [Letta] 0x001888c0 e 0x00186a28: eroe appena creato.
HeroProgress NewHero(const ProfessionData& profession);
// [Letta] 0x0018a1f8: sblocca gli incantesimi di classe fino al livello attuale; entrano negli slot finché ce ne sono
// meno di sei.
void UnlockSpells(HeroProgress& hero);
// [Letta] 0x00189d98 (dalla schermata di vittoria): sale di livello finché l'esperienza basta. Restituisce i livelli
// guadagnati.
int LevelUp(HeroProgress& hero, const ProfessionData& profession);
// [Letta] 0x00185f08: valore massimo di un'abilità che costa `cost` punti.
int SkillCap(int level, int cost);
// [Letta] cLevelUpMenu::vf11 (0x00130030) e 0x001307c8: alza di 1 un'abilità, se bastano i punti e non è al massimo.
bool RaiseSkill(HeroProgress& hero, const ProfessionData& profession, int skill);

}  // namespace wargstone
