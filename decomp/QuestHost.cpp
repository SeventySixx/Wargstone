#include "QuestHost.hpp"

#include <cstring>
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
    const TextLibrary* texts = Host(L).context().texts;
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

// [Read] 0x001c7098 / 0x001c7c30: (quest, battle index, hero level).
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
    // [Read] 0x001caf00: without all three texts the game reports the error and shows nothing.
    if (!lua_isstring(L, 1) || !lua_isstring(L, 2) || !lua_isstring(L, 3)) return 0;
    QuestRequest request;
    request.kind = QuestRequestKind::Message;
    request.title = Str(L, 1);
    request.text = Str(L, 2);
    request.location = Str(L, 3);
    Host(L).requests().push_back(request);
    return 0;
}

// QUEST_REWARD_MENU(title, text) and QUEST_REWARD_MENU_CALLBACK(title, text, quest, function).
int RewardMenu(lua_State* L) {
    QuestRequest request;
    request.kind = QuestRequestKind::RewardMenu;
    request.title = Str(L, 1);
    request.text = Str(L, 2);
    request.callback = Str(L, 4);
    Host(L).requests().push_back(request);
    return 0;
}

// QUEST_MESSAGE_CALLBACK(title, text, place, quest, function).
int MessageCallback(lua_State* L) {
    QuestRequest request;
    request.kind = QuestRequestKind::Message;
    request.title = Str(L, 1);
    request.text = Str(L, 2);
    request.location = Str(L, 3);
    request.callback = Str(L, 5);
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

// [Read] 0x001c7320: like QUEST_BATTLE (quest, index, level), then the script functions to call during the fight
// (lessons of the first quest).
int BattleCustom(lua_State* L) {
    Battle(L, false);
    Host(L).requests().back().script = {Str(L, 4), Str(L, 5), Str(L, 6), Str(L, 7),
                                        Str(L, 8), Str(L, 9), Str(L, 10), Str(L, 11)};
    return 0;
}

int TutorialActive(lua_State* L) {
    lua_pushnumber(L, Host(L).context().tutorials ? 1.0f : 0.0f);
    return 1;
}

// The hint opens after the screens already requested.
int TutorialOpen(lua_State* L) {
    QuestRequest request;
    request.kind = QuestRequestKind::Tutorial;
    request.text = Str(L, 1);
    Host(L).requests().push_back(request);
    return 0;
}

template <QuestRequestKind kind>
int Screen(lua_State* L) {
    QuestRequest request;
    request.kind = kind;
    request.location = Str(L, 1);
    request.file = Str(L, 1);
    Host(L).requests().push_back(request);
    return 0;
}

int Push(lua_State* L, int value) {
    lua_pushnumber(L, static_cast<lua_Number>(value));
    return 1;
}

int RewardXp(lua_State* L) {
    Host(L).RewardXp(Num(L, 1));
    return 0;
}
int RewardGold(lua_State* L) {
    Host(L).RewardGold(Num(L, 1));
    return 0;
}
// [Read] 0x00140930 and 0x001c6930: the item goes into the inventory with the rule of 0x0018b518.
int GiveItem(lua_State* L) {
    AcquireItem(Host(L).hero(), Str(L, 1), Host(L).context().items);
    return 0;
}
int GiveReward(lua_State* L) {
    GiveItem(L);
    Host(L).RewardItem(Str(L, 1));
    return 0;
}
int TakeItem(lua_State* L) {
    RemoveItem(Host(L).hero(), Str(L, 1));
    return 0;
}
int HeroHasItem(lua_State* L) { return Push(L, HasItem(Host(L).hero(), Str(L, 1))); }
int HeroHasAward(lua_State* L) { return Push(L, HasAward(Host(L).hero(), Str(L, 1))); }
int HeroHasCompanion(lua_State* L) { return Push(L, HasCompanion(Host(L).hero(), Str(L, 1))); }
int HeroCompanionSelected(lua_State* L) { return Push(L, CompanionSelected(Host(L).hero(), Str(L, 1))); }
int JoinCompanion(lua_State* L) {
    AddCompanion(Host(L).hero(), Str(L, 1));
    return 0;
}
int LeaveCompanion(lua_State* L) {
    RemoveCompanion(Host(L).hero(), Str(L, 1));
    return 0;
}
int GiveAward(lua_State* L) {
    Host(L).AddAward(Str(L, 1));
    return 0;
}
// [Read] 0x001c6f78: writes straight into the skill (+0x34).
int AddSkill(lua_State* L) {
    const int skill = Num(L, 1);
    if (skill >= 0 && skill < 7) Host(L).hero().skills[skill] += Num(L, 2);
    return 0;
}
int Complete(lua_State* L) {
    Host(L).Complete(Str(L, 1));
    return 0;
}
int Abandon(lua_State* L) {
    Host(L).Abandon(Str(L, 1));
    return 0;
}
// [Read] 0x001c8bc0: records quest, place and number in the hero; OnCompleteAction arrives later (ResumePart). Without
// the third argument (Q3I3, Q3W2) the game reports the error and does nothing.
int CompletePart(lua_State* L) {
    if (!lua_isnumber(L, 3)) return 0;
    SaveBytes<9>& part = Host(L).hero().last_part;
    part = {};
    const std::string quest = Str(L, 1), place = Str(L, 2);
    std::copy_n(quest.begin(), std::min<std::size_t>(quest.size(), 4), part.begin());
    std::copy_n(place.begin(), std::min<std::size_t>(place.size(), 4), part.begin() + 4);
    part[8] = static_cast<std::uint8_t>(Num(L, 3));
    return 0;
}
int CountDone(lua_State* L) { return Push(L, QuestDone(Host(L).hero(), Str(L, 1))); }
int GetGold(lua_State* L) { return Push(L, Host(L).hero().gold); }
int SpendGold(lua_State* L) {
    SaveHero& hero = Host(L).hero();
    hero.gold = std::max(hero.gold - Num(L, 1), 0);
    return 0;
}
int GetDate(lua_State* L) { return Push(L, Host(L).hero().date); }
int Visibility(lua_State* L) {
    SetVisible(Host(L).hero(), Str(L, 1), Num(L, 2) != 0);
    return 0;
}
int Visible(lua_State* L) { return Push(L, IsVisible(Host(L).hero(), Str(L, 1))); }
int CityStatus(lua_State* L) {
    SetCityStatus(Host(L).hero(), Str(L, 1), Num(L, 2));
    return 0;
}
int OpenRuin(lua_State* L) {
    AddRuin(Host(L).hero(), Str(L, 1));
    return 0;
}
int CloseRuin(lua_State* L) {
    FinishRuin(Host(L).hero(), Str(L, 1));
    return 0;
}
int EncounterAdd(lua_State* L) {
    AddEncounter(Host(L).hero(), Str(L, 1));
    return 0;
}
int EncounterGet(lua_State* L) {
    QuestHost& host = Host(L);
    lua_pushstring(L, EncounterAt(host.hero(), host.context().encounters, Str(L, 1), Str(L, 2)).c_str());
    return 1;
}
int EncounterRemove(lua_State* L) {
    QuestHost& host = Host(L);
    RemoveEncounter(host.hero(), EncounterAt(host.hero(), host.context().encounters, Str(L, 1), Str(L, 2)));
    return 0;
}
int LoadInt(lua_State* L) { return Push(L, Host(L).loaded()); }
int SaveInt(lua_State* L) {
    Host(L).Store(Num(L, 1));
    return 0;
}
int RandomSync(lua_State* L) { return Push(L, Host(L).dice().Roll(Num(L, 1), Num(L, 2))); }
int Percentile(lua_State* L) { return Push(L, Host(L).dice().Roll(1, 100)); }
// Encounters: 0x001c5698 (battle of type 2), 0x001c5a80 and 0x001c64f8.
int RoadBattle(lua_State* L) {
    Host(L).EncounterBattle(Str(L, 2), Num(L, 3) != 0);
    return 0;
}
int RoadContinue(lua_State* L) {
    Host(L).EncounterChoice(1);
    return 0;
}
int RoadTurnBack(lua_State* L) {
    Host(L).EncounterChoice(-1);
    return 0;
}
int RoadRemove(lua_State* L) {
    RemoveEncounter(Host(L).hero(), Str(L, 1));
    return 0;
}
int HeroLevel(lua_State* L) { return Push(L, Host(L).hero().level); }
// The map (update, stopping the journey) and the on-screen lessons are not there yet.
int Nothing(lua_State*) { return 0; }
int Zero(lua_State* L) { return Push(L, 0); }
// [Read] 0x001c2cb8 and the other IS_ functions push a boolean (0x0024aee0): in Lua the number 0 is true.
int False(lua_State* L) {
    lua_pushboolean(L, 0);
    return 1;
}
// For the items on the rewards: after a battle the game leaves the game marked as finished.
int GameOver(lua_State* L) {
    lua_pushboolean(L, 1);
    return 1;
}

}  // namespace

