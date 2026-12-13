#include "cMessageMenu.hpp"

namespace wargstone {

cMessageMenu::cMessageMenu(std::string title, std::string text, std::function<void()> done, std::string screen)
    : cSageMenu(std::move(screen)), title_(std::move(title)), text_(std::move(text)), done_(std::move(done)) {}

void cMessageMenu::OnOpen() {
    if (Name() == "QuestMessageMenu") Stack().Sound("snd_questmessage");  // [Letto] cQuestMessageMenu::vf19
    SetText("str_heading", Game().Text(title_));
    SetText("str_message", Game().Text(text_));
    SetText("str_message2", "");  // [Ipotesi] il secondo testo del file serve solo a nomi di file
}

void cMessageMenu::OnCommand(int /*id*/) {
    const auto done = done_;
    Close();
    if (done) done();
}

cYesNoMenu::cYesNoMenu(std::string title, std::string text, std::function<void(bool)> answer, std::string yes,
                       std::string no)
    : cSageMenu("YesNoMenu"), title_(std::move(title)), text_(std::move(text)), answer_(std::move(answer)),
      yes_(std::move(yes)), no_(std::move(no)) {}

void cYesNoMenu::OnOpen() {
    SetText("str_heading", Game().Text(title_));
    SetText("str_message", Game().Text(text_));
    SetText("str_message2", "");  // [Ipotesi] il secondo testo del file serve solo a nomi di file
    // Nel file le due scritte dei pulsanti del pad sono scambiate: △ è «No», ✕ è «Sì» ([Verificato in gioco]).
    SetText("gp_yes", Game().Text(yes_));
    SetText("gp_no", Game().Text(no_));
}

void cYesNoMenu::OnCommand(int id) {
    if (id != 0 && id != 1) return;
    const auto answer = answer_;
    Close();
    if (answer) answer(id == 1);
}

}  // namespace wargstone
