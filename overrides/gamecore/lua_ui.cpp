// UI: what the interface's scripts ask the engine. Read from the original (00760d50).
// Left out: what needs a network game or the graphics, and deleting files. What needs a running game is in lua_ui_game.cpp.
#include "CvGameCoreDLLPCH.h"
#include "CvLocalization.h"
#include "engine_ref.h"
#include "engine_settings.h"
#include "game_core.h"
#include "screen_libs.h"
#include "../include/Engine/LuaHost.h"
#include "../include/Engine/Packages.h"
#include <memory>

static int PushBool(lua_State* L, bool value) { lua_pushboolean(L, value); return 1; }

static int GetVersionInfo(lua_State* L)
{
    lua_pushstring(L, GetGameCoreOwner().m_sBuild.c_str());
    return 1;
}
static int HasShownLegal(lua_State* L) { return PushBool(L, Engine::GetScreenState().legalShown); }
static int CheckForCommandLineInvitation(lua_State* L) { return PushBool(L, false); } // the command line isn't read for them
static int IsTouchScreenEnabled(lua_State* L) { return PushBool(L, false); } // 0049fad0
static int AreMediumLeadersAllowed(lua_State* L) { return PushBool(L, true); } // 004b5a28
static int IsDX9(lua_State* L) { return PushBool(L, false); }
static int IsLoadedGame(lua_State* L) { return PushBool(L, GC.GetEngineUserInterface()->IsLoadedGame()); }
static int ExitGame(lua_State*) { Engine::GetScreenState().exit = true; return 0; }
static int GetCurrentGameState(lua_State* L) { lua_pushinteger(L, Engine::GetScreenState().gameState); return 1; }

static int s_lobbyMode;
static int GetMultiplayerLobbyMode(lua_State* L) { lua_pushinteger(L, s_lobbyMode); return 1; }
static int SetMultiplayerLobbyMode(lua_State* L) { s_lobbyMode = lua_tointeger(L, 1); return 0; }
static int SetDontShowPopups(lua_State* L) { GC.GetEngineUserInterface()->SetDontShowPopups(lua_toboolean(L, 1) != 0); return 0; }

static int CompareFileTime(lua_State* L)
{
    FILETIME first, second;
    first.dwHighDateTime = luaL_checkinteger(L, 1);
    first.dwLowDateTime = luaL_checkinteger(L, 2);
    second.dwHighDateTime = luaL_checkinteger(L, 3);
    second.dwLowDateTime = luaL_checkinteger(L, 4);
    lua_pushinteger(L, CompareFileTime(&first, &second));
    return 1;
}

static int GetCredits(lua_State* L)
{
    const Localization::StringDictionary& dictionary = Localization::GetStringDictionary();
    for (const unsigned int language : {dictionary.GetCurrentLanguageIndex(), 0u}) {
        std::string text;
        if (ReadGameFile((std::string("CIV5Credits_") + dictionary.GetLanguageType(language) + ".txt").c_str(), text)) {
            lua_pushlstring(L, text.data(), text.size());
            return 1;
        }
    }
    return luaL_error(L, "Could not find credits file.");
}

// Maps and their players come from the DLL.
static Ref<ICvWorldBuilderMapLoader1> Loader() { return Own(DllGetGameContext()->GetWorldBuilderMapLoader()); }
static int GetMapPreview(lua_State* L)
{
    size_t length = 0;
    const char* const path = luaL_optlstring(L, 1, "", &length);
    if (length >= 4 && _stricmp(path + length - 4, ".lua") == 0)
        return 0;
    return Loader()->GetMapPreview(L);
}
static int GetMapPlayers(lua_State* L) { return Loader()->GetMapPlayers(L); }
static int IsMapScenario(lua_State* L)
{
    if (lua_gettop(L) < 1)
        return PushBool(L, false);
    return PushBool(L, Loader()->PreviewPlayableCivCount(Wide(luaL_checkstring(L, 1)).c_str()) > 0);
}
static int ResetScenarioPlayerSlots(lua_State*) { Loader()->ResetPlayerSlots(); return 0; }
static int MoveScenarioPlayerToSlot(lua_State* L)
{
    if (lua_gettop(L) == 2)
        Loader()->MapPlayerToSlot(lua_tointeger(L, 1), static_cast<PlayerTypes>(lua_tointeger(L, 2)));
    return 0;
}