QuestHost::QuestHost(SaveHero& hero, const QuestContext& context)
    : state_(lua_open()), hero_(hero), context_(context), dice_(context.seed) {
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
        {"GET_RANDOM_SYNC", RandomSync},
        {"GET_GAME_ID", Zero},
        {"IS_DEMO", False},
        {"IS_GAME_OVER", GameOver},
        {"PERCENTILE_CHANCE_SYNC", Percentile},
        {"PERCENTILE_CHANCE", Percentile},
        {"QUEST_HERO_LEVEL", HeroLevel},
        {"QUEST_ENCOUNTER_BATTLE", RoadBattle},
        {"QUEST_ENCOUNTER_CONTINUE", RoadContinue},
        {"QUEST_ENCOUNTER_TURNBACK", RoadTurnBack},
        {"QUEST_ENCOUNTER_REMOVE", RoadRemove},
        {"NOTIFY_OF_ACTIVATED_ITEM", Nothing},
        {"EXTRA_TURN", Nothing},
        {"ADD_TEXT_MESSAGE2", Nothing},
        {"IS_MENU_OPEN", False},
        {"IS_SPELL_CASTABLE", False},
        {"GET_NUM_SPELLS", Zero},
        {"TUTORIAL_ACTIVE", TutorialActive},
        {"TUTORIAL_OPEN", TutorialOpen},
        {"TUTORIAL_GLOW_WIDGET", Nothing},
        {"TUTORIAL_GAME_SET_GEMS", Nothing},
        {"TUTORIAL_OPPTUTE_SWAP", Nothing},
        {"TUTORIAL_OPPTUTE_SPELL", Nothing},
        {"TUTORIAL_OPPTUTE_GEM", Nothing},
        {"SET_ILLEGAL_MOVE_DAMAGE_ENABLED", Nothing},
        {"SET_WILDCARD_CHANCE_ENABLED", Nothing},
        {"SET_EXTRATURN_CHANCE_ENABLED", Nothing},
        {"SET_DAMAGE_MULTIPLIER_ENABLED", Nothing},
        {"SET_45_PATTERN_ENABLED", Nothing},
        {"QUEST_CONVERSATION", Conversation},
        {"QUEST_BATTLE", BattleCapture},
        {"QUEST_BATTLE_NOCAPTURE", BattleNoCapture},
        {"QUEST_BATTLE_CUSTOM", BattleCustom},
        {"QUEST_MESSAGE", Message},
        {"QUEST_MESSAGE_CALLBACK", MessageCallback},
        {"QUEST_REWARD_MENU", RewardMenu},
        {"QUEST_REWARD_MENU_CALLBACK", RewardMenu},
        {"QUEST_COMPANION_MESSAGE", CompanionMessage},
        {"QUEST_MOVE", Screen<QuestRequestKind::Move>},
        {"QUEST_CUTSCENE", Screen<QuestRequestKind::Cutscene>},
        {"QUEST_ROLL_CREDITS", Screen<QuestRequestKind::Credits>},
        {"QUEST_STOP_MOVEMENT", Nothing},
        {"QUEST_UPDATE_MAP", Nothing},
        {"QUEST_REWARD_XP", wargstone::RewardXp},
        {"QUEST_REWARD_GOLD", wargstone::RewardGold},
        {"QUEST_REWARD_ITEM", GiveReward},
        {"QUEST_REWARD_ITEM_WITH_TEXT", GiveReward},
        {"QUEST_ADD_ITEM", GiveItem},
        {"QUEST_REMOVE_ITEM", TakeItem},
        {"QUEST_HERO_HAS_ITEM", HeroHasItem},
        {"QUEST_ADD_AWARD", GiveAward},
        {"QUEST_ADD_SKILL", AddSkill},
        {"QUEST_HERO_HAS_AWARD", HeroHasAward},
        {"QUEST_ADD_COMPANION", JoinCompanion},
        {"QUEST_REMOVE_COMPANION", LeaveCompanion},
        {"QUEST_HERO_HAS_COMPANION", HeroHasCompanion},
        {"QUEST_HERO_HAS_COMPANION_SELECTED", HeroCompanionSelected},
        {"QUEST_COMPLETE", wargstone::Complete},
        {"QUEST_COMPLETE_PART", CompletePart},
        {"QUEST_ABANDON", wargstone::Abandon},
        {"QUEST_COUNT_DONE", CountDone},
        {"QUEST_GET_GOLD", GetGold},
        {"QUEST_SPEND_GOLD", SpendGold},
        {"QUEST_GET_DATE", GetDate},
        {"QUEST_SET_VISIBILITY", Visibility},
        {"QUEST_IS_VISIBLE", Visible},
        {"QUEST_SET_CITY_STATUS", CityStatus},
        {"QUEST_ADD_RUIN", OpenRuin},
        {"QUEST_SET_RUIN_DONE", CloseRuin},
        {"QUEST_ENCOUNTER_ADD", EncounterAdd},
        {"QUEST_ENCOUNTER_GET_AT", EncounterGet},
        {"QUEST_ENCOUNTER_REMOVE_AT", EncounterRemove},
        {"QUEST_LOAD_INT", LoadInt},
        {"QUEST_SAVE_INT", SaveInt},
    };
    for (const auto& [name, function] : functions) lua_register(state_, name, function);
    // The game has the "os" library (with "io", liolib.c); the scripts only need os.time (QS02), and we give nothing
    // else.
    lua_newtable(state_);
    lua_pushstring(state_, "time");
    lua_pushcfunction(state_, Zero);
    lua_rawset(state_, -3);
    lua_setglobal(state_, "os");
    if (!context_.script_dir.empty()) {
        RunFile(context_.script_dir + "/Scripts/StandardConstants.lua", "StandardConstants");
        RunFile(context_.script_dir + "/Scripts/StandardUtilityScripts.lua", "StandardUtilityScripts");
    }
}

