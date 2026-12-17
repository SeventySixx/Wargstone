#include "cPauseMenu.hpp"

#include "cMessageMenu.hpp"
#include "cOptionsMenu.hpp"
#include "cPuzzleMenus.hpp"

namespace wargstone {

// [Ipotesi] i quattro oggetti controllati dal gioco sono la battaglia e i tre rompicapo sul tabellone.
bool cPauseMenu::InBattle() {
    for (const char* name : {"GameMenu", "CaptureMenu", "SpellGameMenu", "ItemGameMenu"}) {
        if (Stack().Find(name)) return true;
    }
    return false;
}

void cPauseMenu::OnOpen() {
    SetText("butt_quit", Game().Text(InBattle() ? "[EXITBATTLE]" : "[EXITGAME]"));
    // Porting, su richiesta dell'utente: il menu si apre sempre su «Riprendi gioco» (`gp_entry` del file). Nel gioco
    // [Verificato] sulla mappa, in battaglia e nelle prove di forgia e studio parte dall'uscita.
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
            // [Verificato in gioco] uscire da una prova riporta da dove si era partiti, non al menu principale.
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
