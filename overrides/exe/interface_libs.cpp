// The libraries for the scripts of the interface's screens, read from the original.
// There is neither a network game nor Steam: those functions do what the original does without them.
// Left out: finding, hosting and joining games, chat, the list of players, and Steam's cloud.
#include "interface_events.h"
#include "Engine/Mods.h"
#include "Engine/Packages.h"
#include <algorithm>
#include <cstring>

void RegisterUIEnums_0064fd80(lua_State* L);

int l_GetDirectoryName_005141e0(lua_State* L);
int l_GetExtension_007713f0(lua_State* L);
int l_GetFileName_00771440(lua_State* L);
int l_GetFileNameWithoutExtension_005f2080(lua_State* L);
int l_HasExtension_00771660(lua_State* L);

static void (*s_giveMore)(lua_State* L, lua_State* thread);

static int Open(lua_State* L, const luaL_Reg* functions)
{
    lua_newtable(L);
    for (; functions->name; ++functions) {
        lua_pushcfunction(L, functions->func);
        lua_setfield(L, -2, functions->name);
    }
    return 1;
}
static int PushBool(lua_State* L, bool value) { lua_pushboolean(L, value); return 1; }
static int PushInt(lua_State* L, int value) { lua_pushinteger(L, value); return 1; }
static int Nothing(lua_State*) { return 0; }
static int False(lua_State* L) { return PushBool(L, false); }
static int True(lua_State* L) { return PushBool(L, true); }
static int MinusOne(lua_State* L) { return PushInt(L, -1); }

// f_007715d0
static int NormalizePath(lua_State* L)
{
    size_t length = 0;
    const char* const path = luaL_checklstring(L, 1, &length);
    if (length == 0)
        return 0;
    std::string changed(path, length);
    std::replace(changed.begin(), changed.end(), '/', '\\');
    lua_pushlstring(L, changed.data(), length);
    return 1;
}
template <char C> static int PushCharacter(lua_State* L) { lua_pushfstring(L, "%c", C); return 1; }

// f_00771830
static int OpenPath(lua_State* L)
{
    static const luaL_Reg functions[] = {
        {"GetDirectoryName", l_GetDirectoryName_005141e0}, {"GetExtension", l_GetExtension_007713f0},
        {"GetFileName", l_GetFileName_00771440}, {"GetFileNameWithoutExtension", l_GetFileNameWithoutExtension_005f2080},
        {"UsesExtension", l_HasExtension_00771660}, {"NormalizePath", NormalizePath},
        {"GetAltDirectorySeparatorChar", PushCharacter<'/'>}, {"GetDirectorySeparatorChar", PushCharacter<'\\'>},
        {"GetExtensionSeparatorChar", PushCharacter<'.'>}, {"GetPathSeparatorChar", PushCharacter<';'>},
        {"GetVolumeSeparatorChar", PushCharacter<':'>}, {nullptr, nullptr},
    };
    return Open(L, functions);
}

// f_0076df00
int OpenNetwork(lua_State* L)
{
    static const luaL_Reg functions[] = {
        {"IsDedicatedServer", False}, {"HasReconnectCache", False}, {"IsPlayerHotJoining", False}, {"IsPlayerConnected", False},
        {"IsPlayerKicked", False}, {"GetPingTime", MinusOne}, {"IsConnectedToSteam", Nothing}, {"SendChat", Nothing},
        {"BroadcastGameSettings", Nothing}, {"BroadcastPlayerInfo", Nothing}, {nullptr, nullptr},
    };
    return Open(L, functions);
}

// Matchmaking (007659c0)
static int GetCurrentGameName(lua_State* L) { lua_pushstring(L, ""); return 1; }
int OpenMatchmaking(lua_State* L)
{
    static const luaL_Reg functions[] = {
        {"IsHost", False}, {"GetLocalID", MinusOne}, {"GetHostID", MinusOne}, {"IsLaunchingGame", False}, {"LeaveMultiplayerGame", True},
        {"KickPlayer", Nothing}, {"GetFriendList", Nothing}, {"GetCurrentGameName", GetCurrentGameName}, {nullptr, nullptr},
    };
    return Open(L, functions);
}

