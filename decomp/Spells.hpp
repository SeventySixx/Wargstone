// Incantesimi: dati (Assets/Spells/*.xml), condizioni di lancio, costo, resistenza dell'avversario, tempi di attesa
// e ganci. Ricostruzione di 0x0015ebb8 (scelta del mostro), 0x0015ee90 (lancio del mostro), 0x001135d8 (lancio del
// giocatore), 0x001c1020 (IS_SPELL_CASTABLE), 0x001c0aa8 (HANDLE_SPELL_COST), 0x001658f8 (resistenza),
// 0x001a0850 (ganci), 0x001a0948 (maggiorazione del costo), 0x001b58c8 (chiamata di CastSpell).
// Vedi docs/analysis/spells.md. Il record dell'incantesimo in memoria ha 0x30 byte: +0 codice, +0x10 costi
// (terra, fuoco, aria, acqua, short), +0x18 tipo di bersaglio, +0x1c punteggio, +0x20 maschere, +0x24 tasti,
// +0x28 tempo di attesa. [Verificato] leggendo la tabella in PCSX2 contro i file XML.
#pragma once

#include <array>
#include <functional>
#include <map>
#include <string>

#include "BoardRewards.hpp"
#include "cDice.hpp"

namespace wargstone {

// Valori di +0x18 ([Verificato] su STHR, SDIV, SCHG: grid = 3, none = 0, row = 2). [Ipotesi] che column valga 1.
enum class SpellInput : int { None = 0, Column = 1, Row = 2, Grid = 3 };

struct Spell {
    std::string code;
    std::array<int, 4> cost{};  // terra, fuoco, aria, acqua (ordine di Combatant::mana)
    SpellInput input = SpellInput::None;
    int cooldown = 0;
    int score = 0;  // Learn/score, +0x1c: difficoltà dello studio
    int masks = 0, keys = 0;  // Learn/masks e keys, +0x20 e +0x24
};

class SpellTable {
public:
    // Legge un file Assets/Spells/XXXX.xml (XML binario, stringhe UTF-16LE dopo 8 + il primo u32).
    bool LoadXml(const std::string& bytes);
    bool LoadXmlFile(const std::string& path);
    void Add(Spell spell) { spells_[spell.code] = std::move(spell); }
    const Spell* Find(const std::string& code) const;

private:
    std::map<std::string, Spell> spells_;
};

// [Letta] 0x001a0948: per i personaggi con il controllo (record +0x10) il costo di ogni elemento cresce della metà
// (troncata) quando l'incantesimo non compare nell'elenco del personaggio (+0xd0, voci da 12 byte) o la voce ha
// il campo +8 diverso da 0 ([Da chiarire] il significato dell'elenco).
std::array<int, 4> SurchargedCost(const std::array<int, 4>& cost);

// [Letta] 0x001a0948 e 0x00113a28; [Verificato in gioco, 2026-12-07] costo di un lancio: per i personaggi con il
// controllo, se il codice non è tra gli incantesimi appresi (+0xd0) il costo del record cresce della metà (troncata). È il
// costo usato sia per il controllo (0x001135d8, IS_SPELL_CASTABLE) sia per il pagamento (0x00113a28 sottrae i costi
// della copia maggiorata). Gli altri personaggi usano il costo del record.
std::array<int, 4> SpellCost(const Combatant& caster, const Spell& spell);

// [Letta] 0x001c1020, 0x001135d8, 0x0015ebb8: tutti i mana disponibili coprono il costo e il blocco +0x14 è spento.
bool CanPay(const Combatant& caster, const std::array<int, 4>& cost);

// [Letta] 0x001135d8: il giocatore può lanciare lo slot se il tempo di attesa è nullo, ha i mana e il blocco è
// spento. Le altre condizioni (stato 3 della griglia, turno, flag +0x10/+0x11/+0x12) sono del chiamante.
bool CanCastSlot(const Combatant& caster, const Spell& spell, int slot, bool surcharge);

// [Letta] 0x001658f8: l'avversario resiste all'elemento i (primo con costo > 0, resistenza > 0 e tiro 1..100 <=
// resistenza). Restituisce l'indice + 1, 0 se nessuno resiste. I tiri si consumano in ordine solo per gli elementi
// con costo e resistenza positivi (la condizione corto-circuita il tiro).
int ResistedElement(const Combatant& opponent, const Spell& spell, cDice& dice);

// [Letta] 0x001c0aa8 e 0x0015ee90: sottrae il costo da ciascun mana, senza scendere sotto 0. Scrittura diretta
// (nessun gestore OnReceiveMana), tra le chiamate 0x001626e0 e 0x00162770 [Da chiarire: probabile aggiornamento
// dell'interfaccia].
void PayCost(Combatant& caster, const std::array<int, 4>& cost);

// [Letta] 0x001a0850: OnCastSpell di chi lancia, poi OnEnemyCastSpell di ogni avversario (tipo 7, proprietario
// l'avversario, altro = chi lancia).
void RunCastHooks(Combatant& caster, std::vector<Combatant*>& enemies);

struct CastOutcome {
    bool resisted = false;
    int element = 0;       // elemento che ha resistito (1..4), 0 se nessuno
    bool paid_by_cast = false;
};

// [Letta] 0x0015ee90 (lancio del mostro, e per il resto uguale per il giocatore: stesso modulo di 0x001a07e8):
//  1. tiro di resistenza dell'avversario; se resiste non si esegue lo script;
//  2. altrimenti `cast` esegue CastSpell (che con HANDLE_SPELL_COST paga il costo e restituisce vero);
//  3. se il costo non è stato pagato dallo script lo paga qui;
//  4. se lo slot ha tempo di attesa base > 0, il corrente diventa base + 1;
//  5. OnCastSpell e OnEnemyCastSpell.
CastOutcome CastSlot(Combatant& caster, Combatant& opponent, std::vector<Combatant*>& enemies, const Spell& spell,
                     int slot, cDice& resist_dice, const std::function<bool()>& cast);

// [Letta] 0x0015ebb8: scelta del mostro. `difficulty` è il campo +0x44 dell'oggetto di gioco: con 0 il mostro
// considera uno slot solo con un tiro 1..100 >= 50, con 1 con un tiro >= 25, con altri valori senza tiro. Per ogni
// slot (in ordine) servono: blocco spento, mana sufficienti (senza maggiorazione), tempo di attesa non positivo,
// il tiro e `should_cast` (ShouldAICastSpell dello script). Restituisce lo slot scelto o -1.
int ChooseMonsterSpell(const Combatant& caster, const SpellTable& table, int difficulty, cDice& dice,
                       const std::function<bool(const Spell&)>& should_cast);

}  // namespace wargstone