QuestHost::~QuestHost() { lua_close(state_); }

bool QuestHost::RunFile(const std::string& path, const std::string& name) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    const std::string source(std::istreambuf_iterator<char>(in), {});
    const int top = lua_gettop(state_);
    const bool ok = luaL_loadbuffer(state_, source.data(), source.size(), name.c_str()) == 0 &&
                    lua_pcall(state_, 0, 0, 0) == 0;
    if (!ok) error_ = lua_tostring(state_, -1);
    lua_settop(state_, top);
    return ok;
}

bool QuestHost::Load(const std::string& code, const std::string& source_path) {
    code_ = code;
    if (!RunFile(source_path, code)) return false;
    Call("OnInit", {}, std::nullopt, 0);  // a script may not have it
    return error_.empty();
}

// Calls object.function() without touching the stack of whoever is already inside a call.
void QuestHost::CallObject(const std::string& object, const char* function) {
    const int top = lua_gettop(state_);
    lua_getglobal(state_, object.c_str());
    if (lua_istable(state_, -1)) {
        lua_pushstring(state_, function);
        lua_gettable(state_, -2);
        if (lua_isfunction(state_, -1) && lua_pcall(state_, 0, 0, 0) != 0 && error_.empty()) {
            error_ = lua_tostring(state_, -1);
        }
    }
    lua_settop(state_, top);
}

