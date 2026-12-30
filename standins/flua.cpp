#include "CvGameCoreDLLPCH.h"
#include <cstdarg>
#include <cstdio>

namespace FLua {

namespace Details {
void Error(const TCHAR* format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    fprintf(stderr, "Lua: %s\n", text);
}

bool CCallWithErrorHandling(lua_State* L, lua_CFunction function, void* data)
{
    if (lua_cpcall(L, function, data) == 0)
        return true;
    const char* message = lua_tostring(L, -1);
    Error("%s", message ? message : "unknown error");
    lua_pop(L, 1);
    return false;
}
}

Value::Value() : m_pkLuaState(nullptr), m_iRef(LUA_NOREF) {}
Value::Value(lua_State* L, int index) : m_pkLuaState(nullptr), m_iRef(LUA_NOREF) { Set(L, index); }
Value::~Value() { Unref(); }

void Value::Unref()
{
    if (Valid())
        luaL_unref(m_pkLuaState, LUA_REGISTRYINDEX, m_iRef);
    m_pkLuaState = nullptr;
    m_iRef = LUA_NOREF;
}

void Value::Set(lua_State* L, int index)
{
    lua_pushvalue(L, index);
    Unref();
    m_pkLuaState = L;
    m_iRef = luaL_ref(L, LUA_REGISTRYINDEX);
}

bool Value::Push() const
{
    if (!Valid())
        return false;
    lua_rawgeti(m_pkLuaState, LUA_REGISTRYINDEX, m_iRef);
    return true;
}

bool Table::Push() const { return m_kLuaVal.Push(); }

}
