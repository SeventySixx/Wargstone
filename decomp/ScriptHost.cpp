#include "ScriptHost.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

namespace wargstone {
namespace {

static_assert(sizeof(lua_Number) == sizeof(float), "il gioco usa numeri a precisione singola");

constexpr HookKind kKinds[] = {HookKind::QuerySkill,  HookKind::ReceiveDamage,   HookKind::GiveDamage,
                               HookKind::ReceiveMana, HookKind::ReceiveXp,       HookKind::ReceiveGold,
                               HookKind::QueryResistance, HookKind::StartTurn,   HookKind::ExtraTurn,
                               HookKind::Match4,      HookKind::Match5,         HookKind::StartBattle,
                               HookKind::Victory,     HookKind::Defeat,         HookKind::CastSpell,
                               HookKind::EnemyCastSpell};

const char* HookName(HookKind kind) {
    switch (kind) {
        case HookKind::QuerySkill: return "OnQuerySkill";
        case HookKind::ReceiveDamage: return "OnReceiveDamage";
        case HookKind::GiveDamage: return "OnGiveDamage";
        case HookKind::ReceiveMana: return "OnReceiveMana";
        case HookKind::ReceiveXp: return "OnReceiveXP";
        case HookKind::ReceiveGold: return "OnReceiveGold";
        case HookKind::QueryResistance: return "OnQueryResistance";
        case HookKind::StartTurn: return "OnStartTurn";
        case HookKind::ExtraTurn: return "OnExtraTurn";
        case HookKind::Match4: return "OnMatch4";
        case HookKind::Match5: return "OnMatch5";
        case HookKind::StartBattle: return "OnStartBattle";
        case HookKind::Victory: return "OnVictory";
        case HookKind::Defeat: return "OnDefeat";
        case HookKind::CastSpell: return "OnCastSpell";
        case HookKind::EnemyCastSpell: return "OnEnemyCastSpell";
    }
    return "";
}

ScriptHost& Host(lua_State* L) {
    return *static_cast<ScriptHost*>(lua_touserdata(L, lua_upvalueindex(1)));
}

int Number(lua_State* L, int position) { return static_cast<int>(luaL_checknumber(L, position)); }

// [Letta] 0x001beee8, 0x001bf008: se un argomento non è un numero l'originale scrive nel registro e non restituisce
// valori, e lo script continua (SKLO e SDDI passano variabili inesistenti).
bool HasNumbers(lua_State* L, int count) {
    for (int i = 1; i <= count; ++i) {
        if (!lua_isnumber(L, i)) return false;
    }
    return true;
}

void Push(lua_State* L, int value) { lua_pushnumber(L, static_cast<lua_Number>(value)); }

Combatant& Argument(lua_State* L, int position = 1) {
    Combatant* combatant = Host(L).Find(Number(L, position));
    if (!combatant) luaL_error(L, "personaggio non disponibile");
    return *combatant;
}

int Element(lua_State* L) { return static_cast<int>(lua_tonumber(L, lua_upvalueindex(2))); }

Battle& CurrentBattle(lua_State* L) {
    Battle* battle = Host(L).battle();
    if (!battle) luaL_error(L, "nessuna battaglia");
    return *battle;
}

// Coordinate degli script: x 1-8, y com'è. A differenza dell'originale si controllano i limiti.
std::pair<int, int> Cell(lua_State* L) {
    const int x = Number(L, 1) - 1, y = Number(L, 2);
    if (x < 0 || x >= cGridManager::kWidth || y < 0 || y >= cGridManager::kRows) luaL_error(L, "cella fuori limite");
    return {x, y};
}

constexpr int kCap = 99999;

// [Letta] 0x001bce78 e simili: passa da OnReceiveMana, poi limita al massimo.
int AddMana(lua_State* L) {
    GiveMana(Argument(L), Element(L), Number(L, 2));
    return 0;
}

// [Letta] 0x001c2998 e simili: nessun modificatore, non sotto zero.
int SubtractMana(lua_State* L) {
    int& mana = Argument(L).mana[Element(L)];
    mana = std::max(mana - Number(L, 2), 0);
    return 0;
}

// [Letta] 0x001c1cc0: limite al massimo soltanto.
int SetMana(lua_State* L) {
    Combatant& combatant = Argument(L);
    combatant.mana[Element(L)] = std::min(Number(L, 2), combatant.max_mana[Element(L)]);
    return 0;
}

int GetMana(lua_State* L) { Push(L, Argument(L).mana[Element(L)]); return 1; }
int GetMaxMana(lua_State* L) { Push(L, Argument(L).max_mana[Element(L)]); return 1; }
int GetLife(lua_State* L) { Push(L, Argument(L).life); return 1; }
int GetMaxLife(lua_State* L) { Push(L, Argument(L).max_life); return 1; }
int GetLevel(lua_State* L) { Push(L, Argument(L).level); return 1; }
int GetSkill(lua_State* L) {
    const int index = Number(L, 2);
    if (index < 0 || index > 6) luaL_error(L, "abilità inesistente");
    Push(L, Skill(Argument(L), index));
    return 1;
}

// [Letta] 0x001bc968: nessun modificatore.
int AddLife(lua_State* L) {
    Combatant& combatant = Argument(L);
    combatant.life = std::min(combatant.life + Number(L, 2), combatant.max_life);
    return 0;
}

int AddMaxLife(lua_State* L) { Argument(L).max_life += Number(L, 2); return 0; }

// [Letta] 0x001c2670: (bersaglio, quantità, origine), solo OnReceiveDamage del bersaglio.
int SubtractLife(lua_State* L) {
    Combatant& target = Argument(L);
    Combatant& source = Argument(L, 3);
    const int damage = RunHooks(HookKind::ReceiveDamage, Number(L, 2), 0, target, source);
    target.life = std::max(target.life - damage, 0);
    return 0;
}

// [Letta] 0x001be300 e 0x001bc820.
int AddXp(lua_State* L) {
    Combatant& c = Argument(L);
    c.xp = std::min(c.xp + RunHooks(HookKind::ReceiveXp, Number(L, 2), 0, c, c), kCap);
    return 0;
}

int AddGold(lua_State* L) {
    Combatant& c = Argument(L);
    c.gold = std::min(c.gold + RunHooks(HookKind::ReceiveGold, Number(L, 2), 0, c, c), kCap);
    return 0;
}

int SubtractXp(lua_State* L) {
    Combatant& c = Argument(L);
    c.xp = std::max(c.xp - Number(L, 2), 0);
    return 0;
}

// [Letta] 0x001c13c8 e 0x001c0040: stesso dado.
int EvaluateBoard(lua_State* L) { Push(L, Host(L).board_evaluation()); return 1; }
int PercentileChance(lua_State* L) { Push(L, Host(L).sync_dice().Roll(1, 100)); return 1; }
int RandomSync(lua_State* L) {
    const int low = Number(L, 1), high = Number(L, 2);
    Push(L, Host(L).sync_dice().Roll(low, high));
    return 1;
}

// [Letta] 0x001be830 e 0x00184708: (attivo, notifica a OnExtraTurn).
int ExtraTurn(lua_State* L) {
    Battle& battle = CurrentBattle(L);
    battle.extra_turn = Number(L, 1) != 0;
    Combatant* current = Host(L).Find(battle.current);
    if (battle.extra_turn && lua_tonumber(L, 2) != 0 && current) {
        RunHooks(HookKind::ExtraTurn, 0, 0, *current, *current);
    }
    return 0;
}
// [Letta] 0x001846f8: (personaggio, turni).
int MissTurns(lua_State* L) {
    const int character = Number(L, 1);
    CurrentBattle(L).missed_turns[character] = Number(L, 2);
    return 0;
}
// [Letta] 0x001c0ec8 con 0x0024aee0: restituisce un booleano (in Lua 5.0 anche 0 è vero).
int IsGameOver(lua_State* L) {
    lua_pushboolean(L, CurrentBattle(L).game_over);
    return 1;
}

int GetGem(lua_State* L) {
    if (!HasNumbers(L, 2)) return 0;
    const auto [x, y] = Cell(L);
    Battle& battle = CurrentBattle(L);
    if (!battle.grid) luaL_error(L, "nessun tabellone");
    Push(L, static_cast<int>(battle.grid->at(x, y)));
    return 1;
}

int SetGem(lua_State* L) {
    const auto [x, y] = Cell(L);
    Battle& battle = CurrentBattle(L);
    if (!battle.grid) luaL_error(L, "nessun tabellone");
    battle.grid->set(x, y, static_cast<Gem>(Number(L, 3)));
    return 0;
}

// [Letta] 0x001c3948: otto testi, uno per riga (1..8 dall'alto), otto caratteri ciascuno. Se un argomento non è
// una stringa l'originale scrive un messaggio nel registro e non modifica nulla.
int TutorialSetGems(lua_State* L) {
    Battle& battle = CurrentBattle(L);
    if (!battle.grid) luaL_error(L, "nessun tabellone");
    std::array<std::string, 8> rows;
    for (int i = 0; i < 8; ++i) {
        if (!lua_isstring(L, i + 1)) return 0;
        rows[i] = lua_tostring(L, i + 1);
    }
    for (int i = 0; i < 8; ++i) battle.grid->SetTutorialRow(i, rows[i]);
    return 0;
}

// [Letta] 0x001a95a8: la gemma è risolta come una linea di una cella per il personaggio di turno.
int DestroyGem(lua_State* L) {
    const auto [x, y] = Cell(L);
    Battle& battle = CurrentBattle(L);
    Combatant* active = nullptr;
    Combatant* enemy = nullptr;
    for (Combatant* combatant : battle.combatants) {
        if (combatant->index == battle.current) active = combatant;
        else if (!enemy) enemy = combatant;
    }
    if (!battle.grid || !battle.grid_dice || !battle.chance_dice || !active || !enemy) {
        luaL_error(L, "battaglia incompleta");
    }
    const Match match = battle.grid->SingleGem(x, y);
    battle.grid->ClearLine(match, *battle.grid_dice, battle.flags.long_lines);
    // La stessa funzione dei premi delle linee (0x001ac2d8): valgono gli indicatori impostati dagli script, il turno
    // extra già in attesa e il jolly casuale. [Verificata] SDIV distrugge le stelle con i tiri spenti.
    const RewardResult reward = ApplyLineRewards(match.line, *active, *enemy, *battle.chance_dice, battle.flags,
                                                 battle.extra_turn);
    if (reward.extra_turn) battle.extra_turn = true;
    for (int k = 0; k < reward.wildcards; ++k) battle.grid->PlaceChanceWildcard(match, *battle.grid_dice);
    Host(L).GemRewarded(x, y, reward.shown);
    std::vector<ExplodedGain> exploded;
    ResolveExplosion(*battle.grid, match.line.red_skulls, {match}, *active, *enemy, &exploded);
    for (const ExplodedGain& one : exploded) Host(L).GemRewarded(one.x, one.y, one.shown);
    return 0;
}

// Effetti di stato ([Letta] 0x001bd5f0, 0x001c0c70, 0x001c0410, 0x001c23e0).
int ApplyEffect(lua_State* L) {
    if (!Host(L).AddEffect(Argument(L), luaL_checkstring(L, 2))) luaL_error(L, "effetto non definito");
    return 0;
}

// [Letta] 0x001bd828.
int ApplyEffectFor(lua_State* L) {
    if (!Host(L).AddEffect(Argument(L), luaL_checkstring(L, 2), Number(L, 3))) {
        luaL_error(L, "effetto non definito");
    }
    return 0;
}

int EffectIndex(const Combatant& combatant, const std::string& code) {
    for (std::size_t i = 0; i < combatant.effects.size(); ++i) {
        if (combatant.effects[i].code == code) return static_cast<int>(i);
    }
    return -1;
}

int HasEffect(lua_State* L) {
    lua_pushboolean(L, EffectIndex(Argument(L), luaL_checkstring(L, 2)) >= 0);
    return 1;
}

int GetEffectIndex(lua_State* L) {
    Push(L, EffectIndex(Argument(L), luaL_checkstring(L, 2)));
    return 1;
}

// A differenza dell'originale, un indice inesistente è un errore.
int SetEffectDuration(lua_State* L) {
    Combatant& combatant = Argument(L);
    const int index = Number(L, 2);
    if (index < 0 || index >= static_cast<int>(combatant.effects.size())) luaL_error(L, "effetto inesistente");
    combatant.effects[index].duration = Number(L, 3);
    return 0;
}

int TempSkill(lua_State* L) {
    const int index = Number(L, 2);
    if (index < 0 || index > 6) luaL_error(L, "abilità inesistente");
    AddTempSkill(Argument(L), index, Number(L, 3));
    return 0;
}

// [Letta] 0x001bd1d8.
int TempResistance(lua_State* L) {
    const int element = Number(L, 2);
    if (element < 0 || element > 3) luaL_error(L, "resistenza inesistente");
    Argument(L).resistance[element] += Number(L, 3);
    return 0;
}

int CharacterId(lua_State* L) {
    lua_pushstring(L, Argument(L).id.c_str());
    return 1;
}

// [Letta] 0x001be5b8 (0x00164dc8): toglie tutti gli effetti e riabilita gli incantesimi.
int ClearEffects(lua_State* L) {
    Combatant& combatant = Argument(L);
    combatant.effects.clear();
    combatant.spells_allowed = true;
    return 0;
}

// [Letta] 0x001be7c0: vale per il personaggio di turno.
int DisallowSpells(lua_State* L) {
    Combatant* current = Host(L).Find(CurrentBattle(L).current);
    if (current) current->spells_allowed = false;
    return 0;
}

// [Ipotesi] 0x001beee8 con due sole squadre: l'n-esimo avversario vivo, altrimenti sé stesso.
int GetEnemy(lua_State* L) {
    if (!HasNumbers(L, 2)) return 0;
    const int self = Number(L, 1);
    int wanted = Number(L, 2);
    for (const Combatant* combatant : CurrentBattle(L).combatants) {
        if (combatant->index != self && combatant->life > 0 && wanted-- == 0) {
            Push(L, combatant->index);
            return 1;
        }
    }
    Push(L, self);
    return 1;
}

// [Letta] 0x001c24f0, 0x001c1650, 0x001c15e0, 0x001c1570.
template <bool RewardFlags::*Flag>
int SetRewardFlag(lua_State* L) {
    CurrentBattle(L).flags.*Flag = Number(L, 1) != 0;
    return 0;
}

// [Letta] 0x001becc0: (RUNE_BASE|RUNE_MODIFIER|RUNE_POWER) -> carattere del codice dell'oggetto corrente
// (byte 1, 2 o 3 della parola). Senza numero segnala un errore e non restituisce nulla.
int RuneCode(lua_State* L) {
    if (!lua_isnumber(L, 1)) luaL_error(L, "GET_CURRENT_RUNE_CODE richiede un numero");
    const std::string& item = Host(L).current_item();
    const int position = Number(L, 1) + 1;
    const char character = position >= 0 && position < static_cast<int>(item.size()) ? item[position] : '\0';
    lua_pushlstring(L, &character, character ? 1 : 0);
    return 1;
}
// [Letta] 0x001beba8 e 0x001bedd0.
int RuneBaseData(lua_State* L) {
    Push(L, Host(L).runes().BaseData(Host(L).current_item()));
    return 1;
}
int RunePowerData(lua_State* L) {
    Push(L, Host(L).runes().PowerData(Host(L).current_item()));
    return 1;
}

// Grafica, suono e testi: nessun effetto sulle regole.
// [Letta] 0x001bfe20: numero di incantesimi del personaggio, (fine - inizio) / 4 del vettore +0x28.
int GetNumSpells(lua_State* L) {
    Push(L, static_cast<int>(Argument(L).spells.size()));
    return 1;
}

// [Letta] 0x001c1020: copia il record dell'incantesimo dello slot, con la maggiorazione del costo ([Letta]
// 0x001a0948) per i personaggi con il controllo, e restituisce (booleano, [Ipotesi] 0x0024aee0 = lua_pushboolean) se
// i mana coprono il costo e il blocco +0x14 è spento. Non guarda il tempo di attesa dello slot.
int IsSpellCastable(lua_State* L) {
    const Combatant& caster = Argument(L);
    const int slot = Number(L, 2);
    bool castable = false;
    const SpellTable* table = Host(L).spell_table();
    if (table && slot >= 0 && slot < static_cast<int>(caster.spells.size())) {
        if (const Spell* spell = table->Find(caster.spells[slot])) {
            castable = CanPay(caster, SpellCost(caster, *spell));
        }
    }
    lua_pushboolean(L, castable ? 1 : 0);
    return 1;
}

// [Letta] 0x001c3100.
int TutorialActive(lua_State* L) { Push(L, Host(L).tutorial_active() ? 1 : 0); return 1; }

// Funzioni di interfaccia del tutorial: 0x001c35c8 OPEN, 0x001c32b0 GLOW_WIDGET, 0x001c49c0 OPPTUTE_GEM,
// 0x001c4c80 OPPTUTE_SPELL, 0x001c4ef8 OPPTUTE_SWAP (quest Q0T1 e Q0T2). [Letta] aprono finestre o suggerimenti
// (0x0013b0d8) senza toccare lo stato di gioco; qui si registrano gli argomenti.
const char* const kTutorialUi[] = {"TUTORIAL_OPEN", "TUTORIAL_GLOW_WIDGET", "TUTORIAL_OPPTUTE_GEM",
                                   "TUTORIAL_OPPTUTE_SPELL", "TUTORIAL_OPPTUTE_SWAP"};
int TutorialUi(lua_State* L) {
    std::string call = kTutorialUi[Element(L)];
    for (int i = 1, n = lua_gettop(L); i <= n; ++i) {
        call += i == 1 ? " " : ",";
        call += lua_isstring(L, i) ? lua_tostring(L, i) : "?";
    }
    Host(L).RecordTutorialCall(std::move(call));
    return 0;
}

// [Letta] 0x001cd5e8: cerca il menu per nome (0x00212e80) e restituisce il byte +0x0a, [Ipotesi] come booleano
// (0x0024aee0 = lua_pushboolean). Senza interfaccia nessun menu è aperto.
int IsMenuOpen(lua_State* L) {
    const std::string& open = Host(L).open_menu();
    lua_pushboolean(L, !open.empty() && lua_isstring(L, 1) && open == lua_tostring(L, 1));
    return 1;
}

int Ignore(lua_State*) { return 0; }
// [Letto] 0x00114688: un oggetto che si attiva si fa sentire ([Ipotesi] il collegamento con questa funzione).
int NotifyItem(lua_State* L) {
    Host(L).ItemActivated();
    return 0;
}
int Zero(lua_State* L) { Push(L, 0); return 1; }
int CompanionActivated(lua_State* L) {
    if (lua_isstring(L, 1)) Host(L).ActivateCompanion(lua_tostring(L, 1));
    return 0;
}
int PlaySoundTag(lua_State* L) {
    if (lua_isstring(L, 1)) Host(L).PlaySound(lua_tostring(L, 1));
    return 0;
}
// [Letta] gli argomenti: (x, y, nome) sulla griglia, (combattente, nome) su un ritratto.
int GridEffect(lua_State* L, bool animated) {
    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isstring(L, 3)) {
        Host(L).ShowEffect(lua_tostring(L, 3), static_cast<int>(lua_tonumber(L, 1)), static_cast<int>(lua_tonumber(L, 2)),
                           animated);
    }
    return 0;
}
int CharacterEffect(lua_State* L, bool animated) {
    if (lua_isnumber(L, 1) && lua_type(L, 2) == LUA_TSTRING) {
        Host(L).ShowEffect(lua_tostring(L, 2), static_cast<int>(lua_tonumber(L, 1)), -1, animated);
    }
    return 0;
}
int GridParticles(lua_State* L) { return GridEffect(L, false); }
int GridAnimation(lua_State* L) { return GridEffect(L, true); }
int CharacterParticles(lua_State* L) { return CharacterEffect(L, false); }
int CharacterAnimation(lua_State* L) { return CharacterEffect(L, true); }
// [Letta] gli argomenti dagli script: (testo, durata, colore) e (combattente, testo, durata, colore).
int CentreMessage(lua_State* L) {
    if (lua_type(L, 1) == LUA_TSTRING) Host(L).ShowMessage(lua_tostring(L, 1), -1, static_cast<int>(lua_tonumber(L, 3)));
    return 0;
}
int CharacterMessage(lua_State* L) {
    if (lua_isnumber(L, 1) && lua_type(L, 2) == LUA_TSTRING) {
        Host(L).ShowMessage(lua_tostring(L, 2), static_cast<int>(lua_tonumber(L, 1)), static_cast<int>(lua_tonumber(L, 4)));
    }
    return 0;
}
// Punti dello schermo per gli effetti; senza chi li fornisce valgono zero.
int PointValue(lua_State* L, bool grid, bool vertical) {
    const int first = lua_isnumber(L, 1) ? static_cast<int>(lua_tonumber(L, 1)) : 0;
    const ScriptHost::Point point =
        grid ? Host(L).GridPoint(vertical ? 1 : first, vertical ? first : 1) : Host(L).CharacterPoint(first);
    lua_pushnumber(L, static_cast<lua_Number>(vertical ? point.second : point.first));
    return 1;
}
int GridPointX(lua_State* L) { return PointValue(L, true, false); }
int GridPointY(lua_State* L) { return PointValue(L, true, true); }
int CharacterX(lua_State* L) { return PointValue(L, false, false); }
int CharacterY(lua_State* L) { return PointValue(L, false, true); }
int Lightning(lua_State* L) {
    for (int i = 1; i <= 5; ++i) {
        if (!lua_isnumber(L, i)) return 0;
    }
    const auto at = [L](int i) { return static_cast<int>(lua_tonumber(L, i)); };
    Host(L).ShowLightning({at(1), at(2)}, {at(3), at(4)}, static_cast<float>(lua_tonumber(L, 5)));
    return 0;
}
// Non è la tabella dei testi del gioco (non ricostruita): restituisce la chiave, per riconoscere i messaggi negli script.
// [Letta] 0x001c07b8: testo della chiave (la chiave se manca); con un argomento non stringa nessun risultato.
int GetText(lua_State* L) {
    if (!lua_isstring(L, 1)) return 0;
    const std::string key = lua_tostring(L, 1);
    const TextLibrary* texts = Host(L).texts();
    const std::string& text = texts ? texts->Get(key) : key;
    lua_pushstring(L, text.c_str());
    return 1;
}

// [Letta] 0x001c08c8: come sopra, con il testo usato da formato per l'intero (secondo argomento, troncato).
int GetTextFormatInt(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) return 0;
    const std::string key = lua_tostring(L, 1);
    const TextLibrary* texts = Host(L).texts();
    const std::string text = texts ? texts->FormatInt(key, static_cast<int>(lua_tonumber(L, 2))) : key;
    lua_pushstring(L, text.c_str());
    return 1;
}