// f_00779900
static int SetOverlayNotificationPosition(lua_State* L)
{
    static const char* const places[] = {"top_left", "top_right", "bottom_left", "bottom_right", nullptr};
    luaL_checkoption(L, 1, "bottom_right", places);
    return 0;
}
static int GetCloudSaveFileName(lua_State* L)
{
    lua_pushfstring(L, "CloudSave %d.Civ5Save", luaL_checkinteger(L, 1));
    return 1;
}
static int GetMaxCloudSaves(lua_State* L) { return PushInt(L, 10); }
static int GetCloudSaves(lua_State* L) { lua_newtable(L); return 1; }
static int OpenSteam(lua_State* L)
{
    static const luaL_Reg functions[] = {
        {"SetOverlayNotificationPosition", SetOverlayNotificationPosition}, {"IsOverlayEnabled", False},
        {"ActivateGameOverlayToStore", Nothing}, {"GetCloudSaveFileName", GetCloudSaveFileName}, {"GetMaxCloudSaves", GetMaxCloudSaves},
        {"GetCloudSaves", GetCloudSaves}, {nullptr, nullptr},
    };
    return Open(L, functions);
}

// ContentManager (006e3b20): the packages
static Engine::Mods* s_mods;

static std::string PackageId(const char* text)
{
    std::string id;
    for (; *text; ++text) {
        if (!strchr("{}-", *text))
            id += (char)toupper((unsigned char)*text);
    }
    return id.size() == 32 && id.find_first_not_of("0123456789ABCDEF") == std::string::npos ? id : "";
}
static const Engine::Package* FindPackage(const std::string& id)
{
    for (const Engine::Package& package : Engine::GetPackages()) {
        if (package.id == id && package.flags & Engine::PACKAGE_ENABLED)
            return &package;
    }
    return nullptr;
}
static int GetAllPackageIDs(lua_State* L)
{
    lua_newtable(L);
    std::vector<std::string> ids;
    for (const Engine::Package& package : Engine::GetPackages()) {
        const unsigned int flags = Engine::PACKAGE_OFFICIAL | Engine::PACKAGE_ENABLED;
        if ((package.flags & flags) != flags || std::find(ids.begin(), ids.end(), package.id) != ids.end())
            continue;
        ids.push_back(package.id);
        lua_pushstring(L, package.id.c_str());
        lua_rawseti(L, -2, (int)ids.size());
    }
    return 1;
}
static int IsUpgrade(lua_State* L)
{
    const Engine::Package* const package = FindPackage(PackageId(luaL_checkstring(L, 1)));
    return PushBool(L, package && package->flags & Engine::PACKAGE_UPGRADE);
}
static int IsActive(lua_State* L)
{
    const Engine::Package* const package = FindPackage(PackageId(luaL_checkstring(L, 1)));
    const int set = luaL_checkinteger(L, 2);
    return PushBool(L, package && package->IsOn(set));
}
static int GetPackageDescription(lua_State* L)
{
    const std::string id = PackageId(luaL_checkstring(L, 1));
    if (id.empty())
        return 0;
    lua_pushstring(L, ("TXT_KEY_" + id + "_DESCRIPTION").c_str());
    return 1;
}
// 006e37e0: (ID, version, on), or a table of those
static int SetActive(lua_State* L)
{
    std::vector<std::pair<std::string, bool>> changes;
    if (lua_type(L, 1) == LUA_TSTRING) {
        changes.emplace_back(PackageId(lua_tostring(L, 1)), lua_toboolean(L, 3) != 0);
        if (changes.back().first.empty())
            return luaL_argerror(L, 1, "Invalid GUID");
    } else if (lua_type(L, 1) == LUA_TTABLE) {
        lua_pushnil(L);
        while (lua_next(L, 1)) {
            lua_rawgeti(L, -1, 1);
            lua_rawgeti(L, -2, 3);
            changes.emplace_back(PackageId(luaL_checkstring(L, -2)), lua_toboolean(L, -1) != 0);
            if (changes.back().first.empty())
                return luaL_argerror(L, 1, "Invalid GUID");
            lua_pop(L, 3);
        }
    } else {
        return luaL_argerror(L, 1, "Invalid type");
    }
    if (!s_mods || changes.empty())
        return 0;
    std::vector<std::string>& off = s_mods->switchedOff;
    for (const auto& change : changes) {
        if (!FindPackage(change.first))
            continue;
        off.erase(std::remove(off.begin(), off.end(), change.first), off.end());
        if (!change.second)
            off.push_back(change.first);
    }
    s_mods->DeactivateMods();
    return 0;
}
static int OpenContentManager(lua_State* L)
{
    static const luaL_Reg functions[] = {
        {"SetActive", SetActive}, {"GetAllPackageIDs", GetAllPackageIDs}, {"IsUpgrade", IsUpgrade}, {"IsActive", IsActive},
        {"GetPackageDescription", GetPackageDescription}, {nullptr, nullptr},
    };
    return Open(L, functions);
}

