#include "cLevelUpMenu.hpp"

#include "cCityMenu.hpp"
#include "cMessageMenu.hpp"

#include <string>

namespace wargstone {

namespace {

std::string Numbered(const char* name, int index) { return name + std::to_string(index); }

void Keep(SaveHero& hero, const HeroProgress& progress) {
    hero.skills = progress.skills;
    hero.skill_points = static_cast<std::int16_t>(progress.skill_points);
    hero.gold = progress.gold;
    hero.skill_purchases = progress.skill_purchases;
}

}  // namespace

void cLevelUpMenu::OnOpen() {
    SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    start_ = hero.skills;
    // [Letto] cLevelUpMenu::vf19: se il nuovo livello dà un incantesimo lo annuncia la voce.
    const auto profession = Game().professions.find(hero.profession);
    if (hero.unknown_1a4 == 0 && profession != Game().professions.end()) {
        for (const auto& spell : profession->second.spells) {
            if (spell.first == hero.level) {
                Stack().Sound("snd_voice_newspell");
                break;
            }
        }
    }
    // [Letto] 0x0012f958: dal livello 3, senza oggetti, al primo passaggio si consiglia la Bottega.
    const bool advise = hero.unknown_1a4 == 0 && hero.level > 2 && hero.inventory.empty();
    hero.unknown_1a4 = 1;
    SetText("str_name", Utf8(hero.name));
    Show("butt_done", false);
    Show("butt_help", false);
    Refresh();
    SetFocus("butt_skill0");  // [Verificato in gioco] «Altre info» risponde subito
    if (advise) Stack().Open(std::make_unique<cMessageMenu>("[NOITEMS0]", "[NOITEMS1]"));
}

void cLevelUpMenu::Refresh() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    const ProfessionData& profession = Game().professions.at(hero.profession);
    SetText("str_points", Format(hero.skill_points == 1 ? "[SKILLPOINT]" : "[SKILLPOINTS]", hero.skill_points));
    for (int i = 0; i < 7; ++i) {
        const auto skill = static_cast<std::size_t>(i);
        const int cost = profession.skill_cost[skill];
        SetText(Numbered("str_rank", i), std::to_string(hero.skills[skill]));
        SetText(Numbered("str_cost", i), Format(cost == 1 ? "[NPT]" : "[NPTS]", cost));
        Enable(Numbered("butt_skill", i),
               hero.skill_points >= cost && hero.skills[skill] < SkillCap(hero.level, cost));
        Enable(Numbered("butt_minus", i), start_[skill] < hero.skills[skill]);
    }
}

void cLevelUpMenu::OnCommand(int id) {
    SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    const ProfessionData& profession = Game().professions.at(hero.profession);
    if (id >= 50 && id < 57) {
        HeroProgress progress = hero.Progress();
        if (RaiseSkill(progress, profession, id - 50)) {
            Keep(hero, progress);
            Stack().Sound("snd_buttup");  // [Letto] cLevelUpMenu::vf23
        }
        Refresh();
    } else if (id >= 60 && id < 67) {
        const auto skill = static_cast<std::size_t>(id - 60);
        if (hero.skills[skill] > start_[skill]) {
            --hero.skills[skill];
            Stack().Sound("snd_buttup");
            hero.skill_points = static_cast<std::int16_t>(hero.skill_points + profession.skill_cost[skill]);
        }
        Refresh();
    } else if (id == 100) {
        cMenuStack& stack = Stack();
        stack.Ask({MenuRequest::Kind::SaveHeroes, hero_});
        Close();
    }
}

void cBuyStatsMenu::OnOpen() {
    SetText("str_name", Utf8(Game().heroes.at(static_cast<std::size_t>(hero_)).name));
    Show("butt_done", false);
    Show("butt_help", false);
    Refresh();
    SetFocus("butt_skill0");  // [Verificato in gioco]
}

void cBuyStatsMenu::Refresh() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    const HeroProgress progress = hero.Progress();
    const ProfessionData& profession = Game().professions.at(hero.profession);
    const int left = TemplePurchasesLeft(progress);
    SetText("str_points", Format("[YOUHAVEGOLD]", hero.gold));
    SetText("str_remain", Format("[POINTSAVAILABLE_N]", left));
    for (int i = 0; i < 7; ++i) {
        const auto skill = static_cast<std::size_t>(i);
        const int value = hero.skills[skill];
        SetText(Numbered("str_rank", i), std::to_string(value));
        SetText(Numbered("str_cost", i), Format("[NGOLD]", TemplePrice(value)));
        Enable(Numbered("butt_skill", i), hero.gold >= TemplePrice(value) &&
                                              value < SkillCap(hero.level, profession.skill_cost[skill]) &&
                                              left > 0);
    }
}

void cBuyStatsMenu::OnCommand(int id) {
    SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    if (id >= 50 && id < 57) {
        HeroProgress progress = hero.Progress();
        if (BuySkill(progress, Game().professions.at(hero.profession), id - 50)) {
            Keep(hero, progress);
            Stack().Sound("snd_donategold");  // [Letto] cBuyStatsMenu::vf11
            if (auto* city = dynamic_cast<cCityMenu*>(Stack().Find("CityMenu"))) city->ShowGeneralHelp();
            Stack().Ask({MenuRequest::Kind::SaveHeroes, hero_});
        }
        Refresh();
    } else if (id == 100) {
        Close();
    }
}

}  // namespace wargstone
