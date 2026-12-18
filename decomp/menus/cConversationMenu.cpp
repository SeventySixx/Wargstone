#include "cConversationMenu.hpp"
#include "cHeroDetailsMenu.hpp"
#include "cLevelUpMenu.hpp"
#include "cMainMenu.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace wargstone {

namespace {

// [Letto] 0x0010b0c8: il testo sta in un riquadro largo 450 punti.
constexpr int kTextWidth = 450;

constexpr double kOpen = kConversationOpenMs / 1000.0, kEnter = kConversationPortraitMs / 1000.0;

bool Continuation(char byte) { return (static_cast<unsigned char>(byte) & 0xc0) == 0x80; }  // UTF-8

std::size_t Letters(const std::string& text) {
    return static_cast<std::size_t>(std::count_if(text.begin(), text.end(), [](char c) { return !Continuation(c); }));
}

}  // namespace

void cConversationMenu::OnOpen() {
    Stack().Sound("snd_questconv");  // [Letto] cConversationMenu::vf19
    conversation_.Start(male_, young_);
    if (!Step()) Finish();
}

bool cConversationMenu::Step() {
    while (const ConversationAction* action = conversation_.Next()) {
        if (action->kind == ConversationActionKind::Talk) {
            line_key_ = action->text;
            line_ = Game().Text(line_key_);
            speaker_ = action->character;
            SetText("str_help", line_);
            Wrap();
            page_ = typed_ = 0;
            clock_ = entered_ = 0;
            return true;
        }
        if (action->kind == ConversationActionKind::ScriptCall && call_) call_(action->object, action->function);
        if (action->kind == ConversationActionKind::End) break;
    }
    return false;
}

void cConversationMenu::Finish() {
    const auto done = done_;
    Close();
    if (done) done();
}

void cConversationMenu::Wrap() {
    rows_.clear();
    const cTextMetrics* metrics = Game().metrics;
    std::istringstream paragraphs(line_);
    for (std::string paragraph; std::getline(paragraphs, paragraph);) {
        std::istringstream words(paragraph);
        std::string row;
        for (std::string word; words >> word;) {
            const std::string joined = row.empty() ? word : row + " " + word;
            if (row.empty() || !metrics || metrics->Width("font_speech", joined) <= kTextWidth) {
                row = joined;
            } else {
                rows_.push_back(row);
                row = word;
            }
        }
        if (!row.empty()) rows_.push_back(row);
    }
}

std::size_t cConversationMenu::PageEnd() const {
    return std::min(rows_.size(), page_ + static_cast<std::size_t>(kConversationLinesPerPage));
}

std::size_t cConversationMenu::PageLetters() const {
    std::size_t letters = 0;
    for (std::size_t row = page_; row < PageEnd(); ++row) letters += Letters(rows_[row]);
    return letters;
}

std::vector<std::string> cConversationMenu::Visible() const {
    std::vector<std::string> visible;
    std::size_t left = typed_;
    for (std::size_t row = page_; row < PageEnd() && left > 0; ++row) {
        const std::string& text = rows_[row];
        std::size_t end = 0;
        for (; end < text.size() && left > 0; --left) {
            do ++end; while (end < text.size() && Continuation(text[end]));
        }
        visible.push_back(text.substr(0, end));
    }
    return visible;
}

bool cConversationMenu::More() const { return Typed() && PageEnd() < rows_.size(); }

bool cConversationMenu::Arrow() const { return More() && std::fmod(blink_, 0.8) < 0.48; }

void cConversationMenu::Update(double seconds) {
    if (opened_ < kOpen) {
        opened_ += seconds;
        return;
    }
    if (entered_ < kEnter) {
        entered_ += seconds;
        return;
    }
    if (More()) blink_ += seconds;
    if (Typed()) return;
    if (Game().instant_text) {  // porting
        typed_ = PageLetters();
        return;
    }
    constexpr double kLetter = kConversationLetterMs / 1000.0;
    for (clock_ += seconds; clock_ >= kLetter && !Typed(); clock_ -= kLetter) ++typed_;
}

float cConversationMenu::Opening() const { return static_cast<float>(std::min(opened_ / kOpen, 1.0)); }

float cConversationMenu::Entrance() const { return static_cast<float>(std::min(entered_ / kEnter, 1.0)); }

bool cConversationMenu::Ready() const { return opened_ >= kOpen && entered_ >= kEnter; }

void cConversationMenu::Advance() {
    if (!Ready()) return;  // [Letto] 0x0010a060: durante le due animazioni il tasto non fa nulla
    Stack().Sound("snd_questconvclick");  // [Letto] cConversationMenu::vf04
    if (!Typed()) {
        typed_ = PageLetters();
    } else if (More()) {
        page_ = PageEnd();  // 0x0010b038
        typed_ = 0;
        clock_ = blink_ = 0;
    } else if (!Step()) {
        Finish();
    }
}

void cConversationMenu::OnCommand(int id) {
    if (id != 10) return;
    // [Ipotesi] saltando, le chiamate agli script rimaste vengono comunque eseguite.
    while (Step()) {}
    Finish();
}

