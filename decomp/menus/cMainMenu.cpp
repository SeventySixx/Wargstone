#include "cMainMenu.hpp"

#include "cConversationMenu.hpp"
#include "cMessageMenu.hpp"
#include "cOptionsMenu.hpp"
#include "cVictoryMenu.hpp"
#include "cSinglePlayerMenu.hpp"

namespace wargstone {

void cMainMenu::OnCommand(int id) {
    cMenuStack& stack = Stack();
    switch (id) {
        case 1:
            Close();
            cSinglePlayerMenu::OpenOn(stack);
            break;
        case 5:
            Close();
            stack.Open(std::make_unique<cHiScoreMenu>());
            break;
        case 7: stack.Open(std::make_unique<cOptionsMenu>()); break;
        case 12:
            if (Game().heroes.empty()) {
                stack.Open(std::make_unique<cMessageMenu>("[BLANK]", "[ERROR_NOHERO1]"));
            } else {
                Close();
                stack.Open(std::make_unique<cHeadToHeadMenu>());  // [Verified] on PS2 the two-player duel
            }
            break;
        case 101: stack.Ask({MenuRequest::Kind::OpenRecompSettings}); break;  // port: opens the F1 menu
        case 0:
        case 100:  // no button on PS2
            stack.Open(std::make_unique<cYesNoMenu>("[QUIT]", "[QUITCONFIRM]", [&stack](bool yes) {
                if (yes) stack.Ask({MenuRequest::Kind::Quit});
            }));
            break;
        default: break;
    }
}

}  // namespace wargstone
