#include "cNoticeMenus.hpp"

#include "cMessageMenu.hpp"

namespace wargstone {

void cMonsterInfoMenu::OnOpen() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    const std::string& code = setup_.monster;
    SetText("str_title", Game().Text(setup_.name.empty() ? "[MONSTER_" + code + "_NAME]" : setup_.name));
    SetText("str_message1", Game().Text("[MONSTER_" + code + "_DESC]"));
    SetText("str_message2", Game().Text(setup_.source == Source::RuneKeeper ? "[RUNEKEEPER_HELP]" : setup_.speech));
    for (const char* button : {"butt_okay", "butt_cancel", "butt_capture", "butt_avoid"}) Show(button, false);
    Show("gp_capture", setup_.capturable);
    // [Ipotesi] un incontro si evita se la cavalcatura usata supera il livello del nemico.
    bool avoid = false;
    if (setup_.source == Source::Encounter && hero.mount >= 0 && hero.mount < static_cast<int>(hero.mounts.size())) {
        avoid = setup_.level < static_cast<int>(hero.mounts[static_cast<std::size_t>(hero.mount)].value & 0xffff);
    }
    Show("gp_avoid", avoid);
}

void cMonsterInfoMenu::OnCommand(int id) {
    if (id < 0 || id > 3) return;
    const auto chosen = chosen_;
    Close();
    if (chosen) chosen(static_cast<Choice>(id));
}

void cQuestRewardMenu::OnOpen() {
    SetText("str_title", Game().Text(title_));
    // [Verificato in gioco] il titolo grande e «Hai ricevuto:» restano quelli del file.
    SetText("str_message", Game().Text(text_));
    Show("butt_done", false);
}

void cQuestRewardMenu::OnCommand(int id) {
    if (id != 0) return;
    const auto done = done_;
    Close();
    if (done) done();
}

void cTutorialMenu::OnCommand(int id) {
    if (id == 830) {
        Close();
    } else if (id == 0x5f || id == 0x33e || id == 0x33f) {
        cMenuStack& stack = Stack();
        stack.Open(std::make_unique<cYesNoMenu>("[HIDE_TUTORIAL]", "[HIDE_TUTORIAL_HELP]", [&stack](bool yes) {
            if (yes) {
                stack.Game().tutorials = false;
                stack.Ask({MenuRequest::Kind::SaveSettings});
            }
            stack.Close("TutorialMenu");
        }));
    }
}

void cSplashMenu::OnOpen() { SetText("str_continue", Game().Text("[MSG_SPLASH_CONTINUE1]")); }

void cSplashMenu::OnCommand(int id) {
    if (id != 666) return;
    const auto done = done_;
    Close();
    if (done) done();
}

void cCreditsMenu::OnCommand(int id) {
    if (id != 0) return;
    cMenuStack& stack = Stack();
    const bool ending = ending_;
    Close();
    if (ending) stack.Open(std::make_unique<cMessageMenu>("[QUEST_CONTINUE]", "[QUEST_CONTINUE_TEXT]"));
}

}  // namespace wargstone
