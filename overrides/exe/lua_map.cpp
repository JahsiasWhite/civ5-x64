// Global functions: places on the map and finding controls, for the interface's scripts. Without a drawn map no place has a point in the world, as in the original.
// Left out: what changes the water, the strategic view and the waves.
#include "lua_calls.h"
#include "interface_lua.h"

static int Field(lua_State* L, const char* name)
{
    lua_getfield(L, 1, name);
    const int value = static_cast<int>(lua_tointeger(L, -1));
    lua_pop(L, 1);
    return value;
}
static void SetField(lua_State* L, const char* name, int value) { lua_pushinteger(L, value); lua_setfield(L, -2, name); }

// 00675d90
static int ToGridFromHex(lua_State* L)
{
    const int x = static_cast<int>(lua_tointeger(L, 1)), y = static_cast<int>(lua_tointeger(L, 2));
    lua_pushinteger(L, x + (y >> 1));
    lua_pushinteger(L, y);
    return 2;
}
// 00678d30
static int ToHexFromGrid(lua_State* L)
{
    const bool table = lua_istable(L, 1);
    const int x = table ? Field(L, "x") : 0, y = table ? Field(L, "y") : 0;
    lua_createtable(L, 0, 2);
    SetField(L, "x", x - (y >> 1));
    SetField(L, "y", y);
    return 1;
}
// 00675f40
static int GridToWorld(lua_State* L)
{
    for (int i = 0; i < 4; ++i)
        lua_pushnumber(L, 0);
    return 4;
}
// 00678d50, 00678d70
static int HexToWorld(lua_State* L)
{
    lua_createtable(L, 0, 4);
    for (const char* const name : {"x", "y", "z", "w"})
        SetField(L, name, 0);
    return 1;
}
static int InStrategicView(lua_State* L) { lua_pushboolean(L, false); return 1; } // 005d6720

// 0067e6b0
static int LookUpControl(lua_State* L)
{
    Engine::UI::Control* const control = Engine::UI::Manager::Get().LookUpControl(luaL_optstring(L, 1, ""));
    if (!control)
        return 0;
    Engine::UI::PushControl(L, control);
    return 1;
}

void GiveMapFunctions(lua_State* thread)
{
    lua_register(thread, "ToGridFromHex", ToGridFromHex);
    lua_register(thread, "ToHexFromGrid", ToHexFromGrid);
    lua_register(thread, "GridToWorld", GridToWorld);
    lua_register(thread, "HexToWorld", HexToWorld);
    lua_register(thread, "HexVertexToWorld", HexToWorld);
    lua_register(thread, "InStrategicView", InStrategicView);
    lua_register(thread, "LookUpControl", LookUpControl);
}