// [Letta] 0x001be448 e 0x001651b8: 0 per chi ha il controllo (record +0x10); per un mostro 1 se il nome è vuoto o è
// uno dei suoi tipi (0x0019b338). [Da chiarire] se il confronto distingue le maiuscole.
int CheckType(lua_State* L) {
    const Combatant& target = Argument(L);
    const std::string type = luaL_checkstring(L, 2);
    const bool found = type.empty() || std::find(target.types.begin(), target.types.end(), type) != target.types.end();
    Push(L, !target.is_character && found ? 1 : 0);
    return 1;
}

int IsMonster(lua_State* L) {  // [Letta] 0x001c0f90: record +0x10 nullo
    Push(L, Argument(L).is_character ? 0 : 1);
    return 1;
}

int GetNumEnemies(lua_State* L) {  // nella battaglia a due c'è un solo avversario
    Argument(L);
    Push(L, 1);
    return 1;
}

int GetNumEffects(lua_State* L) {  // [Letta] 0x001bfec8
    Push(L, static_cast<int>(Argument(L).effects.size()));
    return 1;
}

int GetGold(lua_State* L) {  // [Letta] 0x001bf500
    Push(L, Argument(L).gold);
    return 1;
}

int SubtractGold(lua_State* L) {  // [Letta] 0x001c2560: non scende sotto 0
    Combatant& target = Argument(L);
    target.gold = std::max(target.gold - Number(L, 2), 0);
    return 0;
}

