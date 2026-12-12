// Prepara i combattenti dai file di gioco e carica i loro script nell'host.
// Non è la ricostruzione del codice originale: riunisce quanto in GameData, ScriptHost e Spells.
#pragma once

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "GameData.hpp"
#include "ScriptHost.hpp"
#include "Spells.hpp"

namespace wargstone {

struct HeroSetup {
    HeroState state;
    std::string profession;  // PKNI, PWIZ, PWAR, PDRU
    std::string mount;       // codice del mostro cavalcato, vuoto se a piedi; il suo incantesimo si aggiunge da sé
    std::vector<std::string> items, companions;
};

class BattleSetup {
public:
    // data_dir: i file estratti (.xml); script_dir: i sorgenti Lua. Entrambi non versionati.
    BattleSetup(ScriptHost& scripts, SpellTable& spells, std::string data_dir = "analysis/pak/Assets",
                std::string script_dir = "analysis/lua_src/Assets");

    // Script comuni ed effetti di stato. Va chiamata per prima.
    bool Load();

    // Indossa un oggetto nella casella della sua posizione, o una runa nella prima casella libera ([Da chiarire]
    // quale sia nel gioco). false se non si carica o se non c'è posto.
    bool Equip(Combatant& combatant, const std::string& code);
    // [Letta] cHero::vf09 (0x00193a98): di un compagno si usa solo OnStartBattle, dopo gli oggetti.
    bool AddCompanion(Combatant& combatant, const std::string& code);
    bool LoadSpell(const std::string& code);  // dati e script
    bool AddSpell(Combatant& combatant, const std::string& code);  // nel prossimo slot, senza attesa

    // Combattente completo, con i valori di inizio battaglia. L'eroe ha indice 0, il mostro 1.
    const std::string& data_dir() const { return data_; }
    // `extra` sono oggetti aggiunti ai suoi, che sostituiscono quelli nella stessa posizione.
    std::optional<Combatant> Monster(const std::string& code, int level, bool force = false,
                                     const std::vector<std::string>& extra = {},
                                     const std::vector<std::string>& extra_spells = {},
                                     const std::function<void(Combatant&, const MonsterData&)>& adjust = {});
    std::optional<Combatant> Hero(const HeroSetup& hero);
    // La sfida a due con «Handicap»: aggiunge i bonus ai due eroi appena preparati e ne rifà i valori di inizio.
    bool Handicap(Combatant& first, const HeroSetup& first_hero, Combatant& second, const HeroSetup& second_hero);

private:
    ScriptHost& scripts_;
    SpellTable& spells_;
    std::string data_, source_;
    std::set<std::string> loaded_;  // tabelle Lua già caricate
    bool LoadTable(const std::string& table, const std::string& folder);
};

}  // namespace wargstone
