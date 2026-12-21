#include "cOptionsMenu.hpp"

#include "cMessageMenu.hpp"
#include "cNoticeMenus.hpp"

namespace wargstone {

void cOptionsMenu::OnOpen() {
    previous_ = Game().options;
    const std::vector<std::string> volume = {"[VOL0]", "[VOL1]", "[VOL2]", "[VOL3]", "[VOL4]", "[VOL5]"};
    const std::vector<std::string> choice = {"[NO]", "[YES]"};
    SetItems("drop_sfx", volume, Game().options.sfx_volume);
    SetItems("drop_music", volume, Game().options.music_volume);
    SetItems("drop_tutorial", choice, Game().tutorials);
    SetItems("drop_rumble", choice, Game().options.rumble);
    SetItems("drop_autosave", choice, Game().options.autosave);
    // [Verified] with the pad: the confirm and cancel buttons are the pad keys (`gp_`).
    // Port: it always saves, so the autosave choice is not shown (docs/public/TECHNICAL_NOTES.md).
    Show("drop_autosave", false);
    Show("str_autosave", false);
    Show("butt_okay", false);
    Show("butt_cancel", false);
    Show("butt_credits", false);
    Show("gp_credits", !paused_);
    Show("butt_rescan", !paused_);
    Show("str_rescan", !paused_);
}

void cOptionsMenu::OnSelect(int id, int index) {
    cOptionsManager& options = Game().options;
    switch (id) {
        case 10: options.sfx_volume = index; break;    // applied at once
        case 11: options.music_volume = index; break;
        case 21: options.rumble = index != 0; break;   // Cancel does not restore them
        case 22: options.autosave = index != 0; break;
        default: return;
    }
    Stack().Ask({MenuRequest::Kind::SaveSettings});
}

void cOptionsMenu::OnCommand(int id) {
    cMenuStack& stack = Stack();
    switch (id) {
        case 0: {  // [Read] 0x00178038: the previous volumes come back
            cOptionsManager& options = Game().options;
            options.sfx_volume = previous_.sfx_volume;
            options.music_volume = previous_.music_volume;
            stack.Ask({MenuRequest::Kind::SaveSettings});
            Close();
            break;
        }
        case 1:
            if (const Widget* drop = Layout().Find("drop_tutorial")) Game().tutorials = drop->selection != 0;
            stack.Ask({MenuRequest::Kind::SaveSettings});
            Close();
            break;
        case 17:
            stack.Open(std::make_unique<cYesNoMenu>("[MSG_RESCAN_HEROS]", "[MSG_RESCAN_QUESTION]",
                                                    [this](bool yes) {
                if (!yes) return;
                Game().options = cOptionsManager{};
                Stack().Ask({MenuRequest::Kind::RescanHeroes});
                OnOpen();
            }));
            break;
        case 150: stack.Open(std::make_unique<cCreditsMenu>()); break;
        default: break;
    }
}

}  // namespace wargstone
