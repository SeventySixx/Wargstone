// Esegue gli script di oggetti ed effetti con Lua 5.0.2 e li collega ai modificatori.
// Non è la ricostruzione del codice originale: i nomi delle funzioni Lua sono quelli del gioco.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "BoardRewards.hpp"

struct lua_State;

namespace wargstone {

class ScriptHost {
public:
    // sync_dice è il dado di PERCENTILE_CHANCE_SYNC ([Letta] 0x001c13c8: intero 1-100).
    explicit ScriptHost(cDice& sync_dice);
    ~ScriptHost();
    ScriptHost(const ScriptHost&) = delete;
    ScriptHost& operator=(const ScriptHost&) = delete;

    // Esegue il sorgente, che deve definire la tabella globale `code`.
    bool Load(const std::string& code, const std::string& source);
    bool LoadFile(const std::string& code, const std::string& path);

    // Gestori definiti dalla tabella `code`. L'host deve restare in vita finché sono usati.
    std::vector<Hook> Hooks(const std::string& code);

    // Errori di caricamento o di esecuzione, per esempio funzioni del gioco non ancora fornite.
    const std::vector<std::string>& errors() const { return errors_; }

    // Usati dalle funzioni esposte a Lua.
    Combatant* Find(int index) const;
    cDice& sync_dice() { return sync_dice_; }

private:
    int Call(const std::string& code, HookKind kind, int value, int element, Combatant& owner, Combatant& other);

    lua_State* state_;
    cDice& sync_dice_;
    std::map<int, Combatant*> combatants_;  // personaggi visibili allo script in esecuzione
    std::vector<std::string> errors_;
};

}  // namespace wargstone
