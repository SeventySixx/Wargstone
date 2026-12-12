// Crescita dell'eroe fra una battaglia e l'altra: livello, punti abilità e incantesimi di classe.
#pragma once

#include <array>
#include <cstdint>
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
    std::int32_t source = 0;  // +8: 0 = incantesimo di classe
};

struct HeroProgress {
    std::string profession;
    int level = 1;                 // +0x54
    int xp = 0;                    // +0x58
    int gold = 0;                  // +0x80
    int base_life = 50;            // +0x84
    int skill_points = 0;          // +0x1b4
    int skill_purchases = 0;       // +0x248: abilità comprate al Tempio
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

// Il Tempio della cittadella: abilità in cambio di oro, a parte dai punti dei livelli.
// [Letta] cBuyStatsMenu::vf11 (0x001003b8): prezzo in oro dell'abilità che vale `value`.
int TemplePrice(int value);
// [Letta] 0x00100020: due acquisti per livello, in tutto.
int TemplePurchasesLeft(const HeroProgress& hero);
// [Letta] 0x00100838 (quando il pulsante è attivo) e cBuyStatsMenu::vf11. [Ipotesi] il gioco usa il valore con i
// modificatori (0x001868e0), qui quello base.
bool BuySkill(HeroProgress& hero, const ProfessionData& profession, int skill);

// La Stalla della cittadella: una cavalcatura si addestra battendo il mostro corrispondente a turni a tempo; vincendo
// sale di 1. [Letta] cSelectMountMenu::vf11 (0x00142d90), 0x00166268 e 0x00165bc8 (battaglia di tipo 7).
constexpr int kMountMaxLevel = 50;
// Livello dell'avversario, da costruire senza il limite `levelto`.
int TrainingOpponentLevel(int monster_base_level, int mount_level);
// Secondi per ogni turno del giocatore (0x00184798).
int TrainingTurnSeconds(int mount_level);

// «Handicap» della sfida a due ([Letta] 0x00166268, con 0x0016ace8, 0x0016af68, 0x0016ae10).
struct HandicapHero {
    int level = 1;
    std::array<int, 7> skills{};  // quelle del salvataggio
    const ProfessionData* profession = nullptr;
};
struct HandicapBonus {
    int life = 0;                // vita massima in più
    std::array<int, 7> skills{};  // abilità temporanee (record +0x68)
};
// All'eroe di livello più basso: per ogni livello di differenza la vita per livello della professione, e a ogni
// abilità la differenza diviso il suo costo (1: intera, 2: metà, 3: un quarto, altrimenti un decimo, arrotondata).
// All'eroe con meno punti spesi oltre i 4 di ogni livello: la differenza, ripartita in proporzione alle sue abilità
// pesate col costo.
std::array<HandicapBonus, 2> Handicap(const std::array<HandicapHero, 2>& heroes);

}  // namespace wargstone
