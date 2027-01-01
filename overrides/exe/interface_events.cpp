// The Events that scripts answer and send, read from the original. Left out: those with arguments that the menus don't
// use; scripts find nil for them.
#include "interface_events.h"
#include <algorithm>
#include <cstring>
#include <vector>

int l_Count(lua_State* L);
int l_RemoveAll(lua_State* L);

namespace {

// Arguments: i number, b boolean, s text, n text of up to 63 characters, t of up to 255,
// w of up to 259, f fraction, U SystemUpdateUI's,
// ! only the engine sends it, ~ a sound, which nothing plays yet
struct Kind {
    const char* name;
    const char* arguments;
};
const Kind s_kinds[] = {
    {"AppInitComplete", ""}, {"DontRecordCommandStreams", ""}, {"RecordCommandStreams", ""}, {"WonderTogglePlacement", ""},
    {"ToggleDisplayUnits", ""}, {"LandmarkLibrarySwap", ""}, {"UnitLibrarySwap", ""}, {"SequenceGameInitComplete", ""},
    {"SerialEventTest", ""}, {"SerialEventTestAnimations", ""}, {"SerialEventStartGame", ""}, {"SerialEventCameraBack", ""},
    {"SerialEventCameraStartMovingBack", ""}, {"SerialEventCameraStopMovingBack", ""}, {"SerialEventCameraForward", ""},
    {"SerialEventCameraStartMovingForward", ""}, {"SerialEventCameraStopMovingForward", ""}, {"SerialEventCameraLeft", ""},
    {"SerialEventCameraStartMovingLeft", ""}, {"SerialEventCameraStopMovingLeft", ""}, {"SerialEventCameraRight", ""},
    {"SerialEventCameraStartMovingRight", ""}, {"SerialEventCameraStopMovingRight", ""}, {"CameraStartRotatingCW", ""},
    {"CameraStopRotatingCW", ""}, {"CameraStartRotatingCCW", ""}, {"CameraStopRotatingCCW", ""}, {"CameraStartPitchingUp", ""},
    {"CameraStopPitchingUp", ""}, {"CameraStartPitchingDown", ""}, {"CameraStopPitchingDown", ""}, {"SerialEventHexGridOn", ""},
    {"SerialEventHexGridOff", ""}, {"ClearHexHighlights", ""}, {"SerialEventEnterCityScreen", ""},
    {"SerialEventExitCityScreen", ""}, {"EventOpenOptionsScreen", ""}, {"UnitSelectionCleared", ""}, {"GoldenAgeStarted", ""},
    {"GoldenAgeEnded", ""}, {"GameOptionsChanged", ""}, {"GraphicsOptionsChanged", ""}, {"SerialEventLeaderToggleDebugCam", ""},
    {"ExitToMainMenu", ""}, {"ActivePlayerTurnStart", ""}, {"ActivePlayerTurnEnd", ""}, {"RemotePlayerTurnStart", ""},
    {"RemotePlayerTurnEnd", ""}, {"AILeaderMessage", ""}, {"SerialEventCityScreenDirty", ""}, {"SerialEventCityInfoDirty", ""},
    {"SerialEventCityHexHighlightDirty", ""}, {"EventPoliciesDirty", ""}, {"SerialEventInfoPaneDirty", ""},
    {"SerialEventUnitInfoDirty", ""}, {"SerialEventGameDataDirty", ""}, {"SerialEventTurnTimerDirty", ""},
    {"SerialEventResearchDirty", ""}, {"SerialEventEndTurnDirty", ""}, {"SerialEventScoreDirty", ""},
    {"SerialEventEspionageScreenDirty", ""}, {"SerialEventLeagueScreenDirty", ""}, {"SerialEventGreatWorksScreenDirty", ""},
    {"ClearDiplomacyTradeTable", ""}, {"RemoveAllArrowsEvent", ""}, {"AdvisorDisplayHide", ""},
    {"MultiplayerConnectionComplete", ""}, {"MultiplayerConnectionFailed", ""}, {"MultiplayerJoinRoomAttempt", ""},
    {"MultiplayerJoinRoomComplete", ""}, {"MultiplayerGameLobbyInvite", ""}, {"MultiplayerGameServerInvite", ""},
    {"MultiplayerGameLaunched", ""}, {"MultiplayerProfileDisconnected", ""}, {"MultiplayerProfileFailed", ""},
    {"MultiplayerGameListClear", ""}, {"MultiplayerGameListComplete", ""}, {"MultiplayerNetRegistered", ""},
    {"MultiplayerGamePlayerUpdated", ""}, {"MultiplayerGameLastPlayer", ""}, {"PreGameDirty", ""},
    {"MultiplayerPingTimesChanged", ""}, {"MultiplayerHotJoinStarted", ""}, {"MultiplayerHotJoinCompleted", ""},
    {"LoadScreenClose", ""}, {"ParticleEffectReloadRequested", ""}, {"ParticleEffectStatsRequested", ""},
    {"ClearUnitMoveHexRange", ""}, {"StartUnitMoveHexRange", ""}, {"EndUnitMoveHexRange", ""},
    {"AudioAdvanceCurrentPlaylistTrack", ""}, {"AudioRewindCurrentPlaylistTrack", ""}, {"BeforeModsActivate", ""},
    {"AfterModsActivate", ""}, {"BeforeModsDeactivate", ""}, {"AfterModsDeactivate", ""}, {"UserRequestClose", ""},
    {"LeavingLeaderViewMode", ""},
    {"SystemUpdateUI", "U"}, {"FrontEndPopup", "t"}, {"AIProcessingStartedForPlayer", "in"},
    {"AIProcessingEndedForPlayer", "in"}, {"NewGameTurn", "i"}, {"ConnectedToNetworkHost", "i"},
    {"MultiplayerGamePlayerDisconnected", "i"}, {"MultiplayerGameHostMigration", "i"}, {"MultiplayerGameAbandoned", "i"},
    {"SerialEventDawnOfManHide", "i"}, {"SerialEventDawnOfManShow", "i"}, {"PlayerVersionMismatchEvent", "isb"},
    {"PlayerChoseToLoadGame", "sb"}, {"MultiplayerJoinRoomFailed", "is"}, {"MultiplayerGameListUpdated", "iiii"},
    {"SearchForPediaEntry", "w"}, {"GoToPediaHomePage", "i"}, {"AudioVolumeChanged", "if"},
    {"GameMessageChat", "!"}, {"GameplaySetActivePlayer", "!"}, {"AudioPlay2DSound", "~"},
};

struct Value {
    char type;
    int number;
    std::string text;
    float fraction = 0;
};

// One thread's functions for one event
struct Listener {
    const Kind* kind;
    lua_State* thread; // its table of globals has _Event
    bool added;
};

struct Sent {
    const Kind* kind;
    std::vector<Value> values;
};

std::vector<Listener*> s_listeners; // in the order they were added
std::vector<Sent> s_sent;
std::vector<std::pair<std::string, std::function<void()>>> s_handlers;

std::string Text(lua_State* L, int index, size_t most)
{
    const char* const text = lua_tostring(L, index);
    return std::string(text ? text : "").substr(0, most);
}

// 006dcca0. What follows the text goes to a number or a text, by its place.
std::vector<Value> ReadSystemUpdate(lua_State* L)
{
    std::vector<Value> values = {{'i', (int)lua_tointeger(L, 1), ""}, {'s', 0, std::string(luaL_optstring(L, 2, "")).substr(0, 255)},
        {'i', 0, ""}, {'i', 0, ""}, {'s', 0, ""}, {'s', 0, ""}};
    for (int i = 3; i <= lua_gettop(L) && i < 5; ++i) {
        switch (lua_type(L, i)) {
        case LUA_TBOOLEAN: values[i - 1].number = lua_toboolean(L, i); break;
        case LUA_TNUMBER: values[i - 1].number = (int)lua_tonumber(L, i); break;
        case LUA_TSTRING: values[i + 1].text = Text(L, i, 255); break;
        default: luaL_argerror(L, i, "Argument must be [boolean, number, or string]."); break;
        }
    }
    return values;
}

std::vector<Value> Read(lua_State* L, const Kind& kind)
{
    if (kind.arguments[0] == 'U')
        return ReadSystemUpdate(L);
    if (kind.arguments[0] == '!')
        luaL_error(L, "Don't call this");
    std::vector<Value> values;
    for (int i = 1; kind.arguments[i - 1]; ++i) {
        switch (kind.arguments[i - 1]) {
        case 'i': values.push_back({'i', (int)lua_tointeger(L, i), ""}); break;
        case 'b': values.push_back({'b', lua_toboolean(L, i), ""}); break;
        case 's': values.push_back({'s', 0, Text(L, i, std::string::npos)}); break;
        case 'f': values.push_back({'f', 0, "", (float)lua_tonumber(L, i)}); break;
        case 'w': values.push_back({'s', 0, Text(L, i, 259)}); break;
        case 'n': values.push_back({'s', 0, Text(L, i, 63)}); break;
        case 't': values.push_back({'s', 0, Text(L, i, 255)}); break;
        default: break;
        }
    }
    return values;
}

// 006ff340 and the others like it
int CallDispatch(lua_State* L)
{
    const Sent& sent = *static_cast<const Sent*>(lua_touserdata(L, 1));
    lua_getglobal(L, "_Event");
    lua_getfield(L, -1, "Dispatch");
    if (!lua_isfunction(L, -1))
        return 0;
    for (const Value& value : sent.values) {
        if (value.type == 'i')
            lua_pushinteger(L, value.number);
        else if (value.type == 'f')
            lua_pushnumber(L, value.fraction);
        else if (value.type == 'b')
            lua_pushboolean(L, value.number);
        else
            lua_pushstring(L, value.text.c_str());
    }
    lua_call(L, (int)sent.values.size(), 0);
    return 0;
}

void Deliver(const Sent& sent)
{
    const auto handlers = s_handlers;
    for (const auto& handler : handlers) {
        if (handler.first == sent.kind->name)
            handler.second();
    }
    const std::vector<Listener*> listeners = s_listeners;
    for (Listener* listener : listeners) {
        if (std::find(s_listeners.begin(), s_listeners.end(), listener) != s_listeners.end() && listener->kind == sent.kind)
            CallProtected_0086ac00(listener->thread, CallDispatch, const_cast<Sent*>(&sent));
    }
}

const Kind& GetKind(lua_State* L) { return *static_cast<const Kind*>(lua_touserdata(L, lua_upvalueindex(2))); }

// 00708860: at the end of the frame
int Call(lua_State* L)
{
    const std::vector<Value> values = Read(L, GetKind(L));
    s_sent.push_back({&GetKind(L), values});
    return 0;
}

// 007088b0
int CallImmediate(lua_State* L)
{
    Deliver({&GetKind(L), Read(L, GetKind(L))});
    return 0;
}

Listener* GetListener(lua_State* L)
{
    lua_getfield(L, lua_upvalueindex(1), "event_handle");
    Listener* const listener = static_cast<Listener*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return listener;
}

// 00732f50
int Add(lua_State* L)
{
    Listener* const listener = GetListener(L);
    if (!listener->added)
        s_listeners.push_back(listener);
    listener->added = true;
    lua_pushvalue(L, -1);
    lua_rawseti(L, lua_upvalueindex(1), (int)lua_objlen(L, lua_upvalueindex(1)) + 1);
    return 1;
}

void Forget(Listener* listener)
{
    s_listeners.erase(std::remove(s_listeners.begin(), s_listeners.end(), listener), s_listeners.end());
    listener->added = false;
}

// 0071d490
int Remove(lua_State* L)
{
    const int count = (int)lua_objlen(L, lua_upvalueindex(1));
    lua_settop(L, 1);
    for (int i = 1; i <= count; ++i) {
        lua_rawgeti(L, lua_upvalueindex(1), i);
        const bool same = lua_rawequal(L, -1, 1) != 0;
        lua_pop(L, 1);
        for (int k = i; same && k <= count; ++k) {
            lua_rawgeti(L, lua_upvalueindex(1), k + 1);
            lua_rawseti(L, lua_upvalueindex(1), k);
        }
    }
    if (lua_objlen(L, lua_upvalueindex(1)) == 0)
        Forget(GetListener(L));
    return 0;
}

// 006e7960
int Dispatch(lua_State* L)
{
    const unsigned int count = (unsigned int)lua_objlen(L, lua_upvalueindex(1));
    const int arguments = lua_gettop(L);
    for (unsigned int i = 1; i <= count; ++i) {
        lua_rawgeti(L, lua_upvalueindex(1), (int)i);
        for (int k = 1; k <= arguments; ++k)
            lua_pushvalue(L, k);
        lua_call(L, arguments, 0);
    }
    return 0;
}

// 00731590
int ForgetListener(lua_State* L)
{
    Forget(static_cast<Listener*>(lua_touserdata(L, 1)));
    return 0;
}

// 006e8eb0
int CallWrapper(lua_State* L)
{
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 2);
    lua_call(L, lua_gettop(L) - 2, 0);
    return 0;
}

