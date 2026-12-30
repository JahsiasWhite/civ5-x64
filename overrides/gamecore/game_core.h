// The engine's start of the gameplay DLL, and what the DLL asks of the engine.
#pragma once
#include <string>
#include "engine_config.h"

class ICvGameContext1;
class ICvEngineScriptSystem1;
class ICvEngineUtility4;
class ICvUserInterface2;
namespace Database { class Connection; }
namespace Engine { class LuaHost; }

// The engine has one of each; the DLL reaches them through its utility.
struct GameCoreOwner {
    Database::Connection* m_pGameDatabase = nullptr;
    Database::Connection* m_pModsDatabase = nullptr;
    Engine::LuaHost* m_pLua = nullptr;
    bool m_bValidateDatabase = false;
    std::string m_sCacheFolder;
    std::string m_sVersion; // the program's own
    // The player's options for scenarios
    bool m_bQuickCombat = false;
    bool m_bQuickMovement = false;
};

// 007b2d50, when no DLL was running yet. Null if the DLL doesn't give a context.
ICvGameContext1* StartGameCore(const GameCoreOwner& owner, UserConfig& config);
const GameCoreOwner& GetGameCoreOwner();

ICvEngineUtility4* CreateEngineUtility();
ICvUserInterface2* CreateEngineInterface();
// The utility's settings for the DLL's thread
void SetGameCoreThreading(bool on, bool usesJobManager);
ICvEngineScriptSystem1* GetEngineScriptSystem();

void SetNetMessageLog(bool on);
// 0047db30
std::string GuidText(const GUID& guid, bool punctuation);