// 0075ff90: adds a folder's files to a table, without its subfolders'.
static void AddSaves(lua_State* L, int& count, const wchar_t* name, const wchar_t* second, bool automatic)
{
    for (const wchar_t* const folder : {name, second}) {
        if (!folder)
            continue;
        const std::string path = Narrow((GetGameCoreOwner().m_sUserFolder + folder).c_str());
        for (const std::string& file : Engine::ListFolder(path, automatic ? "*AutoSave*.Civ5Save" : "*.Civ5Save")) {
            if (file.find_last_of("\\/") != path.size())
                continue;
            lua_pushinteger(L, count++);
            lua_pushstring(L, file.c_str());
            lua_settable(L, 1);
        }
    }
}
// SaveFileList(table, kind, automatic, modded)
static int SaveFileList(lua_State* L)
{
    int count = 0;
    const int kind = lua_tointeger(L, 2);
    const bool automatic = lua_toboolean(L, 3) != 0;
    if (kind == 0) {
        const bool modded = lua_toboolean(L, 4) != 0;
        if (automatic) {
            AddSaves(L, count, L"Saves\\single\\auto", L"Saves\\single\\auto\\prev", true);
            if (modded)
                AddSaves(L, count, L"ModdedSaves\\single\\auto", L"ModdedSaves\\single\\auto\\prev", true);
        } else {
            AddSaves(L, count, L"Saves\\single", nullptr, false);
            AddSaves(L, count, L"Saves\\single\\quick", nullptr, false);
            if (modded) {
                AddSaves(L, count, L"ModdedSaves\\single", nullptr, false);
                AddSaves(L, count, L"ModdedSaves\\single\\quick", nullptr, false);
            }
        }
    } else if (kind == 1) {
        if (automatic) {
            AddSaves(L, count, L"Saves\\multi\\auto", L"Saves\\multi\\auto\\prev", true);
        } else {
            AddSaves(L, count, L"Saves\\multi", nullptr, false);
            AddSaves(L, count, L"Saves\\multi", nullptr, true);
        }
    } else if (kind == 2) {
        if (automatic)
            AddSaves(L, count, L"Saves\\hotseat\\auto", L"Saves\\hotseat\\auto\\prev", true);
        else
            AddSaves(L, count, L"Saves\\hotseat", nullptr, false);
    }
    lua_pushinteger(L, count);
    return 1;
}
// f_00760340
static int GetReplayFiles(lua_State* L)
{
    lua_newtable(L);
    int count = 0;
    for (const std::string& file : Engine::ListFolder(Narrow((GetGameCoreOwner().m_sUserFolder + L"Replays").c_str()), "*.Civ5Replay", true)) {
        lua_pushstring(L, file.c_str());
        lua_rawseti(L, -2, ++count);
    }
    return 1;
}

// 004d67f0. What comes after the extension doesn't matter, as in the original.
static bool HasExtension(const std::string& path, const char* extension)
{
    const size_t dot = path.rfind('.');
    return dot != std::string::npos && _strnicmp(path.c_str() + dot, extension, strlen(extension)) == 0;
}
static bool GetTime(lua_State* L, bool replay, FILETIME& time)
{
    const std::string path = luaL_checkstring(L, 1);
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!(replay ? HasExtension(path, ".Civ5Replay") : HasExtension(path, ".Civ5Save") || HasExtension(path, ".Civ5Map"))
        || !GetFileAttributesExW(Wide(path.c_str()).c_str(), GetFileExInfoStandard, &data))
        return false;
    time = data.ftLastWriteTime;
    return true;
}
static int PushTime(lua_State* L, bool replay)
{
    FILETIME time;
    SYSTEMTIME parts;
    if (!GetTime(L, replay, time))
        return 0;
    if (!FileTimeToSystemTime(&time, &parts))
        return 1; // without a result, as in the original
    lua_pushstring(L, Localization::ConvertUTCDateTimetoLocalTZDateTime(parts, nullptr, nullptr).toUTF8());
    return 1;
}
static int PushRawTime(lua_State* L, bool replay)
{
    FILETIME time;
    if (!GetTime(L, replay, time))
        return 0;
    lua_pushinteger(L, time.dwHighDateTime);
    lua_pushinteger(L, time.dwLowDateTime);
    return 2;
}
static int GetSavedGameModificationTime(lua_State* L) { return PushTime(L, false); }
static int GetSavedGameModificationTimeRaw(lua_State* L) { return PushRawTime(L, false); }
static int GetReplayModificationTime(lua_State* L) { return PushTime(L, true); }
static int GetReplayModificationTimeRaw(lua_State* L) { return PushRawTime(L, true); }

// f_00665470, f_006656c0
static int BindMouse(lua_State* L)
{
    if (Engine::GetScreenState().bindMouse)
        Engine::GetScreenState().bindMouse(lua_toboolean(L, 1) != 0);
    return 0;
}
static int PostKeyMessage(lua_State* L)
{
    if (Engine::GetScreenState().postKey)
        Engine::GetScreenState().postKey((int)lua_tonumber(L, 1));
    return 0;
}

int OpenUI_00760d50(lua_State* L)
{
#define FUNCTION(name) {#name, name}
    static const luaL_Reg functions[] = {
        FUNCTION(GetVersionInfo), FUNCTION(HasShownLegal), FUNCTION(CheckForCommandLineInvitation), FUNCTION(IsTouchScreenEnabled),
        FUNCTION(IsDX9), FUNCTION(AreMediumLeadersAllowed), FUNCTION(IsLoadedGame), FUNCTION(ExitGame), FUNCTION(GetCurrentGameState), FUNCTION(GetMultiplayerLobbyMode),
        FUNCTION(SetMultiplayerLobbyMode), FUNCTION(SetDontShowPopups), FUNCTION(CompareFileTime), FUNCTION(GetCredits),
        FUNCTION(GetMapPreview), FUNCTION(GetMapPlayers), FUNCTION(IsMapScenario), FUNCTION(ResetScenarioPlayerSlots),
        FUNCTION(MoveScenarioPlayerToSlot), FUNCTION(SaveFileList), FUNCTION(GetReplayFiles), FUNCTION(GetSavedGameModificationTime),
        FUNCTION(GetSavedGameModificationTimeRaw), FUNCTION(GetReplayModificationTime), FUNCTION(GetReplayModificationTimeRaw),
        FUNCTION(BindMouse), FUNCTION(PostKeyMessage),
        {nullptr, nullptr},
    };
#undef FUNCTION
    lua_newtable(L);
    for (const luaL_Reg* function = functions; function->name; ++function) {
        lua_pushcfunction(L, function->func);
        lua_setfield(L, -2, function->name);
    }
    AddGameUI(L);
    AddSavesUI(L);
    return 1;
}
