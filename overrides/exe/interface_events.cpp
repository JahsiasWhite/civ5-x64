// The Events that scripts answer and send, from f_00702ca0, f_006f9500 and f_006de9b0 of the decomp and the original. Left out:
// those that no screen uses, CameraViewChanged, UnitDataEdited, UnitTypeChanged, ParticleEffectStatsResponse, GameplayFX and
// SpawnArrowEvent; scripts find nil for them.
#include "interface_events.h"
#include "Engine/Mods.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

int l_Count(lua_State* L);
int l_RemoveAll(lua_State* L);

namespace {

// Arguments: i number, b boolean, s text, n text of up to 63 characters, t of up to 256,
// p a path, q a path that can be left out, f fraction, l MultiplayerJoinRoomFailed's list, U SystemUpdateUI's,
// h a short number, y a byte, 7 text of up to 127, 8 of up to 256, v a hex {x, y, z} whose z follows from the others, 2 the same
// from {x, y}, 3 a hex as it is, c a colour or position {x, y, z, w}, P a popup, A an advisor's message, K a task, W text in the
// world, Y RequestYieldDisplay's, ! only the engine sends it, ~ a sound, which nothing plays yet
struct Kind {
    const char* name;
    const char* arguments;
    int queue; // emptied in this order: 0 at 0x2895500, 1 at 0x2895780, 2 at 0x2894a00, 3 at 0x1893980
};
const Kind s_kinds[] = {
    {"SequenceGameInitComplete", "", 0},
    {"SerialEventTest", "", 1}, {"SerialEventTestAnimations", "", 1}, {"SerialEventStartGame", "", 1},
    {"SerialEventCameraBack", "", 1}, {"SerialEventCameraStartMovingBack", "", 1}, {"SerialEventCameraStopMovingBack", "", 1},
    {"SerialEventCameraForward", "", 1}, {"SerialEventCameraStartMovingForward", "", 1},
    {"SerialEventCameraStopMovingForward", "", 1}, {"SerialEventCameraLeft", "", 1},
    {"SerialEventCameraStartMovingLeft", "", 1}, {"SerialEventCameraStopMovingLeft", "", 1}, {"SerialEventCameraRight", "", 1},
    {"SerialEventCameraStartMovingRight", "", 1}, {"SerialEventCameraStopMovingRight", "", 1}, {"CameraStartRotatingCW", "", 1},
    {"CameraStopRotatingCW", "", 1}, {"CameraStartRotatingCCW", "", 1}, {"CameraStopRotatingCCW", "", 1},
    {"CameraStartPitchingUp", "", 1}, {"CameraStopPitchingUp", "", 1}, {"CameraStartPitchingDown", "", 1},
    {"CameraStopPitchingDown", "", 1}, {"UnitSelectionCleared", "", 1}, {"GoldenAgeStarted", "", 1}, {"GoldenAgeEnded", "", 1},
    {"ActivePlayerTurnStart", "", 1}, {"ActivePlayerTurnEnd", "", 1}, {"RemotePlayerTurnStart", "", 1},
    {"RemotePlayerTurnEnd", "", 1}, {"AILeaderMessage", "", 1}, {"SerialEventCityScreenDirty", "", 1},
    {"SerialEventCityInfoDirty", "", 1}, {"SerialEventCityHexHighlightDirty", "", 1}, {"EventPoliciesDirty", "", 1},
    {"SerialEventInfoPaneDirty", "", 1}, {"SerialEventUnitInfoDirty", "", 1}, {"SerialEventGameDataDirty", "", 1},
    {"SerialEventTurnTimerDirty", "", 1}, {"SerialEventResearchDirty", "", 1}, {"SerialEventEndTurnDirty", "", 1},
    {"SerialEventScoreDirty", "", 1}, {"SerialEventEspionageScreenDirty", "", 1}, {"SerialEventLeagueScreenDirty", "", 1},
    {"SerialEventGreatWorksScreenDirty", "", 1}, {"ClearDiplomacyTradeTable", "", 1}, {"AdvisorDisplayHide", "", 1},
    {"PreGameDirty", "", 1}, {"NewGameTurn", "i", 1}, {"SearchForPediaEntry", "p", 1}, {"GoToPediaHomePage", "i", 1},
    {"GameplaySetActivePlayer", "!", 1},
    {"AppInitComplete", "", 2}, {"DontRecordCommandStreams", "", 2}, {"RecordCommandStreams", "", 2},
    {"WonderTogglePlacement", "", 2}, {"ToggleDisplayUnits", "", 2}, {"LandmarkLibrarySwap", "", 2}, {"UnitLibrarySwap", "", 2},
    {"GameOptionsChanged", "", 2}, {"GraphicsOptionsChanged", "", 2}, {"AIProcessingStartedForPlayer", "in", 2},
    {"AIProcessingEndedForPlayer", "in", 2},
    {"SerialEventHexGridOn", "", 3}, {"SerialEventHexGridOff", "", 3}, {"ClearHexHighlights", "", 3},
    {"SerialEventEnterCityScreen", "", 3}, {"SerialEventExitCityScreen", "", 3}, {"EventOpenOptionsScreen", "", 3},
    {"SerialEventLeaderToggleDebugCam", "", 3}, {"ExitToMainMenu", "", 3}, {"RemoveAllArrowsEvent", "", 3},
    {"MultiplayerConnectionComplete", "", 3}, {"MultiplayerConnectionFailed", "", 3}, {"MultiplayerJoinRoomAttempt", "", 3},
    {"MultiplayerJoinRoomComplete", "", 3}, {"MultiplayerGameLobbyInvite", "", 3}, {"MultiplayerGameServerInvite", "", 3},
    {"MultiplayerGameLaunched", "", 3}, {"MultiplayerProfileDisconnected", "", 3}, {"MultiplayerProfileFailed", "", 3},
    {"MultiplayerGameListClear", "", 3}, {"MultiplayerGameListComplete", "", 3}, {"MultiplayerNetRegistered", "", 3},
    {"MultiplayerGamePlayerUpdated", "", 3}, {"MultiplayerGameLastPlayer", "", 3}, {"MultiplayerPingTimesChanged", "", 3},
    {"MultiplayerHotJoinStarted", "", 3}, {"MultiplayerHotJoinCompleted", "", 3}, {"LoadScreenClose", "", 3},
    {"ParticleEffectReloadRequested", "", 3}, {"ParticleEffectStatsRequested", "", 3}, {"ClearUnitMoveHexRange", "", 3},
    {"StartUnitMoveHexRange", "", 3}, {"EndUnitMoveHexRange", "", 3}, {"AudioAdvanceCurrentPlaylistTrack", "", 3},
    {"AudioRewindCurrentPlaylistTrack", "", 3}, {"BeforeModsActivate", "", 3}, {"AfterModsActivate", "", 3},
    {"BeforeModsDeactivate", "", 3}, {"AfterModsDeactivate", "", 3}, {"UserRequestClose", "", 3},
    {"LeavingLeaderViewMode", "", 3}, {"SystemUpdateUI", "U", 3}, {"FrontEndPopup", "t", 3}, {"ConnectedToNetworkHost", "i", 3},
    {"MultiplayerGamePlayerDisconnected", "i", 3}, {"MultiplayerGameHostMigration", "i", 3},
    {"MultiplayerGameAbandoned", "i", 3}, {"SerialEventDawnOfManHide", "i", 3}, {"SerialEventDawnOfManShow", "i", 3},
    {"PlayerVersionMismatchEvent", "isb", 3}, {"PlayerChoseToLoadGame", "qb", 3}, {"MultiplayerJoinRoomFailed", "il", 3},
    {"MultiplayerGameListUpdated", "iiii", 3}, {"AudioVolumeChanged", "if", 3}, {"GameMessageChat", "!", 3},
    {"AudioPlay2DSound", "~", 3},
    {"SerialEventRawResourceIconCreated", "hhiii", 1}, {"GenericWorldAnchor", "ibiii", 1},
    {"UnitSelectionChanged", "iiiiibb", 1}, {"SerialEventCitySetDamage", "iiiiihh", 1},
    {"SerialEventUnitCreated", "ii3iiiccicbbb", 1}, {"SerialEventImprovementCreated", "hhiiiiiii", 1},
    {"SerialEventRawResourceCreated", "hhiiiiiii", 1}, {"SerialEventCityPopulationChanged", "hhii", 1},
    {"UnitFlagUpdated", "iifb", 1}, {"EndTurnTimerUpdate", "f", 3}, {"SerialEventBuildingSizeChanged", "f", 3},
    {"SerialEventHexHighlight", "2bc", 3}, {"EndTurnBlockingChanged", "ii", 1}, {"UnitDataRequested", "i", 1},
    {"UnitDebugFSM", "i", 1}, {"SerialEventRoadCreated", "hhii", 1}, {"UnitVisibilityChanged", "iibbf", 1},
    {"UnitHexHighlight", "iiibi", 3}, {"AdvisorDisplayShow", "A", 1}, {"SerialEventCityCreated", "viiiiiiiy", 1},
    {"SerialEventCityCaptured", "viii", 1}, {"SerialEventCityDestroyed", "viii", 1}, {"SerialEventUnitMoveToHexes", "ii", 1},
    {"SerialEventUnitMove", "ii", 1}, {"SerialEventUnitDestroyed", "ii", 1}, {"SerialEventUnitFlagSelected", "ii", 3},
    {"ShowAttackTargets", "ii", 1}, {"ShowMovementRange", "ii", 1}, {"UnitActionChanged", "ii", 1},
    {"UnitNameChanged", "ii", 1}, {"OpenPlayerDealScreenEvent", "i", 1}, {"NotificationRemoved", "ii", 1},
    {"TechAcquired", "!", 1}, {"EndGameShow", "ii", 1}, {"InitCityRangeStrike", "ii", 1}, {"InterfaceModeChanged", "ii", 3},
    {"SerialEventEraChanged", "ii", 1}, {"SerialEventGameMessagePopupProcessed", "ii", 1},
    {"SerialEventHexDeSelected", "ii", 3}, {"UIPathFinderUpdate", "!", 3}, {"SerialEventGameMessagePopup", "P", 1},
    {"SerialEventGameMessagePopupShown", "P", 1}, {"SerialEventCityContinentChanged", "hhi", 3},
    {"SerialEventUnitSetDamage", "iiii", 1}, {"UnitEmbark", "iib", 1}, {"UnitGarrison", "iib", 1},
    {"UnitMarkThreatening", "iib", 1}, {"UnitMoveQueueChanged", "iib", 1}, {"UnitShouldDimFlag", "iib", 1},
    {"SerialEventCityCultureChanged", "hhi", 1}, {"NotificationAdded", "!", 1}, {"WarStateChanged", "iib", 1},
    {"SerialEventUnitTeleportedToHex", "iiii", 1}, {"HexYieldMightHaveChanged", "hh", 1}, {"NaturalWonderRevealed", "hh", 1},
    {"SerialEventHexSelected", "hh", 3}, {"SerialEventRoadDestroyed", "hh", 1},
    {"SerialEventRawResourceIconDestroyed", "hh", 1}, {"SerialEventMouseOverHex", "hh", 3}, {"TaskListUpdate", "K", 1},
    {"ClearHexHighlightStyle", "7", 3}, {"GameplayAlertMessage", "8", 1}, {"SpecificCityInfoDirty", "iii", 1},
    {"OpenInfoCorner", "i", 1}, {"HexFOWStateChanged", "vib", 1}, {"DisplayMovementIndicator", "b", 3},
    {"Event_ToggleTradeRouteDisplay", "b", 3}, {"WorldMouseOver", "b", 3}, {"RunCombatSim", "!", 1}, {"EndCombatSim", "!", 1},
    {"StrategicViewStateChanged", "bb", 2}, {"AudioDebugChangeMusic", "bbb", 3}, {"LocalMachineAppUpdate", "if", 3},
    {"KeyUpEvent", "!", 3}, {"MinimapTextureBroadcastEvent", "iiii", 3}, {"AddUnitMoveHexRangeHex", "iiibi", 3},
    {"UnitMemberOverlayShowHide", "iiib", 3}, {"UnitMemberCombatTargetChanged", "iiiiii", 3},
    {"UnitMemberCombatStateChanged", "iiii", 3}, {"UnitMemberOverlayAdd", "iiic", 3}, {"UnitMemberPositionChanged", "iiic", 3},
    {"UnitMemberOverlayRemove", "iii", 3}, {"BuildingLibrarySwap", "ii", 2}, {"GameViewTypeChanged", "ii", 2},
    {"UnitStateChangeDetected", "iiy", 3}, {"LocalMachineUnitPositionChanged", "iic", 3},
    {"Leaderboard_ScoresDownloaded", "ibb", 3}, {"ShowHexYield", "!", 3}, {"RequestYieldDisplay", "Y", 3},
    {"MinimapClickedEvent", "ff", 3}, {"AddPopupTextEvent", "W", 1},
};

using Value = EventValue;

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
std::vector<Sent> s_sent[4]; // by queue
std::vector<std::pair<std::string, std::function<void(const std::vector<Value>&)>>> s_handlers;

std::string Text(lua_State* L, int index, size_t most)
{
    const char* const text = lua_tostring(L, index);
    return std::string(text ? text : "").substr(0, most);
}

int ToInt(lua_Number number) { return number > -9.2e18 && number < 9.2e18 ? (int)(long long)number : 0; }

// f_006dcca0. After the text come up to two numbers and two texts, in any order.
std::vector<Value> ReadSystemUpdate(lua_State* L)
{
    std::vector<Value> values = {{'i', (int)lua_tointeger(L, 1), ""}, {'s', 0, std::string(luaL_optstring(L, 2, "")).substr(0, 255)},
        {'i', 0, ""}, {'i', 0, ""}, {'s', 0, ""}, {'s', 0, ""}};
    int numbers = 0, texts = 0;
    for (int i = 3; i <= lua_gettop(L); ++i) {
        const int type = lua_type(L, i);
        if (type == LUA_TBOOLEAN || type == LUA_TNUMBER) {
            if (numbers < 2)
                values[2 + numbers].number = type == LUA_TBOOLEAN ? lua_toboolean(L, i) : ToInt(lua_tonumber(L, i));
            ++numbers;
        } else if (type == LUA_TSTRING) {
            if (texts < 2)
                values[4 + texts].text = Text(L, i, 255);
            ++texts;
        } else {
            luaL_argerror(L, i, "Argument must be [boolean, number, or string].");
        }
    }
    return values;
}

float GetFloat(lua_State* L, int table, const char* name)
{
    lua_getfield(L, table, name);
    const float value = (float)lua_tonumber(L, -1);
    lua_pop(L, 1);
    return value;
}

// f_006de9b0: 006de9b0, 006dee60, 006df150, 006deac0
Value ReadVector(lua_State* L, int index, char kind)
{
    Value value = {'T', 0, ""};
    if (kind == 'c') {
        for (const char* name : {"x", "y", "z", "w"})
            value.fields.push_back({name, {'f', 0, "", lua_istable(L, index) ? GetFloat(L, index, name) : 0}});
        return value;
    }
    int at[3] = {};
    for (int i = 0; i < 3 && lua_istable(L, index); ++i)
        at[i] = ToInt(GetFloat(L, index, i == 0 ? "x" : i == 1 ? "y" : "z"));
    return kind == '3' ? EventValue::Table({{"x", at[0]}, {"y", at[1]}, {"z", at[2]}})
        : kind == 'v' ? EventValue::Hex((short)at[0], (short)at[1]) : EventValue::Hex(at[0], at[1]);
}

Value ReadField(lua_State* L, const char* name, char kind, size_t most = std::string::npos)
{
    lua_getfield(L, 1, name);
    Value value = {kind, 0, ""};
    if (kind == 'i')
        value.number = (int)lua_tointeger(L, -1);
    else if (kind == 'b')
        value.number = lua_toboolean(L, -1);
    else
        value.text = Text(L, -1, most);
    lua_pop(L, 1);
    return value;
}

// f_006dfa90 and f_006de9b0 (006dd770)
Value ReadPopup(lua_State* L)
{
    Value value = {'T', 0, ""};
    luaL_checktype(L, 1, LUA_TTABLE);
    value.fields = {{"Type", ReadField(L, "Type", 'i')}, {"Text", ReadField(L, "Text", 's', 511)}};
    for (const char* name : {"Choice1", "Choice2", "Choice3"})
        value.fields.push_back({name, ReadField(L, name, 's', 127)});
    for (const char* name : {"Option1", "Option2"})
        value.fields.push_back({name, ReadField(L, name, 'b')});
    for (const char* name : {"Data1", "Data2", "Data3", "Data4", "Data5"})
        value.fields.push_back({name, ReadField(L, name, 'i')});
    lua_getfield(L, 1, "Priority");
    value.fields.push_back({"Priority", {'i', lua_isnil(L, -1) ? 10000 : (int)lua_tointeger(L, -1), ""}});
    lua_pop(L, 1);
    return value;
}

// f_006e0070 and 006de2b0
Value ReadAdvisor(lua_State* L)
{
    Value value = {'T', 0, ""};
    luaL_checktype(L, 1, LUA_TTABLE);
    value.fields = {{"IDName", ReadField(L, "IDName", 's')}, {"Advisor", ReadField(L, "Advisor", 'i')}};
    for (const char* name : {"TitleText", "BodyText", "ActivateButtonText", "Concept1", "Concept2", "Concept3"})
        value.fields.push_back({name, ReadField(L, name, 's')});
    value.fields.push_back({"Modal", ReadField(L, "Modal", 'b')});
    return value;
}

// f_006e0470 and 006de670
Value ReadTask(lua_State* L)
{
    Value value = {'T', 0, ""};
    luaL_checktype(L, 1, LUA_TTABLE);
    value.fields = {{"Text", ReadField(L, "Text", 's', 511)}, {"TaskStatus", ReadField(L, "TaskStatus", 'i')}, {"Index", ReadField(L, "Index", 'i')}};
    if (value.fields[1].second.number < 0 || value.fields[1].second.number > 2)
        luaL_argerror(L, 1, "Bad task status");
    return value;
}

// 0042f810 and 006e0760: the kind, a number for kind 8, and for kinds 5 to 8 a hex
std::vector<Value> ReadYieldDisplay(lua_State* L)
{
    const int kind = (int)lua_tointeger(L, 1);
    const int hex = kind == 8 ? 3 : 2;
    const bool has = kind >= 5 && kind <= 8;
    return {{'i', kind, ""}, {'i', kind == 8 ? (int)lua_tointeger(L, 2) : 0, ""},
        EventValue::Hex(has ? (short)lua_tointeger(L, hex) : 0, has ? (short)lua_tointeger(L, hex + 1) : 0)};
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
        case 'h': values.push_back({'i', (short)lua_tointeger(L, i), ""}); break;
        case 'y': values.push_back({'i', (unsigned char)lua_tointeger(L, i), ""}); break;
        case '7': values.push_back({'s', 0, Text(L, i, 127)}); break;
        case '8': values.push_back({'s', 0, Text(L, i, 256)}); break;
        case 'v':
        case '2':
        case '3':
        case 'c': values.push_back(ReadVector(L, i, kind.arguments[i - 1])); break;
        case 'P': values.push_back(ReadPopup(L)); break;
        case 'A': values.push_back(ReadAdvisor(L)); break;
        case 'K': values.push_back(ReadTask(L)); break;
        case 'W': return {ReadVector(L, 1, 'c'), {'s', 0, Text(L, 2, 255)}, {'f', 0, "", (float)lua_tonumber(L, 3)}};
        case 'Y': return ReadYieldDisplay(L);
        case 'b': values.push_back({'b', lua_toboolean(L, i), ""}); break;
        case 's': values.push_back({lua_tostring(L, i) ? 's' : '0', 0, Text(L, i, std::string::npos)}); break;
        case 'f': values.push_back({'f', 0, "", (float)lua_tonumber(L, i)}); break;
        case 'q':
            if (lua_gettop(L) < i) {
                values.push_back({'s', 0, Engine::CleanPath("")});
                break;
            }
            // fall through
        case 'p':
            luaL_checkstring(L, i);
            values.push_back({'s', 0, Engine::CleanPath(Text(L, i, 259))});
            break;
        case 'n': values.push_back({'s', 0, Text(L, i, 63)}); break;
        case 't': values.push_back({'s', 0, Text(L, i, 256)}); break;
        case 'l': values.push_back({'l', values[0].number, Text(L, i, 511)}); break;
        default: break;
        }
    }
    return values;
}