// f_00790db0, 00790cd0, 00791500, 007908d0, without sound
static int GetVolumeKnobIDFromName(lua_State* L)
{
    if (lua_gettop(L) == 1)
        return PushInt(L, -1);
    LogError("%s could not be called: requires 1 argument but received %i.", "GetVolumeKnobIDFromName", lua_gettop(L));
    return 0;
}
static int GetVolumeKnobValue(lua_State* L) { lua_pushnumber(L, 0); return 1; }

// f_00779e00, f_007787f0, 006e2f60
static int GiveEnums(lua_State* L)
{
    FindThreadKey_0077c9d0(L, static_cast<lua_State*>(lua_touserdata(L, 1)));
    RegisterUIEnums_0064fd80(L);
    static const luaL_Reg sounds[] = {{"GetVolumeKnobIDFromName", GetVolumeKnobIDFromName}, {"GetVolumeKnobValue", GetVolumeKnobValue},
        {"SetVolumeKnobValue", Nothing}, {"SaveAudioOptions", Nothing}};
    for (const luaL_Reg& sound : sounds) {
        lua_pushcfunction(L, sound.func);
        lua_setfield(L, -2, sound.name);
    }
    lua_newtable(L);
    static const struct { const char* name; int value; } types[] = {{"GAMEPLAY", 1}, {"UISKIN", 2}, {"COMMON", 0}};
    for (const auto& type : types) {
        lua_pushinteger(L, type.value);
        lua_setfield(L, -2, type.name);
    }
    lua_setfield(L, -2, "ContentType");
    return 0;
}

void SetContentMods(Engine::Mods* mods) { s_mods = mods; }

void GiveInterfaceLibs(lua_State* L, lua_State* thread)
{
    GiveEvents_007582c0(L, thread);
    CallProtected_0086ac00(L, GiveEnums, thread);
    if (s_giveMore) // first, as the first library of a name stays
        s_giveMore(L, thread);
    RegisterLuaLib_0077cb70(L, thread, "Network", OpenNetwork);
    RegisterLuaLib_0077cb70(L, thread, "Steam", OpenSteam);
    RegisterLuaLib_0077cb70(L, thread, "Matchmaking", OpenMatchmaking);
    RegisterLuaLib_0077cb70(L, thread, "ContentManager", OpenContentManager);
    RegisterLuaLib_0077cb70(L, thread, "Path", OpenPath);
}

namespace Engine {

void LuaHost::SetScreenLibraries(void (*give)(lua_State* L, lua_State* thread)) { s_giveMore = give; }

ScreenState& GetScreenState()
{
    static ScreenState state;
    return state;
}

}
