// cDice (original class name, RTTI): the game's random generator.
// Reconstructed method and field names. Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once
#include <array>
#include <cstddef>

#include <cstdint>
#include <deque>

namespace wargstone {

class cDice {
public:
    // [Read] 0x002a8d28: seeding identical to init_genrand of MT19937. The game derives the seed
    // from time and clock (0x002a8eb8), not reconstructed.
    explicit cDice(std::uint32_t seed) {
        state_[0] = seed;
        for (std::uint32_t i = 1; i < kWords; ++i) {
            state_[i] = 1812433253u * (state_[i - 1] ^ (state_[i - 1] >> 30)) + i;
        }
    }

    static constexpr std::size_t kWords = 624;

    // Not part of the original: resumes the state read from the game's memory (words, index of the next one, how many
    // remain before the reshuffle).
    void Restore(const std::array<std::uint32_t, kWords>& state, std::size_t next, std::size_t left) {
        state_ = state;
        next_ = next;
        left_ = left;
    }

    // [Read] 0x002085e0: MT19937 output reduced to the low 16 bits.
    // The branch without MT state (null pointer) is not reconstructed.
    std::uint32_t Next() {
        if (armed_ && forced_.empty()) ++starved_;
        if (!forced_.empty()) {
            const std::uint32_t value = forced_.front();
            forced_.pop_front();
            return value;
        }
        return Word() & 0xFFFFu;
    }

    // Not part of the original: the next outputs are the given ones (check with recorded rolls).
    void Force(std::deque<std::uint32_t> values) {
        forced_ = std::move(values);
        armed_ = true;
    }
    std::size_t Forced() const { return forced_.size(); }
    // Draws requested after the given values ran out (to notice missing rolls).
    int Starved() const { return starved_; }

    // [Read] 0x00208548 with 0x00208460: integer between the two bounds, inclusive.
    int Roll(int a, int b);

    // [Verified] 0x00208460: conversion of a 16-bit value into 1..sides.
    static int Face(std::uint32_t value, int sides);

private:
    // [Read] 0x002a8da0 and 0x002085e0: MT19937 with a counter of the words left.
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