int SetMaxMana(lua_State* L) {  // [Letta] 0x001c21d0: anche il mana corrente è limitato al nuovo massimo
    Combatant& target = Argument(L);
    const int element = static_cast<int>(lua_tonumber(L, lua_upvalueindex(2)));
    target.max_mana[element] = Number(L, 2);
    target.mana[element] = std::min(target.mana[element], target.max_mana[element]);
    return 0;
}

// [Letta] 0x001be630, 0x001a9570: svuota la cella, senza premi.
int DeleteGem(lua_State* L) {
    const auto [x, y] = Cell(L);
    Battle& battle = CurrentBattle(L);
    if (!battle.grid) luaL_error(L, "nessun tabellone");
    battle.grid->set(x, y, static_cast<Gem>(0));
    return 0;
}

int HandleSpellCost(lua_State* L) {
    PayCost(Argument(L), Host(L).spell_cost());
    Host(L).MarkSpellPaid();
    return 0;
}

int FreeSpell(lua_State* L) {  // [Letta] 0x001c1350
    Host(L).MarkSpellPaid();
    return 0;
}

int LuaGetInputData(lua_State* L) {
    Push(L, Host(L).input_data(Number(L, 1)));
    return 1;
}

int LuaSetInputData(lua_State* L) {
    Host(L).SetInputData(Number(L, 1), Number(L, 2));
    return 0;
}

