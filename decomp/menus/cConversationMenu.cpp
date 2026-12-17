#include "cConversationMenu.hpp"
#include "cHeroDetailsMenu.hpp"
#include "cLevelUpMenu.hpp"
#include "cMainMenu.hpp"

#include <algorithm>

namespace wargstone {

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

void cConversationMenu::Advance() {
    Stack().Sound("snd_questconvclick");  // [Letto] cConversationMenu::vf04
    if (!Step()) Finish();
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
