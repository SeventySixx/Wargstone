#include "cPauseMenu.hpp"

#include "cMessageMenu.hpp"
#include "cOptionsMenu.hpp"
#include "cPuzzleMenus.hpp"

namespace wargstone {

// [Hypothesis] the four objects checked by the game are the battle and the three puzzles on the board.
bool cPauseMenu::InBattle() {
    for (const char* name : {"GameMenu", "CaptureMenu", "SpellGameMenu", "ItemGameMenu"}) {
        if (Stack().Find(name)) return true;
    }
    return false;
}

void cPauseMenu::OnOpen() {
    SetText("butt_quit", Game().Text(InBattle() ? "[EXITBATTLE]" : "[EXITGAME]"));
    // Port, at the user's request: the menu always opens on "Resume game" (`gp_entry` of the file). In the game
    // [Verified] on the map, in battle and in the forge and study trials it starts on the exit.
    SetFocus("butt_resume");
}

void cPauseMenu::OnCommand(int id) {
    cMenuStack& stack = Stack();
    if (id == 0) {
        Close();
    } else if (id == 1) {
        stack.Open(std::make_unique<cOptionsMenu>(true));
    } else if (id == 2) {
        const bool battle = InBattle();
        const char* title = battle ? "[EXITBATTLE]" : "[EXITGAME]";
        const char* text = battle                    ? "[ABANDONCONFIRM]"
                           : stack.Find("MapMenu") ? "[EXITGAMECONFIRM1]"
                                                   : "[EXITGAMECONFIRM2]";
        stack.Open(std::make_unique<cYesNoMenu>(title, text, [this](bool yes) {
            if (!yes) return;
            cMenuStack& menus = Stack();
            const bool fighting = menus.Find("GameMenu") != nullptr;
            cPuzzleMenu* solo = nullptr;
            for (const char* name : {"CaptureMenu", "SpellGameMenu", "ItemGameMenu"}) {
                if (auto* found = dynamic_cast<cPuzzleMenu*>(menus.Find(name))) solo = found;
            }
            Close();
            // [Verified in game] leaving a trial takes you back where you started from, not to the main menu.
            if (solo) {
                solo->Abandon();
            } else if (fighting) {
                menus.Close("GameMenu");
                menus.Ask({MenuRequest::Kind::AbandonBattle});
            } else {
                menus.Ask({MenuRequest::Kind::LeaveGame});
            }
        }));
    }
}

}  // namespace wargstone
