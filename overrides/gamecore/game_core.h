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
    std::string m_sBuild;
    std::wstring m_sUserFolder; // where saved games go, with a backslash at the end
    // The player's options for scenarios
    bool m_bQuickCombat = false;
    bool m_bQuickMovement = false;
    // The player's options, with the defaults of UserSettings.ini
    bool m_bWorkersDontReplace = false;
    bool m_bWorkersLeaveFeatures = false;
    bool m_bQuickSelectionAdvance = false;
    bool m_bAutoUnitCycle = true;
    bool m_bAutoEndTurn = false;
    bool m_bMultiplayerAutoEndTurn = false;
    bool m_bNoRewardPopups = false;
    bool m_bSinglePlayerQuickCombat = false;
    bool m_bMultiplayerQuickCombat = true;
    bool m_bAdvisorBadAttackInterrupt = true;
    bool m_bAdvisorCityAttackInterrupt = true;
    int m_iAdvisorLevel = 2;
    int m_iTurnsBetweenAutosave = 10;
    int m_iNumAutosavesKept = 5;
};

// f_007b2d50, when no DLL was running yet. Null if the DLL doesn't give a context.
ICvGameContext1* StartGameCore(const GameCoreOwner& owner, UserConfig& config);
const GameCoreOwner& GetGameCoreOwner();
std::string GetVersionText();
// The player changed them.
void SetGameCoreOptions(const GameCoreOwner& owner);

ICvEngineUtility4* CreateEngineUtility();
ICvEngineUtility4* GetEngineUtility();
ICvUserInterface2* CreateEngineInterface();
// 006741c0: the interface's own frame
void UpdateEngineInterface();
// A leader talks to the player, until the player leaves.
void SendArchaeologyChoice(PlayerTypes player, int unit, int choice);
void SendIdeologyChoice(PlayerTypes player, int choice);
void ShowLeader(PlayerTypes player, int state, const char* text, int animation, int data);
void LeaveLeader();
bool UpdateLeaderView();
// 00673b40
void ResetEngineInterface();
void SetLoadedGame(bool loaded);
// The utility's settings for the DLL's thread
void SetGameCoreThreading(bool on, bool usesJobManager);
ICvEngineScriptSystem1* GetEngineScriptSystem();

void SetNetMessageLog(bool on);
// 0047db30
std::string GuidText(const GUID& guid, bool punctuation);
bool ParseGuid(const std::string& text, GUID& guid); // with or without punctuation
