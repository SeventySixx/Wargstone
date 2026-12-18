#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>
#include <random>

#include "BinaryXml.hpp"
#include "BattleLoop.hpp"
#include "BoardRewards.hpp"
#include "GameData.hpp"
#include "MonsterAI.hpp"
#include "ScriptHost.hpp"
#include "RuneTable.hpp"
#include "Spells.hpp"
#include "TurnOrder.hpp"
#include "cGridManager.hpp"

using namespace wargstone;

#define CHECK(condition)                                              \
    do {                                                              \
        if (!(condition)) {                                           \
            std::printf("fallito, riga %d: %s\n", __LINE__, #condition); \
            std::exit(1);                                             \
        }                                                             \
    } while (false)

namespace {

cGridManager Row(std::initializer_list<Gem> gems) {
    cGridManager grid;
    int x = 0;
    for (Gem gem : gems) grid.set(x++, 1, gem);
    return grid;
}

}  // namespace

int main() {
    // L'esplosione avviene dopo i premi della linea: una gemma cambiata nel frattempo esplode com'è diventata.
    {
        cDice dice(0);
        cGridManager grid;
        for (int x = 0; x < 3; ++x) grid.set(x, 8, x == 1 ? Gem::RedSkull : Gem::Skull);
        grid.set(1, 7, Gem::Earth);
        const std::vector<Match> matches = grid.FindMatches();
        CHECK(matches.size() == 1);
        grid.ClearLine(matches[0], dice);
        CHECK(grid.at(1, 7) == Gem::Earth);
        grid.set(1, 7, Gem::Star);
        Combatant active, enemy;
        enemy.index = 1;
        std::vector<ExplodedGain> gains;
        ResolveExplosion(grid, matches[0].line.red_skulls, matches, active, enemy, &gains);
        CHECK(grid.at(1, 7) == Gem::Empty && active.xp == 1 && active.mana[0] == 0);
        CHECK(gains.size() == 1 && gains[0].x == 1 && gains[0].y == 7 && gains[0].shown[6] == 1);
    }
    // DESTROY_GEM rispetta gli indicatori impostati dagli script: con i tiri spenti il dado di probabilità non si usa.
    {
        cDice dice(0), grid_dice(1), chance(2), untouched(2);
        ScriptHost scripts(dice);
        CHECK(scripts.Load("TEST", R"(
            TEST = {CastSpell = function()
              SET_EXTRATURN_CHANCE_ENABLED(0)
              SET_WILDCARD_CHANCE_ENABLED(0)
              DESTROY_GEM(1, 1)
            end}
        )"));
        Combatant hero, monster;
        monster.index = 1;
        hero.life = monster.life = 10;
        cGridManager grid;
        grid.set(0, 1, Gem::Star);
        Battle battle{&grid, &grid_dice, &chance, {&hero, &monster}};
        scripts.SetBattle(&battle);
        int shown = 0;
        scripts.SetGemRewarded([&](int x, int y, const std::array<int, 7>& gain) { shown += x == 0 && y == 1 ? gain[6] : 0; });
        scripts.CastSpell("TEST", hero, monster, {});
        CHECK(scripts.errors().empty() && hero.xp > 0 && shown == hero.xp);
        CHECK(chance.Next() == untouched.Next());
    }
    // GET_ITEM e SET_ITEM (0x001bf370, 0x001c1890), usate da SDUP per copiare un oggetto del nemico.
    {
        cDice dice(0);
        ScriptHost scripts(dice);
        CHECK(scripts.Load("TEST", R"(
            local function CastSpell(c)
              local e = GET_ENEMY(c, 0)
              if GET_ITEM(e, 2) ~= GET_ITEM(c, 2) and GET_ITEM(c, 2) == "" then
                SET_ITEM(c, 2, GET_ITEM(e, 2))
              end
            end
            TEST = {CastSpell = CastSpell}
            IAXE = {OnGiveDamage = function(damage) return damage + 3 end}
        )"));
        Combatant hero, monster;
        monster.index = 1;
        hero.life = monster.life = 10;
        hero.items[2] = "IAXE";
        hero.item_hooks[2] = scripts.Hooks("IAXE");
        Battle battle{nullptr, &dice, &dice, {&hero, &monster}};
        scripts.SetBattle(&battle);
        scripts.CastSpell("TEST", monster, hero, {});
        CHECK(monster.items[2] == "IAXE" && RunHooks(HookKind::GiveDamage, 1, 0, monster, hero) == 4);
        CHECK(scripts.errors().empty());
    }
    // Premi di vittoria (0x00159ca0, 0x00159618, 0x001596a8).
    {
        CHECK(ScaleRewardByLevel(50, 12, 10) == 50 && ScaleRewardByLevel(50, 15, 10) == 35);
        CHECK(ScaleRewardByLevel(50, 21, 10) == 5 && ScaleRewardByLevel(50, 60, 10) == 5);
        CHECK(ScaleRewardByDifficulty(50, 0) == 37 && ScaleRewardByDifficulty(50, 1) == 50);
        CHECK(ScaleRewardByDifficulty(50, 2) == 62);
        cDice dice(0);
        Combatant hero, monster;
        hero.level = monster.level = 30;
        hero.skills[5] = 12;  // curva dei bonus: 49%
        monster.min_gold = monster.max_gold = 40;
        monster.min_xp = monster.max_xp = 60;
        const Reward won = GiveVictoryReward(hero, monster, true, 1, 0, dice);
        CHECK(won.gold == 40 && won.xp == 60 && won.bonus_gold == 19 && won.bonus_xp == 29);
        CHECK(hero.gold == 59 && hero.xp == 89);
        const Reward lost = GiveVictoryReward(hero, monster, false, 1, 0, dice);
        CHECK(lost.gold == 0 && lost.bonus_xp == 0 && hero.gold == 59 && hero.xp == 89);
        CHECK(GiveVictoryReward(hero, monster, true, 1, 2, dice).gold == 44);
        // Valori della vittoria osservata in gioco (2026-12-07).
        monster.min_gold = monster.max_gold = 27;
        monster.min_xp = monster.max_xp = 38;
        const Reward seen = GiveVictoryReward(hero, monster, true, 1, 0, dice);
        CHECK(seen.bonus_gold == 13 && seen.bonus_xp == 18);
    }
    // Ciclo di battaglia senza dati di gioco: due combattenti senza incantesimi giocano finché uno muore.
    {
        cDice dice(0);
        ScriptHost scripts(dice);
        SpellTable spells;
        Combatant hero, monster;
        hero.is_character = true;
        monster.index = 1;
        for (Combatant* c : {&hero, &monster}) {
            c->life = c->max_life = 30;
            c->max_mana = {30, 30, 30, 30};
        }
        BattleLoop loop(scripts, spells, hero, monster, 7);
        loop.Start();
        CHECK(!loop.Over() && loop.grid().HasLegalMove() && loop.grid().FindMatches().empty());
        CHECK(!loop.Play(Action{-1, 1, 1, 3, 1}));  // celle non adiacenti
        CHECK(!loop.Play(Action{0}));               // nessun incantesimo
        const Combatant& slow = loop.Current() == 0 ? hero : monster;
        loop.Pass();
        CHECK(slow.life == 25);  // 0x00110060: il tempo scaduto costa 5 punti vita
        int moves = 0;
        while (!loop.Over() && moves < 500) {
            CHECK(loop.Play(loop.Suggest()));
            ++moves;
        }
        CHECK(loop.Over() && (hero.life == 0) != (monster.life == 0) && scripts.errors().empty());
    }
    // Funzioni usate da compagni e incantesimi (0x001be448, 0x001c0aa8, 0x001c1350, 0x001be630).
    {
        cDice dice(0);
        ScriptHost scripts(dice);
        CHECK(scripts.Load("TEST", R"(
            local function CastSpell(c)
              local e = GET_ENEMY(c, 0)
              if CHECK_TYPE(e, "Undead") == 1 and CHECK_TYPE(c, "Undead") == 0 then
                SUBTRACT_LIFE(e, GET_INPUT_DATA(0), c)
              end
              local gem = GET_GEM(nothing, nothing)
              DELETE_GEM(1, 1)
              HANDLE_SPELL_COST(c)
            end
            local function Free(c) end
            TEST = {CastSpell = CastSpell}
            FREE = {CastSpell = Free}
        )"));
        Combatant hero, monster;
        hero.is_character = true;
        monster.index = 1;
        monster.life = 20;
        monster.types = {"Undead"};
        hero.mana = {5, 5, 5, 5};
        cGridManager grid;
        grid.set(0, 1, Gem::Fire);
        Battle battle{&grid, &dice, &dice, {&hero, &monster}};
        scripts.SetBattle(&battle);
        scripts.SetInputData(0, 7);
        CHECK(scripts.CastSpell("TEST", hero, monster, {2, 9, 0, 1}));
        CHECK(monster.life == 13 && hero.mana == (std::array<int, 4>{3, 0, 5, 4}));
        CHECK(grid.at(0, 1) == Gem::Empty && scripts.errors().empty());
        CHECK(!scripts.CastSpell("FREE", hero, monster, {1, 0, 0, 0}) && hero.mana[0] == 3);
    }
    // Eroe (0x00189228, 0x00166268): cavaliere di livello 30 su un lupo di livello 4, valori letti in gioco.
    {
        HeroState state;
        state.level = 30;
        state.skills = {11, 10, 10, 9, 19, 12, 18};
        state.base_life = 50;
        state.mount_level = 4;
        const MountData wolf{1, 3, 1, 3, "SHWL"};
        CHECK(MountBonus(wolf, 4) == 2 && MountBonus(wolf, 2) == 1);
        Combatant hero = MakeHero(state, &wolf);
        StartBattleStats(hero, state.base_life, 2);
        CHECK(hero.is_character && hero.max_life == 137 && hero.life == 137);
        CHECK(hero.max_mana == (std::array<int, 4>{31, 30, 30, 31}));
        CHECK(hero.mana == (std::array<int, 4>{3, 3, 3, 3}));
        CHECK(hero.spell_resistance == (std::array<int, 4>{0, 0, 0, 0}));
    }
    // Mostro dai dati (0x0019af28, 0x00186ca8, 0x001a5230): i valori sono quelli di MSCO al livello 30.
    {
        MonsterData data;
        data.base_level = 7;
        data.level_to = 30;
        data.life = 60;
        data.life_add = 3.0f;
        data.skills = {7, 6, 1, 0, 10, 4, 0};
        data.skill_add = {0.2f, 0.2f, 0.2f, 0.2f, 0.5f, 0.2f, 0.2f};
        Combatant monster = MakeMonster(data, 40);  // oltre level_to: si ferma a 30
        CHECK(monster.level == 30 && monster.skills == (std::array<int, 7>{11, 10, 5, 4, 21, 8, 4}));
        StartBattleStats(monster, monster.max_life);
        CHECK(monster.max_life == 135 && monster.life == 135);
        CHECK(monster.max_mana == (std::array<int, 4>{31, 30, 28, 27}));
        CHECK(monster.mana == (std::array<int, 4>{3, 3, 2, 1}));
        CHECK(MakeMonster(data, 3).level == 7 && MakeMonster(data, 40, true).level == 40);
        CHECK(StartingMana(4) == 1 && StartingMana(30) == 5 && StartingMana(50) == 7);
    }
    // File .xml binari e testi (0x001f2dd0, 0x002a8958, 0x0021b4c8): un file costruito qui, con la chiave ripetuta.
    {
        static const char16_t raw[] = u"TextLibrary\0Text\0tag\0[A]\0Citt\u00e0 %d%%\0secondo";
        const std::u16string strings(raw, sizeof raw / sizeof raw[0]);  // compreso lo zero finale
        const auto at = [&](const std::u16string& s) { return static_cast<std::uint32_t>(strings.find(s + u'\0') * 2); };
        std::vector<std::uint32_t> nodes;
        const auto element = [&](std::uint32_t name, std::initializer_list<std::uint32_t> kinds) {
            nodes.insert(nodes.end(), {name, static_cast<std::uint32_t>(kinds.size()), 0, 0, 0, 0});
            for (const std::uint32_t kind : kinds) nodes.insert(nodes.end(), {kind, 0});
        };
        element(0, {2});  // documento
        element(at(u"TextLibrary"), {2, 2});
        for (const char16_t* value : {u"Citt\u00e0 %d%%", u"secondo"}) {
            element(at(u"Text"), {1, 3});
            nodes.insert(nodes.end(), {at(u"tag"), at(u"[A]"), at(value)});
        }
        const std::uint32_t node_bytes = static_cast<std::uint32_t>(nodes.size() * 4);
        const std::uint32_t size = node_bytes + static_cast<std::uint32_t>(strings.size() * 2);
        std::ofstream file("test_texts.xml", std::ios::binary);
        for (const std::uint32_t word : {node_bytes, size}) file.write(reinterpret_cast<const char*>(&word), 4);
        file.write(reinterpret_cast<const char*>(nodes.data()), node_bytes);
        file.write(reinterpret_cast<const char*>(strings.data()), strings.size() * 2);
        file.close();
        TextLibrary texts;
        CHECK(texts.Load("test_texts.xml") && texts.size() == 1);
        CHECK(texts.Get("[A]") == "Citt\xC3\xA0 %d%%");  // vale la prima voce
        CHECK(texts.Get("[B]") == "[B]");
        CHECK(texts.FormatInt("[A]", 7) == "Citt\xC3\xA0 7%");
        cDice dice(0);
        ScriptHost host(dice);
        host.SetTexts(&texts);
        CHECK(host.Load("text", "assert(GET_TEXT_FORMAT_INT('[A]', 3.9) == GET_TEXT_FORMAT_INT('[A]', 3)) "
                                "assert(GET_TEXT('[B]') == '[B]') assert(GET_TEXT('[A]') ~= '[A]')"));
        CHECK(host.errors().empty());
        texts.Unload("test_texts.xml");
        CHECK(texts.size() == 0);
        std::remove("test_texts.xml");
    }
    // Intelligenza del mostro (0x0015c368, 0x0015e920, 0x0015e018).
    {
        // Costi di SHID (5, 0, 3, 5): +2 a terra e acqua, +1 all'aria; a difficoltà 2 il disturbo non si applica.
        cDice dice(1);
        CHECK(InitAiWeights({{{5, 0, 3, 5}}}, 2, dice) == (AiWeights{4, 2, 3, 4, 10, 1, 1, 20, 20, 20}));
        LineMatch line;
        line.length = 4;
        line.totals[0] = 4;
        const AiWeights weights{2, 2, 2, 2, 10, 1, 1, 20, 20, 20};
        CHECK(ScoreLine(line, 3, weights, 2, {}, dice) == 3 + 12 + 8 + 30);
        // Griglia senza linee né scambi utili tranne uno: terra in (0,1), (1,1) e (2,2).
        cGridManager grid;
        for (int x = 0; x < 8; ++x) {
            for (int y = 0; y < cGridManager::kRows; ++y) grid.set(x, y, static_cast<Gem>((x + 2 * y) % 4 + 1));
        }
        grid.set(0, 1, Gem{1});
        grid.set(1, 1, Gem{1});
        grid.set(2, 1, Gem{2});
        grid.set(2, 2, Gem{1});
        const BestMove best = EvaluateBoard(grid, weights, 2, {}, dice);
        CHECK(best.found && best.score >= 1 + 9 + 3 * 2);
    }
    using enum Gem;

    CHECK(Compatible(Fire, Fire) && Compatible(Skull, RedSkull) && Compatible(WildcardX2, Water));
    CHECK(!Compatible(Empty, Empty) && !Compatible(WildcardX2, Gold) && !Compatible(Fire, Water));
    CHECK(!Compatible(WildcardX2, Skull));

    auto match = Row({Gold, Gold, Gold, Fire}).MatchLine(0, 1, true);
    CHECK(match && match->length == 3 && match->totals[5] == 3 && match->multiplier == 1);
    CHECK(!Row({Gold, Gold, Gold}).MatchLine(1, 1, true));  // già contata dalla cella precedente
    CHECK(!Row({Gold, Gold, Fire}).MatchLine(0, 1, true));

    match = Row({Skull, RedSkull, Skull}).MatchLine(0, 1, true);
    CHECK(match && match->totals[4] == 7 && match->totals[7] == 1 && match->red_skulls.size() == 1);

    // Jolly: riferimento alla prima gemma di mana, moltiplicatori in prodotto.
    match = Row({WildcardX2, WildcardX3, Air, Air}).MatchLine(0, 1, true);
    CHECK(match && match->length == 4 && match->multiplier == 6 && match->totals[2] == 12);
    CHECK(!Row({WildcardX2, Gold, Gold}).MatchLine(0, 1, true));
    CHECK(!Row({WildcardX2, WildcardX2, WildcardX2}).MatchLine(0, 1, true));
    match = Row({Fire, WildcardX2, Fire}).MatchLine(0, 1, true, 10.0f);
    CHECK(match && match->multiplier == 3 && match->totals[1] == 6);  // 2.2 arrotondato in su

    cGridManager column;
    for (int y = 0; y < cGridManager::kRows; ++y) column.set(7, y, Water);
    match = column.MatchLine(7, 0, false);
    CHECK(match && match->length == 8 && match->totals[3] == 8);  // al massimo 8

    // Valore noto di MT19937: la 10000ª uscita con seme 5489 è 4123659995.
    cDice dice(5489);
    for (int i = 1; i < 10000; ++i) dice.Next();
    CHECK(dice.Next() == (4123659995u & 0xFFFFu));
    CHECK(cDice::Face(0, 100) == 1 && cDice::Face(0xFFFF, 100) == 100 && cDice::Face(0x8000, 100) == 51);

    cDice random(1);
    for (int seed = 0; seed < 200; ++seed) {
        const auto gems = MakeInitialGems(random);
        for (int a = 0; a < 8; ++a) {
            for (int i = 0; i < 8; ++i) {
                const Gem gem = gems[a * 8 + i];
                CHECK(gem != Empty && !IsWildcard(gem));
                if (i < 6) CHECK(!(Compatible(gem, gems[a * 8 + i + 1]) && Compatible(gem, gems[a * 8 + i + 2])));
                if (a < 6) CHECK(!(Compatible(gem, gems[a * 8 + i + 8]) && Compatible(gem, gems[a * 8 + i + 16])));
            }
        }
    }
    for (int i = 0; i < 1000; ++i) {
        CHECK(IsWildcard(RandomWildcard(random)));
        CHECK(RandomIncomingGem(random, true) != Empty);
    }
    // Parte 2. Tabellone senza linee: colori alternati a scacchi di due colonne.
    cGridManager board;
    for (int x = 0; x < 8; ++x) {
        for (int y = 1; y < 9; ++y) board.set(x, y, static_cast<Gem>(1 + (x + 2 * (y % 2)) % 4));
    }
    CHECK(board.FindMatches().empty() && !board.HasLegalMove());

    // La coda riempie il tabellone vuoto: la posizione i finisce nella riga i+1.
    cGridManager empty;
    auto queue = MakeInitialGems(random);
    const auto original = queue;
    empty.Settle(queue);
    for (int x = 0; x < 8; ++x) {
        CHECK(empty.at(x, 0) == Empty);
        for (int i = 0; i < 8; ++i) CHECK(empty.at(x, i + 1) == original[x * 8 + i]);
    }
    CHECK(empty.FindMatches().empty());

    // Scambio che crea una linea di quattro: lecito, turno extra, poi caduta.
    cGridManager play = board;
    for (int x : {0, 1, 3}) play.set(x, 8, Gold);
    play.set(2, 7, Gold);
    CHECK(play.IsLegalMove(2, 7, 2, 8) && play.HasLegalMove() && !play.IsLegalMove(5, 1, 6, 1));
    play.Swap(2, 7, 2, 8);
    auto found = play.FindMatches();
    CHECK(found.size() == 1 && found[0].line.length == 4 && found[0].y == 8);
    const Gem above = play.at(0, 7);
    CHECK(play.RemoveMatches(found, random));
    IncomingGems stars{};
    stars.fill(Star);
    play.Settle(stars);
    CHECK(play.at(0, 8) == above && play.at(0, 1) == Star);

    // Linea di cinque: resta un jolly nella terza cella.
    cGridManager five = board;
    for (int x = 0; x < 5; ++x) five.set(x, 8, Gold);
    CHECK(five.RemoveMatches(five.FindMatches(), random));
    CHECK(IsWildcard(five.at(2, 8)) && five.at(0, 8) == Empty && five.at(4, 8) == Empty);

    // Teschio rosso abbinato: esplode il 3x3, e un teschio rosso colpito esplode a sua volta.
    cGridManager blast = board;
    blast.set(0, 5, Skull);
    blast.set(1, 5, RedSkull);
    blast.set(2, 5, Skull);
    blast.set(2, 4, RedSkull);
    blast.RemoveMatches(blast.FindMatches(), random);
    for (int x = 0; x < 3; ++x) CHECK(blast.at(x, 4) == Empty && blast.at(x, 6) == Empty);
    CHECK(blast.at(3, 3) == Empty && blast.at(1, 3) == Empty);
    CHECK(blast.at(4, 4) != Empty && blast.at(0, 3) != Empty);

    // Parte 3: curve, premi senza abilità e con abilità.
    CHECK(ChanceCurve(4) == 12.0f && ChanceCurve(9) == 22.0f && ChanceCurve(24) == 37.0f);
    CHECK(BonusCurve(0) == 0.0f && BonusCurve(9) == 40.0f && BonusCurve(25) == 76.0f);
    Combatant hero, foe;
    hero.max_mana = {10, 10, 10, 10};
    hero.mana[1] = 9;
    foe.life = 5;
    auto reward = Row({Fire, Fire, Fire}).MatchLine(0, 1, true);
    auto outcome = ApplyLineRewards(*reward, hero, foe, random);
    CHECK(hero.mana[1] == 10 && !outcome.extra_turn && outcome.wildcards == 0);
    hero.skills[4] = 2;  // +10%: 7 teschi diventano 8
    reward = Row({Skull, RedSkull, Skull}).MatchLine(0, 1, true);
    ApplyLineRewards(*reward, hero, foe, random);
    CHECK(foe.life == 0);
    ApplyExplodedGem(Gold, hero, foe);
    ApplyExplodedGem(WildcardX2, hero, foe);
    CHECK(hero.gold == 1 && hero.xp == 0);

    // Script: danno -> modificatore dell'attaccante -> del bersaglio, con effetti collaterali.
    Combatant attacker, target;
    attacker.max_mana = {10, 10, 10, 10};
    target.life = 20;
    attacker.hooks.push_back({HookKind::GiveDamage, [](int damage, int, Combatant& owner, Combatant&) {
                                  if (damage >= 5) GiveMana(owner, 1, 2);
                                  return damage + 1;
                              }});
    attacker.hooks.push_back({HookKind::ReceiveMana, [](int value, int, Combatant& owner, Combatant&) {
                                  GiveMana(owner, 0, 1);  // lo stesso tipo non rientra nei gestori
                                  return value * 2;
                              }});
    target.hooks.push_back({HookKind::ReceiveDamage, [](int damage, int, Combatant&, Combatant&) { return damage / 2; }});
    DealDamage(attacker, target, 7);
    CHECK(target.life == 16 && attacker.mana[1] == 4 && attacker.mana[0] == 1);
    attacker.hooks.push_back({HookKind::QuerySkill, [](int value, int, Combatant&, Combatant&) { return value + 2000; }});
    CHECK(Skill(attacker, 0) == 999);

    // Lua: script di prova (non del gioco) con la stessa forma degli oggetti.
    ScriptHost host(random);
    CHECK(host.Load("TEST", "local function OnGiveDamage(damage, sourceIdx, targetIdx)\n"
                            "  if 5 <= damage then ADD_MANA_FIRE(sourceIdx, 2) NOTIFY_OF_ACTIVATED_ITEM() end\n"
                            "  return damage / 2 + targetIdx\n"
                            "end\n"
                            "local function OnReceiveGold(value) MISSING_FUNCTION() end\n"
                            "TEST = {OnGiveDamage = OnGiveDamage, OnReceiveGold = OnReceiveGold}\n"));
    Combatant caster, victim;
    victim.index = 1;
    victim.life = 20;
    caster.max_mana = {10, 10, 10, 10};
    caster.hooks = host.Hooks("TEST");
    CHECK(caster.hooks.size() == 2);
    DealDamage(caster, victim, 7);
    CHECK(caster.mana[1] == 2 && victim.life == 16);  // 7 / 2 + 1, troncato a 4
    CHECK(host.errors().empty());
    CHECK(RunHooks(HookKind::ReceiveGold, 5, 0, caster, victim) == 5 && host.errors().size() == 1);

    // Lo script di battaglia se ne va con il suo ScriptHost: la battaglia dopo non deve richiamarlo.
    {
        Combatant owner, other;
        owner.life = 10, owner.max_life = 50, other.index = 1;
        {
            cDice sync(1);
            ScriptHost lesson(sync);
            CHECK(lesson.Load("LESSON", "LESSON = {Start = function(idx) ADD_LIFE(idx, 5) end}"));
            BattleScript script;
            script.table = "LESSON", script.start_battle = "Start";
            lesson.SetBattleScript(script);
            RunHooks(HookKind::StartBattle, 0, 0, owner, other);
            CHECK(owner.life == 15);
        }
        RunHooks(HookKind::StartBattle, 0, 0, owner, other);
        CHECK(owner.life == 15);
    }

    // Funzioni di battaglia chiamate dagli script.
    cGridManager arena = board;
    arena.set(0, 8, RedSkull);
    cDice grid_dice(2), chance_dice(3);
    caster.max_life = 30;
    caster.life = 10;
    Battle battle{&arena, &grid_dice, &chance_dice, {&caster, &victim}};
    ScriptHost api(random);
    api.SetBattle(&battle);
    CHECK(api.Load("API", "ADD_LIFE(0, 50) ADD_MAX_LIFE(0, 5) SUBTRACT_LIFE(1, 3, 0) ADD_GOLD(0, 100000)\n"
                          "SET_MANA_EARTH(0, 99) MISS_TURNS(1, 2) EXTRA_TURN(1, 0) PLAY_SOUND('x')\n"
                          "SET_GEM(3, 4, GET_RANDOM_SYNC(7, 7)) assert(GET_GEM(3, 4) == 7)\n"
                          "DESTROY_GEM(1, 8)\n"
                          "API = {}\n"));
    CHECK(api.errors().empty());
    CHECK(caster.life == 30 && caster.max_life == 35 && caster.gold == 99999 && caster.mana[0] >= 10);
    CHECK(arena.at(2, 4) == Gold && arena.at(0, 8) == Empty && arena.at(1, 7) == Empty);
    // 16 - 3, poi il teschio rosso: 5 danni ridotti a 3 dal modificatore dell'attaccante.
    CHECK(victim.life == 10 && battle.extra_turn && battle.missed_turns[1] == 2);

    // Effetti di stato: copie, scadenza, OnStartTurn.
    Combatant sick, healthy;
    healthy.index = 1;
    sick.life = 50;
    ScriptHost effects(random);
    CHECK(effects.Load("VEN", "local function OnStartTurn(idx, turn) SUBTRACT_LIFE(idx, 2, idx) end\n"
                              "Ven = {OnStartTurn = OnStartTurn}\n"));
    effects.DefineEffect("EVEN", {"Ven", 3, 2});
    CHECK(effects.AddEffect(sick, "EVEN") && !effects.AddEffect(sick, "NONE"));
    StartTurn(sick, healthy, 1);
    CHECK(sick.life == 48 && sick.effects[0].duration == 2);
    effects.AddEffect(sick, "EVEN");
    effects.AddEffect(sick, "EVEN");  // già due copie: si rinnova la più breve
    CHECK(sick.effects.size() == 2 && sick.effects[0].duration == 3 && sick.effects[1].duration == 3);
    for (int turn = 2; turn < 5; ++turn) StartTurn(sick, healthy, turn);
    CHECK(sick.effects.empty() && sick.life == 40);  // l'effetto scade prima di agire
    AddStatusEffect(sick, {"EHID", 0, {}}, 1);
    StartTurn(sick, healthy, 5);
    CHECK(sick.effects.size() == 1);  // permanente
    CHECK(effects.Load("T", "assert(HAS_STATUS_EFFECT(0, 'EHID') == false) T = {}") == false);  // fuori battaglia

    Battle ward{nullptr, nullptr, nullptr, {&sick, &healthy}};
    effects.SetBattle(&ward);
    sick.id = "NSIC";
    CHECK(effects.Load("T2", "assert(HAS_STATUS_EFFECT(0, 'EHID')) assert(GET_STATUS_EFFECT_INDEX(0, 'EPOI') == -1)\n"
                             "SET_STATUS_EFFECT_DURATION(0, GET_STATUS_EFFECT_INDEX(0, 'EHID'), 4)\n"
                             "ADD_TEMP_RESISTANCE(0, 1, 10) assert(GET_CHARACTER_ID(0) == 'NSIC')\n"));
    CHECK(sick.effects[0].duration == 4 && Resistance(sick, 1) == 10);

    // Abilità temporanee: massimo del mana e vita seguono Terra e Morale.
    CHECK(BaseMaxMana(11) == 31 && BaseMaxMana(10) == 30 && BaseMaxMana(4) == 27);
    sick.skills = {5, 0, 0, 0, 0, 0, 4};
    sick.max_mana = {30, 25, 25, 25};  // 28 di base più 2
    sick.max_life = 60;
    AddTempSkill(sick, 0, 4);
    CHECK(Skill(sick, 0) == 9 && sick.max_mana[0] == 32);
    AddTempSkill(sick, 6, 5);
    CHECK(sick.max_life == 67 && sick.life == 47);

    CHECK(effects.Load("T3", "SET_WILDCARD_CHANCE_ENABLED(0) SET_EXTRATURN_CHANCE_ENABLED(0)"));
    CHECK(effects.Load("T4", "ADD_STATUS_EFFECT_AND_DURATION(1, 'EVEN', 9.7)"));
    CHECK(healthy.effects.size() == 1 && healthy.effects[0].duration == 9);
    // IS_GAME_OVER restituisce un booleano ([Letta] 0x001c0ec8): `not IS_GAME_OVER()` vale vero a partita in corso.
    CHECK(effects.Load("T5", "assert(IS_GAME_OVER() == false and not IS_GAME_OVER()) T5 = {}"));
    // Come Favored: un tiro per punto di esperienza, cura se <= 50; con i tiri 77, 78, 38 cura 1.
    CHECK(effects.Load("FAV", R"lua(
local function OnReceiveXP(value, idx)
  if not IS_GAME_OVER() then
    local heal = 0
    for i = 1, value do
      if PERCENTILE_CHANCE_SYNC() <= 50 then heal = heal + 1 end
    end
    if 0 < heal then ADD_LIFE(idx, heal) end
  end
  return value
end
Fav = {OnReceiveXP = OnReceiveXP}
)lua"));
    Combatant favored;
    favored.life = 100;
    favored.max_life = 137;
    favored.effects.push_back({"EFAV", 5, effects.Hooks("Fav")});
    random.Force({49909, 50637, 24884});
    CHECK(RunHooks(HookKind::ReceiveXp, 3, 0, favored, healthy) == 3 && favored.life == 101);
    // Quinta risoluzione consecutiva: 100 XP all'eroe, non al mostro; passano da OnReceiveXP.
    Combatant hero_bonus, monster_bonus;
    hero_bonus.is_character = true;
    ApplyConsecutiveBonus(hero_bonus, monster_bonus);
    ApplyConsecutiveBonus(monster_bonus, hero_bonus);
    CHECK(hero_bonus.xp == 100 && monster_bonus.xp == 0);
    hero_bonus.xp = 99950;
    ApplyConsecutiveBonus(hero_bonus, monster_bonus);
    CHECK(hero_bonus.xp == 99999);
    // Dado di probabilità: un teschio rosso (voce 7) aggiunge due tiri (turno extra e jolly) con soglia 0.
    {
        LineMatch skulls, with_red;
        skulls.length = with_red.length = 3;
        skulls.totals[4] = 3;
        with_red.totals[4] = 7;
        with_red.totals[7] = 1;
        cDice plain(11), red(11), reference(11);
        Combatant a, b;
        b.index = 1;
        a.skills = {10, 10, 10, 10, 10, 10, 10};
        b.skills = a.skills;
        ApplyLineRewards(skulls, a, b, plain);
        ApplyLineRewards(with_red, a, b, red);
        for (int i = 0; i < 2; ++i) reference.Roll(1, 100);
        CHECK(plain.Next() == reference.Next());
        cDice reference_red(11);
        for (int i = 0; i < 4; ++i) reference_red.Roll(1, 100);
        CHECK(red.Next() == reference_red.Next());
    }
    // Linee sovrapposte: la seconda svuota le sue celle e cancella il jolly casuale della prima.
    {
        cGridManager board;
        for (int x = 0; x < 8; ++x) board.set(x, 1, Gem::Skull);
        Match first, second;
        first.x = 3; first.y = 1; first.horizontal = true; first.line.length = 4;
        second.x = 5; second.y = 1; second.horizontal = true; second.line.length = 3;
        board.ClearMatchCells(first);
        cDice any(5);
        CHECK(board.PlaceChanceWildcard(first, any) && IsWildcard(board.at(5, 1)));  // cella lunghezza/2
        board.ClearMatchCells(second);
        CHECK(board.at(5, 1) == Gem::Empty && board.at(3, 1) == Gem::Empty);
    }
    // Turni (0x00184098): ordine, turno extra, turni da saltare, morti e fine partita.
    {
        std::array<Combatant, 3> c;
        for (int i = 0; i < 3; ++i) c[i].index = i, c[i].life = 10;
        c[1].skills[5] = 7;  // iniziativa più alta: inizia il giocatore 1
        std::vector<Participant> players(3);
        for (int i = 0; i < 3; ++i) players[i].combatant = &c[i], players[i].team = i == 2 ? 1 : 0;
        TurnOrder turns;
        turns.Begin(players);
        CHECK(turns.order == (std::vector<int>{1, 2, 0}) && turns.Current() == 1);
        std::vector<int> started;
        const auto start = [&](int who, int) { started.push_back(who); };
        turns.EndTurn(players, start);
        CHECK(turns.Current() == 2 && started == std::vector<int>{2});
        turns.extra_turn = true;  // il turno extra non richiama l'inizio del turno
        turns.EndTurn(players, start);
        CHECK(turns.Current() == 2 && !turns.extra_turn && started.size() == 1);
        turns.missed[0] = 2;  // chi salta due turni viene scavalcato e perde un turno ogni volta
        turns.EndTurn(players, start);
        CHECK(turns.Current() == 1 && turns.missed[0] == 1 && turns.round == 2);
        c[2].life = 0;  // muore l'unico avversario del giocatore 1 e 0: restano 0 e 1, stessa squadra
        turns.EndTurn(players, start);
        CHECK(turns.game_over && !players[2].alive);
    }
    // Fine della risoluzione (0x001aa6f8), anche dopo uno scambio illecito: il turno passa all'avversario.
    {
        std::array<Combatant, 2> c;
        for (int i = 0; i < 2; ++i) c[i].index = i, c[i].life = 10;
        c[0].skills[5] = 9;  // inizia l'eroe
        std::vector<Participant> players(2);
        for (int i = 0; i < 2; ++i) players[i].combatant = &c[i], players[i].team = i;
        players[0].flag10 = players[0].flag11 = true;
        TurnOrder turns;
        turns.Begin(players);
        std::vector<int> started;
        const auto start = [&](int who, int) { started.push_back(who); };
        CHECK(turns.Current() == 0 && started.empty());
        auto end = FinishResolution(turns, players, start, 0, true);
        CHECK(end.turn_ended && end.state == BoardState::AiMove && turns.Current() == 1 && started == std::vector<int>{1});
        end = FinishResolution(turns, players, start, 0, true);
        CHECK(end.state == BoardState::PlayerInput && turns.Current() == 0);
        turns.extra_turn = true;  // turno extra: resta all'eroe
        end = FinishResolution(turns, players, start, 0, true);
        CHECK(end.state == BoardState::PlayerInput && turns.Current() == 0 && !turns.extra_turn);
        players[0].flag11 = false;
        end = FinishResolution(turns, players, start, 0, true);  // passa al mostro
        end = FinishResolution(turns, players, start, 0, true);  // e torna all'eroe
        CHECK(end.state == BoardState::PlayerInputIdle);
        end = FinishResolution(turns, players, start, 0, true, false);  // tutorial: l'eroe passa e il mostro non muove
        CHECK(end.state == BoardState::Resolve && turns.Current() == 1);
        const int before = turns.Current();
        end = FinishResolution(turns, players, start, 0, false);  // nessuna mossa: rimescola, il turno non passa
        CHECK(!end.turn_ended && end.state == BoardState::Refill && turns.Current() == before);
        end = FinishResolution(turns, players, start, 2, false);  // modalità 2: controlla la fine partita
        CHECK(!end.turn_ended && end.state == BoardState::Resolve && !turns.game_over);
    }
    // Incantesimi (0x0015ebb8, 0x0015ee90, 0x001135d8, 0x001658f8, 0x001a0850, 0x00164318).
    {
        const auto raw_for = [](int face) {  // un valore grezzo che dà la faccia voluta su 100
            for (std::uint32_t raw = 0; raw < 0x10000; ++raw) {
                if (cDice::Face(raw, 100) == face) return raw;
            }
            return 0u;
        };
        Spell fire{"SFBA", {0, 9, 6, 0}, SpellInput::Grid, 1};
        Spell water{"STHR", {0, 6, 0, 6}, SpellInput::Grid, 0};
        CHECK(SurchargedCost(fire.cost) == (std::array<int, 4>{0, 13, 9, 0}));
        // SpellCost (0x001a0948, 0x00113a28): maggiorato solo per chi ha il controllo e non ha appreso l'incantesimo.
        {
            Combatant hero, monster;
            hero.is_character = true;
            hero.learned_spells = {"STHR"};
            CHECK(SpellCost(hero, fire) == (std::array<int, 4>{0, 13, 9, 0}));   // SFBA non appreso
            CHECK(SpellCost(hero, water) == water.cost);                         // STHR appreso: costo del record
            CHECK(SpellCost(monster, fire) == fire.cost);                        // senza controllo: mai maggiorato
            hero.learned_spells.push_back("SFBA");
            CHECK(SpellCost(hero, fire) == fire.cost);
        }
        Combatant mage, foe;
        mage.index = 0, foe.index = 1;
        mage.mana = {0, 9, 6, 0};
        mage.spells = {"SFBA", "STHR"};
        mage.spell_cooldown_base = {1, 0};
        mage.spell_cooldown = {0, 0};
        CHECK(CanCastSlot(mage, fire, 0, false) && !CanCastSlot(mage, fire, 0, true));
        mage.spells_allowed = false;  // blocco: nessun lancio, anche con i mana
        CHECK(!CanCastSlot(mage, fire, 0, false));
        mage.spells_allowed = true;
        mage.mana = {0, 8, 6, 0};
        CHECK(!CanCastSlot(mage, fire, 0, false));
        mage.mana = {0, 9, 6, 0};
        mage.spell_cooldown[0] = 1;
        CHECK(!CanCastSlot(mage, fire, 0, false));
        mage.spell_cooldown[0] = 0;
        // Resistenza: solo gli elementi con costo e resistenza positivi consumano un tiro.
        foe.spell_resistance = {50, 50, 0, 100};
        cDice dice(1);
        dice.Force({raw_for(70), raw_for(10)});  // fuoco 70 > 50 regge; acqua 10 <= 100 resiste
        CHECK(ResistedElement(foe, water, dice) == 4 && dice.Forced() == 0);
        dice.Force({raw_for(40)});
        CHECK(ResistedElement(foe, fire, dice) == 2 && dice.Forced() == 0);  // aria senza resistenza: nessun tiro
        // Lancio: lo script paga il costo; se non lo paga, lo paga il lancio. Tempo di attesa = base + 1.
        std::vector<Combatant*> enemies{&foe};
        int cast_hooks = 0, enemy_hooks = 0;
        mage.hooks.push_back({HookKind::CastSpell, [&](int v, int, Combatant&, Combatant&) { ++cast_hooks; return v; }});
        foe.hooks.push_back({HookKind::EnemyCastSpell, [&](int v, int, Combatant&, Combatant& c) {
                                 enemy_hooks += c.index == 0 ? 1 : 100;
                                 return v;
                             }});
        foe.spell_resistance = {};
        auto out = CastSlot(mage, foe, enemies, fire, 0, dice, [] { return false; });
        CHECK(!out.resisted && mage.mana == (std::array<int, 4>{0, 0, 0, 0}) && mage.spell_cooldown[0] == 2);
        CHECK(cast_hooks == 1 && enemy_hooks == 1);
        mage.mana = {0, 9, 6, 0};
        out = CastSlot(mage, foe, enemies, fire, 0, dice, [] { return true; });  // pagato dallo script: nessun doppio costo
        CHECK(out.paid_by_cast && mage.mana == (std::array<int, 4>{0, 9, 6, 0}));
        foe.spell_resistance = {0, 100, 0, 0};  // resiste: lo script non gira, il costo si paga comunque
        bool ran = false;
        dice.Force({raw_for(1)});
        out = CastSlot(mage, foe, enemies, fire, 0, dice, [&] { ran = true; return true; });
        CHECK(out.resisted && out.element == 2 && !ran && mage.mana == (std::array<int, 4>{0, 0, 0, 0}));
        // A inizio turno dell'avversario scende di uno il tempo di attesa di chi ha lanciato.
        mage.spell_cooldown = {2, 0};
        StartTurn(foe, mage, 1);  // inizia foe: scende il tempo di attesa di mage, che ha lanciato
        CHECK(foe.spell_cooldown.empty() && mage.spell_cooldown == (std::vector<int>{1, 0}));
        StartTurn(mage, foe, 2);  // inizia mage: scendono quelli di foe, non i suoi
        CHECK(mage.spell_cooldown == (std::vector<int>{1, 0}));
        foe.spell_cooldown = {3};
        StartTurn(mage, foe, 3);
        CHECK(foe.spell_cooldown == (std::vector<int>{2}));
        // Scelta del mostro: difficoltà 0 richiede un tiro >= 50, 1 un tiro >= 25, 2 nessun tiro.
        SpellTable table;
        table.Add(fire);
        table.Add(water);
        mage.mana = {0, 9, 6, 0};
        mage.spell_cooldown = {0, 0};
        const auto yes = [](const Spell&) { return true; };
        dice.Force({raw_for(49)});
        CHECK(ChooseMonsterSpell(mage, table, 0, dice, yes) == -1);  // 49 scarta SFBA; STHR non ha i mana
        dice.Force({raw_for(50)});
        CHECK(ChooseMonsterSpell(mage, table, 0, dice, yes) == 0);
        dice.Force({raw_for(24)});
        CHECK(ChooseMonsterSpell(mage, table, 1, dice, yes) == -1);
        dice.Force({});
        CHECK(ChooseMonsterSpell(mage, table, 2, dice, yes) == 0 && ChooseMonsterSpell(mage, table, 2, dice, [](const Spell&) { return false; }) == -1);
        mage.spell_cooldown[0] = 1;
        CHECK(ChooseMonsterSpell(mage, table, 2, dice, yes) == -1);
        mage.spell_cooldown[0] = 0;
        mage.spells_allowed = false;
        CHECK(ChooseMonsterSpell(mage, table, 2, dice, yes) == -1);
    }
    // Modalità 4 (0x001ab314): contatore di mosse, mossa illecita e funzione di ritorno.
    {
        TutorialMoves moves;
        moves.moves_left = 2;
        moves.callback = "T1_Done";
        std::string called;
        const auto call = [&](const std::string& name) { called = name; };
        CHECK(FinishTutorialResolution(moves, call) == BoardState::Resolve && moves.moves_left == 1 && called.empty());
        MarkIllegalSwap(moves);  // la mossa illecita non si conta
        CHECK(FinishTutorialResolution(moves, call) == BoardState::PlayerInput && moves.moves_left == 1 && !moves.illegal_move);
        CHECK(FinishTutorialResolution(moves, call) == BoardState::End && called == "T1_Done" && moves.moves_left == 0);
    }
    // TUTORIAL_GAME_SET_GEMS (0x001a92d8): tabella dei caratteri e righe 1..8.
    {
        using G = cGridManager;
        CHECK(G::GemFromTutorialChar('*') == Gem::Star && G::GemFromTutorialChar('2') == Gem::WildcardX2 &&
              G::GemFromTutorialChar('8') == Gem::WildcardX8 && G::GemFromTutorialChar('7') == Gem::WildcardX7);
        CHECK(G::GemFromTutorialChar('G') == Gem::Earth && G::GemFromTutorialChar('R') == Gem::Fire &&
              G::GemFromTutorialChar('Y') == Gem::Air && G::GemFromTutorialChar('B') == Gem::Water);
        CHECK(G::GemFromTutorialChar('O') == Gem::Gold && G::GemFromTutorialChar('S') == Gem::Skull &&
              G::GemFromTutorialChar('X') == Gem::RedSkull && G::GemFromTutorialChar('1') == Gem::Empty &&
              G::GemFromTutorialChar('g') == Gem::Empty && G::GemFromTutorialChar(' ') == Gem::Empty);
        cGridManager grid;
        grid.SetTutorialRow(0, "R**BO*RS");
        grid.SetTutorialRow(7, "GX2");  // più corta: il resto resta vuoto
        CHECK(grid.at(0, 1) == Gem::Fire && grid.at(1, 1) == Gem::Star && grid.at(7, 1) == Gem::Skull);
        CHECK(grid.at(0, 8) == Gem::Earth && grid.at(1, 8) == Gem::RedSkull && grid.at(2, 8) == Gem::WildcardX2 &&
              grid.at(3, 8) == Gem::Empty && grid.at(7, 8) == Gem::Empty);
    }
    // Rune: codice 'J' + base + modificatore + potere, tabella JXXX e dati calcolati (0x001beba8, 0x001bedd0).
    {
        RuneTable table;
        table.Add(RuneTable::Base{'0', 1});
        table.Add(RuneTable::Base{'2', 3});
        table.Add(RuneTable::Modifier{'0', 0, 1, 0, 1});
        table.Add(RuneTable::Modifier{'2', 1, 1, 0, 1.25f});
        table.Add(RuneTable::Modifier{'5', -1, 1, 0, 2.5f});
        table.Add(RuneTable::Modifier{'7', 3, 1, 0, 0.5f});
        table.Add(RuneTable::Power{'0', 2});
        table.Add(RuneTable::Power{'4', 8});
        CHECK(table.BaseData("J000") == 1 && table.BaseData("J200") == 3 && table.BaseData("J220") == 4);
        CHECK(table.BaseData("J225") == 4 && table.BaseData("J250") == 2 && table.BaseData("J270") == 6);
        CHECK(table.PowerData("J204") == 8 && table.PowerData("J224") == 10 && table.PowerData("J254") == 20 &&
              table.PowerData("J274") == 4);
        CHECK(table.BaseData("JZZZ") == 1);  // codice sconosciuto: primo record ([Letta] 0x0017f5e0)

        cDice sync(4);
        ScriptHost host(sync);
        host.runes() = table;
        CHECK(host.Load("JXXX",
                        "local function OnStartBattle(idx)\n"
                        "  if GET_CURRENT_RUNE_CODE(RUNE_POWER) == '4' then ADD_MAX_LIFE(idx, GET_CURRENT_RUNE_POWERDATA()) end\n"
                        "end\n"
                        "local function OnQuerySkill(value, idx, skill)\n"
                        "  if GET_CURRENT_RUNE_CODE(RUNE_BASE) == '2' and skill == 2 then value = value + GET_CURRENT_RUNE_BASEDATA() end\n"
                        "  return value\n"
                        "end\n"
                        "JXXX = {OnStartBattle = OnStartBattle, OnQuerySkill = OnQuerySkill}\n"));
        CHECK(host.Load("CONST", "RUNE_BASE = 0 RUNE_MODIFIER = 1 RUNE_POWER = 2\n"));
        Combatant wearer;
        wearer.max_life = 20;
        wearer.hooks = host.Hooks("J254");
        RunHooks(HookKind::StartBattle, 0, 0, wearer, wearer);
        CHECK(host.errors().empty() && wearer.max_life == 40);  // base 0 e potere '4' con modificatore Caos: 20 vita
        CHECK(Skill(wearer, 2) == 2);                           // base '2' (3) con modificatore '5' (-1) = 2
        wearer.hooks = host.Hooks("J274");
        wearer.max_life = 20;
        RunHooks(HookKind::StartBattle, 0, 0, wearer, wearer);
        CHECK(wearer.max_life == 24 && host.current_item().empty());
    }
    // Script globale di battaglia (QUEST_BATTLE_CUSTOM): gestori dopo gli oggetti e sorgente delle gemme.
    {
        cDice sync(6), grid(7);
        ScriptHost host(sync);
        CHECK(host.Load("QT", "calls = {}\n"
                              "QT = {Turn = function(idx, turn) table.insert(calls, 'T' .. idx .. ':' .. turn) end,\n"
                              "      Start = function(idx) table.insert(calls, 'S' .. idx) end,\n"
                              "      M4 = function(idx) table.insert(calls, 'M' .. idx) end,\n"
                              "      Gem = function(initial) if initial == 1 then return 5 end return -1 end}\n"));
        Combatant owner, other;
        owner.index = 3;
        other.index = 4;
        std::vector<int> order;
        owner.hooks.push_back({HookKind::StartTurn, [&](int value, int, Combatant&, Combatant&) {
                                   order.push_back(1);
                                   return value;
                               }});
        BattleScript script;
        script.table = "QT";
        script.start_turn = "Turn";
        script.start_battle = "Start";
        script.match4 = "M4";
        script.gem = "Gem";
        host.SetBattleScript(script);
        RunHooks(HookKind::StartTurn, 7, 0, owner, other);
        RunHooks(HookKind::StartBattle, 0, 0, owner, other);
        RunHooks(HookKind::Match4, 0, 0, owner, other);
        RunHooks(HookKind::Match5, 0, 0, owner, other);   // nome vuoto: saltato
        RunHooks(HookKind::GiveDamage, 4, 0, owner, other);  // tipo senza script globale
        CHECK(host.Load("CHK", "assert(table.getn(calls) == 3 and calls[1] == 'T3:7' and calls[2] == 'S3' and calls[3] == 'M3')\n"));
        CHECK(order == std::vector<int>{1} && host.errors().empty());
        // Gemme: l'iniziale è sostituita (5), quelle in arrivo ripiegano sul dado (negativo).
        CHECK(RandomInitialGem(grid) == Gem::Skull);
        cDice reference(7);
        CHECK(RandomIncomingGem(grid, false) == RandomIncomingGem(reference, false));
        // Tabella mancante: errore; funzione mancante: nulla.
        script.table = "NONE";
        host.SetBattleScript(script);
        RunHooks(HookKind::StartBattle, 0, 0, owner, other);
        CHECK(host.errors().size() == 1);
        script.table = "";
        host.SetBattleScript(script);  // tabella vuota: nessuno script
        RunHooks(HookKind::StartBattle, 0, 0, owner, other);
        CHECK(host.errors().size() == 1);
        cDice a(9), b(9);
        CHECK(RandomInitialGem(a) == RandomInitialGem(b));
    }
    // Indicatore +0x389 (SET_45_PATTERN_ENABLED): spento, le linee da 4 e 5 non hanno eventi né turno extra né gemma centrale.
    {
        LineMatch four;
        four.length = 4;
        four.totals[0] = 4;
        Combatant a, b;
        b.index = 1;
        int events = 0;
        a.hooks.push_back({HookKind::Match4, [&](int value, int, Combatant&, Combatant&) { ++events; return value; }});
        cDice dice(5);
        RewardFlags off;
        off.long_lines = false;
        off.extra_turn_chance = off.wildcard_chance = false;
        CHECK(!ApplyLineRewards(four, a, b, dice, off).extra_turn && events == 0);
        CHECK(ApplyLineRewards(four, a, b, dice, RewardFlags{false, false}).extra_turn && events == 1);
        cGridManager flat;
        for (int x = 0; x < 5; ++x) flat.set(x, 0, Gem::Skull);
        cDice grid_dice(3);
        Match five;
        five.line.length = 5;
        five.horizontal = true;
        CHECK(!flat.RemoveMatches({five}, grid_dice, nullptr, false) && flat.at(2, 0) == Gem::Empty);
        for (int x = 0; x < 5; ++x) flat.set(x, 0, Gem::Skull);
        CHECK(flat.RemoveMatches({five}, grid_dice, nullptr, true) && IsWildcard(flat.at(2, 0)));
        cDice sync(2);
        ScriptHost host(sync);
        std::array<Combatant, 2> pair;
        cGridManager arena;
        cDice gd(1), cd(2);
        Battle battle{&arena, &gd, &cd, {&pair[0], &pair[1]}};
        host.SetBattle(&battle);
        CHECK(host.Load("FLAG", "SET_45_PATTERN_ENABLED(0)\n") && !battle.flags.long_lines);
        CHECK(host.Load("FLAG2", "SET_45_PATTERN_ENABLED(1)\n") && battle.flags.long_lines);
    }
    // GET_NUM_SPELLS (0x001bfe20) e IS_SPELL_CASTABLE (0x001c1020): costo, blocco +0x14 e maggiorazione; il tempo
    // di attesa non conta.
    {
        cDice sync(2);
        ScriptHost host(sync);
        SpellTable table;
        table.Add({"SFBA", {0, 9, 6, 0}, SpellInput::Grid, 1});
        host.SetSpellTable(&table);
        std::array<Combatant, 2> pair;
        pair[1].index = 1;
        pair[0].spells = {"SFBA", "NONE"};
        pair[0].spell_cooldown = {3, 0};  // in attesa: IS_SPELL_CASTABLE non lo guarda
        pair[0].mana = {0, 9, 6, 0};
        cGridManager arena;
        cDice gd(1), cd(2);
        Battle battle{&arena, &gd, &cd, {&pair[0], &pair[1]}};
        host.SetBattle(&battle);
        // Lo script confronta da solo i risultati e solleva un errore se non coincidono.
        const auto run = [&](int count, bool first, bool second, bool outside) {
            const auto flag = [](bool value) { return value ? "true" : "false"; };
            return host.Load("SPL", std::string("local n = GET_NUM_SPELLS(0); local a = IS_SPELL_CASTABLE(0, 0); ") +
                                        "local b = IS_SPELL_CASTABLE(0, 1); local c = IS_SPELL_CASTABLE(0, 5); " +
                                        "if n ~= " + std::to_string(count) + " or a ~= " + flag(first) + " or b ~= " + flag(second) +
                                        " or c ~= " + flag(outside) + " then error('SPL') end; SPL = {}");
        };
        CHECK(run(2, true, false, false) && host.errors().empty());
        pair[0].spells_allowed = false;
        CHECK(run(2, false, false, false));
        pair[0].spells_allowed = true;
        pair[0].is_character = true;  // maggiorazione: 13 di fuoco e 9 di aria
        CHECK(run(2, false, false, false));
        pair[0].mana = {0, 13, 9, 0};
        CHECK(run(2, true, false, false));
        CHECK(!run(2, false, false, false));  // il controllo stesso funziona: un valore errato dà un errore
    }
    // Mossa illecita (0x001a8dd8): 5 danni a chi muove, con i suoi modificatori; spento l'indicatore, nessun danno.
    {
        Combatant mover;
        mover.life = 20;
        CHECK(ApplyIllegalMovePenalty(mover) == 5 && mover.life == 15);
        RewardFlags off;
        off.illegal_move_damage = false;
        CHECK(ApplyIllegalMovePenalty(mover, off) == 0 && mover.life == 15);
        // OnGiveDamage non agisce (sorgente = bersaglio); OnReceiveDamage sì: 5 - 4 = 1.
        mover.hooks.push_back({HookKind::GiveDamage, [](int value, int, Combatant&, Combatant&) { return value + 4; }});
        mover.hooks.push_back({HookKind::ReceiveDamage, [](int value, int, Combatant&, Combatant&) { return value - 4; }});
        CHECK(ApplyIllegalMovePenalty(mover) == 5 && mover.life == 14);
        mover.life = 1;
        mover.hooks.back() = {HookKind::ReceiveDamage, [](int value, int, Combatant&, Combatant&) { return value + 5; }};
        CHECK(ApplyIllegalMovePenalty(mover) == 5 && mover.life == 0);
    }
    CHECK(!ward.flags.wildcard_chance && !ward.flags.extra_turn_chance && ward.flags.multipliers);
    return 0;
}
