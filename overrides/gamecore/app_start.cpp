// Starts the gameplay DLL for a program with the interface, and gives the scripts what needs it.
#include "CvGameCoreDLLPCH.h"
#include "engine_settings.h"
#include "engine_ref.h"
#include "game_core.h"
#include "game_saver.h"
#include "game_starter.h"
#include "game_view.h"
#include "interface_state.h"
#include "screen_libs.h"
#include "turn_state.h"
#include "../include/Engine/GameCoreStart.h"
#include "../include/Engine/LuaHost.h"

BOOL APIENTRY DllMain(HANDLE, DWORD, LPVOID);
void LogError(const char* format, ...);
void RegisterLuaLib_0077cb70(lua_State* L, lua_State* thread, const char* name, lua_CFunction open);

static UserConfig s_config, s_user, s_graphics;

static bool HasArguments(lua_State* L, const char* name)
{
    if (lua_gettop(L) == 0)
        return false;
    LogError("%s could not be called: takes no arguments but received %i.", name, lua_gettop(L));
    return true;
}
// f_00758450
static int IsGameCoreBusy(lua_State* L)
{
    if (HasArguments(L, "IsGameCoreBusy"))
        return 0;
    lua_pushboolean(L, GetEngineUtility()->IsGameCoreExecuting());
    return 1;
}
// f_00758520
static int SetEndTurnTimerLength(lua_State* L)
{
    if (lua_gettop(L) == 1)
        GetEngineUtility()->endTurnTimerLength(static_cast<float>(lua_tonumber(L, 1)));
    else
        LogError("%s could not be called: requires 1 argument but received %i.", "setEndTurnTimerLength", lua_gettop(L));
    return 0;
}
// 00758600 in f_00758520
static int GetEndTurnTimerLength(lua_State* L)
{
    if (HasArguments(L, "getEndTurnTimerLength"))
        return 0;
    lua_pushnumber(L, GetEngineUtility()->endTurnTimerLength());
    return 1;
}

static void GiveLibraries(lua_State* L, lua_State* thread)
{
    RegisterLuaLib_0077cb70(L, thread, "OptionsManager", OpenOptions_0076fef0);
    RegisterLuaLib_0077cb70(L, thread, "UI", OpenUI_00760d50);
    RegisterLuaLib_0077cb70(L, thread, "Network", OpenNetwork_0076d690);
    RegisterLuaLib_0077cb70(L, thread, "Matchmaking", OpenMatchmaking_00765690);
    RegisterLuaLib_0077cb70(L, thread, "PreGame", OpenPreGame_00774d50);
    lua_getglobal(thread, "Modding");
    if (lua_istable(thread, -1))
        AddSavesModding(thread);
    lua_pop(thread, 1);
    lua_register(thread, "IsGameCoreBusy", IsGameCoreBusy);
    lua_register(thread, "setEndTurnTimerLength", SetEndTurnTimerLength);
    lua_register(thread, "getEndTurnTimerLength", GetEndTurnTimerLength);
}

static Engine::LanguageChoice ReadLanguages(const std::string& settings)
{
    UserConfig config;
    config.Open((Wide(settings.c_str()) + L"config.ini").c_str());
    Engine::LanguageChoice choice;
    ReadLanguages(config, "english", &choice.text, &choice.spoken); // as the original does without Steam
    choice.noFallback = ReadNoFallbackLanguage(config);
    return choice;
}

static bool Start(const Engine::GameCoreParts& parts)
{
    DllMain(nullptr, DLL_PROCESS_ATTACH, nullptr);
    // The player's, if they are there
    s_config.Open((Wide(parts.settings.c_str()) + L"config.ini").c_str());
    s_user.Open((Wide(parts.settings.c_str()) + L"UserSettings.ini").c_str());
    s_graphics.Open((Wide(parts.settings.c_str()) + L"GraphicsSettingsDX11.ini").c_str());
    GameCoreOwner owner;
    owner.m_pGameDatabase = parts.rules;
    owner.m_pModsDatabase = parts.mods;
    owner.m_pLua = parts.lua;
    owner.m_sUserFolder = Wide(parts.folder.c_str());
    owner.m_sCacheFolder = parts.folder + "cache/";
    // f_00476ca0: the original's own version
    owner.m_sVersion = "403694";
    owner.m_sBuild = "1.0.3.279 (403694)";
    MakeFolders(owner.m_sUserFolder);
    if (!StartGameCore(owner, s_config))
        return false;
    ReadOptions(s_user, s_graphics);
    SetPreGameConfig(&s_config, parts.settings.empty() ? "" : parts.settings + "cache/Civ5UserHistoryDatabase.db");
    RestoreGameSetup(); // the start of 004d3cc0
    int panel = 0;
    s_config.GetInt("User Settings", "DebugPanel", &panel, "Set to 1 to activate the debug panel", 0); // f_00496670
    Engine::GetScreenState().debugPanel = panel != 0;
    int library = 0;
    s_config.GetInt("Debugging", "EnableLuaDebugLibrary", &library, "Enables the use of the standard Lua debug library.", 0); // f_007781b0
    Engine::GetScreenState().debugLibrary = library == 1;
    parts.lua->SetScreenLibraries(GiveLibraries);
    return true;
}
static void Stop() { DllMain(nullptr, DLL_PROCESS_DETACH, nullptr); }

static bool s_made;

// f_004d3a90. The setup isn't kept, as the player's files are only read.
static void StartGame()
{
    {
        const Ref<ICvPreGame1> pregame = Own(DllGetGameContext()->GetPreGame());
        static const char* const maps[] = {"Assets/Maps/Pangaea.lua", "Assets/Maps/Continents.lua", "Assets/Maps/Archipelago.lua",
            "Assets/Maps/Fractal.lua"};
        if (pregame->randomMapScript())
            pregame->setMapScriptName(maps[rand() % 4]);
    }
    ConnectLocalPlayer(0, "");
    SetLoadedGame(false);
    Turns::Send([] {
        StartNewGame();
        s_made = true;
    });
}
static bool RunMessages()
{
    s_made = false;
    Turns::NetworkFrame();
    return s_made;
}
static bool Finish()
{
    Turns::NetworkFrame();
    return FinishLoading();
}
// f_00666b80
static void Leave()
{
    LeaveGameView();
    Own(DllGetGameContext()->GetPreGame())->closeAllSlots();
    RestoreGameSetup();
}

static bool CanLoad(const std::string& path) { return Saves::CanLoad(Wide(path.c_str())); }
static bool LoadGame(const std::string& path) { return Saves::LoadOver(Wide(path.c_str())); }

const Engine::GameCoreStart g_gameCoreStart
    = {ReadLanguages, Start, Stop, StartGame, RunMessages, EnterGameView, Finish, SelectFirstUnit, UpdateGameView, Leave, IsGridOn, PopupProcessed,
        CanLoad, LoadGame};
