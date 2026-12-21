// cHero (original class name, RTTI) - for now only the gold handling.
// Reconstructed method and field names. Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace wargstone {

// Result of a Lua OnReceiveGold handler.
struct ScriptResult {
    bool returned_number;
    float value;
};

// An active effect; std::nullopt means the script does not define OnReceiveGold.
using ReceiveGoldHook = std::function<std::optional<ScriptResult>(float value, float character_index)>;

class cHero {
public:
    // [Read] 0x001bc910; [Verified] in the collection of taxes (0x0016be80).
    static constexpr std::int32_t kMaxGold = 99999;

    explicit cHero(std::int32_t gold = 0) : gold_(gold) {}

    // Field at +0x80 of the original object. [Verified] in PCSX2.
    std::int32_t gold() const { return gold_; }

    // Byte at +0xa8, set to 1 after every change. [Read] the value; [Hypothesis] the meaning.
    bool dirty() const { return dirty_; }

    // [Read] 0x001bc8ec-0x001bc928: modifies the value, adds and clamps upwards only.
    // The same sequence, repeated inline, is [Verified] in PCSX2 without known active modifiers in the board coins
    // (0x001ad0a8) and at the end of battle (0x0015a530, 0x0015a8a8) and in the quest reward (0x00140380).
    void AddGold(std::int32_t amount, std::int32_t character_index,
                 const std::vector<ReceiveGoldHook>& hooks = {});

    // [Read] 0x001c2600-0x001c2618: subtracts and clamps downwards only; no modifier.
    void SubtractGold(std::int32_t amount);

    // Purchase in a shop, 0x0014bb80: subtracts the price and clamps upwards only.
    // [Verified] the subtraction (one case: 8710 - 55); [Read] the limit.
    void PayShopPrice(std::int32_t price);

    // Sale in a shop, 0x0014be30: adds the price and clamps upwards only,
    // without OnReceiveGold. [Verified] the write instruction 0x0014beb4 and the sum
    // (one case: 9392 + shown price 200); [Read] the limit and the absence of modifiers.
    void ReceiveShopPrice(std::int32_t price);

private:
    void CapGold();

    std::int32_t gold_;
    bool dirty_ = false;
};

// Applies the OnReceiveGold handlers in order (call in 0x001b76c8). [Verified] with a single handler (Ruby Ring) and
// without handlers; [Hypothesis] the order with more handlers and non-numeric results.
std::int32_t ApplyReceiveGoldHooks(std::int32_t amount, std::int32_t character_index,
                                   const std::vector<ReceiveGoldHook>& hooks);

}  // namespace wargstone
