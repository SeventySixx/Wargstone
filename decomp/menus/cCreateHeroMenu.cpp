#include "cCreateHeroMenu.hpp"

#include <algorithm>

#include "cMainMenu.hpp"
#include "cMessageMenu.hpp"

namespace wargstone {

namespace {

// Port, at the user's request: 15 letters (`maxchars` of edit_name is 8), as long as the name is no wider than the
// narrowest place that shows it, the battle heading and the record table.
constexpr std::size_t kMaxName = 15;
constexpr int kMaxNameWidth = 200;  // in `font_system`

// [Read] the letters that up and down scroll through (`0x002ea9e8`).
const std::u16string kLetters =
    u" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890"
    u"\u00c4\u00c5\u00c6\u00c9\u00d1\u00d6\u00dc\u00e0\u00e1\u00e2\u00e4\u00e5\u00e6\u00e7\u00e8\u00e9\u00ea\u00eb"
    u"\u00ec\u00ed\u00ef\u00ee\u00f1\u00f2\u00f3\u00f4\u00f6\u00f9\u00fa\u00fc\u00fb\u0192\u00df";

const char* const kHelp[] = {"icon_hlp0", "str_hlp0", "icon_hlp1", "str_hlp1", "icon_hlp2", "str_hlp2"};

}  // namespace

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
    SetItems("gp_profession", names, 0);
    // [Verified in game] with the pad: drop-down with square, L1 and R1 for the portraits; the hints only while
    // writing.
    for (const char* hidden : {"drop_profession", "butt_portraitprev", "butt_portraitnext", "butt_okay",
                               "butt_cancel"}) {
        Show(hidden, false);
    }
    for (const char* help : kHelp) Show(help, false);
    buffer_.clear();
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

// [Read] the proposed name changes when the portrait's sex changes.
void cCreateHeroMenu::Refresh() {
    const ProfessionData& profession = Profession();
    SetText("str_profdesc", Game().Text("[PROF_" + profession.code + "_DESC]"));
    const bool female = profession.Female(portrait_);
    if (!named_ || female != female_) {
        named_ = true;
        female_ = female;
        if (Game().random_name) {
            // [Read] up to 100 attempts for an unused name.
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

void cCreateHeroMenu::ShowEditor() {
    for (const char* help : kHelp) Show(help, editing());
    SetText("edit_name", Utf8(editing() ? buffer_ : name_));
}

bool cCreateHeroMenu::Fits(const std::u16string& name) {
    const cTextMetrics* metrics = Game().metrics;
    return name.size() <= kMaxName && (!metrics || metrics->Width("font_system", Utf8(name)) <= kMaxNameWidth);
}

void cCreateHeroMenu::BeginEdit() {
    before_ = name_;
    buffer_ = name_.substr(0, kMaxName - 1) + u' ';
    ShowEditor();
}

void cCreateHeroMenu::StepLetter(int direction) {
    if (!editing()) return;
    const std::size_t found = kLetters.find(buffer_.back()), count = kLetters.size();
    std::size_t at = found == std::u16string::npos ? 0 : found;
    // The letters that would make the name too wide are passed over.
    std::u16string name = buffer_;
    for (std::size_t tried = 0; tried < count; ++tried) {
        at = (at + (direction < 0 ? count - 1 : 1)) % count;
        name.back() = kLetters[at];
        if (Fits(name)) break;
    }
    if (Fits(name)) buffer_ = name;
    ShowEditor();
}

void cCreateHeroMenu::Advance() {
    if (!editing()) return;
    const char16_t cell = buffer_.back() == u' ' ? u' ' : u'A';  // [Read] the new cell
    if (!Fits(buffer_ + cell)) return;
    buffer_ += cell;
    ShowEditor();
}

void cCreateHeroMenu::Erase() {
    if (!editing() || buffer_.size() <= 1) return;
    buffer_.pop_back();
    ShowEditor();
}

void cCreateHeroMenu::Type(char16_t letter) {
    if (!editing()) return;
    std::u16string name = buffer_;
    name.back() = letter;
    if (!Fits(name)) return;
    buffer_ = name;
    if (Fits(buffer_ + u' ')) buffer_ += u' ';
    ShowEditor();
}

void cCreateHeroMenu::EndEdit(bool accept) {
    if (!editing()) return;
    std::u16string name = accept ? buffer_ : before_;
    while (!name.empty() && name.back() == u' ') name.pop_back();
    buffer_.clear();
    SetName(name);
    ShowEditor();
}

void cCreateHeroMenu::OnSelect(int id, int index) {
    if (id != 20 || index < 0 || index >= static_cast<int>(codes_.size())) return;
    profession_ = index;
    portrait_ = 0;
    for (const char* list : {"drop_profession", "gp_profession"}) {
        if (Widget* drop = Layout().Find(list)) {
            drop->selection = index;
            drop->text = drop->items[static_cast<std::size_t>(index)];
        }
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
            if (game.heroes.empty()) {  // without heroes it goes back to the main menu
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
            // [Hypothesis] 0x0016d278 refuses an already used name.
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
            // [Read] 0x001888c0 → 0x0018c1c0: the starting city joins the hero's places, theirs (+4), not rebel (+5),
            // capital (+6) and with +7 at 1.
            SaveBytes<12> home{};
            std::copy_n(hero.location.begin(), std::min<std::size_t>(hero.location.size(), 4), home.begin());
            home[4] = home[6] = home[7] = 1;
            hero.places.push_back(home);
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
