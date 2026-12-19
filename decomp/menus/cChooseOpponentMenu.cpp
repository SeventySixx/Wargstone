#include "cChooseOpponentMenu.hpp"

#include <algorithm>

namespace wargstone {

namespace {

bool Defeated(const SaveHero& hero, const std::string& code) {
    return std::any_of(hero.monster_record.begin(), hero.monster_record.end(),
                       [&](const SaveEntry& entry) { return entry.code == code && (entry.value >> 16) > 0; });
}

bool Owns(const SaveHero& hero, const std::string& code) {
    const auto same = [&](const SaveEntry& entry) { return entry.code == code; };
    return std::any_of(hero.mounts.begin(), hero.mounts.end(), same) ||
           std::any_of(hero.captured.begin(), hero.captured.end(), same);
}

}  // namespace

std::vector<Opponent> Opponents(const std::vector<MonsterData>& monsters, const SaveHero& hero) {
    std::vector<Opponent> found;
    for (const MonsterData& monster : monsters) {
        if (monster.code == "MTUT" || (monster.boss && !Defeated(hero, monster.code))) continue;
        int difficulty = 0;
        if (hero.level < monster.max_level * 2) {
            if (monster.max_level < hero.level) difficulty = 1;
            else if (hero.level >= monster.min_level) difficulty = 2;
            else difficulty = monster.min_level / 2 <= hero.level ? 3 : 4;
        }
        found.push_back({&monster, difficulty});
    }
    return found;
}

const Opponent* cChooseOpponentMenu::Chosen() const {
    return selected_ >= 0 && selected_ < static_cast<int>(opponents_.size())
               ? &opponents_[static_cast<std::size_t>(selected_)]
               : nullptr;
}

void cChooseOpponentMenu::OnOpen() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    opponents_.clear();
    if (Game().monsters) opponents_ = Opponents(*Game().monsters, hero);
    // [Read] 0x00177180: at random among those of the hero's level; if there are none, the strongest.
    std::vector<int> fitting;
    int strongest = 0;
    for (int i = 0; i < static_cast<int>(opponents_.size()); ++i) {
        const MonsterData& monster = *opponents_[static_cast<std::size_t>(i)].monster;
        if (monster.min_level <= hero.level && hero.level <= monster.max_level) fitting.push_back(i);
        if (monster.max_level > opponents_[static_cast<std::size_t>(strongest)].monster->max_level) strongest = i;
    }
    selected_ = opponents_.empty() ? -1 : strongest;
    if (!fitting.empty()) {
        selected_ = fitting[static_cast<std::size_t>(Game().dice.Roll(0, static_cast<int>(fitting.size()) - 1))];
    }
    scale_ = true;
    for (const char* button : {"butt_okay", "butt_cancel", "butt_prev", "butt_next", "butt_capture", "chk_scale"}) {
        Show(button, false);
    }
    SetItems("gp_scale", {"[SCALEOPPONENT0]", "[SCALEOPPONENT1]"}, scale_);
    Refresh();
}

void cChooseOpponentMenu::Refresh() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    const Opponent* chosen = Chosen();
    Show("gp_okay", chosen != nullptr);
    Show("gp_capture", false);
    if (!chosen) {
        for (const char* text : {"str_name", "str_levels", "str_difficulty", "str_victories", "str_desc"}) {
            SetText(text, "");
        }
        return;
    }
    const MonsterData& monster = *chosen->monster;
    // Two numbers in one format: the two `%d` are replaced in order.
    const auto two = [&](const std::string& key, int first, int second) {
        std::string text = Game().Text(key);
        for (const int value : {first, second}) {
            const std::size_t at = text.find("%d");
            if (at != std::string::npos) text.replace(at, 2, std::to_string(value));
        }
        return text;
    };
    int battles = 0, wins = 0;
    for (const SaveEntry& entry : hero.monster_record) {
        if (entry.code != monster.code) continue;
        battles = static_cast<int>(entry.value & 0xffff);
        wins = static_cast<int>(entry.value >> 16);
    }
    SetText("str_name", Game().Text("[MONSTER_" + monster.code + "_NAME]"));
    SetText("str_levels", two("[LEVELS_N_N]", monster.min_level, monster.max_level));
    std::string difficulty = Game().Text("[DIFFICULTY_]");
    const std::size_t at = difficulty.find("%s");
    if (at != std::string::npos) {
        difficulty.replace(at, 2, Game().Text("[OPPDIFFICULTY" + std::to_string(chosen->difficulty) + "]"));
    }
    SetText("str_difficulty", difficulty);
    SetText("str_victories", two("[VICTORIES_NN]", wins, battles));
    SetText("str_desc", Game().Text("[MONSTER_" + monster.code + "_DESC]"));
    // [Read] only a monster that some hero already has is captured here, if the chosen hero can still take it.
    const bool owned = std::any_of(Game().heroes.begin(), Game().heroes.end(),
                                   [&](const SaveHero& other) { return Owns(other, monster.code); });
    Show("gp_capture", owned && hero.CanCapture(monster));
}

void cChooseOpponentMenu::OnSelect(int id, int index) {
    if (id != 20) return;
    scale_ = index != 0;
    SetItems("gp_scale", {"[SCALEOPPONENT0]", "[SCALEOPPONENT1]"}, scale_);
}

void cChooseOpponentMenu::OnCommand(int id) {
    const int count = static_cast<int>(opponents_.size());
    if (id == 1) {
        Close();
    } else if ((id == 10 || id == 11) && count > 0) {
        selected_ = (selected_ + (id == 10 ? count - 1 : 1)) % count;
        Refresh();
    } else if (id == 20) {
        OnSelect(20, !scale_);
    } else if ((id == 0 || id == 2) && Chosen()) {
        cMenuStack& stack = Stack();
        const MenuRequest request{id == 0 ? MenuRequest::Kind::ChosenBattle : MenuRequest::Kind::CaptureBattle,
                                  hero_, Chosen()->monster->code, scale_};
        Close();
        stack.Close("SinglePlayerMenu");
        stack.Ask(request);
    }
}

}  // namespace wargstone
