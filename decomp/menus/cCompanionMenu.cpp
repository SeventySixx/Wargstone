#include "cCompanionMenu.hpp"

namespace wargstone {

namespace {

std::string Key(const std::string& code, const char* field) { return "[COMP_" + code + "_" + field + "]"; }

// [Letta] i luoghi `C...` sono città, i `W...` punti della mappa.
std::string PlaceName(const std::string& code) {
    return (!code.empty() && code[0] == 'W' ? "[WAYPOINT_" : "[CITY_") + code + "_NAME]";
}

}  // namespace

void cCompanionMenu::OnOpen() {
    Show("butt_done", false);
    Refresh();
}

void cCompanionMenu::Refresh() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    const std::string& code = companion_->code;
    SetText("str_name", Game().Text(Key(code, "NAME")));
    SetText("str_gender", Game().Text(Key(code, "GNDR")));
    SetText("str_race", Game().Text(Key(code, "RACE")));
    SetText("str_age", std::to_string(companion_->age));
    SetText("str_flavor", Game().Text(Key(code, "FLAV")));
    SetText("str_description", Game().Text(Key(code, "DESC")));
    Show("butt_action", false);
    Show("gp_action", false);
    SetText("str_title", Game().Text(joined_ ? "[NEWCOMPANION]" : "[COMPANION]"));
    if (joined_) {
        // [Ipotesi] NEW1 se è entrato nel gruppo, NEW0 se il gruppo era al completo.
        SetText("str_status", Game().Text(CompanionSelected(hero, code) ? "[COMPANIONSTATUS_NEW1]"
                                                                        : "[COMPANIONSTATUS_NEW0]"));
        return;
    }
    std::string status;
    const char* action = nullptr;
    switch (StatusOf(hero, *companion_)) {
        case CompanionStatus::InParty:
            status = Game().Text("[COMPANIONSTATUS_IN]");
            action = "[REMOVE]";
            break;
        case CompanionStatus::CanRejoin:
            status = Game().Text("[COMPANIONSTATUS_OUT1]");
            action = "[ADD]";
            break;
        case CompanionStatus::PartyFull: status = Game().Text("[COMPANIONSTATUS_OUT2]"); break;
        case CompanionStatus::Away: {
            status = Game().Text("[COMPANIONSTATUS_OUT0]");
            const std::size_t at = status.find("%s");
            if (at != std::string::npos) status.replace(at, 2, Game().Text(PlaceName(companion_->home)));
            break;
        }
    }
    SetText("str_status", status);
    if (action) {
        Show("gp_action", true);
        SetText("gp_action", Game().Text(action));
    }
}

void cCompanionMenu::OnCommand(int id) {
    if (id == 0) {
        const auto done = done_;
        Close();
        if (done) done();
        return;
    }
    if (id != 1 || joined_) return;
    SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    const CompanionStatus status = StatusOf(hero, *companion_);
    cMenuStack& stack = Stack();
    if (status == CompanionStatus::CanRejoin) {
        if (RejoinCompanion(hero, *companion_)) stack.Ask({MenuRequest::Kind::SaveHeroes, hero_});
        Close();
    } else if (status == CompanionStatus::InParty) {
        const int chosen = hero_;
        const CompanionData& companion = *companion_;
        Close();
        stack.Open(std::make_unique<cDepartureMenu>(chosen, companion));
    }
}

void cDepartureMenu::OnOpen() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    int count = 0;
    for (const SaveEntry& entry : hero.companions) {
        if (entry.code == companion_->code) count = static_cast<int>(entry.value & 0xffff);
    }
    // [Letta]: all'ultimo utilizzo il saluto è un addio.
    const bool last = companion_->uses > 0 && count >= companion_->uses - 1;
    SetText("str_heading", Game().Text(Key(companion_->code, "NAME")));
    SetText("str_message", Game().Text(Key(companion_->code, last ? "GBYE" : "DEPT")));
    Show("butt_yes", false);
    Show("butt_no", false);
}

void cDepartureMenu::OnCommand(int id) {
    if (id == 1) {
        SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
        if (DismissCompanion(hero, *companion_)) Stack().Ask({MenuRequest::Kind::SaveHeroes, hero_});
    }
    if (id == 0 || id == 1) Close();
}

}  // namespace wargstone
