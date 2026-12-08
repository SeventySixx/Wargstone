// Lo script globale di battaglia impostato da QUEST_BATTLE_CUSTOM. Evidenze: docs/analysis/board.md
#pragma once

#include <string>

namespace wargstone {

// Script globale di battaglia ([Letta] QUEST_BATTLE_CUSTOM 0x001c7320, stringhe a 0x002fa190..0x002fa1ac): il nome
// di una tabella Lua e di una funzione per evento. Il nome vuoto salta l'evento. Usato dai quest tutorial Q0T1 e
// Q0T2 (gli unici nei dati). Funzione di ogni evento: (personaggio) tranne start_turn (personaggio, turno);
// gem riceve 1 per il riempimento iniziale e 0 per le gemme in arrivo e restituisce la gemma o un valore negativo.
struct BattleScript {
    std::string table, start_turn, start_battle, gem, victory, defeat, match4, match5;
};

}  // namespace wargstone
