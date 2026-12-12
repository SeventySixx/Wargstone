// Ricalcola con il codice ricostruito gli eventi catturati da tools/pcsx2_trace_board.py.
// Uso: replay_board FILE [giocatore:OGGETTO ...] (i file catturati restano in analysis/).
// Gli script degli oggetti si leggono da analysis/lua_src (non versionati).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <set>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include <vector>

#include "ScriptHost.hpp"
#include "Spells.hpp"
#include "GameData.hpp"
#include "BattleSetup.hpp"
#include "MonsterAI.hpp"
#include "TurnOrder.hpp"

using namespace wargstone;

// Carica lo script di un oggetto. Le rune (codice di 4 caratteri con 'J' iniziale) usano la tabella JXXX e
// i dati di Runes.xml ([Letta] 0x00199948).
bool LoadItemScript(ScriptHost& scripts, const std::string& code) {
    // Effetti che oggetti e rune applicano (ISTG, poteri 9 e A): dati da Assets/StatusEffects. Vanno definiti prima di
    // eseguire gli script.
    static ScriptHost* defined_for = nullptr;
    if (defined_for != &scripts) {
        defined_for = &scripts;
        scripts.LoadStandardScripts("analysis/lua_src/Assets");
        for (const std::string name : {"Poison", "Disease"}) {
            const auto data = LoadEffectData("analysis/pak/Assets/StatusEffects/" + name + ".xml");
            if (!data) continue;
            scripts.LoadFile(data->script_object, "analysis/lua_src/Assets/StatusEffects/" + name + ".lua");
            scripts.DefineEffect(data->code, {data->script_object, data->duration, data->max_stack});
        }
    }
    if (code.size() == 4 && code[0] == 'J') {
        static bool loaded = false, ok = false;
        if (!loaded) {
            loaded = true;
            scripts.LoadStandardScripts("analysis/lua_src/Assets");
            ok = scripts.runes().Load("analysis/pak/Assets/Runes/Runes.xml") &&
                 scripts.LoadFile("JXXX", "analysis/lua_src/Assets/Runes/JXXX.lua");
        }
        return ok;
    }
    return scripts.LoadFile(code, "analysis/lua_src/Assets/Items/" + code + ".lua");
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    cDice script_dice(0);
    ScriptHost scripts(script_dice);
    std::vector<std::pair<std::size_t, Hook>> equipped;
    if (argc > 2 && !scripts.LoadStandardScripts("analysis/lua_src/Assets")) return 2;
    for (int a = 2; a < argc; ++a) {
        const std::string item = argv[a];
        const std::string code = item.size() > 2 ? item.substr(2) : "";
        if (code.empty() || !LoadItemScript(scripts, code)) {
            std::printf("oggetto non caricato: %s\n", item.c_str());
            return 2;
        }
        for (const Hook& hook : scripts.Hooks(code)) equipped.push_back({static_cast<std::size_t>(item[0] - '0'), hook});
    }
    std::ifstream in(argv[1]);
    int matches = 0, bad_matches = 0, bonus = 0, rolls = 0, bad_rolls = 0, gems = 0;
    std::string line;
    std::vector<std::string> lines;
    while (std::getline(in, line)) lines.push_back(line);
    // Righe E di pcsx2_trace_effects.py: effetti, bonus e resistenze al momento del passo precedente.
    // Codici e tabelle Lua degli effetti, da Assets/StatusEffects/*.xml.
    std::map<std::string, std::string> effect_objects;  // codice -> tabella Lua (e nome del file)
    if (std::filesystem::exists("analysis/pak/Assets/StatusEffects")) {
        for (const auto& entry : std::filesystem::directory_iterator("analysis/pak/Assets/StatusEffects")) {
            if (const auto data = LoadEffectData(entry.path().string())) effect_objects[data->code] = data->script_object;
        }
    }
    std::map<std::string, std::vector<Hook>> effect_hooks, item_hooks;
    std::size_t at = 0;
    cDice sync_grid(0), sync_chance(0);
    // Passi di risoluzione: dal precedente si prevede la griglia del successivo.
    cGridManager expected;
    bool have_expected = false;
    // [Letta] 0x001acd38: con un turno extra già in attesa (+0x2e, registrato a ogni passo) un tiro riuscito non ne
    // concede un altro.
    bool step_extra = false;
    int steps = 0, predicted = 0, different = 0, consecutive = 0;
    struct TurnRecord {  // stato dei turni registrato a ogni passo
        int current, extra;
        std::vector<Participant> players;
        std::vector<Combatant> combatants;
    };
    std::vector<TurnRecord> turn_log;
    cDice unused(0);
    std::vector<Combatant> predicted_players;
    int random_extras = 0, extra_checks = 0, extra_different = 0, reward_checks = 0, reward_different = 0, steps_with_rolls = 0, starved_steps = 0, chance_steps = 0, chance_mismatch = 0;
    for (; at < lines.size(); ++at) {
        line = lines[at];
        std::istringstream fields(line);
        char kind = 0;
        fields >> kind;
        if (kind == 'M') {
            int x, y, horizontal, length, multiplier, totals[10];
            fields >> x >> y >> horizontal >> length >> multiplier;
            for (int& total : totals) fields >> total;
            cGridManager grid;
            for (int cx = 0; cx < cGridManager::kWidth; ++cx) {
                for (int cy = 0; cy < cGridManager::kRows; ++cy) {
                    int value;
                    fields >> value;
                    grid.set(cx, cy, static_cast<Gem>(value));
                }
            }
            ++matches;
            const auto match = grid.MatchLine(x, y, horizontal != 0);
            bool same = match && match->length == length;
            if (same && match->multiplier != multiplier) ++bonus;  // bonus ai jolly non noto
            // I totali del gioco sono catturati prima della moltiplicazione.
            for (int k = 0; same && k < 10; ++k) same = match->totals[k] == totals[k] * match->multiplier;
            if (!same) {
                ++bad_matches;
                std::printf("linea diversa: x=%d y=%d orizzontale=%d lunghezza=%d\n", x, y, horizontal, length);
            }
        } else if (kind == 'R') {
            unsigned raw;
            int result;
            fields >> raw >> result;
            ++rolls;
            if (cDice::Face(raw, 99) != result && cDice::Face(raw, 101) != result &&
                cDice::Face(raw, 102) != result) {
                ++bad_rolls;
                std::printf("estrazione diversa: valore=%u risultato=%d\n", raw, result);
            }
        } else if (kind == 'S') {
            cGridManager grid;
            for (int x = 0; x < cGridManager::kWidth; ++x) {
                for (int y = 0; y < cGridManager::kRows; ++y) {
                    int value;
                    fields >> value;
                    grid.set(x, y, static_cast<Gem>(value));
                }
            }
            IncomingGems queue{};
            for (Gem& gem : queue) {
                int value;
                fields >> value;
                gem = static_cast<Gem>(value);
            }
            ++steps;
            int current = 0, extra = 0, count = 0;
            fields >> current >> extra >> count;
            step_extra = extra != 0;
            std::vector<Combatant> players(fields ? count : 0);
            std::vector<int> teams(players.size()), alive(players.size());
            for (std::size_t p = 0; p < players.size(); ++p) {
                Combatant& c = players[p];
                c.index = static_cast<int>(p);
                c.is_character = p == 0;  // [Ipotesi] l'eroe è il giocatore 0; il campo +0x10 non è registrato
                fields >> teams[p] >> alive[p] >> c.xp >> c.life;
                for (int& v : c.mana) fields >> v;
                for (int& v : c.max_mana) fields >> v;
                fields >> c.gold;
                for (int& v : c.skills) fields >> v;
            }
            {
                TurnRecord record{current, extra, {}, players};
                for (std::size_t p = 0; p < players.size(); ++p) {
                    Participant participant;
                    participant.team = teams[p];
                    participant.alive = alive[p] != 0;
                    participant.flag10 = participant.flag11 = p == 0;  // [Ipotesi] come is_character
                    record.players.push_back(participant);
                }
                turn_log.push_back(std::move(record));
            }
            for (std::size_t next = at + 1; next < lines.size(); ++next) {
                std::istringstream extra_fields(lines[next]);
                std::string tag;
                extra_fields >> tag;
                if (tag == "F" || tag == "K") continue;  // K: incantesimi, tempi di attesa (vedi docs/analysis/spells.md)
                if (tag == "I") {  // oggetti registrati: usati se non indicati sulla riga di comando
                    std::size_t owner = 0;
                    extra_fields >> owner;
                    if (argc > 2 || owner >= players.size()) continue;
                    for (std::string code; extra_fields >> code;) {
                        if (code[0] == 'L') {
                            players[owner].level = std::stoi(code.substr(1));
                            continue;
                        }
                        if (!item_hooks.count(code)) {
                            scripts.LoadStandardScripts("analysis/lua_src/Assets");
                            if (LoadItemScript(scripts, code)) {
                                item_hooks[code] = scripts.Hooks(code);
                            } else {
                                std::printf("oggetto senza script: %s\n", code.c_str());
                                item_hooks[code] = {};
                            }
                            std::printf("giocatore %zu: oggetto %s\n", owner, code.c_str());
                        }
                        auto& hooks = players[owner].hooks;
                        hooks.insert(hooks.end(), item_hooks[code].begin(), item_hooks[code].end());
                    }
                    continue;
                }
                if (tag != "E") break;
                std::size_t p = 0;
                int skipped;
                extra_fields >> p;
                if (p >= players.size()) continue;
                Combatant& c = players[p];
                extra_fields >> c.spells_allowed >> skipped >> c.max_life;
                for (int k = 0; k < 8; ++k) extra_fields >> skipped;  // mana e massimi, già letti
                for (int& v : c.skill_bonus) extra_fields >> v;
                for (int& v : c.resistance) extra_fields >> v;
                for (std::string entry; extra_fields >> entry;) {
                    const std::string code = entry.substr(0, 4);
                    const auto object = effect_objects.find(code);
                    if (object == effect_objects.end()) continue;
                    if (!effect_hooks.count(code)) {
                        scripts.LoadStandardScripts("analysis/lua_src/Assets");
                        scripts.LoadFile(code, "analysis/lua_src/Assets/StatusEffects/" + object->second + ".lua");
                        effect_hooks[code] = scripts.Hooks(object->second);
                    }
                    c.effects.push_back({code, std::stoi(entry.substr(5)), effect_hooks[code]});
                }
            }
            for (const auto& [player, hook] : equipped) {
                if (player < players.size()) players[player].hooks.push_back(hook);
            }
            if (have_expected && predicted_players.size() == players.size() && !players.empty()) {
                ++reward_checks;
                bool same = true;
                for (std::size_t p = 0; p < players.size(); ++p) {
                    const Combatant &a = predicted_players[p], &b = players[p];
                    if (a.xp != b.xp || a.life != b.life || a.mana != b.mana || a.gold != b.gold) {
                        same = false;
                        std::printf("passo %d giocatore %zu: previsto/gioco xp %d/%d vita %d/%d oro %d/%d "
                                    "mana %d,%d,%d,%d/%d,%d,%d,%d\n",
                                    steps, p, a.xp, b.xp, a.life, b.life, a.gold, b.gold, a.mana[0], a.mana[1],
                                    a.mana[2], a.mana[3], b.mana[0], b.mana[1], b.mana[2], b.mana[3]);
                    }
                }
                reward_different += !same;
            }
            if (have_expected) {
                ++predicted;
                int wrong = 0;
                for (int x = 0; x < cGridManager::kWidth; ++x) {
                    for (int y = 0; y < cGridManager::kRows; ++y) {
                        const Gem a = expected.at(x, y), b = grid.at(x, y);
                        // Il valore del jolly creato da una linea di 5 non è prevedibile qui.
                        if (a != b && !(IsWildcard(a) && IsWildcard(b))) ++wrong;
                    }
                }
                if (wrong) {
                    ++different;
                    std::printf("passo %d: %d celle diverse dal previsto\n", steps, wrong);
                    if (std::getenv("SHOW_DIFF")) {
                        for (int y = 1; y < cGridManager::kRows; ++y) {
                            for (int x = 0; x < cGridManager::kWidth; ++x) std::printf("%2d ", static_cast<int>(expected.at(x, y)));
                            std::printf("   ");
                            for (int x = 0; x < cGridManager::kWidth; ++x) std::printf("%2d ", static_cast<int>(grid.at(x, y)));
                            std::printf("\n");
                        }
                    }
                }
            }
            // Il bonus ai jolly (abilità 5) appartiene a chi ha il turno.
            const bool known = current >= 0 && current < static_cast<int>(players.size());
            const auto matches = grid.FindMatches(known ? BonusCurve(Skill(players[current], 5)) : 0.0f);
            have_expected = !matches.empty();
            consecutive = have_expected ? consecutive + 1 : 0;  // [Letta] 0x001ab308 azzera, 0x001ab550 conta
            if (have_expected) {
                std::vector<Gem> exploded;
                grid.RemoveMatches(matches, unused, &exploded);  // +0x389 non registrato: assunto attivo
                predicted_players = players;
                int enemy = -1;
                for (std::size_t p = 0; p < players.size() && enemy < 0; ++p) {
                    if (alive[p] && teams[p] != teams[current]) enemy = static_cast<int>(p);
                }
                if (enemy >= 0) {
                    Combatant &mine = predicted_players[current], &other = predicted_players[enemy];
                    // Gli script (per esempio ICAR) modificano la griglia della risoluzione in corso, prima della caduta.
                    Battle battle{&grid, &sync_grid, &sync_chance, {&mine, &other}};
                    battle.current = current;
                    scripts.SetBattle(&battle);
                    // Tiri del dado degli script registrati tra questo passo e il successivo.
                    std::deque<std::uint32_t> recorded;
                    for (std::size_t next = at + 1; next < lines.size() && lines[next][0] != 'S'; ++next) {
                        if (lines[next][0] != 'Y') continue;
                        std::istringstream roll(lines[next].substr(1));
                        std::uint32_t raw;
                        roll >> raw;
                        recorded.push_back(raw);
                    }
                    // Tiri del dado di probabilità (+0x39c): turno extra e jolly casuali.
                    std::deque<std::uint32_t> chance_rolls;
                    for (std::size_t next = at + 1; next < lines.size() && lines[next][0] != 'S'; ++next) {
                        if (lines[next][0] != 'C') continue;
                        std::istringstream roll(lines[next].substr(1));
                        std::uint32_t raw;
                        roll >> raw;
                        chance_rolls.push_back(raw);
                    }
                    const std::size_t chance_rolls_count = chance_rolls.size();
                    const bool have_chance = !chance_rolls.empty();
                    if (have_chance) unused.Force(std::move(chance_rolls));
                    const int chance_starved_before = unused.Starved();
                    if (std::getenv("SHOW_ROLLS")) {
                        std::printf("passo %d: tiri di probabilità %zu, linee %zu, gemme esplose", steps, chance_rolls_count, matches.size());
                        for (const Gem g : exploded) std::printf(" %d", static_cast<int>(g));
                        for (const Match& m : matches) {
                            std::printf(" [x=%d y=%d %s len %d totali", m.x, m.y, m.horizontal ? "orizz" : "vert", m.line.length);
                            for (int total : m.line.totals) std::printf(" %d", total);
                            std::printf("]");
                        }
                        std::printf("\n");
                    }
                    const bool have_rolls = !recorded.empty();
                    if (have_rolls) script_dice.Force(std::move(recorded));
                    const int starved_before = script_dice.Starved();
                    bool predicted_extra = false, long_line = false;
                    for (const Match& match : matches) {
                        grid.ClearMatchCells(match);
                        const RewardResult reward =
                            ApplyLineRewards(match.line, mine, other, unused, {}, step_extra || predicted_extra);
                        predicted_extra = predicted_extra || reward.extra_turn;
                        long_line = long_line || match.line.length >= 4;
                        if (have_chance) {
                            for (int k = 0; k < reward.wildcards; ++k) grid.PlaceChanceWildcard(match, sync_grid);  // il valore usa il dado della griglia, non quello di probabilità
                        }
                    }
                    // Turno extra: evento `extra` (0x00184708) fra questo passo e il successivo. Confrontabile solo se i tiri
                    // di probabilità sono registrati o c'è una linea da 4 o più (turno extra certo).
                    // Le registrazioni di pcsx2_trace_board.py non hanno righe EVENTO: il confronto non è possibile.
                    const bool has_events = std::any_of(lines.begin(), lines.end(), [](const std::string& l) { return l.rfind("EVENTO", 0) == 0; });
                    if (has_events && (have_chance || long_line)) {
                        bool recorded_extra = false;
                        for (std::size_t next = at + 1; next < lines.size() && lines[next][0] != 'S'; ++next) {
                            recorded_extra = recorded_extra || lines[next].rfind("EVENTO extra", 0) == 0;
                        }
                        ++extra_checks;
                        if (recorded_extra && !long_line) ++random_extras;  // turno extra dal solo tiro di probabilità
                        if (recorded_extra != predicted_extra) {
                            ++extra_different;
                            std::printf("passo %d: turno extra previsto %d, registrato %d (linee %zu, da 4 o più %d)%s", steps, predicted_extra,
                                        recorded_extra, matches.size(), long_line, "\n");
                        }
                    }
                    for (const Gem gem : exploded) ApplyExplodedGem(gem, mine, other);
                    if (consecutive == kConsecutiveBonusStep) ApplyConsecutiveBonus(mine, other);
                    if (have_chance) {
                        ++chance_steps;
                        if (unused.Starved() != chance_starved_before || unused.Forced() != 0) {
                            ++chance_mismatch;
                            for (const Match& m : matches) {
                                std::printf("   linea x=%d y=%d %s lunghezza %d totali", m.x, m.y, m.horizontal ? "orizz" : "vert", m.line.length);
                                for (int total : m.line.totals) std::printf(" %d", total);
                                std::printf("\n");
                            }
                            std::printf("passo %d: tiri di probabilità registrati e consumati diversi (avanzati %zu, mancanti %d)\n", steps,
                                        unused.Forced(), unused.Starved() - chance_starved_before);
                        }
                    }
                    scripts.SetBattle(nullptr);
                    if (have_rolls) {
                        ++steps_with_rolls;
                        if (script_dice.Starved() != starved_before) {
                            ++starved_steps;
                            std::printf("passo %d: tiri registrati insufficienti\n", steps);
                        }
                    }
                } else {
                    predicted_players.clear();
                }
                grid.Settle(queue);
                expected = grid;
            }
        } else if (kind == 'G') {
            ++gems;
        }
    }
    // Turni: il primo giocatore e ogni cambio di giocatore devono coincidere con TurnOrder.
    int turn_changes = 0, turn_different = 0;
    if (!turn_log.empty()) {
        TurnRecord& first = turn_log.front();
        for (std::size_t p = 0; p < first.players.size(); ++p) first.players[p].combatant = &first.combatants[p];
        TurnOrder start;
        start.Begin(first.players);
        std::printf("primo giocatore previsto %d, registrato %d\n", start.Current(), first.current);
        for (std::size_t k = 0; k + 1 < turn_log.size(); ++k) {
            TurnRecord &a = turn_log[k], &b = turn_log[k + 1];
            if (a.current == b.current) continue;
            ++turn_changes;
            for (std::size_t p = 0; p < a.players.size(); ++p) a.players[p].combatant = &a.combatants[p];
            TurnOrder order = start;
            order.round = 2;
            order.position = static_cast<int>(std::find(order.order.begin(), order.order.end(), a.current) - order.order.begin());
            order.extra_turn = a.extra != 0;
            order.EndTurn(a.players, [](int, int) {});
            if (order.Current() != b.current || a.extra) {
                ++turn_different;
                std::printf("passo %zu: turno previsto %d, registrato %d (extra %d)\n", k + 2, order.Current(), b.current, a.extra);
            }
        }
        std::printf("cambi di turno %d (diversi %d)\n", turn_changes, turn_different);
    }
    std::printf("linee %d (diverse %d, moltiplicatore diverso %d); estrazioni %d (diverse %d); gemme %d\n",
                matches, bad_matches, bonus, rolls, bad_rolls, gems);
    for (const std::string& error : scripts.errors()) std::printf("errore script: %s\n", error.c_str());
    // Mosse illecite (EVENTO swap, 0x001a8dd8): la penalità dell'eroe si ricalcola dai tiri Y tra lo scambio e la fine
    // dello scambio (EVENTO after_swap). Senza tiri lo scambio era lecito e la vita non cambia.
    int swaps = 0, illegal_checked = 0, illegal_different = 0;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].rfind("EVENTO swap", 0) != 0) continue;
        std::deque<std::uint32_t> recorded;
        int before = -1, after = -1;
        std::vector<std::string> items;
        bool finished = false;
        for (std::size_t j = i + 1; j < lines.size() && lines[j].rfind("EVENTO swap", 0) != 0; ++j) {
            std::istringstream row(lines[j]);
            std::string tag;
            row >> tag;
            if (tag == "EVENTO") {
                std::string name;
                row >> name;
                if (name == "after_swap") finished = true;
            } else if (tag == "Y" && !finished) {
                std::uint32_t raw;
                row >> raw;
                recorded.push_back(raw);
            } else if (tag == "E") {
                int player, skipped, life;
                row >> player >> skipped >> life;  // incantesimi permessi, vita
                if (player != 0) continue;
                if (!finished && before < 0) before = life;
                if (finished && after < 0) after = life;
            } else if (tag == "I" && items.empty()) {
                int player;
                row >> player;
                if (player != 0) continue;
                for (std::string code; row >> code;) if (code[0] != 'L') items.push_back(code);
            }
            if (finished && after >= 0) break;
        }
        if (before < 0 || after < 0 || items.empty()) continue;
        ++swaps;
        Combatant hero;
        hero.index = 0;
        hero.level = 30;
        hero.life = before;
        scripts.LoadStandardScripts("analysis/lua_src/Assets");
        for (const std::string& code : items) {
            if (!item_hooks.count(code)) {
                LoadItemScript(scripts, code);
                item_hooks[code] = scripts.Hooks(code);
            }
            hero.hooks.insert(hero.hooks.end(), item_hooks[code].begin(), item_hooks[code].end());
        }
        Combatant other;
        other.index = 1;
        cGridManager swap_grid;
        Battle battle{&swap_grid, &sync_grid, &sync_chance, {&hero, &other}};
        battle.current = 0;
        scripts.SetBattle(&battle);
        if (recorded.empty()) {
            if (before != after) {
                ++illegal_different;
                std::printf("mossa %zu: senza tiri ma la vita cambia %d -> %d\n", i, before, after);
            }
            continue;
        }
        ++illegal_checked;
        script_dice.Force(std::move(recorded));
        ApplyIllegalMovePenalty(hero);
        scripts.SetBattle(nullptr);
        if (hero.life != after || script_dice.Forced() != 0) {
            ++illegal_different;
            std::printf("mossa illecita %zu: vita prevista %d, registrata %d (tiri avanzati %zu)\n", i, hero.life, after,
                        script_dice.Forced());
        }
    }
    if (swaps) std::printf("scambi %d; mosse illecite controllate %d (diverse %d)\n", swaps, illegal_checked, illegal_different);
    // Incantesimi (EVENTO cast, EVENTO turn e righe K): costo pagato, tempo di attesa dopo il lancio e discesa dei
    // tempi di attesa all'inizio dei turni. Gli XML degli incantesimi si leggono da analysis/pak/Assets/Spells.
    int choices = 0, choices_different = 0, scripts_asked = 0, monster_casts = 0;
    std::set<std::string> spell_scripts;
    int resisted_casts = 0, spell_casts = 0, spell_state_different = 0, spell_different = 0, wait_checks = 0, wait_different = 0, lock_checks = 0, lock_different = 0;
    {
        SpellTable table;
        const auto snapshot = [&](std::size_t from) {  // righe E e K che seguono la riga `from`, fino al prossimo evento
            std::vector<Combatant> out(2);
            for (std::size_t j = from + 1; j < lines.size() && lines[j].rfind("EVENTO", 0) != 0 && lines[j][0] != 'S'; ++j) {
                std::istringstream row(lines[j]);
                std::string tag;
                std::size_t who;
                row >> tag >> who;
                if (who >= out.size()) continue;
                Combatant& c = out[who];
                c.index = static_cast<int>(who);
                if (tag == "E") {
                    int allowed, skipped;
                    row >> allowed >> c.life >> c.max_life;
                    for (int& m : c.mana) row >> m;
                    c.spells_allowed = allowed != 0;
                    (void)skipped;
                    for (int& m : c.max_mana) row >> m;
                    for (int k = 0; k < 11; ++k) row >> skipped;  // bonus delle abilità, resistenze
                    c.effects.clear();
                    for (std::string entry; row >> entry;) {
                        const std::string code = entry.substr(0, 4);
                        const auto object = effect_objects.find(code);
                        if (object == effect_objects.end()) continue;
                        if (!effect_hooks.count(code)) {
                            scripts.LoadStandardScripts("analysis/lua_src/Assets");
                            scripts.LoadFile(code, "analysis/lua_src/Assets/StatusEffects/" + object->second + ".lua");
                            effect_hooks[code] = scripts.Hooks(object->second);
                        }
                        c.effects.push_back({code, std::stoi(entry.substr(5)), effect_hooks[code]});
                    }
                } else if (tag == "K") {
                    for (int& r : c.spell_resistance) row >> r;
                    for (std::string entry; row >> entry;) {
                        const std::string code = entry.substr(0, 4);
                        const std::size_t a = entry.find(':'), b = entry.find(':', a + 1);
                        c.spells.push_back(code);
                        c.spell_cooldown_base.push_back(std::stoi(entry.substr(a + 1, b - a - 1)));
                        c.spell_cooldown.push_back(std::stoi(entry.substr(b + 1)));
                        if (!table.Find(code)) table.LoadXmlFile("analysis/pak/Assets/Spells/" + code + ".xml");
                    }
                }
            }
            return out;
        };
        const auto current_after = [&](std::size_t from) {  // giocatore di turno nella prima riga S successiva
            for (std::size_t j = from + 1; j < lines.size(); ++j) {
                if (lines[j][0] != 'S') continue;
                std::istringstream row(lines[j]);
                std::string skip;
                row >> skip;
                for (int k = 0; k < cGridManager::kWidth * cGridManager::kRows + 64; ++k) row >> skip;
                int current = -1;
                row >> current;
                return current;
            }
            return -1;
        };
        // Righe `L giocatore CODICE...`: incantesimi appresi (+0xd0). Senza di esse (registrazioni vecchie) si considerano
        // appresi tutti gli slot, quindi nessuna maggiorazione del costo.
        std::map<int, std::vector<std::string>> learned_by_player;
        for (const std::string& text : lines) {
            if (text.size() < 2 || text[0] != 'L' || text[1] != ' ') continue;
            std::istringstream row(text);
            std::string tag;
            int who = 0;
            row >> tag >> who;
            for (std::string code; row >> code;) learned_by_player[who].push_back(code);
        }
        for (std::size_t i = 0; i < lines.size(); ++i) {
            const bool cast = lines[i].rfind("EVENTO cast ", 0) == 0, turn = lines[i] == "EVENTO turn";
            if (!cast && !turn) continue;
            std::vector<Combatant> before = snapshot(i);
            if (cast) {
                const std::string code = lines[i].substr(12, 4);
                std::size_t before_event = i;  // evento precedente (le righe E, I, K dello stato lo separano)
                while (before_event > 0 && lines[before_event - 1].rfind("EVENTO", 0) != 0 && lines[before_event - 1][0] != 'S') --before_event;
                const bool monster = before_event > 0 && lines[before_event - 1].rfind("EVENTO ai_cast", 0) == 0;
                // Stato dopo il lancio: la prima riga after_swap successiva.
                std::size_t end = i + 1;
                while (end < lines.size() && lines[end].rfind("EVENTO after_swap", 0) != 0) ++end;
                if (end >= lines.size() || before.size() < 2) continue;
                std::vector<Combatant> after = snapshot(end);
                Combatant& mage = before[monster ? 1 : 0];
                Combatant& foe = before[monster ? 0 : 1];
                const Spell* spell = table.Find(code);
                int slot = -1;
                for (std::size_t s = 0; s < mage.spells.size(); ++s) if (mage.spells[s] == code) slot = static_cast<int>(s);
                if (!spell || slot < 0) continue;
                ++spell_casts;
                std::vector<Combatant*> enemies{&foe};
                cDice resist(0);
                const Spell& cost_spell = *spell;
                mage.is_character = !monster;  // [Ipotesi] l'eroe è il giocatore 0 (campo +0x10 non registrato)
                const auto learned = learned_by_player.find(monster ? 1 : 0);
                mage.learned_spells = learned != learned_by_player.end() ? learned->second : mage.spells;
                const std::array<int, 4> cost = SpellCost(mage, cost_spell);
                // Lo script vero dell'incantesimo, su una griglia vuota (nessuno di quelli registrati la usa).
                BattleSetup setup(scripts, table);
                if (!setup.Load() || !setup.LoadSpell(code)) continue;
                spell = table.Find(code);
                before[0].index = 0;
                before[1].index = 1;
                cGridManager cast_grid;
                cDice cast_grid_dice(0), cast_chance(0);
                Battle cast_battle{&cast_grid, &cast_grid_dice, &cast_chance, {&before[0], &before[1]}};
                cast_battle.current = monster ? 1 : 0;
                scripts.SetBattle(&cast_battle);
                // Oggetti dalle righe I. Quelli a probabilità si lasciano fuori: il tiro del lancio non è registrato.
                for (std::size_t row_index = i + 1; row_index < lines.size() && lines[row_index].rfind("EVENTO", 0) != 0;
                     ++row_index) {
                    std::istringstream row(lines[row_index]);
                    std::string tag;
                    int who = -1;
                    row >> tag >> who;
                    if (tag != "I" || who < 0 || who > 1) continue;
                    for (std::string item; row >> item;) {
                        if (item[0] == 'L') {
                            before[who].level = std::stoi(item.substr(1));
                            continue;
                        }
                        std::ifstream source("analysis/lua_src/Assets/Items/" + item + ".lua");
                        const std::string text((std::istreambuf_iterator<char>(source)), {});
                        if (!text.empty() && text.find("PERCENTILE_CHANCE") == std::string::npos) {
                            setup.Equip(before[who], item);
                        }
                    }
                }
                const CastOutcome outcome = CastSlot(mage, foe, enemies, *spell, slot, resist,
                                                     [&] { return scripts.CastSpell(code, mage, foe, cost); });
                scripts.SetBattle(nullptr);
                if (outcome.resisted) ++resisted_casts;
                for (int k = 0; k < 2; ++k) {  // vita ed effetti di entrambi
                    const auto describe = [](const Combatant& c) {
                        std::string text = "vita " + std::to_string(c.life);
                        for (const ActiveEffect& e : c.effects) text += " " + e.code + ":" + std::to_string(e.duration);
                        return text;
                    };
                    const std::string expected = describe(before[k]), recorded_state = describe(after[k]);
                    if (expected != recorded_state) {
                        ++spell_state_different;
                        std::printf("lancio %s riga %zu, giocatore %d: previsto %s, registrato %s\n", code.c_str(), i,
                                    k, expected.c_str(), recorded_state.c_str());
                    }
                }
                const Combatant& real = after[monster ? 1 : 0];
                if (mage.mana != real.mana || mage.spell_cooldown != real.spell_cooldown) {
                    ++spell_different;
                    std::printf("lancio %s riga %zu: mana previsti %d,%d,%d,%d registrati %d,%d,%d,%d; attesa prevista %d registrata %d%s",
                                code.c_str(), i, mage.mana[0], mage.mana[1], mage.mana[2], mage.mana[3], real.mana[0],
                                real.mana[1], real.mana[2], real.mana[3], mage.spell_cooldown[slot],
                                real.spell_cooldown[slot], "\n");
                }
            } else {
                const int next = current_after(i);
                std::size_t after_row = i + 1;
                while (after_row < lines.size() && lines[after_row][0] != 'E') ++after_row;
                if (next < 0 || next > 1 || before.size() < 2) continue;
                // Dopo `turn` il record successivo con righe E è l'evento seguente: cercare la riga evento.
                std::size_t following = i + 1;
                // Gli eventi duration, clear e add dentro l'inizio del turno (effetti che cambiano la propria durata o si
                // tolgono) sono a metà del turno: il confronto va fatto sul primo evento che non è interno.
                const auto inner = [&](std::size_t row) {
                    return lines[row].rfind("EVENTO duration", 0) == 0 || lines[row].rfind("EVENTO clear", 0) == 0 ||
                           lines[row].rfind("EVENTO add", 0) == 0;
                };
                while (following < lines.size() &&
                       ((lines[following].rfind("EVENTO", 0) != 0 && lines[following][0] != 'S') || inner(following))) {
                    ++following;
                }
                if (following >= lines.size()) continue;
                std::vector<Combatant> after = snapshot(following);
                if (after[0].spells.empty() && after[1].spells.empty()) continue;
                // Il blocco (DISALLOW_SPELLS_THIS_TURN) agisce sul personaggio di turno della battaglia.
                cGridManager turn_grid;
                Battle turn_battle{&turn_grid, &sync_grid, &sync_chance, {&before[0], &before[1]}};
                turn_battle.current = next;
                scripts.SetBattle(&turn_battle);
                StartTurn(before[next], before[1 - next], 0);
                scripts.SetBattle(nullptr);
                for (int p = 0; p < 2; ++p) {
                    ++wait_checks;
                    if (before[p].spell_cooldown != after[p].spell_cooldown) {
                        ++wait_different;
                        std::printf("attesa diversa riga %zu giocatore %d%s", i, p, "\n");
                    }
                    // Blocco degli incantesimi (+0x14) e durate degli effetti dopo l'inizio del turno.
                    ++lock_checks;
                    bool same_effects = before[p].effects.size() == after[p].effects.size();
                    for (std::size_t e = 0; same_effects && e < before[p].effects.size(); ++e) {
                        same_effects = before[p].effects[e].code == after[p].effects[e].code &&
                                       before[p].effects[e].duration == after[p].effects[e].duration;
                    }
                    if (before[p].spells_allowed != after[p].spells_allowed || !same_effects || before[p].mana != after[p].mana) {
                        ++lock_different;
                        const auto list = [](const Combatant& c) {
                            std::string text;
                            for (const ActiveEffect& e : c.effects) text += e.code + ":" + std::to_string(e.duration) + " ";
                            return text;
                        };
                        std::printf("blocco o durate diversi riga %zu giocatore %d: previsto %d, registrato %d; effetti previsti [%s] registrati [%s] mana previsti %d,%d,%d,%d registrati %d,%d,%d,%d\n", i, p,
                                    before[p].spells_allowed, after[p].spells_allowed, list(before[p]).c_str(), list(after[p]).c_str(),
                                    before[p].mana[0], before[p].mana[1], before[p].mana[2], before[p].mana[3],
                                    after[p].mana[0], after[p].mana[1], after[p].mana[2], after[p].mana[3]);
                    }
                }
            }
        }
        // Scelta del mostro (righe `A choose difficoltà`, `A roll0/roll1 tiro`, `A eval voto`, `Y` e `A should esito`).
        for (std::size_t i = 0; i < lines.size(); ++i) {
            if (lines[i].rfind("A choose ", 0) != 0) continue;
            const int difficulty = std::stoi(lines[i].substr(9));
            std::deque<std::uint32_t> face_rolls, sync_rolls;
            int recorded_should = -1;
            std::size_t end = i + 1;
            for (; end < lines.size() && (lines[end].rfind("A ", 0) == 0 || lines[end].rfind("Y ", 0) == 0); ++end) {
                if (lines[end].rfind("A choose ", 0) == 0) break;
                std::istringstream row(lines[end]);
                std::string tag, kind;
                row >> tag;
                if (tag == "Y") {
                    std::uint32_t raw = 0;
                    row >> raw;
                    sync_rolls.push_back(raw);
                    continue;
                }
                int value = 0;
                row >> kind >> value;
                if (kind == "eval") scripts.SetBoardEvaluation(value);
                if (kind == "should") recorded_should = value;
                if (kind == "roll0" || kind == "roll1") {  // è registrato il risultato: un valore grezzo che lo produce
                    std::uint32_t raw = 0;
                    while (raw < 0xFFFF && cDice::Face(raw, 100) != value) ++raw;
                    face_rolls.push_back(raw);
                }
            }
            std::size_t from = i;
            while (from > 0 && lines[from].rfind("EVENTO", 0) != 0 && lines[from][0] != 'S') --from;
            std::vector<Combatant> state = snapshot(from);
            Combatant& monster = state[1];
            Combatant& hero = state[0];
            monster.index = 1;
            if (monster.spells.empty()) continue;
            cGridManager choice_grid;
            Battle choice_battle{&choice_grid, &sync_grid, &sync_chance, {&hero, &monster}};
            choice_battle.current = 1;
            scripts.SetBattle(&choice_battle);
            if (lines[from] == "EVENTO turn") StartTurn(monster, hero, 0);  // lo stato registrato precede l'inizio turno
            cDice difficulty_dice(0);
            const bool have_faces = !face_rolls.empty(), have_sync = !sync_rolls.empty();
            if (have_faces) difficulty_dice.Force(std::move(face_rolls));
            if (have_sync) script_dice.Force(std::move(sync_rolls));
            int predicted_should = -1;
            const int slot = ChooseMonsterSpell(monster, table, difficulty, difficulty_dice, [&](const Spell& spell) {
                if (!spell_scripts.count(spell.code)) {
                    scripts.LoadStandardScripts("analysis/lua_src/Assets");
                    scripts.LoadFile(spell.code, "analysis/lua_src/Assets/Spells/" + spell.code + ".lua");
                    spell_scripts.insert(spell.code);
                }
                predicted_should = scripts.ShouldAICastSpell(spell.code, monster, hero);
                return predicted_should != 0;
            });
            scripts.SetBattle(nullptr);
            bool cast = false;
            for (std::size_t j = end; j < lines.size() && j < end + 1; ++j) cast = lines[j].rfind("EVENTO ai_cast", 0) == 0;
            ++choices;
            if (predicted_should != recorded_should || (slot >= 0) != cast || difficulty_dice.Forced() != 0) {
                ++choices_different;
                std::printf("scelta del mostro riga %zu: should previsto %d registrato %d; lancio previsto %d registrato %d\n",
                            i + 1, predicted_should, recorded_should, slot >= 0, cast);
            }
            if (recorded_should >= 0) ++scripts_asked;
            if (cast) ++monster_casts;
        }
        if (choices) {
            std::printf("scelte del mostro %d (diverse %d): script interpellato %d volte, lanci %d\n", choices,
                        choices_different, scripts_asked, monster_casts);
        }
    }
    if (spell_casts || wait_checks) {
        if (resisted_casts) std::printf("lanci resistiti previsti %d\n", resisted_casts);
        std::printf("lanci %d (diversi %d); attese dopo i turni %d (diverse %d)%s", spell_casts, spell_different, wait_checks,
                    wait_different, "\n");
        std::printf("blocco incantesimi e durate degli effetti dopo l'inizio del turno %d (diversi %d)\n", lock_checks, lock_different);
    }
    if (extra_checks) std::printf("turni extra controllati %d (diversi %d, casuali con sole linee da 3: %d)\n", extra_checks, extra_different, random_extras);
    std::printf("passi %d; griglie previste %d (diverse %d); premi controllati %d (diversi %d)\n", steps,
                predicted, different, reward_checks, reward_different);
    if (chance_steps) std::printf("passi con tiri di probabilità %d (consumo diverso in %d)\n", chance_steps, chance_mismatch);
    if (steps_with_rolls) {
        std::printf("passi con tiri registrati %d (tiri insufficienti in %d)\n", steps_with_rolls, starved_steps);
    }
    // Valutazione del tabellone (righe `A board`, `A gate/noise/hero` e `A best`): si rifà con i tiri registrati.
    int evaluations = 0, evaluations_different = 0, evaluation_rolls = 0;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].rfind("A board ", 0) != 0) continue;
        std::istringstream row(lines[i].substr(8));
        int difficulty = 0, flag = 0;
        AiWeights weights{};
        AiOpponent opponent;
        row >> difficulty;
        for (int& w : weights) row >> w;
        row >> flag >> opponent.total >> opponent.value;
        opponent.controlled = flag != 0;
        cGridManager grid;
        for (int x = 0; x < cGridManager::kWidth; ++x) {
            for (int y = 0; y < cGridManager::kRows; ++y) {
                int value = 0;
                row >> value;
                grid.set(x, y, static_cast<Gem>(value));
            }
        }
        // I tiri sono registrati come risultati: per ciascuno si cerca un valore grezzo che lo produce.
        std::deque<std::uint32_t> rolls;
        std::size_t end = i + 1;
        const auto raw_for = [](int face, int sides) {
            std::uint32_t raw = 0;
            while (raw < 0xFFFF && cDice::Face(raw, sides) != face) ++raw;
            return raw;
        };
        int range = 0;  // ampiezza del disturbo dell'eroe, per ricavare il valore grezzo
        if (opponent.controlled && opponent.value >= 0) {
            const int v = opponent.value, t = opponent.total;
            if (v < 5) range = 50 - v * 10;
            else if (v < t / 4) range = (t / 4 - v) * 20 + 30;
            else if (v < t / 2) range = (t / 2 - v) * 15 + 20;
            else if (v < t * 3 / 4) range = (t * 3 / 4 - v) * 10 + 10;
        }
        for (; end < lines.size() && lines[end].rfind("A best ", 0) != 0; ++end) {
            std::istringstream roll(lines[end]);
            std::string tag, kind;
            int value = 0;
            roll >> tag >> kind >> value;
            if (kind == "gate") rolls.push_back(raw_for(value, 100));
            else if (kind == "noise") {
                const int half = difficulty == 0 ? 50 : 20;
                rolls.push_back(raw_for(value + half + 1, 2 * half + 1));
            } else if (kind == "hero") rolls.push_back(raw_for(value + range + 1, 2 * range + 1));
        }
        if (end >= lines.size()) break;
        std::istringstream result(lines[end].substr(7));
        int found = 0, x = 0, y = 0, horizontal = 0, score = 0;
        result >> found >> x >> y >> horizontal >> score;
        cDice dice(0);
        const std::size_t count = rolls.size();
        dice.Force(std::move(rolls));
        const BestMove best = EvaluateBoard(grid, weights, difficulty, opponent, dice);
        ++evaluations;
        evaluation_rolls += static_cast<int>(count);
        const bool same_move = !found || (best.x == x && best.y == y && best.horizontal == (horizontal != 0));
        if (best.found != (found != 0) || best.score != score || !same_move || dice.Forced() != 0 || dice.Starved() != 0) {
            ++evaluations_different;
            std::printf("valutazione riga %zu: prevista %d (%d,%d,%d) registrata %d (%d,%d,%d); tiri avanzati %zu mancanti %d\n",
                        i + 1, best.score, best.x, best.y, best.horizontal, score, x, y, horizontal, dice.Forced(),
                        dice.Starved());
        }
    }
    if (evaluations) {
        std::printf("valutazioni del tabellone %d (diverse %d), tiri %d\n", evaluations, evaluations_different,
                    evaluation_rolls);
    }
    // Mossa del mostro: nei suoi turni lo scambio eseguito è la mossa dell'ultima valutazione (0x0015eb30). La
    // funzione è chiamata anche nel turno dell'eroe, quindi conta il giocatore di turno (prima riga S successiva).
    int monster_moves = 0, monster_moves_different = 0;
    if (evaluations) {
        std::array<int, 4> last{};  // x, y, x2, y2 dell'ultima valutazione
        bool have_last = false;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            if (lines[i].rfind("A best ", 0) == 0) {
                std::istringstream row(lines[i].substr(7));
                int found = 0, x = 0, y = 0, horizontal = 0;
                row >> found >> x >> y >> horizontal;
                have_last = found != 0;
                last = {x, y, horizontal ? x + 1 : x, horizontal ? y : y + 1};
                continue;
            }
            if (lines[i].rfind("EVENTO swap ", 0) != 0) continue;
            int current = -1;
            for (std::size_t j = i + 1; j < lines.size() && current < 0; ++j) {
                if (lines[j].empty() || lines[j][0] != 'S') continue;
                std::istringstream row(lines[j].substr(1));
                std::string skip;
                for (int k = 0; k < cGridManager::kWidth * cGridManager::kRows + 64; ++k) row >> skip;
                row >> current;
            }
            if (current != 1 || !have_last) continue;
            std::istringstream row(lines[i].substr(12));
            std::array<int, 4> swap{};
            for (int& v : swap) row >> v;
            ++monster_moves;
            if (swap != last) {
                ++monster_moves_different;
                std::printf("mossa del mostro riga %zu diversa dalla valutazione\n", i + 1);
            }
        }
        std::printf("mosse del mostro %d (diverse %d)\n", monster_moves, monster_moves_different);
    }
    return bad_matches || bad_rolls || different || reward_different || turn_different || illegal_different || spell_different || wait_different || lock_different || extra_different || choices_different || evaluations_different || monster_moves_different ||
                   spell_state_different
               ? 1
               : 0;
}