// Calls code.function(strings..., number); leaves `results` values on the stack, even if the call fails.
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
            if (error_.empty()) error_ = lua_tostring(state_, -1);
        }
    }
    lua_settop(state_, 0);
    for (int i = 0; i < results; ++i) lua_pushnil(state_);
    return false;
}

void QuestHost::Begin() { Call("OnBegin", {}, std::nullopt, 0); }

void QuestHost::Restore(const std::vector<int>& stream, std::size_t& cursor) {
    stream_ = &stream;
    cursor_ = &cursor;
    consumed_ = 0;
    Call("OnLoad", {}, std::nullopt, 0);
    stream_ = nullptr;
    cursor_ = nullptr;
}

void QuestHost::Restore(int value) {
    const std::vector<int> stream{value};
    std::size_t cursor = 0;
    Restore(stream, cursor);
}

std::vector<int> QuestHost::State() {
    stored_.clear();
    Call("OnSave", {}, std::nullopt, 0);
    consumed_ = stored_.size();  // that is how much it takes in the stream, and how much it will read at the next Restore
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

int QuestHost::Difficulty() {
    Call("OnQueryDifficulty", {}, std::nullopt, 1);
    return Num(state_, -1);
}

void QuestHost::CancelAction(const std::string& location) { Call("OnCancelAction", {location}, std::nullopt, 0); }

void QuestHost::Callback(const std::string& function) { Call(function.c_str(), {}, std::nullopt, 0); }

void QuestHost::EnterLocation(const std::string& location) { Call("OnEnterLocation", {location}, std::nullopt, 0); }

// [Read] cMapMenu 0x00133d48 and 0x0018dd80: when there are no open windows, the recorded part is read, reset and
// passed to OnCompleteAction.
bool QuestHost::ResumePart() {
    SaveBytes<9>& part = hero_.last_part;
    const char* text = reinterpret_cast<const char*>(part.data());
    if (std::string(text, strnlen(text, 4)) != code_) return false;
    const std::string place(text + 4, strnlen(text + 4, 4));
    const bool success = part[8] == 1;
    part = {};
    CompleteAction(place, success);
    return true;
}

void QuestHost::Complete(const std::string& code) {
    // [Read] 0x00193908: first OnEnd, then the quest moves among the completed ones.
    if (code == code_) {
        CallObject(code_, "OnEnd");
        completed_ = true;
    }
    FinishQuest(hero_, code, true);
}

void QuestHost::Abandon(const std::string& code) {
    // [Read] 0x00193780: OnAbandon, then it counts as a failed attempt.
    if (code == code_) {
        CallObject(code_, "OnAbandon");
        abandoned_ = true;
    }
    FinishQuest(hero_, code, false);
}

// [Read] 0x0015f3a8 and 0x0018ca20: the award is added once and runs its OnAddAward.
void QuestHost::AddAward(const std::string& code) {
    if (HasAward(hero_, code)) return;
    hero_.awards.push_back(code);
    rewards_.push_back({QuestReward::Kind::Award, code});
    if (!context_.script_dir.empty() && RunFile(context_.script_dir + "/Awards/" + code + ".lua", code)) {
        CallObject(code, "OnAddAward");
    }
}

int QuestHost::CallEncounter(const std::string& code, const char* function, std::optional<int> argument) {
    const int top = lua_gettop(state_);
    lua_getglobal(state_, code.c_str());
    if (!lua_istable(state_, -1)) {
        lua_settop(state_, top);
        if (!RunFile(context_.script_dir + "/Encounters/" + code + ".lua", code)) {
            if (error_.empty()) error_ = "encounter without script: " + code;
            return 0;
        }
        lua_getglobal(state_, code.c_str());
    }
    encounter_choice_ = 0;
    int result = 0;
    if (lua_istable(state_, -1)) {
        lua_pushstring(state_, function);
        lua_gettable(state_, -2);
        if (lua_isfunction(state_, -1)) {
            if (argument) lua_pushnumber(state_, static_cast<lua_Number>(*argument));
            if (lua_pcall(state_, argument ? 1 : 0, 1, 0) == 0) {
                result = static_cast<int>(lua_tonumber(state_, -1));
            } else if (error_.empty()) {
                error_ = lua_tostring(state_, -1);
            }
        }
    }
    lua_settop(state_, top);
    return encounter_choice_ ? encounter_choice_ : result;
}

// [Read] 0x00193a98 and 0x00186348: the value goes through the worn items (0x0f or 0x10). Companions and status effects
// act only in battle.
int QuestHost::ModifyReward(const char* function, int value) {
    if (context_.script_dir.empty()) return value;
    for (const SaveEntry& item : hero_.inventory) {
        if (!(item.value & 0xff) || !RunFile(context_.script_dir + "/Items/" + item.code + ".lua", item.code)) continue;
        const int top = lua_gettop(state_);
        lua_getglobal(state_, item.code.c_str());
        if (lua_istable(state_, -1)) {
            lua_pushstring(state_, function);
            lua_gettable(state_, -2);
            if (lua_isfunction(state_, -1)) {
                lua_pushnumber(state_, static_cast<lua_Number>(value));
                lua_pushnumber(state_, 0);
                if (lua_pcall(state_, 2, 1, 0) == 0) {
                    value = static_cast<int>(lua_tonumber(state_, -1));
                } else if (error_.empty()) {
                    error_ = lua_tostring(state_, -1);
                }
            }
        }
        lua_settop(state_, top);
    }
    return value;
}

// [Read] 0x001403f0: the screen shows the script's value, the hero receives the modified one and levels up at once.
void QuestHost::Listed(QuestReward::Kind kind) {
    for (const QuestReward& reward : rewards_) {
        if (reward.kind == kind) return;
    }
    rewards_.push_back({kind, ""});
}

void QuestHost::RewardXp(int value) {
    reward_xp_ += value;
    Listed(QuestReward::Kind::Experience);
    hero_.xp = std::min(hero_.xp + ModifyReward("OnReceiveXP", value), kCap);
    if (context_.profession) levels_gained_ += hero_.LevelUp(*context_.profession);
}

// [Read] 0x0013fec8
void QuestHost::RewardGold(int value) {
    reward_gold_ += value;
    Listed(QuestReward::Kind::Gold);
    hero_.gold = std::min(hero_.gold + ModifyReward("OnReceiveGold", value), kCap);
}

}  // namespace wargstone
