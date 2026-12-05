// cHero (nome di classe originale, RTTI) - per ora solo la gestione dell'oro.
// Nomi di metodi e campi ricostruiti. Evidenze: docs/analysis/hero_gold.md
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace wargstone {

// Risultato di un gestore Lua OnReceiveGold.
struct ScriptResult {
    bool returned_number;
    float value;
};

// Un effetto attivo; std::nullopt significa che lo script non definisce OnReceiveGold.
using ReceiveGoldHook = std::function<std::optional<ScriptResult>(float value, float character_index)>;

class cHero {
public:
    // [Letta] 0x001bc910; [Verificata] nella riscossione delle tasse (0x0016be80).
    static constexpr std::int32_t kMaxGold = 99999;

    explicit cHero(std::int32_t gold = 0) : gold_(gold) {}

    // Campo a +0x80 dell'oggetto originale. [Verificata] in PCSX2.
    std::int32_t gold() const { return gold_; }

    // Byte a +0xa8, scritto a 1 dopo ogni modifica. [Letta] il valore; [Ipotesi] il significato.
    bool dirty() const { return dirty_; }

    // [Letta] 0x001bc8ec-0x001bc928: modifica il valore, somma e limita solo verso l'alto.
    // La stessa sequenza, ripetuta in linea, è [Verificata] in PCSX2 senza modificatori attivi noti
    // nelle monete del tabellone (0x001ad0a8) e a fine battaglia (0x0015a530, 0x0015a8a8) e nella ricompensa di missione (0x00140380).
    void AddGold(std::int32_t amount, std::int32_t character_index,
                 const std::vector<ReceiveGoldHook>& hooks = {});

    // [Letta] 0x001c2600-0x001c2618: sottrae e limita solo verso il basso; nessun modificatore.
    void SubtractGold(std::int32_t amount);

    // Acquisto in negozio, 0x0014bb80: sottrae il prezzo e limita solo verso l'alto.
    // [Verificata] la sottrazione (un caso: 8710 - 55); [Letta] il limite.
    void PayShopPrice(std::int32_t price);

    // Vendita in negozio, 0x0014be30: somma il prezzo e limita solo verso l'alto,
    // senza OnReceiveGold. [Verificata] l'istruzione di scrittura 0x0014beb4 e la somma
    // (un caso: 9392 + prezzo mostrato 200); [Letta] il limite e l'assenza di modificatori.
    void ReceiveShopPrice(std::int32_t price);

private:
    void CapGold();

    std::int32_t gold_;
    bool dirty_ = false;
};

// Applica in ordine i gestori OnReceiveGold (richiamo in 0x001b76c8). [Verificata] con un solo gestore
// (Anello di rubini) e senza gestori; [Ipotesi] l'ordine con più gestori e i risultati non numerici.
std::int32_t ApplyReceiveGoldHooks(std::int32_t amount, std::int32_t character_index,
                                   const std::vector<ReceiveGoldHook>& hooks);

}  // namespace wargstone
