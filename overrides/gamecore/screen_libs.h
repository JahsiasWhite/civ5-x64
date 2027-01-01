// The libraries of the interface's scripts that need the gameplay DLL or the player's files
#pragma once
#include <string>
struct lua_State;
class UserConfig;

int OpenPreGame_00774d50(lua_State* L);
int OpenOptions_0076fef0(lua_State* L);
int OpenUI_00760d50(lua_State* L);
void AddGameUI(lua_State* L); // what needs a running game, to the table on top
// Saved games and replays, to the table on top
void AddSavesUI(lua_State* L);
void AddSavesModding(lua_State* L);
int OpenNetwork_0076d690(lua_State* L);
int OpenMatchmaking_00765690(lua_State* L);
const std::string& GetHistoryFile(); // the player's, or ""

// Where the last game's choices are: config.ini and the path of the player's history database, if there is one
void SetPreGameConfig(UserConfig* config, const std::string& history);
void RestoreGameSetup(); // after the game has started
// UserSettings.ini and GraphicsSettingsDX11.ini
void ReadOptions(UserConfig& user, UserConfig& graphics);
void SetBadAttackInterrupt(bool on);
void SetCityAttackInterrupt(bool on);
void ForgetAdvisorMessages(); // all count as not seen
bool IsGridOn();
bool ToggleOption(const char* name); // true if it is on now
