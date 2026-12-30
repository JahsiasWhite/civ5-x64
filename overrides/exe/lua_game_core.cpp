// The gameplay DLL's own functions, which scripts get from the table "GameCore".
#include "lua_calls.h"

void CopyTableInto_0077c960(lua_State* L, int index);

static lua_CFunction g_registerGameData;

extern const char g_szName_007587a0[] = "GameCore";
extern const char g_szNameAgain_007587a0[] = "GameCore";

// The start of 007583e0; the DLL does the rest.
static int RegisterGameData(lua_State* L)
{
    lua_createtable(L, 0, 2);
    lua_setglobal(L, "MapModData");
    return g_registerGameData(L);
}

// f_007586d0. There the thread also gets what the interface's scripts do (007781b0), which isn't ported.
int Lua_Open_007587a0(lua_State* L)
{
    lua_State* thread = NewLuaThread(L);
    FindThreadKey_0077c9d0(L, thread);
    const int globals = lua_gettop(L);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setglobal(L, "GameCore");
    lua_newtable(L);
    lua_pushvalue(L, globals);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_setfenv(L, globals - 1);
    if (!CallProtected_0086ac00(thread, RegisterGameData, nullptr))
        luaL_error(L, "Failed to register game data.");
    DestroyLuaThread(L, thread);
    return 0;
}
bool LoadLibrary_007587a0(lua_State* L, lua_CFunction open, unsigned int) { return CallProtected_0086ac00(L, open, nullptr); }
void FindThreadKey_007587a0(lua_State* L, lua_State* thread) { FindThreadKey_0077c9d0(L, thread); }
void CopyTableInto_007587a0(lua_State* L, int index) { CopyTableInto_0077c960(L, index); }
int Lua_Bind_007587a0(lua_State* L);

// 00758820
void GiveGameCore_00758820(lua_State* L, lua_State* thread)
{
    if (g_registerGameData)
        CallProtected_0086ac00(L, Lua_Bind_007587a0, thread);
}

namespace Engine {

void LuaHost::SetGameCore(int (*registerGameData)(lua_State*)) { g_registerGameData = registerGameData; }

}
