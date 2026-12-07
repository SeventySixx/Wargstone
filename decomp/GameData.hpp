// Dati di gioco letti dai file .xml (mostri, oggetti, effetti di stato) e costruzione del mostro per una battaglia.
// I nomi sono nostri; cMonster e cCharacter sono i nomi originali delle classi (RTTI).
#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "BoardRewards.hpp"

namespace wargstone {

// [Letta] 0x0019b3e8 (lettura di Assets/Monsters/*.xml); fra parentesi l'offset in cMonster.
struct MonsterData {
    std::string code;
    int min_level = 0;                // +0xbc
    int max_level = 0;                // +0xc0
    int base_level = 0;               // +0xd4, almeno min_level
    int level_to = 0;                 // +0xd8, almeno max_level
    std::array<int, 7> skills{};      // +0x34: terra, fuoco, aria, acqua, battaglia, astuzia, morale
    std::array<int, 4> resistance{};  // +0x98
    std::array<float, 7> skill_add{};  // +0xdc, per livello oltre quello base
    float life_add = 0.0f;             // +0xf8
    int life = 0;                      // +0x84
    int min_xp = 0, max_xp = 0, min_gold = 0, max_gold = 0;  // +0xc4..+0xd0
    std::vector<std::string> items;
    std::vector<std::string> spells;
};

struct ItemData {
    std::string code;
    std::string location;
    std::string script_object;  // tabella Lua definita dallo script
};

struct EffectData {
    std::string code;
    int duration = 0;
    int max_stack = 0;
    std::string script_object;
};

std::optional<MonsterData> LoadMonsterData(const std::string& path);
std::optional<ItemData> LoadItemData(const std::string& path);
std::optional<EffectData> LoadEffectData(const std::string& path);

// [Letta] 0x001a5230: mana con cui si inizia, dall'abilità dell'elemento.
int StartingMana(int skill);

// [Letta] cMonster::vf03 (0x0019af28): il mostro al livello richiesto. Senza `force` il livello non supera level_to;
// oltre il livello base ogni abilità e la vita crescono di (differenza x incremento), troncato.
Combatant MakeMonster(const MonsterData& data, int level, bool force = false);

// [Letta] cCharacter::vf05 (0x00186ca8): valori di inizio battaglia ricavati dalle abilità, dopo aver collegato gli
// oggetti (le abilità passano dai loro gestori). `base_life` è il campo +0x84.
void StartBattleStats(Combatant& combatant, int base_life);

}  // namespace wargstone
