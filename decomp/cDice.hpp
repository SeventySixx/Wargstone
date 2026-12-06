// cDice (nome di classe originale, RTTI): generatore casuale del gioco.
// Nomi di metodi e campi ricostruiti. Evidenze: docs/analysis/board.md
#pragma once

#include <cstdint>
#include <deque>
#include <random>

namespace wargstone {

class cDice {
public:
    // [Letta] 0x002a8d28: semina identica a init_genrand di MT19937. Il gioco ricava il seme
    // da ora e clock (0x002a8eb8), non ricostruito.
    explicit cDice(std::uint32_t seed) : engine_(seed) {}

    // [Letta] 0x002085e0: uscita di MT19937 ridotta ai 16 bit bassi.
    // Il ramo senza stato MT (puntatore nullo) non è ricostruito.
    std::uint32_t Next() {
        if (armed_ && forced_.empty()) ++starved_;
        if (!forced_.empty()) {
            const std::uint32_t value = forced_.front();
            forced_.pop_front();
            return value;
        }
        return engine_() & 0xFFFFu;
    }

    // Non fa parte dell'originale: le prossime uscite sono quelle date (verifica con tiri registrati).
    void Force(std::deque<std::uint32_t> values) {
        forced_ = std::move(values);
        armed_ = true;
    }
    std::size_t Forced() const { return forced_.size(); }
    // Estrazioni richieste dopo aver esaurito i valori dati (per accorgersi di tiri mancanti).
    int Starved() const { return starved_; }

    // [Letta] 0x00208548 con 0x00208460: intero fra i due estremi, inclusi.
    int Roll(int a, int b);

    // [Verificata] 0x00208460: conversione di un valore a 16 bit in 1..sides.
    static int Face(std::uint32_t value, int sides);

private:
    std::mt19937 engine_;
    std::deque<std::uint32_t> forced_;
    bool armed_ = false;
    int starved_ = 0;
};

}  // namespace wargstone
