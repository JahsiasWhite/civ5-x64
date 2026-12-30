// FLua, ported from the SDK's FLuaWin32.lib.
#include "CvGameCoreDLLPCH.h"
#include <cstdarg>

namespace FLua {

// A plain function is kept in the member pointer, with no object.
void ErrorHandler::operator()(const TCHAR* error) const
{
    if (m_pkClass) {
        (m_pkClass->*m_pfnFunc)(error);
    } else {
        ErrorHandlerStaticFunc function;
        memcpy(&function, &m_pfnFunc, sizeof(function));
        function(error);
    }
}

namespace Details {
void Error(const TCHAR* format, ...)
{
    char text[0x400];
    va_list args;
    va_start(args, format);
    vsprintf_s(text, format, args);
    va_end(args);
    GetErrorHandler()(text);
}

void HandleCPCallError(lua_State* L, int result)
{
    const char* message = lua_tostring(L, -1);
    switch (result) {
    case LUA_ERRRUN: Error("Runtime Error: %s", message); break;
    case LUA_ERRMEM: Error("Memory Allocation Error: %s", message); break;
    case LUA_ERRERR: Error("Error Handler Error: %s", message); break;
    default: Error("%s", message); break;
    }
}

bool CCallWithErrorHandling(lua_State* L, lua_CFunction function, void* data)
{
    const int result = lua_cpcall(L, function, data);
    if (result == 0)
        return true;
    HandleCPCallError(L, result);
    lua_pop(L, 1);
    return false;
}
}

Value::Value() : m_pkLuaState(nullptr), m_iRef(LUA_NOREF) {}
Value::Value(lua_State* L, int index) : m_pkLuaState(L), m_iRef(LUA_NOREF)
{
    lua_checkstack(L, 1);
    lua_pushvalue(L, index);
    m_iRef = luaL_ref(L, LUA_REGISTRYINDEX);
}
Value::~Value() { Unref(); }

void Value::Unref()
{
    if (m_pkLuaState && m_iRef != LUA_NOREF)
        luaL_unref(m_pkLuaState, LUA_REGISTRYINDEX, m_iRef);
    m_pkLuaState = nullptr;
    m_iRef = LUA_NOREF;
}

void Value::Set(lua_State* L, int index)
{
    Unref();
    m_pkLuaState = L;
    if (L) {
        lua_checkstack(L, 1);
        lua_pushvalue(L, index);
        m_iRef = luaL_ref(L, LUA_REGISTRYINDEX);
    }
}

bool Value::Push() const
{
    if (!m_pkLuaState || m_iRef == LUA_NOREF)
        return false;
    lua_checkstack(m_pkLuaState, 1);
    lua_rawgeti(m_pkLuaState, LUA_REGISTRYINDEX, m_iRef);
    return true;
}

bool Table::Push() const { return m_kLuaVal.Push(); }

}
