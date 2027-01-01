// The libraries of the interface's scripts that need the gameplay DLL or the player's files
#pragma once
#include <string>
struct lua_State;
class UserConfig;

int OpenPreGame_00774d50(lua_State* L);
int OpenOptions_0076fef0(lua_State* L);
int OpenUI_00760d50(lua_State* L);

// Where the last game's choices are: config.ini and the path of the player's history database, if there is one
void SetPreGameConfig(UserConfig* config, const std::string& history);
void RestoreGameSetup(); // after the game has started
// UserSettings.ini and GraphicsSettingsDX11.ini
void ReadOptions(UserConfig& user, UserConfig& graphics);