// 0073f920, 0073f9c0, 006f6200
void PushEvent(lua_State* L, const Kind& kind)
{
    lua_newtable(L);
    const int event = lua_gettop(L);

    lua_createtable(L, 0, 1); // the functions
    lua_State* const thread = lua_newthread(L);
    lua_newtable(L);
    lua_pushvalue(L, event);
    lua_setfield(L, -2, "_Event");
    lua_setfenv(L, -2);
    lua_setfield(L, -2, "callback_thread");
    Listener* const listener = static_cast<Listener*>(lua_newuserdata(L, sizeof(Listener)));
    *listener = {&kind, thread, false};
    lua_createtable(L, 0, 1);
    lua_pushcfunction(L, ForgetListener);
    lua_setfield(L, -2, "__gc");
    lua_setmetatable(L, -2);
    lua_setfield(L, -2, "event_handle");

    const struct {
        const char* name;
        lua_CFunction call;
    } methods[] = {{"Add", Add}, {"Call", Call}, {"CallImmediate", CallImmediate}, {"Count", l_Count}, {"Dispatch", Dispatch},
        {"Remove", Remove}, {"RemoveAll", l_RemoveAll}};
    for (const auto& method : methods) {
        lua_pushvalue(L, -1);
        lua_pushlightuserdata(L, const_cast<Kind*>(&kind));
        lua_pushcclosure(L, method.call, 2);
        lua_setfield(L, event, method.name);
    }
    lua_pop(L, 1);

    lua_createtable(L, 0, 2);
    lua_newtable(L);
    lua_setfield(L, -2, "__metatable");
    lua_getfield(L, event, "Call");
    lua_pushcclosure(L, CallWrapper, 1);
    lua_setfield(L, -2, "__call");
    lua_setmetatable(L, event);
}

