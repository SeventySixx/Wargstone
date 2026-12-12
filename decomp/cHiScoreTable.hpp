// Classifica dei record: cHiScoreTable e cLocalHiScoreTable (nomi originali, RTTI); metodi e campi nostri.
// Due tabelle di 20 voci da 236 byte, salvate così come stanno in memoria (`Single.pqhiscore`, `Multi.pqhiscore`).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace wargstone {

struct HiScoreEntry {
    std::int32_t score = 0;                              // +4
    std::u16string name, profession, opponent, date;     // +8, +0x48, +0x88, +0xcc (32, 32, 32, 16 caratteri)
    std::int32_t level = 0;                              // +0xc8 ([Ipotesi] livello)
};

class cHiScoreTable {
public:
    static constexpr std::size_t kEntries = 20, kEntrySize = 236, kSize = kEntries * kEntrySize;

    const std::vector<HiScoreEntry>& Entries() const { return entries_; }  // dal punteggio più alto
    // [Letta] 0x001d6a78: entra se la tabella non è piena o se supera l'ultima voce.
    bool Qualifies(std::int32_t score) const;
    // [Letta] 0x001d6580: a parità di punteggio resta davanti chi c'era già. Falso se non entra.
    bool Add(const HiScoreEntry& entry);

    // Il blocco di 4720 byte del gioco. Load rifiuta una lunghezza diversa.
    bool Load(const std::vector<std::uint8_t>& data);
    std::vector<std::uint8_t> Save() const;

private:
    std::vector<HiScoreEntry> entries_;
};

}  // namespace wargstone