// 006212b0, 00621370, 00621420: one part of a GUID, added as it is written in upper case
bool ReadHex(const std::string& text, size_t& at, int digits, std::string& guid)
{
    at = std::min(text.find_first_not_of("{- ", at), text.size());
    unsigned int value = 0;
    if (at == text.size())
        return false;
    for (int i = 0; i < digits && at < text.size(); ++i, ++at) {
        const char c = text[at];
        if (c >= '0' && c <= '9')
            value = (value << 4) + c - '0';
        else if ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))
            value = (value << 4) + (c | 0x20) - 'a' + 10;
        else
            return false;
    }
    char part[9];
    snprintf(part, sizeof(part), "%0*X", digits, value);
    guid += part;
    return true;
}

// 006e07f0: the names of the packages that are missing, or the message
void PushJoinError(lua_State* L, int error, const std::string& text)
{
    std::vector<std::string> names;
    if (error != 1)
        names.push_back(text);
    for (size_t at = 0; error == 1;) {
        static const int parts[] = {8, 4, 4, 2, 2, 2, 2, 2, 2, 2, 2};
        std::string guid;
        bool whole = true;
        for (int digits : parts)
            whole = whole && ReadHex(text, at, digits, guid);
        if (!whole)
            break;
        at = std::min(text.find_first_not_of('}', at), text.size());
        guid = "TXT_KEY_" + guid + "_NAME";
        if (std::find(names.begin(), names.end(), guid) == names.end())
            names.push_back(guid);
    }
    lua_createtable(L, (int)names.size(), 0);
    for (size_t i = 0; i < names.size(); ++i) {
        lua_pushstring(L, names[i].c_str());
        lua_rawseti(L, -2, (int)i + 1);
    }
}

