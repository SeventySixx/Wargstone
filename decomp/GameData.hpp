// Dati di gioco letti dai file .xml (mostri, oggetti, effetti di stato, professioni) e costruzione dei combattenti.
// I nomi sono nostri; cMonster e cCharacter sono i nomi originali delle classi (RTTI).
#pragma once

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "BoardRewards.hpp"
#include "cDice.hpp"

namespace wargstone {

// Bonus della cavalcatura (elemento Mount del mostro; cMonster +0x108..+0x114).
struct MountData {
    int add_stat = 0;
    int stat = 0;  // indice dell'abilità
    int add_per_level = 0;
    int add_level = 0;
    std::string spell;
    int speed = 0;  // giorni di viaggio risparmiati (meno uno)
};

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
    std::vector<std::string> teaches;  // incantesimi con learn="1": si possono studiare dal prigioniero
    std::vector<std::string> types;  // Types/type1..4, +0x138
    MountData mount;
    bool rideable = false;  // Data/mount, +0x249: catturato diventa una cavalcatura
    bool boss = false;      // Data/boss, +0x24a: non catturabile
    std::array<std::string, 8> capture;  // Capture/Row: il tabellone della cattura (+0x148)
};

struct HeroPortrait {
    std::string file;
    bool female = false;  // sex="1"
    bool old = false;     // age="1"
};

struct ProfessionData {
    std::string code;
    std::vector<HeroPortrait> portraits;  // nell'ordine del file
    std::string start_city;               // Campaign/city
    bool Female(int portrait) const {
        return portrait >= 0 && portrait < static_cast<int>(portraits.size()) &&
               portraits[static_cast<std::size_t>(portrait)].female;
    }
    int life_per_level = 0;  // Level/life, record della professione +0x15c
    std::array<int, 7> start_skills{};  // Start, +0x120
    std::array<int, 7> skill_cost{};    // Skill, +0x13c: punti per alzare di 1 ogni abilità
    int start_gold = 0;                 // +0x158
    std::array<int, 51> xp{};           // XP/levelN, +0x50 + N*4
    int xp_level_add = 0;               // XP/leveladd, +0x11c
    std::vector<std::pair<int, std::string>> spells;  // Spell/levelN: (livello, codice), +0x164
};

// Stato dell'eroe che nel gioco arriva dal salvataggio (offset in cHero).
struct HeroState {
    int level = 0;                    // +0x54
    std::array<int, 7> skills{};      // +0x34
    int base_life = 0;                // +0x84
    std::vector<std::string> spells;  // incantesimi negli slot di battaglia
    std::vector<std::string> learned_spells;  // +0xd0
    int mount_level = 0;                      // elenco cavalcature +0x130, voce +4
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
    std::string name, description;  // chiavi di testo
};

std::optional<MonsterData> LoadMonsterData(const std::string& path);
std::optional<ProfessionData> LoadProfessionData(const std::string& path);
std::optional<ItemData> LoadItemData(const std::string& path);
std::optional<EffectData> LoadEffectData(const std::string& path);

// [Letta] 0x001a5230: mana con cui si inizia, dall'abilità dell'elemento.
int StartingMana(int skill);

// [Letta] cMonster::vf03 (0x0019af28): il mostro al livello richiesto. Senza `force` il livello non supera level_to;
// oltre il livello base ogni abilità e la vita crescono di (differenza x incremento), troncato.
Combatant MakeMonster(const MonsterData& data, int level, bool force = false);
// La sola crescita: le differenze si contano dal livello base, quindi le modifiche già fatte al mostro restano.
void GrowMonster(Combatant& monster, const MonsterData& data, int level, bool force = false);

// [Letta] cCharacter::vf05 (0x00186ca8): valori di inizio battaglia ricavati dalle abilità, dopo aver collegato gli
// oggetti (le abilità passano dai loro gestori). `base_life` è il campo +0x84; `life_per_level` vale solo per l'eroe
// ([Letta] cHero::vf05, 0x00189228) e viene dalla professione.
void StartBattleStats(Combatant& combatant, int base_life, int life_per_level = 0);

// [Letta] 0x001634e0 e 0x00186348: resistenza agli incantesimi = base + gestori + temporanea + morale / 20, limitata a
// 0..100. Il gioco la ricalcola periodicamente.
void RefreshResistance(Combatant& combatant);

// [Letta] 0x00166268: bonus della cavalcatura, sommato alle abilità temporanee prima dei valori di inizio battaglia.
int MountBonus(const MountData& mount, int mount_level);

struct Reward {
    int gold = 0, xp = 0;              // premio del mostro, prima dei modificatori degli oggetti
    int bonus_gold = 0, bonus_xp = 0;  // bonus dall'astuzia
};

// [Letta] 0x00159618: premio ridotto se l'eroe supera il mostro di più di due livelli (di un decimo per livello,
// fino a un decimo).
int ScaleRewardByLevel(int amount, int hero_level, int monster_level);

// [Letta] 0x001596a8: difficoltà 0 = tre quarti, 2 = cinque quarti, altrimenti invariato.
int ScaleRewardByDifficulty(int amount, int difficulty);

// [Letta] 0x00159ca0 e 0x00159710: premi a fine battaglia, già sommati a `hero` passando da OnReceiveGold e
// OnReceiveXP. Se l'eroe ha perso i premi sono nulli. `steps` è il campo +0x30 dell'oggetto dei turni (5% in più per
// unità; [Da chiarire] quando è diverso da zero).
Reward GiveVictoryReward(Combatant& hero, Combatant& monster, bool won, int difficulty, int steps, cDice& dice);

// L'eroe prima di collegare gli oggetti; `mount` può essere nullo. Poi va chiamata StartBattleStats.
Combatant MakeHero(const HeroState& hero, const MountData* mount = nullptr);

}  // namespace wargstone
