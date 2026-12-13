// Incantesimi. Vedi Spells.hpp e docs/analysis/spells.md.
#include "Spells.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <sstream>
#include <vector>

namespace wargstone {

namespace {

// [Verificato] XML binario: stringhe UTF-16LE terminate da zero dopo 8 + il primo u32 (vedi docs/FORMATS.md).
std::vector<std::string> XmlStrings(const std::string& bytes) {
    std::vector<std::string> out;
    if (bytes.size() < 12) return out;
    std::uint32_t nodes = 0;
    for (int i = 0; i < 4; ++i) nodes |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i])) << (8 * i);
    std::string current;
    for (std::size_t at = 8 + static_cast<std::size_t>(nodes); at + 1 < bytes.size(); at += 2) {
        const unsigned lo = static_cast<unsigned char>(bytes[at]), hi = static_cast<unsigned char>(bytes[at + 1]);
        if (lo == 0 && hi == 0) {
            out.push_back(current);
            current.clear();
        } else {
            current.push_back(hi == 0 ? static_cast<char>(lo) : '?');  // le stringhe dei dati sono ASCII
        }
    }
    return out;
}

// Valore dopo il nome `name`, cercato a partire da `from`; vuoto se manca.
std::string ValueAfter(const std::vector<std::string>& tokens, const std::string& name, std::size_t from = 0) {
    for (std::size_t i = from; i + 1 < tokens.size(); ++i) {
        if (tokens[i] == name) return tokens[i + 1];
    }
    return {};
}

}  // namespace

bool SpellTable::LoadXml(const std::string& bytes) {
    const std::vector<std::string> tokens = XmlStrings(bytes);
    const auto first = std::find(tokens.begin(), tokens.end(), "Spell");
    if (first == tokens.end() || std::next(first, 2) >= tokens.end() || *std::next(first) != "id") return false;
    Spell spell;
    spell.code = *std::next(first, 2);
    const auto cost = std::find(tokens.begin(), tokens.end(), "Cost");
    if (cost == tokens.end()) return false;
    const std::size_t at = static_cast<std::size_t>(cost - tokens.begin());
    const char* const elements[4] = {"earth", "fire", "air", "water"};
    for (int k = 0; k < 4; ++k) spell.cost[k] = std::atoi(ValueAfter(tokens, elements[k], at).c_str());
    // L'elemento Input ha l'attributo `type`: il valore è il token dopo "type", cercato dopo "Input".
    const auto input_at = std::find(tokens.begin(), tokens.end(), "Input");
    const std::string input =
        input_at == tokens.end() ? std::string() : ValueAfter(tokens, "type", static_cast<std::size_t>(input_at - tokens.begin()));
    spell.input = input == "grid"     ? SpellInput::Grid
                  : input == "row"    ? SpellInput::Row
                  : input == "column" ? SpellInput::Column
                                      : SpellInput::None;
    // Data/cooldown manca per la maggior parte degli incantesimi (valore 0).
    const auto data = std::find(tokens.begin(), tokens.end(), "Data");
    if (data != tokens.end()) spell.cooldown = std::atoi(ValueAfter(tokens, "cooldown", data - tokens.begin()).c_str());
    const auto learn = std::find(tokens.begin(), tokens.end(), "Learn");
    if (learn != tokens.end()) {
        const auto from = learn - tokens.begin();
        spell.score = std::atoi(ValueAfter(tokens, "score", from).c_str());
        spell.masks = std::atoi(ValueAfter(tokens, "masks", from).c_str());
        spell.keys = std::atoi(ValueAfter(tokens, "keys", from).c_str());
    }
    Add(std::move(spell));
    return true;
}

bool SpellTable::LoadXmlFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream all;
    all << in.rdbuf();
    return LoadXml(all.str());
}

const Spell* SpellTable::Find(const std::string& code) const {
    const auto found = spells_.find(code);
    return found == spells_.end() ? nullptr : &found->second;
}