// 006e42f0: makes an event when it is first asked for
int FindEvent(lua_State* L)
{
    const char* const name = lua_tostring(L, 2);
    for (const Kind& kind : s_kinds) {
        if (!name || std::strcmp(kind.name, name) != 0)
            continue;
        PushEvent(L, kind);
        lua_pushvalue(L, 2);
        lua_pushvalue(L, -2);
        lua_rawset(L, 1);
        return 1;
    }
    return 0;
}

// 00758260
int GiveEventsTo(lua_State* L)
{
    FindThreadKey_0077c9d0(L, static_cast<lua_State*>(lua_touserdata(L, 1)));
    lua_newtable(L);
    lua_newtable(L);
    lua_pushcfunction(L, FindEvent);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_setfield(L, -2, "Events");
    return 0;
}

}

void GiveEvents_007582c0(lua_State* L, lua_State* thread) { CallProtected_0086ac00(L, GiveEventsTo, thread); }

void OnEvent(const char* name, std::function<void()> handler) { s_handlers.push_back({name, handler}); }

void SendEvent(const char* name)
{
    for (const Kind& kind : s_kinds) {
        if (std::strcmp(kind.name, name) == 0)
            s_sent.push_back({&kind, {}});
    }
}

// 004958b0. What is sent meanwhile waits for the next frame.
void DispatchEvents_004958b0()
{
    std::vector<Sent> sent;
    sent.swap(s_sent);
    for (const Sent& event : sent)
        Deliver(event);
}

void ForgetEvents()
{
    s_sent.clear();
    s_handlers.clear();
}
