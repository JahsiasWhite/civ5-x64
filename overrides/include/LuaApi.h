// The Lua API for decomp files. They keep lengths in an unsigned int, which is too small for size_t on x64.
#pragma once
#include <type_traits>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}
#undef lua_equal

inline const char* lua_tolstring(lua_State* L, int index, unsigned int* length)
{
    size_t size = 0;
    const char* text = lua_tolstring(L, index, &size);
    if (length)
        *length = static_cast<unsigned int>(size);
    return text;
}
inline const char* luaL_checklstring(lua_State* L, int argument, unsigned int* length)
{
    size_t size = 0;
    const char* text = luaL_checklstring(L, argument, &size);
    if (length)
        *length = static_cast<unsigned int>(size);
    return text;
}
// For a plain 0 or NULL.
template <class T> std::enable_if_t<std::is_integral<T>::value, const char*> lua_tolstring(lua_State* L, int index, T)
{
    return lua_tolstring(L, index, static_cast<size_t*>(nullptr));
}
template <class T> std::enable_if_t<std::is_integral<T>::value, const char*> luaL_checklstring(lua_State* L, int argument, T)
{
    return luaL_checklstring(L, argument, static_cast<size_t*>(nullptr));
}
