#include "cVictoryMenu.hpp"

#include <cstdio>

#include "cLevelUpMenu.hpp"
#include "cMainMenu.hpp"
#include "cMessageMenu.hpp"

namespace wargstone {

namespace {

std::string Signed(int value) { return (value < 0 ? "" : "+") + std::to_string(value); }

}  // namespace

void cVictoryMenu::OnOpen() {
    using Outcome = BattleSummary::Outcome;
    const BattleSummary& s = summary_;
    const char* title = "[VICTORY]";
    const char* gained = "[VICTORYGAIN]";
    switch (s.outcome) {
        case Outcome::Defeat: title = "[DEFEAT]", gained = "[DEFEATGAIN]"; break;
        case Outcome::Draw: title = "[DRAWNBATTLE]", gained = "[DRAWNBATTLEGAIN]"; break;
        case Outcome::Player1Wins: title = "[PLAYER1WINS]", gained = "[MULTIVICTORYGAIN]"; break;
        case Outcome::Player2Wins: title = "[PLAYER2WINS]", gained = "[MULTIVICTORYGAIN]"; break;
        case Outcome::Victory: break;
    }
    SetText("str_title", Game().Text(title));
    SetText("str_vicgained", Game().Text(gained));
    SetText("str_gold", s.multiplayer ? Signed(s.gold) + " / " + Signed(s.other_gold) : Signed(s.gold));
    SetText("str_xp", s.multiplayer ? Signed(s.xp) + " / " + Signed(s.other_xp) : Signed(s.xp));
    SetText("str_vgold", Signed(s.victory_gold));
    SetText("str_vxp", Signed(s.victory_xp));
    const char* cunning = s.outcome == Outcome::Defeat ? "[CUNNINGDEFEAT]"
                          : s.multiplayer             ? "[MULTICUNNINGGAIN]"
                                                      : "[CUNNINGGAIN]";
    SetText("str_cungained", Format(cunning, s.cunning));
    SetText("str_cgold", Signed(s.cunning_gold));
    SetText("str_cxp", Signed(s.cunning_xp));
    Show("str_levelup", s.level_up);
    if (s.level_up) SetText("str_levelup", Game().Text("[GAINEDLEVEL]"));
    const std::string next = Game().Text(s.level_up ? "[LEVELUP]" : "[CONTINUE]");
    SetText("butt_continue", next);
    SetText("gp_continue", next);
    Show("str_score", s.score.has_value());
    if (s.score) SetText("str_score", Format(s.new_record ? "[NEWHIGHSCORE_N]" : "[SCORE_N]", *s.score));
    Show("butt_continue", false);
    Show("butt_hiscore", false);
    Show("gp_hiscore", s.ranked);  // [Letto] 0x0015b6d8
}

void cVictoryMenu::OnCommand(int id) {
    cMenuStack& stack = Stack();
    const int hero = hero_;
    const bool level_up = summary_.level_up;
    if (id == 0) {
        Close();
        if (!level_up) return;
        // [Letto] 0x0015b670: il livello che porta il settimo incantesimo di classe lo dice subito.
        const SaveHero& grown = stack.Game().heroes.at(static_cast<std::size_t>(hero));
        const auto profession = stack.Game().professions.find(grown.profession);
        bool seventh = false;
        if (grown.class_spells.size() == 7 && profession != stack.Game().professions.end()) {
            for (const auto& spell : profession->second.spells) seventh |= spell.first == grown.level;
        }
        stack.Open(std::make_unique<cLevelUpMenu>(hero));
        if (seventh) stack.Open(std::make_unique<cMessageMenu>("[TOOMANYSPELLS0]", "[TOOMANYSPELLS1]"));
    } else if (id == 1) {
        Close();
        stack.Open(std::make_unique<cHiScoreMenu>());
    }
}

void cHiScoreMenu::OnOpen() {
    SetText("str_title0", Game().Text("[HISCORES0]"));
    SetText("str_title1", Game().Text("[HISCORES1]"));
    // `str_rec<tabella><riga><colonna>`: posto, punti, eroe, professione, livello, avversario, data.
    for (int table = 0; table < 2; ++table) {
        // [Letta] 0x0015b3e8 scrive in 0x002fd2d0 (la prima tabella), che la schermata mostra nelle caselle
        // `str_rec1..`, le sole presenti nel file PS2.
        const cHiScoreTable* records = Game().records[1 - table];
        for (int row = 0; row < static_cast<int>(cHiScoreTable::kEntries); ++row) {
            const std::string base = "str_rec" + std::to_string(table) + std::to_string(row);
            const HiScoreEntry* entry =
                records && row < static_cast<int>(records->Entries().size())
                    ? &records->Entries()[static_cast<std::size_t>(row)]
                    : nullptr;
            std::string columns[7] = {std::to_string(row + 1) + ".", "", "", "", "", "", ""};
            if (entry) {
                char score[16];
                std::snprintf(score, sizeof score, "%04d", static_cast<int>(entry->score));
                columns[1] = score;
                columns[2] = Utf8(entry->name);
                columns[3] = Utf8(entry->profession);
                columns[4] = std::to_string(entry->level);
                columns[5] = Utf8(entry->opponent);
                columns[6] = Utf8(entry->date);
            } else {
                columns[1] = Game().Text("[NOENTRY]");
            }
            for (int column = 0; column < 7; ++column) SetText(base + std::to_string(column), columns[column]);
        }
    }
    Show("butt_done", false);
}

void cHiScoreMenu::OnCommand(int id) {
    if (id != 0) return;
    cMenuStack& stack = Stack();
    Close();
    if (stack.size() == 0) {  // aperta dal menu principale
        stack.Open(std::make_unique<cMainMenu>());
        if (stack.Top()) stack.Top()->SetFocus("butt_bhiscore");
    }
}

}  // namespace wargstone