void cSmallMessageMenu::OnOpen() {
    SetText("str_heading", Game().Text(heading_));
    SetText("str_message", Game().Text(text_));
}

void cSmallMessageMenu::OnCommand(int id) {
    if (id != 0) return;
    const auto done = done_;
    Close();
    if (done) done();
}

void cHeadToHeadMenu::OnOpen() {
    const int heroes = static_cast<int>(Game().heroes.size());
    if (!chosen_) hero_[1] = heroes > 1 ? 1 : heroes - 1;  // porting: con un eroe solo lo usano entrambi
    SetText("str_help", Game().Text("[MP_HELP_H2H]"));
    FillLimits();
    SetItems("drop_handicap", {"[OFF]", "[ON]"}, handicap_ ? 1 : 0);
    Refresh();
}

namespace {
// Porting, su richiesta dell'utente: ai limiti del gioco (16, 12, 8, 4 secondi) si aggiungono 30, 25 e 20. Questo è
// il valore di `duel_time_limit` per ogni riga della tendina.
constexpr int kDuelLimits[8] = {0, 7, 6, 5, 1, 2, 3, 4};
}  // namespace

void cHeadToHeadMenu::FillLimits() {
    std::vector<std::string> rows;
    int selected = 0;
    for (int row = 0; row < 8; ++row) {
        const int limit = kDuelLimits[row];
        std::string text = Game().Text("[TIMELIMIT" + std::to_string(limit < 5 ? limit : 1) + "]");
        // Le righe nuove hanno la scritta di quella da 16 secondi con l'altro numero.
        if (const std::size_t at = text.find("16"); limit >= 5 && at != std::string::npos) {
            text.replace(at, 2, std::to_string(20 + 5 * (limit - 5)));
        }
        rows.push_back(text);
        if (limit == Game().duel_time_limit) selected = row;
    }
    SetItems("drop_timelimit", rows, selected);
}

void cHeadToHeadMenu::Refresh() {
    for (int player = 0; player < 2; ++player) {
        const std::string n = std::to_string(player + 1);
        const bool chosen = hero_[player] >= 0 && hero_[player] < static_cast<int>(Game().heroes.size());
        // [Verificato in gioco] «Inizia battaglia» resta.
        Show("str_startbutt" + n, chosen);
        for (const char* widget : {"icon_prevhero", "icon_nexthero", "icon_inv", "str_inv"}) {
            Show(widget + n, chosen && !ready_[player]);
        }
        const bool pending = CanLevelUp(player);
        Show("str_levelup" + std::to_string(player), pending);
        Show("icon_levelup" + std::to_string(player), pending);
    }
    Show("str_plr2nohero", hero_[1] < 0);
    Enable("gp_done", hero_[0] >= 0 && hero_[1] >= 0);
}

bool cHeadToHeadMenu::CanLevelUp(int player) {
    return hero_[player] >= 0 && hero_[player] < static_cast<int>(Game().heroes.size()) && !ready_[player] &&
           Game().heroes[static_cast<std::size_t>(hero_[player])].skill_points > 0;
}

void cHeadToHeadMenu::SetReady(int player, bool ready) {
    if (ready_[player] == ready) return;
    ready_[player] = ready;
    Refresh();
}

bool cHeadToHeadMenu::OpenInventory(int player) {
    if (player < 0 || player > 1 || hero_[player] < 0) return false;
    Stack().Open(std::make_unique<cHeroDetailsMenu>(hero_[player]));
    return true;
}

bool cHeadToHeadMenu::OpenLevelUp(int player) {
    if (player < 0 || player > 1 || !CanLevelUp(player)) return false;
    Stack().Open(std::make_unique<cLevelUpMenu>(hero_[player]));
    return true;
}

void cHeadToHeadMenu::NextHero(int player, int direction) {
    const int heroes = static_cast<int>(Game().heroes.size());
    if (player < 0 || player > 1 || hero_[player] < 0) return;
    // Aggiunta del porting, su richiesta dell'utente: nell'originale i due eroi devono essere diversi.
    hero_[player] = (hero_[player] + direction + heroes) % heroes;
    Refresh();
}

void cHeadToHeadMenu::OnSelect(int, int index) {
    if (const Widget* drop = Layout().Find("drop_handicap")) handicap_ = drop->selection == 1;
    if (const Widget* drop = Layout().Find("drop_timelimit")) {
        if (drop->selection == index) Game().duel_time_limit = kDuelLimits[std::clamp(index, 0, 7)];
    }
}

void cHeadToHeadMenu::OnCommand(int id) {
    if (id == 999) {
        // [Verificato in gioco] nel menu principale resta scelto «Multiplayer».
        cMenuStack& stack = Stack();
        Close();
        stack.Open(std::make_unique<cMainMenu>());
        if (stack.Top()) stack.Top()->SetFocus("butt_multiplayer");
    } else if (id == 0 && hero_[0] >= 0 && hero_[1] >= 0) {
        Stack().Ask({MenuRequest::Kind::StartDuel, hero_[0], "", handicap_, hero_[1]});
    }
}

}  // namespace wargstone