std::array<int, 4> SurchargedCost(const std::array<int, 4>& cost) {
    std::array<int, 4> out = cost;
    for (int& c : out) c += c / 2;  // 0x001a0948: c + ((c - (c >> 31)) >> 1), troncato verso lo zero
    return out;
}

std::array<int, 4> SpellCost(const Combatant& caster, const Spell& spell) {
    const bool learned = std::find(caster.learned_spells.begin(), caster.learned_spells.end(), spell.code) !=
                         caster.learned_spells.end();
    return caster.is_character && !learned ? SurchargedCost(spell.cost) : spell.cost;
}

bool CanPay(const Combatant& caster, const std::array<int, 4>& cost) {
    if (!caster.spells_allowed) return false;
    for (int k = 0; k < 4; ++k) {
        if (caster.mana[k] < cost[k]) return false;
    }
    return true;
}

bool CanCastSlot(const Combatant& caster, const Spell& spell, int slot, bool surcharge) {
    if (slot >= 0 && slot < static_cast<int>(caster.spell_cooldown.size()) && caster.spell_cooldown[slot] > 0) {
        return false;
    }
    return CanPay(caster, surcharge ? SurchargedCost(spell.cost) : spell.cost);
}

int ResistedElement(const Combatant& opponent, const Spell& spell, cDice& dice) {
    for (int i = 0; i < 4; ++i) {
        if (spell.cost[i] < 1 || opponent.spell_resistance[i] < 1) continue;  // senza tiro
        if (dice.Roll(1, 100) <= opponent.spell_resistance[i]) return i + 1;
    }
    return 0;
}

void PayCost(Combatant& caster, const std::array<int, 4>& cost) {
    for (int k = 0; k < 4; ++k) caster.mana[k] = std::max(caster.mana[k] - cost[k], 0);
}

void RunCastHooks(Combatant& caster, std::vector<Combatant*>& enemies) {
    Combatant& other = enemies.empty() ? caster : *enemies.front();
    RunHooks(HookKind::CastSpell, 0, 0, caster, other);
    for (Combatant* enemy : enemies) RunHooks(HookKind::EnemyCastSpell, 0, 0, *enemy, caster);
}

CastOutcome CastSlot(Combatant& caster, Combatant& opponent, std::vector<Combatant*>& enemies, const Spell& spell,
                     int slot, cDice& resist_dice, const std::function<bool()>& cast) {
    CastOutcome outcome;
    outcome.element = ResistedElement(opponent, spell, resist_dice);
    outcome.resisted = outcome.element != 0;
    if (!outcome.resisted) outcome.paid_by_cast = cast();
    // [Letta] 0x00113a28: se la risoluzione non ha pagato, si sottrae il costo della copia (maggiorato per l'eroe).
    if (!outcome.paid_by_cast) PayCost(caster, SpellCost(caster, spell));
    if (slot >= 0 && slot < static_cast<int>(caster.spell_cooldown_base.size()) && caster.spell_cooldown_base[slot] > 0) {
        if (slot >= static_cast<int>(caster.spell_cooldown.size())) caster.spell_cooldown.resize(slot + 1, 0);
        caster.spell_cooldown[slot] = caster.spell_cooldown_base[slot] + 1;
    }
    RunCastHooks(caster, enemies);
    return outcome;
}

int ChooseMonsterSpell(const Combatant& caster, const SpellTable& table, int difficulty, cDice& dice,
                       const std::function<bool(const Spell&)>& should_cast) {
    if (!caster.spells_allowed) return -1;
    for (int slot = 0; slot < static_cast<int>(caster.spells.size()); ++slot) {
        const Spell* spell = table.Find(caster.spells[slot]);
        if (!spell) continue;
        if (!CanPay(caster, spell->cost)) continue;
        if (slot < static_cast<int>(caster.spell_cooldown.size()) && caster.spell_cooldown[slot] > 0) continue;
        if (difficulty == 0 && dice.Roll(1, 100) < 50) continue;
        if (difficulty == 1 && dice.Roll(1, 100) < 25) continue;
        if (should_cast(*spell)) return slot;
    }
    return -1;
}

}  // namespace wargstone
