// Aggiunta del porting (non è nel gioco originale): dopo un cambio di lingua ogni schermata aperta riscrive i testi
// che aveva composto, senza riaprirsi: scelta, fuoco e scorrimento restano. Le altre schermate lo fanno nel loro header.
#include <algorithm>

#include "cChooseOpponentMenu.hpp"
#include "cCompanionMenu.hpp"
#include "cConversationMenu.hpp"
#include "cCreateHeroMenu.hpp"
#include "cGetQuestMenu.hpp"
#include "cLevelUpMenu.hpp"
#include "cMessageMenu.hpp"
#include "cOptionsMenu.hpp"
#include "cPuzzleMenus.hpp"
#include "cSelectMenu.hpp"
#include "cSinglePlayerMenu.hpp"

namespace wargstone {

void cChooseOpponentMenu::Retext(const TextLibrary&) {
    SetItems("gp_scale", {"[SCALEOPPONENT0]", "[SCALEOPPONENT1]"}, scale_);
    Refresh();
}

void cConversationMenu::Retext(const TextLibrary&) {
    if (line_key_.empty()) return;
    line_ = Game().Text(line_key_);
    SetText("str_help", line_);
}

void cHeadToHeadMenu::Retext(const TextLibrary&) {
    SetText("str_help", Game().Text("[MP_HELP_H2H]"));
    std::vector<std::string> limits;
    for (int i = 0; i < 5; ++i) limits.push_back("[TIMELIMIT" + std::to_string(i) + "]");
    SetItems("drop_timelimit", limits, Game().time_limit);
    SetItems("drop_handicap", {"[OFF]", "[ON]"}, handicap_ ? 1 : 0);
    Refresh();
}

void cCreateHeroMenu::Retext(const TextLibrary&) {
    if (codes_.empty()) return;
    std::vector<std::string> names;
    for (const std::string& code : codes_) names.push_back("[PROF_" + code + "_NAME]");
    SetItems("drop_profession", names, profession_);
    SetItems("gp_profession", names, profession_);
    Refresh();
}

void cGetQuestMenu::Retext(const TextLibrary&) {
    Widget* list = Layout().Find("sbar_list");
    if (!list) return;
    list->items.clear();
    for (const QuestRow& row : rows_) {
        std::string name = Game().Text(row.quest->name_tag);
        if (row.repeat) name += " " + Game().Text("[_REPEAT_]");
        if (row.locked) name += " " + Format("[_LEVELN_]", row.quest->min_level);
        list->items.push_back(name);
    }
}

void cLevelUpMenu::Retext(const TextLibrary&) { Refresh(); }

void cBuyStatsMenu::Retext(const TextLibrary&) { Refresh(); }

void cMessageMenu::Retext(const TextLibrary&) {
    SetText("str_heading", Game().Text(title_));
    SetText("str_message", Game().Text(text_));
}

void cOptionsMenu::Retext(const TextLibrary&) {
    const std::vector<std::string> volume = {"[VOL0]", "[VOL1]", "[VOL2]", "[VOL3]", "[VOL4]", "[VOL5]"};
    const std::vector<std::string> choice = {"[NO]", "[YES]"};
    const std::pair<const char*, const std::vector<std::string>*> drops[] = {{"drop_sfx", &volume},
                                                                            {"drop_music", &volume},
                                                                            {"drop_tutorial", &choice},
                                                                            {"drop_rumble", &choice},
                                                                            {"drop_autosave", &choice}};
    for (const auto& [name, keys] : drops) {
        if (const Widget* drop = Layout().Find(name)) SetItems(name, *keys, drop->selection);  // le scelte restano
    }
}

void cSinglePlayerMenu::Retext(const TextLibrary&) {
    SetItems("drop_timelimit",
             {"[TIMELIMIT0]", "[TIMELIMIT1]", "[TIMELIMIT2]", "[TIMELIMIT3]", "[TIMELIMIT4]"}, Game().time_limit);
    SetItems("drop_difficulty", {"[AILEVEL0]", "[AILEVEL1]", "[AILEVEL2]"}, Game().difficulty);
}

void cItemGameMenu::Retext(const TextLibrary& before) {
    // Nome e descrizione dell'oggetto arrivano già scritti: si risale alla chiave con la lingua di prima.
    const std::string name = before.KeyOf(Utf8(item_name_)), description = before.KeyOf(description_);
    if (!name.empty()) {
        const std::string text = Game().Text(name);  // UTF-8; i nomi stanno nel piano base
        item_name_.clear();
        for (std::size_t i = 0; i < text.size();) {
            const unsigned char first = static_cast<unsigned char>(text[i++]);
            const int more = first < 0x80 ? 0 : first < 0xe0 ? 1 : 2;
            unsigned code = first & (more == 0 ? 0x7fu : more == 1 ? 0x1fu : 0x0fu);
            for (int n = 0; n < more && i < text.size(); ++n) code = code << 6 | (static_cast<unsigned char>(text[i++]) & 0x3fu);
            item_name_ += static_cast<char16_t>(code);
        }
    }
    if (!description.empty()) description_ = Game().Text(description);
    Refresh();
}

void cSelectMenu::Retext(const TextLibrary&) {
    rows_ = Fill();
    Refresh();
}

void cSelectRuneMenu::Retext(const TextLibrary& before) {
    const auto chosen = chosen_;  // Fill li azzera
    const auto recipe = recipe_;
    cSelectMenu::Retext(before);
    chosen_ = chosen;
    recipe_ = recipe;
    SetText("str_target", Game().Text(recipe_ ? "[FORGEITEMS_TARGET" +
                                                    std::to_string(ForgeDifficultyLabel(recipe_->difficulty)) + "]"
                                              : std::string("[FORGEITEMS_TARGET0]")));
    Refresh();
}

}  // namespace wargstone