// [Letta] 0x001bf370: codice dell'oggetto nella casella (+0x88), testo vuoto se non c'è.
int GetItem(lua_State* L) {
    const Combatant& target = Argument(L);
    const int slot = Number(L, 2);
    if (slot < 0 || slot >= static_cast<int>(target.items.size())) luaL_error(L, "casella fuori limite");
    lua_pushstring(L, target.items[slot].c_str());
    return 1;
}

// [Letta] 0x001c1890: scrive nella casella l'oggetto con quel codice; i valori di inizio battaglia non si rifanno.
int SetItem(lua_State* L) {
    Combatant& target = Argument(L);
    const int slot = Number(L, 2);
    const std::string code = luaL_checkstring(L, 3);
    if (slot < 0 || slot >= static_cast<int>(target.items.size())) luaL_error(L, "casella fuori limite");
    target.items[slot] = code;
    target.item_hooks[slot] = code.empty() ? std::vector<Hook>{} : Host(L).Hooks(code);
    return 0;
}

void Register(lua_State* L, ScriptHost* host, const std::string& name, lua_CFunction function, int element) {
    lua_pushstring(L, name.c_str());
    lua_pushlightuserdata(L, host);
    lua_pushnumber(L, static_cast<lua_Number>(element));
    lua_pushcclosure(L, function, 2);
    lua_settable(L, LUA_GLOBALSINDEX);
}

}  // namespace

