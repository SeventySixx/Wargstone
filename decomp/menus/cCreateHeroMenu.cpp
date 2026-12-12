#include "cCreateHeroMenu.hpp"

#include "cMainMenu.hpp"
#include "cMessageMenu.hpp"

namespace wargstone {

const ProfessionData& cCreateHeroMenu::Profession() const {
    return const_cast<cCreateHeroMenu*>(this)->Game().professions.at(codes_.at(static_cast<std::size_t>(profession_)));
}

void cCreateHeroMenu::OnOpen() {
    codes_.clear();
    std::vector<std::string> names;
    for (const auto& [code, profession] : Game().professions) {
        codes_.push_back(code);
        names.push_back("[PROF_" + code + "_NAME]");
    }
    if (codes_.empty()) return;
    SetItems("drop_profession", names, 0);
    Show("butt_okay", false);
    Show("butt_cancel", false);
    profession_ = portrait_ = 0;
    named_ = false;
    Refresh();
}

std::string cCreateHeroMenu::PortraitFile() const {
    if (codes_.empty()) return "";
    const ProfessionData& profession = Profession();
    if (portrait_ < 0 || portrait_ >= static_cast<int>(profession.portraits.size())) return "";
    return profession.portraits[static_cast<std::size_t>(portrait_)].file;
}

// [Letta] il nome proposto cambia quando cambia il sesso del ritratto.
void cCreateHeroMenu::Refresh() {
    const ProfessionData& profession = Profession();
    SetText("str_profdesc", Game().Text("[PROF_" + profession.code + "_DESC]"));
    const bool female = profession.Female(portrait_);
    if (!named_ || female != female_) {
        named_ = true;
        female_ = female;
        if (Game().random_name) {
            // [Letta] fino a 100 tentativi per un nome non usato.
            for (int tries = 0; tries < 100; ++tries) {
                name_ = Game().random_name(female);
                bool taken = false;
                for (const SaveHero& hero : Game().heroes) taken = taken || hero.name == name_;
                if (!taken) break;
            }
        }
    }
    SetName(name_);
}

void cCreateHeroMenu::SetName(const std::u16string& name) {
    name_ = name;
    SetText("edit_name", Utf8(name_));
    Show("gp_okay", !name_.empty());
}

void cCreateHeroMenu::OnSelect(int id, int index) {
    if (id != 20 || index < 0 || index >= static_cast<int>(codes_.size())) return;
    profession_ = index;
    portrait_ = 0;
    if (Widget* drop = Layout().Find("drop_profession")) {
        drop->selection = index;
        drop->text = drop->items[static_cast<std::size_t>(index)];
    }
    Refresh();
}

void cCreateHeroMenu::OnCommand(int id) {
    cMenuStack& stack = Stack();
    MenuGame& game = Game();
    if (codes_.empty()) return;
    const int portraits = static_cast<int>(Profession().portraits.size());
    switch (id) {
        case 0:
            Close();
            if (game.heroes.empty()) {  // senza eroi si torna al menu principale
                stack.Close("SinglePlayerMenu");
                stack.Open(std::make_unique<cMainMenu>());
            }
            break;
        case 30:
        case 31:
            if (portraits > 0) portrait_ = (portrait_ + (id == 30 ? portraits - 1 : 1)) % portraits;
            Refresh();
            break;
        case 10: stack.Ask({MenuRequest::Kind::OpenScreen, -1, "Keyboard"}); break;
        case 1: {
            if (name_.empty()) return;
            // [Ipotesi] 0x0016d278 rifiuta un nome già usato.
            for (const SaveHero& hero : game.heroes) {
                if (hero.name == name_) {
                    stack.Open(std::make_unique<cMessageMenu>("[CANNOTCREATEHERO]", "[CANNOTCREATEHERO_HELP]"));
                    return;
                }
            }
            const ProfessionData& profession = Profession();
            const HeroProgress start = NewHero(profession);
            SaveHero hero;
            hero.name = name_;
            if (portraits > 0) {
                const std::string& file = profession.portraits[static_cast<std::size_t>(portrait_)].file;
                hero.portrait.assign(file.begin(), file.end());
            }
            hero.portrait_variant = portrait_;
            hero.profession = profession.code;
            hero.profession_index = static_cast<std::int16_t>(profession_);
            hero.skills = start.skills;
            hero.gold = start.gold;
            hero.max_life = hero.life = start.base_life;
            hero.class_spells = start.spells;
            hero.location = profession.start_city;
            game.heroes.push_back(hero);
            game.last_hero = name_;
            stack.Ask({MenuRequest::Kind::SaveHeroes, static_cast<int>(game.heroes.size()) - 1});
            Close();
            break;
        }
        default: break;
    }
}

}  // namespace wargstone