void Push(lua_State* L, const Value& value)
{
    switch (value.type) {
    case 'i': lua_pushinteger(L, value.number); break;
    case 'f': lua_pushnumber(L, value.fraction); break;
    case 'b': lua_pushboolean(L, value.number); break;
    case '0': lua_pushnil(L); break;
    case 'l': PushJoinError(L, value.number, value.text); break;
    case 'L': // a list of tables
    case 'T':
        lua_newtable(L);
        for (size_t i = 0; i < value.fields.size(); ++i) {
            Push(L, value.fields[i].second);
            if (value.type == 'L')
                lua_rawseti(L, -2, (int)i + 1);
            else
                lua_setfield(L, -2, value.fields[i].first.c_str());
        }
        break;
    default: lua_pushstring(L, value.text.c_str()); break;
    }
}

// 006ff340 and the others like it
int CallDispatch(lua_State* L)
{
    const Sent& sent = *static_cast<const Sent*>(lua_touserdata(L, 1));
    lua_getglobal(L, "_Event");
    lua_getfield(L, -1, "Dispatch");
    if (!lua_isfunction(L, -1))
        return 0;
    for (const Value& value : sent.values)
        Push(L, value);
    lua_call(L, (int)sent.values.size(), 0);
    return 0;
}

void Deliver(const Sent& sent)
{
    const auto handlers = s_handlers;
    for (const auto& handler : handlers) {
        if (handler.first == sent.kind->name)
            handler.second(sent.values);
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
    s_sent[GetKind(L).queue].push_back({&GetKind(L), values});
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
    lua_createtable(L, 0, 2); // 006ebe10: the rest is the script's
    for (const char* const name : {"__index", "__newindex"}) {
        lua_pushvalue(L, LUA_GLOBALSINDEX);
        lua_setfield(L, -2, name);
    }
    lua_setmetatable(L, -2);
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

void OnEvent(const char* name, std::function<void()> handler)
{
    s_handlers.push_back({name, [handler](const std::vector<Value>&) { handler(); }});
}
void OnEvent(const char* name, std::function<void(const std::vector<EventValue>&)> handler) { s_handlers.push_back({name, handler}); }

void SendEvent(const char* name, const std::vector<EventValue>& values)
{
    for (const Kind& kind : s_kinds) {
        if (std::strcmp(kind.name, name) == 0)
            s_sent[kind.queue].push_back({&kind, values});
    }
}

// In 0049f600: f_0049ca00, f_0049d900, f_0049c5c0, f_004958b0. What is sent meanwhile to a queue already emptied waits for the next frame.
void DispatchEvents_004958b0()
{
    for (std::vector<Sent>& queue : s_sent) {
        std::vector<Sent> sent;
        sent.swap(queue);
        for (const Sent& event : sent)
            Deliver(event);
    }
}

void ForgetEvents()
{
    for (std::vector<Sent>& queue : s_sent)
        queue.clear();
    s_handlers.clear();
}