ScriptHost::ScriptHost(cDice& sync_dice) : state_(lua_open()), sync_dice_(sync_dice) {
    // Niente librerie di file o di sistema.
    luaopen_base(state_);
    luaopen_table(state_);
    luaopen_string(state_);
    luaopen_math(state_);
    lua_settop(state_, 0);
    const char* elements[] = {"EARTH", "FIRE", "AIR", "WATER"};
    for (int element = 0; element < 4; ++element) {
        const std::string suffix = elements[element];
        Register(state_, this, "ADD_MANA_" + suffix, AddMana, element);
        Register(state_, this, "SUBTRACT_MANA_" + suffix, SubtractMana, element);
        Register(state_, this, "GET_MANA_" + suffix, GetMana, element);
        Register(state_, this, "GET_MAX_MANA_" + suffix, GetMaxMana, element);
        Register(state_, this, "SET_MANA_" + suffix, SetMana, element);
        Register(state_, this, "SET_MAX_MANA_" + suffix, SetMaxMana, element);
    }
    const std::pair<const char*, lua_CFunction> functions[] = {
        {"GET_LIFE", GetLife}, {"GET_MAX_LIFE", GetMaxLife}, {"GET_LEVEL", GetLevel}, {"GET_SKILL", GetSkill},
        {"ADD_LIFE", AddLife}, {"ADD_MAX_LIFE", AddMaxLife}, {"SUBTRACT_LIFE", SubtractLife},
        {"ADD_XP", AddXp}, {"SUBTRACT_XP", SubtractXp}, {"ADD_GOLD", AddGold},
        {"EVALUATE_BOARD", EvaluateBoard}, {"PERCENTILE_CHANCE_SYNC", PercentileChance}, {"GET_RANDOM_SYNC", RandomSync},
        {"EXTRA_TURN", ExtraTurn}, {"MISS_TURNS", MissTurns}, {"IS_GAME_OVER", IsGameOver},
        {"GET_GEM", GetGem}, {"SET_GEM", SetGem}, {"DESTROY_GEM", DestroyGem},
        {"TUTORIAL_GAME_SET_GEMS", TutorialSetGems},
        {"ADD_STATUS_EFFECT", ApplyEffect}, {"ADD_STATUS_EFFECT_AND_DURATION", ApplyEffectFor},
        {"HAS_STATUS_EFFECT", HasEffect},
        {"GET_STATUS_EFFECT_INDEX", GetEffectIndex}, {"SET_STATUS_EFFECT_DURATION", SetEffectDuration},
        {"SET_WILDCARD_CHANCE_ENABLED", SetRewardFlag<&RewardFlags::wildcard_chance>},
        {"SET_EXTRATURN_CHANCE_ENABLED", SetRewardFlag<&RewardFlags::extra_turn_chance>},
        {"SET_DAMAGE_MULTIPLIER_ENABLED", SetRewardFlag<&RewardFlags::multipliers>},
        {"SET_ILLEGAL_MOVE_DAMAGE_ENABLED", SetRewardFlag<&RewardFlags::illegal_move_damage>},
        {"SET_45_PATTERN_ENABLED", SetRewardFlag<&RewardFlags::long_lines>},
        {"CLEAR_STATUS_EFFECTS", ClearEffects}, {"DISALLOW_SPELLS_THIS_TURN", DisallowSpells},
        {"GET_ENEMY", GetEnemy}, {"ADD_TEMP_SKILL", TempSkill}, {"ADD_TEMP_RESISTANCE", TempResistance}, {"GET_CHARACTER_ID", CharacterId},
        {"GET_CURRENT_RUNE_CODE", RuneCode}, {"GET_CURRENT_RUNE_BASEDATA", RuneBaseData},
        {"GET_CURRENT_RUNE_POWERDATA", RunePowerData},
        {"NOTIFY_OF_ACTIVATED_ITEM", NotifyItem}, {"PLAY_SOUND", PlaySoundTag}, {"ADD_EFFECT_TO_CHARACTER", CharacterParticles},
        {"ADD_EFFECT_TO_GRID", GridParticles}, {"ADD_ANIMEFFECT_TO_CHARACTER", CharacterAnimation}, {"ADD_LIGHTNING", Lightning},
        {"ADD_TEXT_MESSAGE2", CentreMessage}, {"ADD_TEXT_MESSAGE_TO_CHARACTER", CharacterMessage},
        {"GET_CHARACTER_X", CharacterX}, {"GET_CHARACTER_Y", CharacterY},
        {"GET_NUM_SPELLS", GetNumSpells}, {"IS_SPELL_CASTABLE", IsSpellCastable},
        {"GET_TEXT", GetText}, {"GET_TEXT_FORMAT_INT", GetTextFormatInt},
        {"CHECK_TYPE", CheckType}, {"IS_MONSTER", IsMonster}, {"GET_NUM_ENEMIES", GetNumEnemies},
        {"GET_NUM_STATUS_EFFECTS", GetNumEffects}, {"GET_GOLD", GetGold}, {"SUBTRACT_GOLD", SubtractGold},
        {"DELETE_GEM", DeleteGem}, {"HANDLE_SPELL_COST", HandleSpellCost}, {"NOTIFY_OF_FREE_SPELL", FreeSpell},
        {"GET_INPUT_DATA", LuaGetInputData}, {"SET_INPUT_DATA", LuaSetInputData},
        // Solo interfaccia.
        {"ACTIVATE_COMPANION", CompanionActivated}, {"ADD_TEXT_MESSAGE", Ignore}, {"ADD_TEXT_MESSAGE_TO_CHARACTER2", Ignore},
        {"ADD_ANIMEFFECT_TO_GRID", GridAnimation}, {"GET_GRID_X", GridPointX}, {"GET_GRID_Y", GridPointY},
        {"GET_ITEM", GetItem}, {"SET_ITEM", SetItem}};
    for (const auto& [name, function] : functions) Register(state_, this, name, function, 0);
    Register(state_, this, "TUTORIAL_ACTIVE", TutorialActive, 0);
    Register(state_, this, "IS_MENU_OPEN", IsMenuOpen, 0);
    for (int i = 0; i < 5; ++i) Register(state_, this, kTutorialUi[i], TutorialUi, i);
}

