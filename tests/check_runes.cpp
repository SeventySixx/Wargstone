// Prova le rune con la tabella e lo script originali (non versionati, in analysis/):
// carica Runes.xml e Assets/Runes/JXXX.lua e ripete ogni combinazione di base, modificatore e potere.
// Uso: check_runes [Runes.xml] [Assets]
#include <array>
#include <cstdio>
#include <string>

#include "ScriptHost.hpp"

using namespace wargstone;

namespace {
int failures = 0;
#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("fallito, riga %d: %s\n", __LINE__, #condition);          \
            ++failures;                                                           \
        }                                                                         \
    } while (0)
}  // namespace

int main(int argc, char** argv) {
    const std::string xml = argc > 1 ? argv[1] : "analysis/pak/Assets/Runes/Runes.xml";
    const std::string assets = argc > 2 ? argv[2] : "analysis/lua_src/Assets";
    cDice sync(1);
    ScriptHost host(sync);
    if (!host.runes().Load(xml) || !host.LoadStandardScripts(assets) ||
        !host.LoadFile("JXXX", assets + "/Runes/JXXX.lua")) {
        std::printf("dati non disponibili\n");
        return 2;
    }
    // Effetti applicati dai poteri 9 e A (durata e copie da Assets/StatusEffects/*.xml).
    if (!host.LoadFile("Poison", assets + "/StatusEffects/Poison.lua") ||
        !host.LoadFile("Disease", assets + "/StatusEffects/Disease.lua")) {
        std::printf("effetti non disponibili\n");
        return 2;
    }
    host.DefineEffect("EPOI", {"Poison", 6, 4});
    host.DefineEffect("EDIS", {"Disease", 6, 4});
    const std::string bases = "0123456789ABCDE", modifiers = "0123456789", powers = "0123456789ABC";
    // Valori della tabella: dati base (con modificatore 0) e dati dei poteri.
    const int base_data[] = {1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 2, 1};
    const int power_data[] = {2, 2, 2, 2, 8, 4, 4, 4, 4, 20, 20, 20, 20};
    for (std::size_t b = 0; b < bases.size(); ++b) {
        CHECK(host.runes().BaseData(std::string("J") + bases[b] + "00") == base_data[b]);
    }
    for (std::size_t p = 0; p < powers.size(); ++p) {
        CHECK(host.runes().PowerData(std::string("J00") + powers[p]) == power_data[p]);
    }
    // Modificatori, secondo le descrizioni inglesi del gioco (base +N, potere +N%): Maestria base +2,
    // Goblin +1 e +25%, Nani +2 e +50%, Maghi +100%, Caos -1 e +150%, Elfi +1 e +75%, Giganti +3 e -50%,
    // Draghi +4, Dei +3 e +100%. Prova su base '2' (dato 3) e potere '4' (dato 8).
    const int expected_base[] = {3, 5, 4, 5, 3, 2, 4, 6, 7, 6};
    const int expected_power[] = {8, 8, 10, 12, 16, 20, 14, 4, 8, 16};
    for (int m = 0; m < 10; ++m) {
        const std::string code = std::string("J2") + static_cast<char>('0' + m) + "4";
        CHECK(host.runes().BaseData(code) == expected_base[m]);
        CHECK(host.runes().PowerData(code) == expected_power[m]);
    }

    // Effetti attesi, dalle descrizioni del gioco. Le rune sono indossate da `w`; `f` è l'avversario.
    const auto wear = [&](const std::string& code, Combatant& w) { w.hooks = host.Hooks(code); };
    {
        Combatant w, f;
        f.index = 1;
        w.max_life = w.life = 20;
        wear("J004", w);  // potere dei Troll: +8 alla vita massima e alla vita all'inizio del combattimento
        RunHooks(HookKind::StartBattle, 0, 0, w, f);
        CHECK(w.max_life == 28 && w.life == 28);
        Combatant m;
        m.max_mana = {50, 50, 50, 50};
        wear("J000", m);  // potere del Fuoco: +2 al mana rosso (indice 1)
        RunHooks(HookKind::StartBattle, 0, 0, m, f);
        CHECK(m.mana[1] == 2 && m.mana[0] == 0);
        wear("J00B", w);  // potere dell'Avidità: +20 oro alla vittoria
        RunHooks(HookKind::Victory, 0, 0, w, f);
        CHECK(w.gold == 20);
        wear("J00C", w);  // potere della Vita: +20 esperienza
        RunHooks(HookKind::Victory, 0, 0, w, f);
        CHECK(w.xp == 20);
        // Base dei Pugnali: +1 danno se il danno è almeno 3; base delle Asce: +3 se è almeno 6.
        wear("J000", w);
        CHECK(RunHooks(HookKind::GiveDamage, 2, 0, w, f) == 2 && RunHooks(HookKind::GiveDamage, 3, 0, w, f) == 4);
        wear("J900", w);
        CHECK(RunHooks(HookKind::GiveDamage, 5, 0, w, f) == 5 && RunHooks(HookKind::GiveDamage, 6, 0, w, f) == 9);
        // Base dei Gioielli (dato 2): +2 per ogni riserva di mana piena, solo con danno almeno 3.
        Combatant j;
        j.max_mana = {5, 5, 5, 5};
        j.mana = {5, 5, 0, 5};
        wear("JD00", j);
        CHECK(RunHooks(HookKind::GiveDamage, 4, 0, j, f) == 10 && RunHooks(HookKind::GiveDamage, 2, 0, j, f) == 2);
        // Base degli Scudi (dato 1): rimanda fino a 1 danno se i danni subiti sono almeno 6.
        Combatant s, attacker;
        attacker.index = 1;
        attacker.life = 10;
        s.max_life = s.life = 20;
        wear("JE00", s);
        RunHooks(HookKind::ReceiveDamage, 5, 0, s, attacker);
        CHECK(attacker.life == 10);
        RunHooks(HookKind::ReceiveDamage, 6, 0, s, attacker);
        CHECK(attacker.life == 9);
        // Corone (morale, indice 6 dell'abilità? solo il valore 3 conta qui) e Bastoni (+1 ai quattro mana).
        Combatant k;
        wear("J200", k);
        int morale = -1;
        for (int skill = 0; skill < 7; ++skill) {
            if (Skill(k, skill) == 3) morale = skill;
        }
        CHECK(morale >= 0);
        Combatant staff;
        wear("JA00", staff);
        int boosted = 0;
        for (int skill = 0; skill < 7; ++skill) boosted += Skill(staff, skill) == 1;
        CHECK(boosted == 4);
        // Rune della Musica: +1 a tutti i mana con 4 o 5 gemme; Sfere: quando l'avversario lancia un incantesimo.
        Combatant music;
        music.max_mana = {9, 9, 9, 9};
        wear("JC00", music);
        RunHooks(HookKind::Match4, 0, 0, music, f);
        CHECK(music.mana == (std::array<int, 4>{1, 1, 1, 1}));
        wear("JB00", music);
        RunHooks(HookKind::EnemyCastSpell, 0, 0, music, f);
        CHECK(music.mana == (std::array<int, 4>{2, 2, 2, 2}));
        // Resistenze: Conchiglie +4% all'acqua (mana 3 dopo la conversione degli indici del gioco).
        Combatant r;
        wear("J005", r);
        int resisted = 0;
        for (int element = 0; element < 4; ++element) resisted += RunHooks(HookKind::QueryResistance, 0, element, r, f) == 4;
        CHECK(resisted == 1);
    }

    int combinations = 0;
    for (const char b : bases) {
        for (const char m : modifiers) {
            for (const char p : powers) {
                const std::string code = std::string("J") + b + m + p;
                Combatant wearer, foe;
                foe.index = 1;
                wearer.max_life = wearer.life = 30;
                foe.max_life = foe.life = 30;
                wearer.hooks = host.Hooks(code);
                CHECK(!wearer.hooks.empty());
                RunHooks(HookKind::StartBattle, 0, 0, wearer, foe);
                RunHooks(HookKind::Victory, 0, 0, wearer, foe);
                RunHooks(HookKind::EnemyCastSpell, 0, 0, wearer, foe);
                RunHooks(HookKind::Match4, 0, 0, wearer, foe);
                RunHooks(HookKind::Match5, 0, 0, wearer, foe);
                for (int skill = 0; skill < 7; ++skill) Skill(wearer, skill);
                for (int element = 0; element < 4; ++element) RunHooks(HookKind::QueryResistance, 0, element, wearer, foe);
                RunHooks(HookKind::GiveDamage, 8, 0, wearer, foe);
                RunHooks(HookKind::ReceiveDamage, 8, 0, wearer, foe);
                ++combinations;
            }
        }
    }
    CHECK(host.errors().empty());
    for (std::size_t i = 0; i < host.errors().size() && i < 5; ++i) std::printf("errore script: %s\n", host.errors()[i].c_str());
    std::printf("combinazioni provate %d; errori di script %zu; controlli falliti %d\n", combinations,
                host.errors().size(), failures);
    return failures ? 1 : 0;
}
