// Rifà con il codice ricostruito una battaglia registrata da tools/pcsx2_trace_battle.py.
// Uso: replay_battle FILE [--log]   (la registrazione resta in analysis/, non versionata)
// Ogni mossa riparte dallo stato del gioco, così una differenza non si trascina sulle successive; il risultato si
// confronta con lo stato registrato prima della mossa seguente.
#include <algorithm>
#include <array>
#include <cstdio>
#include <deque>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "BattleLoop.hpp"
#include "BattleSetup.hpp"

using namespace wargstone;

namespace {

using Words = std::vector<std::string>;

struct Dice {
    std::array<std::uint32_t, cDice::kWords> state{};
    std::size_t next = 0, left = 0;
    void ApplyTo(cDice& dice) const { dice.Restore(state, next, left); }
};

struct Move {
    std::string kind;  // swap, cast, end
    Words args;
    Words turns, grid;
    std::map<char, Dice> dice;
    std::map<std::string, Words> players[2];
    std::deque<std::uint32_t> resist;
    int input[2] = {0, 0};
};

int Int(const Words& words, std::size_t i) { return i < words.size() ? std::stoi(words[i]) : 0; }

std::vector<Move> Read(const char* path) {
    std::ifstream in(path);
    std::vector<Move> moves;
    for (std::string line; std::getline(in, line);) {
        std::istringstream row(line);
        std::string tag;
        row >> tag;
        if (tag == "MOSSA") {
            moves.emplace_back();
            row >> moves.back().kind;
            for (std::string word; row >> word;) moves.back().args.push_back(word);
            continue;
        }
        if (moves.empty()) continue;
        Move& move = moves.back();
        if (tag == "D") {
            std::string name, hex;
            Dice dice;
            row >> name >> dice.next >> dice.left >> hex;
            if (name.empty() || hex.size() != cDice::kWords * 8) continue;
            for (std::size_t i = 0; i < cDice::kWords; ++i) {
                std::uint32_t value = 0;
                for (int b = 3; b >= 0; --b) {  // parole little endian
                    value = value << 8 | static_cast<std::uint32_t>(std::stoul(hex.substr(i * 8 + b * 2, 2), nullptr, 16));
                }
                dice.state[i] = value;
            }
            move.dice[name[0]] = dice;
        } else if (tag == "T" || tag == "G") {
            Words& target = tag == "T" ? move.turns : move.grid;
            for (std::string word; row >> word;) target.push_back(word);
        } else if (tag == "P") {
            int player = 0;
            std::string key;
            row >> player >> key;
            if (player < 0 || player > 1) continue;
            Words& values = move.players[player][key];
            values.clear();
            for (std::string word; row >> word;) values.push_back(word);
        } else if (tag == "X") {
            std::uint32_t value = 0;
            row >> value;
            move.resist.push_back(value);
        } else if (tag == "INPUT") {
            row >> move.input[0] >> move.input[1];
        }
    }
    return moves;
}

cGridManager Grid(const Move& move) {
    cGridManager grid;
    for (int x = 0; x < cGridManager::kWidth; ++x) {
        for (int y = 0; y < cGridManager::kRows; ++y) {
            grid.set(x, y, static_cast<Gem>(Int(move.grid, x * cGridManager::kRows + y)));
        }
    }
    return grid;
}

// Porta il combattente allo stato registrato.
void Apply(Combatant& c, std::map<std::string, Words>& values, BattleSetup& setup, ScriptHost& scripts) {
    const Words& stats = values["stats"];
    c.max_life = Int(stats, 0);
    c.level = Int(stats, 1);
    c.xp = Int(stats, 2);
    c.life = Int(stats, 3);
    for (int k = 0; k < 4; ++k) c.mana[k] = Int(stats, 4 + k);
    for (int k = 0; k < 4; ++k) c.max_mana[k] = Int(stats, 8 + k);
    c.gold = Int(stats, 12);
    for (int k = 0; k < 7; ++k) c.skills[k] = Int(values["skills"], k);
    for (int k = 0; k < 7; ++k) c.skill_bonus[k] = Int(values["bonus"], k);
    for (int k = 0; k < 4; ++k) {
        c.spell_resistance[k] = Int(values["resistance"], k);
        c.resistance[k] = Int(values["resistance"], 4 + k);
        c.base_resistance[k] = Int(values["resistance"], 8 + k);
    }
    c.spells_allowed = Int(values["control"], 4) != 0;
    for (std::size_t slot = 0; slot < c.items.size(); ++slot) {
        const std::string code = slot < values["items"].size() ? values["items"][slot] : "-";
        c.items[slot].clear();
        c.item_hooks[slot].clear();
        if (code == "-") continue;
        Combatant scratch;
        if (!setup.Equip(scratch, code)) {
            std::printf("oggetto non caricato: %s\n", code.c_str());
            continue;
        }
        c.items[slot] = code;
        c.item_hooks[slot] = scripts.Hooks(code);
    }
    c.effects.clear();
    for (const std::string& entry : values["effects"]) {
        const std::size_t colon = entry.rfind(':');
        if (!scripts.AddEffect(c, entry.substr(0, colon), std::stoi(entry.substr(colon + 1)))) {
            std::printf("effetto sconosciuto: %s\n", entry.c_str());
        }
    }
    c.spells = values["spells"];
    for (const std::string& code : c.spells) {
        if (!setup.LoadSpell(code)) std::printf("incantesimo non caricato: %s\n", code.c_str());
    }
    c.learned_spells = values["learned"];
    c.spell_cooldown_base.clear();
    c.spell_cooldown.clear();
    for (std::size_t i = 0; i < c.spells.size(); ++i) {
        c.spell_cooldown_base.push_back(Int(values["cooldown_base"], i));
        c.spell_cooldown.push_back(Int(values["cooldown"], i));
    }
}

std::string Join(const std::vector<int>& values) {
    std::string text;
    for (const int v : values) text += (text.empty() ? "" : " ") + std::to_string(v);
    return "[" + text + "]";
}

std::vector<int> Ints(const Words& words, std::size_t first, std::size_t count) {
    std::vector<int> values;
    for (std::size_t i = 0; i < count; ++i) values.push_back(Int(words, first + i));
    return values;
}

template <typename Array>
std::vector<int> Vector(const Array& values) {
    return {values.begin(), values.end()};
}

// Quanti tiri separano lo stato di partenza da quello raggiunto (-1 se oltre il limite).
int Draws(const Dice& start, cDice reached) {
    std::array<std::uint32_t, 4> wanted{};
    for (auto& value : wanted) value = reached.Next();
    cDice dice(0);
    start.ApplyTo(dice);
    std::deque<std::uint32_t> window;
    for (int i = 0; i < 5000; ++i) {
        window.push_back(dice.Next());
        if (window.size() > wanted.size()) window.pop_front();
        if (window.size() == wanted.size() && std::equal(window.begin(), window.end(), wanted.begin())) {
            return i + 1 - static_cast<int>(wanted.size());
        }
    }
    return -1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const bool verbose = argc > 2 && std::string(argv[2]) == "--log";
    std::vector<Move> moves = Read(argv[1]);
    // Uno stato incompleto (per esempio letto fuori battaglia) non si può usare.
    std::erase_if(moves, [](const Move& move) {
        return Int(move.turns, 4) != 2 || move.grid.size() < 80 || move.dice.size() != 3 || move.players[0].empty() ||
               move.players[1].empty();
    });
    if (moves.size() < 2) {
        std::printf("servono almeno due stati registrati, trovati %zu\n", moves.size());
        return 2;
    }

    cDice script_dice(0);
    ScriptHost scripts(script_dice);
    SpellTable spells;
    BattleSetup setup(scripts, spells);
    if (!setup.Load()) {
        std::printf("script comuni non caricati (analysis/lua_src)\n");
        return 2;
    }

    // L'eroe (giocatore 0) si riempie dallo stato; il mostro parte dal suo file, per i tipi.
    std::array<Combatant, 2> combatants;
    for (int p = 0; p < 2; ++p) {
        auto& values = moves[0].players[p];
        const std::string code = values["code"].empty() ? "-" : values["code"][0];
        const bool character = Int(values["control"], 0) != 0;
        if (!character) {
            if (const auto monster = setup.Monster(code, Int(values["stats"], 1))) {
                combatants[p] = *monster;
                combatants[p].hooks.clear();
            } else {
                std::printf("mostro non caricato: %s\n", code.c_str());
            }
        }
        combatants[p].index = p;
        combatants[p].id = code;
        combatants[p].is_character = character;
    }

    BattleLoop loop(scripts, spells, combatants[0], combatants[1], 1);
    if (verbose) loop.SetLog([](const std::string& text) { std::printf("    %s\n", text.c_str()); });

    int checked = 0, different = 0;
    for (std::size_t m = 0; m + 1 < moves.size(); ++m) {
        Move& move = moves[m];
        Move& next = moves[m + 1];
        if (move.kind == "end") continue;
        for (int p = 0; p < 2; ++p) Apply(combatants[p], move.players[p], setup, scripts);

        TurnOrder turns;
        const int count = Int(move.turns, 4);
        turns.position = Int(move.turns, 0);
        turns.round = Int(move.turns, 1);
        turns.extra_turn = Int(move.turns, 2) != 0;
        turns.game_over = Int(move.turns, 3) != 0;
        turns.order = Ints(move.turns, 5, count);
        turns.missed = Ints(move.turns, 5 + count, count);
        std::vector<Participant> players(2);
        for (int p = 0; p < 2; ++p) {
            const Words& control = move.players[p]["control"];
            players[p].flag10 = Int(control, 0) != 0;
            players[p].flag11 = Int(control, 1) != 0;
            players[p].alive = Int(control, 2) != 0;
            players[p].team = Int(control, 3);
        }
        RewardFlags flags;
        const auto flag = [&](int offset) { return Int(move.grid, 72 + offset) != 0; };
        flags.wildcard_chance = flag(0);
        flags.extra_turn_chance = flag(1);
        flags.multipliers = flag(2);
        flags.long_lines = flag(5);
        flags.illegal_move_damage = flag(7);
        loop.Resume(Grid(move), turns, players, flags);
        move.dice['g'].ApplyTo(loop.grid_dice());
        move.dice['c'].ApplyTo(loop.chance_dice());
        move.dice['s'].ApplyTo(scripts.sync_dice());
        const std::size_t errors = scripts.errors().size();
        const int starved = loop.resist_dice().Starved();
        loop.resist_dice().Force(move.resist);

        Action action;
        std::string name = move.kind;
        if (move.kind == "swap") {
            action.x1 = Int(move.args, 0) + 1;
            action.y1 = Int(move.args, 1);
            action.x2 = Int(move.args, 2) + 1;
            action.y2 = Int(move.args, 3);
            name += " (" + std::to_string(action.y1) + "," + std::to_string(action.x1) + ") (" +
                    std::to_string(action.y2) + "," + std::to_string(action.x2) + ")";
        } else {
            const std::string code = move.args.size() > 1 ? move.args[1] : "";
            const Combatant& caster = combatants[loop.Current()];
            for (std::size_t slot = 0; slot < caster.spells.size(); ++slot) {
                if (caster.spells[slot] == code) action.slot = static_cast<int>(slot);
            }
            action.input0 = move.input[0];
            action.input1 = move.input[1];
            name += " " + code;
        }
        const int mover = loop.Current();

        std::vector<std::string> differences;
        if (move.kind == "cast" && Int(move.args, 0) != mover) differences.push_back("a lanciare non è chi ha il turno");
        if ((move.kind == "cast" && action.slot < 0) || !loop.Play(action)) {
            differences.push_back("il nostro codice non ammette la mossa");
        } else {
            const bool last = next.kind == "end";
            const cGridManager expected = Grid(next);
            int cells = 0;
            for (int x = 0; x < cGridManager::kWidth; ++x) {
                for (int y = 1; y < cGridManager::kRows; ++y) cells += loop.grid().at(x, y) != expected.at(x, y);
            }
            if (cells) differences.push_back("griglia: " + std::to_string(cells) + " celle diverse");
            const auto compare = [&](const std::string& what, const std::vector<int>& ours,
                                     const std::vector<int>& game) {
                if (ours != game) differences.push_back(what + ": nostro " + Join(ours) + ", gioco " + Join(game));
            };
            for (int p = 0; p < 2; ++p) {
                const Combatant& c = combatants[p];
                auto& values = next.players[p];
                const std::string who = p == 0 ? "eroe " : "mostro ";
                const Words& stats = values["stats"];
                compare(who + "vita", {c.life, c.max_life}, {Int(stats, 3), Int(stats, 0)});
                compare(who + "mana", Vector(c.mana), Ints(stats, 4, 4));
                compare(who + "mana massimo", Vector(c.max_mana), Ints(stats, 8, 4));
                if (!last) {  // a fine battaglia il nostro codice ha già dato il premio
                    compare(who + "esperienza e oro", {c.xp, c.gold}, {Int(stats, 2), Int(stats, 12)});
                    compare(who + "abilità temporanee", Vector(c.skill_bonus), Ints(values["bonus"], 0, 7));
                    compare(who + "attese", c.spell_cooldown, Ints(values["cooldown"], 0, c.spells.size()));
                    std::string ours, game;
                    for (const ActiveEffect& e : c.effects) ours += e.code + ":" + std::to_string(e.duration) + " ";
                    for (const std::string& e : values["effects"]) game += e + " ";
                    if (ours != game) differences.push_back(who + "effetti: nostro " + ours + "| gioco " + game);
                }
            }
            if (!last) {
                const int players_count = Int(next.turns, 4);
                const int position = Int(next.turns, 0);
                compare("turno (chi, round, extra)", {loop.Current(), loop.Turn(), loop.turns().extra_turn},
                        {Int(next.turns, 5 + position), Int(next.turns, 1), Int(next.turns, 2)});
                compare("turni da saltare", loop.turns().missed, Ints(next.turns, 5 + players_count, players_count));
                const auto dice = [&](char key, const cDice& ours, const char* what) {
                    cDice game(0);
                    next.dice[key].ApplyTo(game);
                    const int mine = Draws(move.dice[key], ours), theirs = Draws(move.dice[key], game);
                    if (mine != theirs) {
                        differences.push_back(std::string(what) + ": tiri nostri " + std::to_string(mine) + ", gioco " +
                                              std::to_string(theirs));
                    }
                };
                // Il dado degli script è riseminato a ogni mossa e non si confronta.
                dice('g', loop.grid_dice(), "dado delle gemme");
                dice('c', loop.chance_dice(), "dado del turno extra");
            }
            if (loop.resist_dice().Forced() || loop.resist_dice().Starved() != starved) {
                differences.push_back("tiri di resistenza: numero diverso");
            }
        }
        for (std::size_t i = errors; i < scripts.errors().size(); ++i) differences.push_back("script: " + scripts.errors()[i]);

        ++checked;
        different += !differences.empty();
        std::printf("%3zu %-7s %s%s\n", m + 1, mover == 0 ? "eroe" : "mostro", name.c_str(),
                    differences.empty() ? ": uguale" : ":");
        for (const std::string& difference : differences) std::printf("      %s\n", difference.c_str());
    }
    std::printf("mosse confrontate %d, diverse %d\n", checked, different);
    return different ? 1 : 0;
}
