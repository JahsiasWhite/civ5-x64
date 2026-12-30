// The decomp's file passes the thread as an int.
#include "lua_calls.h"

int Lua_RegisterDatabase_006b8d60(lua_State* L);
int Lua_RegisterGameInfo_006e3b60(lua_State* L);
int Lua_RegisterGameDefines_006e3e80(lua_State* L);

void RegisterDatabaseLibs_006e41d0(lua_State* L, lua_State* thread)
{
    RegisterLuaLib_0077cb70(L, thread, "DB", Lua_RegisterDatabase_006b8d60);
    RegisterLuaLib_0077cb70(L, thread, "GameInfo", Lua_RegisterGameInfo_006e3b60);
    RegisterLuaLib_0077cb70(L, thread, "GameDefines", Lua_RegisterGameDefines_006e3e80);
}
