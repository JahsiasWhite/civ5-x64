// Starts the gameplay DLL for a program with the interface, and gives the scripts what needs it.
#include "CvGameCoreDLLPCH.h"
#include "engine_settings.h"
#include "game_core.h"
#include "screen_libs.h"
#include "../include/Engine/GameCoreStart.h"
#include "../include/Engine/LuaHost.h"

BOOL APIENTRY DllMain(HANDLE, DWORD, LPVOID);
void RegisterLuaLib_0077cb70(lua_State* L, lua_State* thread, const char* name, lua_CFunction open);

static UserConfig s_config, s_user, s_graphics;

static void GiveLibraries(lua_State* L, lua_State* thread)
{
    RegisterLuaLib_0077cb70(L, thread, "OptionsManager", OpenOptions_0076fef0);
    RegisterLuaLib_0077cb70(L, thread, "UI", OpenUI_00760d50);
    RegisterLuaLib_0077cb70(L, thread, "PreGame", OpenPreGame_00774d50);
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
    // 00476ca0: the original's own version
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
    parts.lua->SetScreenLibraries(GiveLibraries);
    return true;
}
static void Stop() { DllMain(nullptr, DLL_PROCESS_DETACH, nullptr); }

const Engine::GameCoreStart g_gameCoreStart = {Start, Stop};
