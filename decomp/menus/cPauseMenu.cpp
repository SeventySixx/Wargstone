#include "cPauseMenu.hpp"

#include "cMessageMenu.hpp"
#include "cOptionsMenu.hpp"

namespace wargstone {

// [Ipotesi] i quattro oggetti controllati dal gioco sono la battaglia e i tre rompicapo sul tabellone.
bool cPauseMenu::InBattle() {
    for (const char* name : {"GameMenu", "CaptureMenu", "SpellGameMenu", "ItemGameMenu"}) {
        if (Stack().Find(name)) return true;
    }
    return false;
}

void cPauseMenu::OnOpen() { SetText("butt_quit", Game().Text(InBattle() ? "[EXITBATTLE]" : "[EXITGAME]")); }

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
            Close();
            menus.Ask({MenuRequest::Kind::LeaveGame});
        }));
    }
}

}  // namespace wargstone
