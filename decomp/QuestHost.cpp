#include "QuestHost.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>

#include "Quests.hpp"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}

namespace wargstone {

namespace {

constexpr const char* kHostKey = "quest_host";
constexpr int kCap = 99999;
constexpr int kPartySize = 8;

QuestHost& Host(lua_State* L) {
    lua_pushstring(L, kHostKey);
    lua_rawget(L, LUA_REGISTRYINDEX);
    QuestHost* host = static_cast<QuestHost*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return *host;
}

std::string Str(lua_State* L, int i) { return lua_isstring(L, i) ? lua_tostring(L, i) : ""; }
int Num(lua_State* L, int i) { return static_cast<int>(lua_tonumber(L, i)); }

int GetText(lua_State* L) {
    const std::string key = Str(L, 1);
    const TextLibrary* texts = Host(L).texts();
    lua_pushstring(L, (texts ? texts->Get(key) : key).c_str());
    return 1;
}

int Conversation(lua_State* L) {
    QuestRequest request;
    request.kind = QuestRequestKind::Conversation;
    request.file = Str(L, 1);
    request.location = Str(L, 2);
    Host(L).requests().push_back(request);
    return 0;
}

// [Letta] 0x001c7098 / 0x001c7c30: (missione, indice della battaglia, livello dell'eroe).
int Battle(lua_State* L, bool capture) {
    QuestRequest request;
    request.kind = QuestRequestKind::Battle;
    request.battle = Num(L, 2);
    request.scale = Num(L, 3) != 0;
    request.capture = capture;
    Host(L).requests().push_back(request);
    return 0;
}
int BattleCapture(lua_State* L) { return Battle(L, true); }
int BattleNoCapture(lua_State* L) { return Battle(L, false); }

int Message(lua_State* L) {
    QuestRequest request;
    request.kind = QuestRequestKind::Message;
    request.title = Str(L, 1);
    request.text = Str(L, 2);
    request.location = Str(L, 3);
    Host(L).requests().push_back(request);
    return 0;
}

// QUEST_REWARD_MENU(titolo, testo[, missione, funzione]).
int RewardMenu(lua_State* L) {
    QuestRequest request;
    request.kind = QuestRequestKind::RewardMenu;
    request.title = Str(L, 1);
    request.text = Str(L, 2);
    request.callback = Str(L, 4);
    Host(L).requests().push_back(request);
    return 0;
}

int CompanionMessage(lua_State* L) {
    QuestRequest request;
    request.kind = QuestRequestKind::CompanionMessage;
    request.companion = Str(L, 1);
    Host(L).requests().push_back(request);
    return 0;
}

int RewardXp(lua_State* L) {
    Host(L).RewardXp(Num(L, 1));
    return 0;
}
int RewardGold(lua_State* L) {
    Host(L).RewardGold(Num(L, 1));
    return 0;
}
int AddCompanion(lua_State* L) {
    Host(L).AddCompanion(Str(L, 1));
    return 0;
}
int Complete(lua_State* L) {
    Host(L).Complete(Str(L, 1));
    return 0;
}
int LoadInt(lua_State* L) {
    lua_pushnumber(L, static_cast<lua_Number>(Host(L).loaded()));
    return 1;
}
int SaveInt(lua_State* L) {
    Host(L).Store(Num(L, 1));
    return 0;
}
// La mappa non c'è ancora: l'aggiornamento (percentuali) lo chiede chi chiama.
int UpdateMap(lua_State*) { return 0; }

}  // namespace

QuestHost::QuestHost(SaveHero& hero, const TextLibrary* texts) : state_(lua_open()), hero_(hero), texts_(texts) {
    luaopen_base(state_);
    luaopen_table(state_);
    luaopen_string(state_);
    luaopen_math(state_);
    lua_settop(state_, 0);
    lua_pushstring(state_, kHostKey);
    lua_pushlightuserdata(state_, this);
    lua_rawset(state_, LUA_REGISTRYINDEX);
    const std::pair<const char*, lua_CFunction> functions[] = {
        {"GET_TEXT", GetText},
        {"QUEST_CONVERSATION", Conversation},
        {"QUEST_BATTLE", BattleCapture},
        {"QUEST_BATTLE_NOCAPTURE", BattleNoCapture},
        {"QUEST_MESSAGE", Message},
        {"QUEST_REWARD_MENU", RewardMenu},
        {"QUEST_REWARD_MENU_CALLBACK", RewardMenu},
        {"QUEST_COMPANION_MESSAGE", CompanionMessage},
        {"QUEST_REWARD_XP", wargstone::RewardXp},
        {"QUEST_REWARD_GOLD", wargstone::RewardGold},
        {"QUEST_ADD_COMPANION", wargstone::AddCompanion},
        {"QUEST_COMPLETE", wargstone::Complete},
        {"QUEST_LOAD_INT", LoadInt},
        {"QUEST_SAVE_INT", SaveInt},
        {"QUEST_UPDATE_MAP", UpdateMap},
    };
    for (const auto& [name, function] : functions) lua_register(state_, name, function);
}

QuestHost::~QuestHost() { lua_close(state_); }

bool QuestHost::Load(const std::string& code, const std::string& source_path) {
    std::ifstream in(source_path, std::ios::binary);
    if (!in) return false;
    const std::string source(std::istreambuf_iterator<char>(in), {});
    code_ = code;
    if (luaL_loadbuffer(state_, source.data(), source.size(), code.c_str()) != 0 || lua_pcall(state_, 0, 0, 0) != 0) {
        error_ = lua_tostring(state_, -1);
        lua_settop(state_, 0);
        return false;
    }
    Call("OnInit", {}, std::nullopt, 0);  // uno script può non averla
    return error_.empty();
}

// Chiama code.function(stringhe..., numero); lascia `results` valori in pila, anche se la chiamata fallisce.
bool QuestHost::Call(const char* function, const std::vector<std::string>& strings, std::optional<int> number,
                     int results) {
    lua_settop(state_, 0);
    lua_getglobal(state_, code_.c_str());
    if (lua_istable(state_, -1)) {
        lua_pushstring(state_, function);
        lua_gettable(state_, -2);
        lua_remove(state_, -2);
        if (lua_isfunction(state_, -1)) {
            for (const std::string& text : strings) lua_pushstring(state_, text.c_str());
            if (number) lua_pushnumber(state_, static_cast<lua_Number>(*number));
            const int arguments = static_cast<int>(strings.size()) + (number ? 1 : 0);
            if (lua_pcall(state_, arguments, results, 0) == 0) return true;
            error_ = lua_tostring(state_, -1);
        }
    }
    lua_settop(state_, 0);
    for (int i = 0; i < results; ++i) lua_pushnil(state_);
    return false;
}

void QuestHost::Begin() { Call("OnBegin", {}, std::nullopt, 0); }

void QuestHost::Restore(int value) {
    loaded_value_ = value;
    Call("OnLoad", {}, std::nullopt, 0);
}

std::optional<int> QuestHost::State() {
    stored_.reset();
    Call("OnSave", {}, std::nullopt, 0);
    return stored_;
}

std::string QuestHost::Action(const std::string& location) {
    Call("OnQueryAction", {location}, std::nullopt, 1);
    return Str(state_, -1);
}

void QuestHost::Execute(const std::string& location) { Call("OnExecuteAction", {location}, std::nullopt, 0); }

void QuestHost::CompleteAction(const std::string& location, bool won) {
    Call("OnCompleteAction", {location}, won ? 1 : 0, 0);
}

std::string QuestHost::ProgressText() {
    Call("OnQueryProgress", {}, std::nullopt, 1);
    return Str(state_, -1);
}

int QuestHost::Percentage() {
    Call("OnQueryPercentage", {}, std::nullopt, 1);
    return Num(state_, -1);
}

void QuestHost::Callback(const std::string& function) { Call(function.c_str(), {}, std::nullopt, 0); }

void QuestHost::Complete(const std::string& code) {
    // [Letta] 0x00193908: prima OnEnd, poi la missione passa fra le concluse.
    if (code == code_) {
        const int top = lua_gettop(state_);
        lua_getglobal(state_, code_.c_str());
        lua_pushstring(state_, "OnEnd");
        lua_gettable(state_, -2);
        if (lua_isfunction(state_, -1)) lua_pcall(state_, 0, 0, 0);
        lua_settop(state_, top);
        completed_ = true;
    }
    FinishQuest(hero_, code, true);
}

// [Letta] 0x001403f0: l'esperienza si aggiunge subito. [Pianificato] modificatori di oggetti e compagni e passaggio di
// livello.
void QuestHost::RewardXp(int value) {
    reward_xp_ += value;
    hero_.xp = std::min(hero_.xp + value, kCap);
}

void QuestHost::RewardGold(int value) {
    reward_gold_ += value;
    hero_.gold = std::min(hero_.gold + value, kCap);
}

// [Letta] 0x0018d1c0: entra attivo se ce ne sono meno di 8 attivi.
void QuestHost::AddCompanion(const std::string& code) {
    int active = 0;
    for (const SaveEntry& companion : hero_.companions) {
        if (companion.code == code) return;
        active += ((companion.value >> 16) & 0xff) != 0;
    }
    hero_.companions.push_back({code, active < kPartySize ? 0x10001u : 0u});
}

}  // namespace wargstone
