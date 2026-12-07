// cDice (nome di classe originale, RTTI): generatore casuale del gioco.
// Nomi di metodi e campi ricostruiti. Evidenze: docs/analysis/board.md
#pragma once
#include <array>
#include <cstddef>

#include <cstdint>
#include <deque>

namespace wargstone {

class cDice {
public:
    // [Letta] 0x002a8d28: semina identica a init_genrand di MT19937. Il gioco ricava il seme
    // da ora e clock (0x002a8eb8), non ricostruito.
    explicit cDice(std::uint32_t seed) {
        state_[0] = seed;
        for (std::uint32_t i = 1; i < kWords; ++i) {
            state_[i] = 1812433253u * (state_[i - 1] ^ (state_[i - 1] >> 30)) + i;
        }
    }

    static constexpr std::size_t kWords = 624;

    // Non fa parte dell'originale: riprende lo stato letto dalla memoria del gioco (parole, indice della prossima,
    // quante ne restano prima del rimescolamento).
    void Restore(const std::array<std::uint32_t, kWords>& state, std::size_t next, std::size_t left) {
        state_ = state;
        next_ = next;
        left_ = left;
    }

    // [Letta] 0x002085e0: uscita di MT19937 ridotta ai 16 bit bassi.
    // Il ramo senza stato MT (puntatore nullo) non è ricostruito.
    std::uint32_t Next() {
        if (armed_ && forced_.empty()) ++starved_;
        if (!forced_.empty()) {
            const std::uint32_t value = forced_.front();
            forced_.pop_front();
            return value;
        }
        return Word() & 0xFFFFu;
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
    // [Letta] 0x002a8da0 e 0x002085e0: MT19937 con contatore delle parole rimaste.
    std::uint32_t Word() {
        if (left_ == 0) {
            for (std::size_t i = 0; i < kWords; ++i) {
                const std::uint32_t next = state_[(i + 1) % kWords];
                const std::uint32_t mixed = (state_[i] & 0x80000000u) | (next & 0x7fffffffu);
                state_[i] = state_[(i + 397) % kWords] ^ (mixed >> 1) ^ ((next & 1u) ? 0x9908b0dfu : 0u);
            }
            next_ = 0;
            left_ = kWords;
        }
        --left_;
        std::uint32_t y = state_[next_++];
        y ^= y >> 11;
        y ^= (y << 7) & 0x9d2c5680u;
        y ^= (y << 15) & 0xefc60000u;
        return y ^ (y >> 18);
    }

    std::array<std::uint32_t, kWords> state_{};
    std::size_t next_ = 0, left_ = 0;
    std::deque<std::uint32_t> forced_;
    bool armed_ = false;
    int starved_ = 0;
};

}  // namespace wargstone
