// The decomp's Lua helpers, under the names their files give them.
#pragma once
#include "Engine/LuaHost.h"
#include "LuaApi.h"

// Errors and messages
void LogError(const char* format, ...);
void LogLuaError_0086ac00(lua_State* L, int error);

// Calls that keep errors in; false if there was one
bool CallProtected_0086a2a0(lua_State* L, int arguments, int results);
bool CallProtected_0086ac00(lua_State* L, lua_CFunction function, void* data);

// Opens a library and gives it to a thread, read-only.
void RegisterLuaLib_0077cb70(lua_State* L, lua_State* thread, const char* name, lua_CFunction open);

bool ToBoolOr_00596c00(lua_State* L, int index, bool defaultValue);
void ClearLuaTable_0077c8a0(lua_State* L, int index);
// False if the file can't be read, or has an error.
bool RunFile_0086a750(lua_State* L, const char* path);
void CopyFields_006d36a0(lua_State* L, int index, const char** names);
// Pushes the thread and its globals.
void FindThreadKey_0077c9d0(lua_State* L, lua_State* thread);

// Threads with their own globals, and what they share
lua_State* NewLuaThread(lua_State* L);
// Gives a thread what the interface's scripts may use.
int OpenInterfaceThread_007781b0(lua_State* L);
void DestroyLuaThread(lua_State* L, lua_State* thread);
void GiveLuaEvents_0076e410(lua_State* L, lua_State* thread);
void GiveGameCore_00758820(lua_State* L, lua_State* thread);
void GiveModding_0076ae30(lua_State* L, lua_State* thread);
// Events, the interface's enums, and the libraries for its screens
void GiveInterfaceLibs(lua_State* L, lua_State* thread);
void GiveMapFunctions(lua_State* thread);
// For ContentManager
void SetContentMods(Engine::Mods* mods);