ScriptHost::~ScriptHost() {
    // Gli hook globali dello script di battaglia puntano qui: non devono restare alla battaglia successiva.
    if (battle_script_) SetBattleScript({});
    lua_close(state_);
}

Combatant* ScriptHost::Find(int index) const {
    const auto found = combatants_.find(index);
    if (found != combatants_.end()) return found->second;
    if (battle_) {
        for (Combatant* combatant : battle_->combatants) {
            if (combatant->index == index) return combatant;
        }
    }
    return nullptr;
}

bool ScriptHost::Load(const std::string& code, const std::string& source) {
    if (luaL_loadbuffer(state_, source.data(), source.size(), code.c_str()) != 0 ||
        lua_pcall(state_, 0, 0, 0) != 0) {
        errors_.emplace_back(lua_tostring(state_, -1));
        lua_settop(state_, 0);
        return false;
    }
    return true;
}

bool ScriptHost::LoadFile(const std::string& code, const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        errors_.push_back("file non leggibile: " + path);
        return false;
    }
    return Load(code, std::string(std::istreambuf_iterator<char>(in), {}));
}

bool ScriptHost::LoadStandardScripts(const std::string& assets_dir) {
    bool loaded = true;
    for (const char* name : {"StandardConstants", "StandardUtilityScripts", "GridUtilities", "GetRandomGrid",
                             "GridPatterns"}) {
        loaded = LoadFile(name, assets_dir + "/Scripts/" + name + ".lua") && loaded;
    }
    return loaded;
}

