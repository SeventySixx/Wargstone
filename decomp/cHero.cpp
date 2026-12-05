#include "cHero.hpp"

namespace wargstone {

namespace {

// addu/subu del MIPS vanno in overflow senza errore; in C++ si passa da unsigned.
std::int32_t WrapAdd(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
}

std::int32_t WrapSubtract(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) - static_cast<std::uint32_t>(b));
}

}  // namespace

std::int32_t ApplyReceiveGoldHooks(std::int32_t amount, std::int32_t character_index,
                                   const std::vector<ReceiveGoldHook>& hooks) {
    for (const ReceiveGoldHook& hook : hooks) {
        const std::optional<ScriptResult> result =
            hook(static_cast<float>(amount), static_cast<float>(character_index));
        if (!result) {
            continue;  // nessun OnReceiveGold: valore invariato
        }
        // Un risultato non numerico produce un errore nello script e il valore diventa 0.
        // La conversione tronca verso zero; fuori dall'intervallo di int32 non è modellata.
        amount = result->returned_number ? static_cast<std::int32_t>(result->value) : 0;
    }
    return amount;
}

void cHero::AddGold(std::int32_t amount, std::int32_t character_index,
                    const std::vector<ReceiveGoldHook>& hooks) {
    gold_ = WrapAdd(gold_, ApplyReceiveGoldHooks(amount, character_index, hooks));
    CapGold();
}

void cHero::PayShopPrice(std::int32_t price) {
    gold_ = WrapSubtract(gold_, price);
    CapGold();
}

void cHero::ReceiveShopPrice(std::int32_t price) {
    gold_ = WrapAdd(gold_, price);
    CapGold();
}

void cHero::CapGold() {
    if (gold_ > kMaxGold) {
        gold_ = kMaxGold;
    }
    dirty_ = true;
}

void cHero::SubtractGold(std::int32_t amount) {
    gold_ = WrapSubtract(gold_, amount);
    if (gold_ < 0) {
        gold_ = 0;
    }
    dirty_ = true;
}

}  // namespace wargstone
