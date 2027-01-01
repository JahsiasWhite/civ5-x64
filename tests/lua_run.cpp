// Lua runs a script and recovers from an error.
#include <cstdio>
#include <cstring>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

int main()
{
    lua_State* L = luaL_newstate();
    luaL_openlibs(L);
    const char* script =
        "local ok, message = pcall(function() error('expected', 0) end)\n"
        "assert(not ok)\n"
        "return message, 6 * 7";
    if (luaL_loadstring(L, script) != 0 || lua_pcall(L, 0, 2, 0) != 0) {
        std::printf("FAILED: %s\n", lua_tostring(L, -1));
        return 1;
    }
    bool passed = std::strcmp(lua_tostring(L, -2), "expected") == 0 && lua_tointeger(L, -1) == 42;
    // What the game's lua51_Win32.dll gives
    const struct {
        double number;
        int integer;
    } rounded[] = {{7.5, 8}, {6.5, 6}, {-0.5, 0}, {-1.5, -2}, {2.4, 2}, {-2.6, -3}, {2147483647.0, 2147483647}, {3e9, -2147483647 - 1}};
    for (const auto& r : rounded) {
        lua_pushnumber(L, r.number);
        passed = passed && lua_tointeger(L, -1) == r.integer;
    }
    lua_close(L);
    std::printf(passed ? "Lua test: passed\n" : "FAILED: wrong results\n");
    return passed ? 0 : 1;
}