void ScriptHost::DefineEffect(const std::string& code, EffectDefinition definition) {
    effects_[code] = std::move(definition);
}

bool ScriptHost::AddEffect(Combatant& combatant, const std::string& code, int duration) {
    const auto found = effects_.find(code);
    if (found == effects_.end()) return false;
    const EffectDefinition& definition = found->second;
    AddStatusEffect(combatant, {code, duration < 0 ? definition.duration : duration, Hooks(definition.object)},
                    definition.max_stack);
    return true;
}

int ScriptHost::CallBattleFunction(const std::string& table, const std::string& function, int first, int second,
                                   bool has_second, bool want_result, Combatant* owner, Combatant* other) {
    const auto previous = combatants_;
    if (owner) combatants_[owner->index] = owner;
    if (other) combatants_[other->index] = other;
    const int top = lua_gettop(state_);
    int result = want_result ? -1 : 0;
    lua_pushstring(state_, table.c_str());
    lua_gettable(state_, LUA_GLOBALSINDEX);
    if (!lua_istable(state_, -1)) {
        errors_.push_back("tabella non definita: " + table);
    } else {
        lua_pushstring(state_, function.c_str());
        lua_gettable(state_, -2);
        if (lua_isfunction(state_, -1)) {
            lua_pushnumber(state_, static_cast<lua_Number>(first));
            if (has_second) lua_pushnumber(state_, static_cast<lua_Number>(second));
            if (lua_pcall(state_, has_second ? 2 : 1, want_result ? 1 : 0, 0) != 0) {
                errors_.emplace_back(lua_tostring(state_, -1));
            } else if (want_result) {
                if (lua_isnumber(state_, -1)) {
                    result = static_cast<int>(lua_tonumber(state_, -1));
                } else {
                    errors_.push_back("risultato non numerico: " + table + "." + function);
                    result = 0;
                }
            }
        }
    }
    lua_settop(state_, top);
    combatants_ = previous;
    return result;
}

bool ScriptHost::CastSpell(const std::string& code, Combatant& caster, Combatant& other,
                           const std::array<int, 4>& cost) {
    spell_cost_ = cost;
    spell_paid_ = false;
    CallBattleFunction(code, "CastSpell", caster.index, 0, false, false, &caster, &other);
    return spell_paid_;
}

