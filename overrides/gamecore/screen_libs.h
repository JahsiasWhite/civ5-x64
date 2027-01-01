// The libraries of the interface's scripts that need the gameplay DLL or the player's files
#pragma once
struct lua_State;
class UserConfig;

int OpenPreGame_00774d50(lua_State* L);
int OpenOptions_0076fef0(lua_State* L);
int OpenUI_00760d50(lua_State* L);

// Where LoadPreGameSettings reads the last game's choices; the game has to start first.
void SetPreGameConfig(UserConfig* config);
// UserSettings.ini and GraphicsSettingsDX11.ini
void ReadOptions(UserConfig& user, UserConfig& graphics);
