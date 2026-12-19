// Settings (cOptionsMenu, RTTI).
#pragma once

#include "cSageMenu.hpp"

namespace wargstone {

class cOptionsMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    // `paused`: opened from the pause ([Read] 0x00318e40), without rereading the heroes and without credits.
    explicit cOptionsMenu(bool paused = false) : cSageMenu("OptionsMenu"), paused_(paused) {}
    void OnOpen() override;                     // 0x0013bb18
    void OnCommand(int id) override;            // 0x0013c410
    void OnSelect(int id, int index) override;  // 0x0013c638

private:
    bool paused_;
    cOptionsManager previous_;
};

}  // namespace wargstone