void ScriptHost::SetBattleScript(const BattleScript& script) {
    battle_script_ = !script.table.empty();
    if (script.table.empty()) {
        SetBattleScriptHooks({});
        SetGemSource({});
        return;
    }
    std::vector<Hook> hooks;
    const auto add = [&](HookKind kind, const std::string& function) {
        if (function.empty()) return;
        hooks.push_back({kind, [this, table = script.table, function, kind](int value, int, Combatant& owner,
                                                                         Combatant& other) {
                             // StartTurn passa (personaggio, turno); gli altri solo il personaggio. [Verificato in
                             // gioco] la lezione scritta per il turno 1 compare al primo turno dell'eroe, anche quando
                             // inizia lui: il turno 0 vale 1 ([Ipotesi] il punto in cui l'originale lo fa).
                             const int turn = kind == HookKind::StartTurn ? std::max(value, 1) : value;
                             CallBattleFunction(table, function, owner.index, turn, kind == HookKind::StartTurn,
                                                false, &owner, &other);
                             return value;
                         }});
    };
    add(HookKind::StartTurn, script.start_turn);
    add(HookKind::StartBattle, script.start_battle);
    add(HookKind::Victory, script.victory);
    add(HookKind::Defeat, script.defeat);
    add(HookKind::Match4, script.match4);
    add(HookKind::Match5, script.match5);
    SetBattleScriptHooks(std::move(hooks));
    if (script.gem.empty()) {
        SetGemSource({});
    } else {
        SetGemSource([this, table = script.table, function = script.gem](bool initial) {
            return CallBattleFunction(table, function, initial ? 1 : 0, 0, false, true, nullptr, nullptr);
        });
    }
}

std::vector<Hook> ScriptHost::Hooks(const std::string& code) {
    std::vector<Hook> hooks;
    const int top = lua_gettop(state_);  // può essere chiamata durante l'esecuzione di uno script
    const std::string table = code.size() == 4 && code[0] == 'J' ? "JXXX" : code;
    for (const HookKind kind : kKinds) {
        lua_pushstring(state_, table.c_str());
        lua_gettable(state_, LUA_GLOBALSINDEX);
        if (lua_istable(state_, -1)) {
            lua_pushstring(state_, HookName(kind));
            lua_gettable(state_, -2);
            if (lua_isfunction(state_, -1)) {
                hooks.push_back({kind, [this, code, kind](int value, int element, Combatant& owner,
                                                          Combatant& other) {
                                     return Call(code, kind, value, element, owner, other);
                                 }});
            }
        }
        lua_settop(state_, top);
    }
    return hooks;
}

void ScriptHost::ItemActivated() {
    PlaySound("snd_useitem");
    if (!item_shown_ || owners_.empty()) return;
    const Combatant& owner = *owners_.back();
    for (int slot = 0; slot < 4; ++slot) {
        if (owner.items[static_cast<std::size_t>(slot)] == current_item()) item_shown_(owner.index, slot);
    }
}

int ScriptHost::Call(const std::string& code, HookKind kind, int value, int element, Combatant& owner,
                     Combatant& other) {
    const auto previous = combatants_;
    combatants_[owner.index] = &owner;
    combatants_[other.index] = &other;
    const int top = lua_gettop(state_);
    items_.push_back(code);
    owners_.push_back(&owner);

    lua_pushstring(state_, (code.size() == 4 && code[0] == 'J' ? "JXXX" : code.c_str()));
    lua_gettable(state_, LUA_GLOBALSINDEX);
    lua_pushstring(state_, HookName(kind));
    lua_gettable(state_, -2);

    int arguments = 0;
    const auto push = [&](int number) {
        lua_pushnumber(state_, static_cast<lua_Number>(number));
        ++arguments;
    };
    const bool event = kind == HookKind::StartTurn || kind == HookKind::ExtraTurn || kind == HookKind::Match4 ||
                       kind == HookKind::Match5 || kind == HookKind::StartBattle || kind == HookKind::Victory ||
                       kind == HookKind::Defeat || kind == HookKind::CastSpell || kind == HookKind::EnemyCastSpell;
    if (!event) push(value);
    if (event) {  // (personaggio) o (personaggio, turno)
        push(owner.index);
        if (kind == HookKind::StartTurn) push(value);
        if (kind == HookKind::EnemyCastSpell) push(other.index);  // (personaggio, avversario)
    } else if (kind == HookKind::ReceiveDamage) {  // (danno, attaccante, bersaglio)
        push(other.index);
        push(owner.index);
    } else if (kind == HookKind::GiveDamage) {
        push(owner.index);
        push(other.index);
    } else {
        push(owner.index);
        if (kind == HookKind::QuerySkill || kind == HookKind::ReceiveMana || kind == HookKind::QueryResistance) {
            push(element);
        }
    }

    int result = value;
    if (lua_pcall(state_, arguments, 1, 0) != 0) {
        errors_.emplace_back(lua_tostring(state_, -1));  // il valore resta invariato
    } else if (!event) {
        // [Letta] per l'oro: troncato a intero; un risultato non numerico vale 0.
        result = lua_isnumber(state_, -1) ? static_cast<int>(lua_tonumber(state_, -1)) : 0;
    }
    lua_settop(state_, top);
    items_.pop_back();
    owners_.pop_back();
    combatants_ = previous;
    return result;
}

}  // namespace wargstone
