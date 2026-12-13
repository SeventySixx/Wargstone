// Salvataggio dell'eroe sulla memory card (file BESLES-54995): lettura e scrittura del record.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "BattleSetup.hpp"
#include "HeroProgress.hpp"

namespace wargstone {

// Voce da 8 byte: codice di 4 caratteri e un valore, il cui significato dipende dall'elenco.
struct SaveEntry {
    std::string code;
    std::uint32_t value = 0;
};

template <std::size_t N>
using SaveBytes = std::array<std::uint8_t, N>;

// I campi nell'ordine di scrittura ([Letta] 0x0018e540; offset di cHero nei commenti).
struct SaveHero {
    std::uint32_t version = 0x10004;
    SaveBytes<8> id{};                  // +0xb8
    std::u16string name, portrait;      // +4, +8
    std::int32_t portrait_variant = 0;  // +0xc
    std::array<std::int32_t, 7> skills{};  // +0x34
    std::int32_t max_life = 0, level = 1, xp = 0, life = 0;  // +0x50..+0x5c
    std::array<std::int32_t, 4> mana{};                      // +0x60
    std::string profession;                                  // +0x1a8
    std::int16_t profession_index = 0;                       // +0x1ac
    std::int32_t gold = 0;                                   // +0x80
    std::int16_t battles = 0, wins = 0, unknown_1b2 = 0, skill_points = 0;  // +0x1ae..+0x1b4
    std::vector<ClassSpell> class_spells;                    // +0xd0
    std::vector<SaveEntry> monster_record;  // +0x100: mostro; battaglie (16 bit bassi), vittorie (alti)
    std::vector<SaveEntry> inventory;       // +0xe0: oggetto; 1 = indossato
    std::vector<SaveEntry> quests;          // +0xf0: missioni
    std::vector<SaveBytes<12>> places;      // +0x110: città e punti della mappa
    std::string location;                   // +0x1b8: dove si trova
    SaveBytes<9> last_part{};             // +0x1e0: missione, luogo, numero di QUEST_COMPLETE_PART
    std::vector<SaveBytes<8>> active_quests;  // +0x1bc, +0x1c0
    SaveBytes<28> quest_state{};              // +0x227, solo se ci sono missioni attive
    std::vector<SaveBytes<20>> ruins, more_ruins;  // +0x1f4, +0x204
    std::string last_encounter;                    // +0x1ec
    std::uint8_t unknown_1f0 = 0;
    std::vector<std::string> encounters;  // +0x214
    std::vector<SaveEntry> captured;      // +0x120: mostri prigionieri
    std::vector<SaveEntry> mounts;        // +0x130: mostro, livello della cavalcatura
    std::int32_t mount = -1;              // +0x1a0: indice in mounts
    std::vector<std::string> awards;      // +0x140
    std::vector<SaveEntry> rumors;        // +0x150
    SaveBytes<9> buildings{};             // +0x190: edifici della cittadella; [0] la Segreta, [3] la Forgia
    std::int32_t date = 0;  // +0x19c: letto da QUEST_GET_DATE
    std::vector<SaveEntry> companions;     // +0x160
    std::vector<std::string> runes;  // +0x170: rune per la forgia
    std::vector<SaveBytes<50>> messages;   // +0x180: avvisi già mostrati
    std::uint8_t unknown_1a4 = 0;
    std::int32_t skill_purchases = 0;  // +0x248: abilità comprate al Tempio

    // L'eroe pronto per la battaglia (cavalcatura, oggetti indossati, compagni, incantesimi negli slot).
    HeroSetup Setup() const;
    // [Letta] 0x00189f30: con la Segreta e almeno 3 vittorie si può catturare un mostro che non sia un boss o una
    // città e che non sia già prigioniero o cavalcatura.
    bool CanCapture(const MonsterData& monster) const;
    // [Letta] 0x00102a68: dopo il tabellone svuotato diventa una cavalcatura (livello 1) o un prigioniero.
    void AddCaptured(const MonsterData& monster);
    // Gli incantesimi che i prigionieri possono insegnare e che l'eroe non ha ancora (cSelectSpellMenu).
    std::vector<std::string> Studiable(const std::vector<MonsterData>& prisoners) const;
    // [Letta] 0x00153398 e 0x0018a498: dopo lo studio riuscito la voce è sbloccata, con origine 2, ed entra negli slot
    // se ce ne sono meno di 6.
    void Learn(const std::string& code);
    // [Letta] 0x0018b518: l'oggetto creato entra nell'inventario, se non c'è già. [Ipotesi] non indossato.
    void AddItem(const std::string& code);
    HeroProgress Progress() const;
    // [Letta] 0x00189d98: sale di livello finché l'esperienza basta (+4 punti abilità e incantesimi di classe) e
    // azzera il campo +0x1a4. Restituisce i livelli guadagnati.
    int LevelUp(const ProfessionData& profession);
};

// nullopt se il record è troncato o non finisce dove dovrebbe.
std::optional<SaveHero> ParseHero(const std::vector<std::uint8_t>& record);
std::vector<std::uint8_t> WriteHero(const SaveHero& hero);

// CRC-32 (polinomio riflesso 0xedb88320), usato dal file di salvataggio.
std::uint32_t Crc32(const std::uint8_t* data, std::size_t size);

// Il file con quegli eroi nei dieci blocchi, nell'ordine dato, e intestazione e CRC ricalcolati. Le impostazioni
// (primo blocco) vengono da `original`; con `original` vuoto o non valido restano a zero. nullopt se gli eroi sono più
// di dieci o un record non entra nel blocco. [Ipotesi] il nome del blocco è il nome dell'eroe.
std::optional<std::vector<std::uint8_t>> BuildSaveFile(const std::vector<std::uint8_t>& original,
                                                       const std::vector<SaveHero>& heroes,
                                                       const std::vector<std::uint8_t>& records = {});

// [Verificato] la tabella dei record del giocatore singolo sta nel primo blocco, qui: 4720 byte (cHiScoreTable).
// Con `records` di altra lunghezza BuildSaveFile lascia quella che c'era.
constexpr std::size_t kSaveRecordsAt = 228, kSaveRecordsSize = 4720;

// I record (grezzi) degli eroi presenti nel file; nullopt se intestazione o CRC non tornano.
// [Verificato] intestazione: 0x3f3, CRC-32 e lunghezza di ciò che segue; poi 11 blocchi (byte usati, nome di 32
// caratteri, 0x2000 byte): il primo sono le impostazioni, gli altri dieci gli eroi.
std::optional<std::vector<std::vector<std::uint8_t>>> ReadSaveRecords(const std::string& path);

}  // namespace wargstone
