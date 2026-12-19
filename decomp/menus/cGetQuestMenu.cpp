#include "cGetQuestMenu.hpp"

#include <algorithm>

#include "cMessageMenu.hpp"

namespace wargstone {

namespace {

std::string Substituted(std::string text, const std::string& value) {
    const std::size_t at = text.find("%s");
    if (at != std::string::npos) text.replace(at, 2, value);
    return text;
}

}  // namespace

std::vector<QuestRow> CityQuests(const MenuGame& game, const SaveHero& hero, const std::string& place) {
    std::vector<QuestRow> rows;
    if (!game.quests) return rows;
    for (const QuestData& quest : *game.quests) {
        if (!QuestAvailable(quest, hero, place, true)) continue;
        rows.push_back({&quest, QuestDone(hero, quest.code) > 0, hero.level < quest.min_level});
    }
    std::stable_sort(rows.begin(), rows.end(), [&](const QuestRow& a, const QuestRow& b) {
        if (a.locked != b.locked) return b.locked;
        if (a.locked && a.quest->min_level != b.quest->min_level) return a.quest->min_level < b.quest->min_level;
        if (a.quest->important != b.quest->important) return a.quest->important;
        if (a.repeat != b.repeat) return b.repeat;
        return game.Text(a.quest->name_tag) < game.Text(b.quest->name_tag);
    });
    return rows;
}

void cGetQuestMenu::OnOpen() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    rows_ = CityQuests(Game(), hero, place_);
    // [Read]: without quests, or with four already in progress, the screen gives way to a notice.
    const bool none = rows_.empty(), full = hero.active_quests.size() >= kActiveQuests;
    if (none || full) {
        cMenuStack& stack = Stack();
        Close();
        stack.Open(std::make_unique<cMessageMenu>(none ? "[NOQUESTS0]" : "[TOOMANYQUESTS0]",
                                                  none ? "[NOQUESTS1]" : "[TOOMANYQUESTS1]"));
        return;
    }
    if (rows_.size() > kQuestRows) rows_.resize(kQuestRows);
    Show("butt_okay", false);
    Show("butt_cancel", false);
    if (Widget* list = Layout().Find("sbar_list")) {
        list->items.clear();
        for (const QuestRow& row : rows_) {
            std::string name = Game().Text(row.quest->name_tag);
            if (row.repeat) name += " " + Game().Text("[_REPEAT_]");
            if (row.locked) name += " " + Format("[_LEVELN_]", row.quest->min_level);
            list->items.push_back(name);
        }
        list->selection = selected_ = 0;
    }
    // [Read] 0x0011cf98 (with the pad) and [Verified in game]: the sheet of the first quest opens by itself.
    OnCommand(0);
}

void cGetQuestMenu::OnSelect(int id, int index) {
    if ((id != 50 && id != 10) || index < 0 || index >= static_cast<int>(rows_.size())) return;
    selected_ = index;
    if (Widget* list = Layout().Find("sbar_list")) list->selection = index;
}

void cGetQuestMenu::OnCommand(int id) {
    if (id == 1) {
        Close();
    } else if (id == 0 && selected_ < static_cast<int>(rows_.size())) {
        Stack().Open(std::make_unique<cGetQuestConfirmMenu>(hero_, *rows_[static_cast<std::size_t>(selected_)].quest));
    }
}

void cGetQuestConfirmMenu::OnOpen() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    SetText("str_title", Game().Text(quest_->name_tag));
    SetText("str_description", Game().Text(quest_->description_tag));
    Show("butt_okay", false);
    Show("butt_cancel", false);
    Show("gp_okay", hero.level >= quest_->min_level);
}

void cGetQuestConfirmMenu::OnCommand(int id) {
    cMenuStack& stack = Stack();
    if (id == 11) {
        Close();
    } else if (id == 10) {
        SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
        if (hero.level < quest_->min_level || !AcceptQuest(hero, quest_->code)) return;
        const int chosen = hero_;
        const std::string code = quest_->code;
        Close();
        stack.Close("GetQuestMenu");
        // Port: nothing is saved here. The quest just accepted does not have its state yet: closing the game during the
        // first dialogue left it half done on disk, with no way to continue it. It is saved when it is started.
        stack.Ask({MenuRequest::Kind::QuestAccepted, chosen, code});
    }
}

void cQuestInfoMenu::OnOpen() {
    SetText("str_title", Game().Text(quest_->name_tag));
    SetText("str_desc1", Game().Text(quest_->description_tag));
    SetText("str_desc2", Game().Text(status_.progress));
    const std::string level = "[OPPDIFFICULTY" + std::to_string(std::clamp(status_.difficulty, 0, 4)) + "]";
    SetText("str_difficulty", Substituted(Game().Text("[DIFFICULTY_]"), Game().Text(level)));
    SetText("str_progress", Format("[PROGRESS_]", status_.percentage));
    Show("butt_done", false);
    Show("butt_abandon", false);
    Show("gp_abandon", quest_->can_abandon);
}

void cQuestInfoMenu::OnCommand(int id) {
    if (id == 0) {
        Close();
    } else if (id == 1 && quest_->can_abandon) {
        cMenuStack& stack = Stack();
        const int hero = hero_;
        const std::string code = quest_->code;
        Close();
        stack.Open(std::make_unique<cYesNoMenu>("[ABANDONQUEST]", "[ABANDONQUEST_CONFIRM]",
                                                [&stack, hero, code](bool yes) {
            if (!yes) return;
            FinishQuest(stack.Game().heroes.at(static_cast<std::size_t>(hero)), code, false);
            stack.Ask({MenuRequest::Kind::SaveHeroes, hero});
            stack.Ask({MenuRequest::Kind::QuestAbandoned, hero, code});
        }));
    }
}

}  // namespace wargstone
