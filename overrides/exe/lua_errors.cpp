// The script log and lock.
#include <cstdarg>
#include <cstdio>
#include "lua_calls.h"
#ifdef _WIN32
#include <windows.h>
#endif

extern void (*g_scriptLog)(const char* text);

// f_0086a120 and f_0086a180 of the decomp keep the log as a 32-bit member pointer. The second also looks up the
// script's line, but doesn't use it.
static void Log(const char* format, va_list arguments)
{
    char text[0x400];
    vsprintf_s(text, sizeof(text), format, arguments);
    g_scriptLog(text);
}
void LogError(const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    Log(format, arguments);
    va_end(arguments);
}
void LuaError_0086a180(lua_State*, const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    Log(format, arguments);
    va_end(arguments);
}

extern const char g_szText_009cd778[] = "%s";
extern const char g_szMemoryError_009cd744[] = "Memory Allocation Error: %s";
extern const char g_szDebug_009cd600[] = "debug";
extern const char g_szTraceback_009cd608[] = "traceback";
extern const char g_szS_009cd66c[] = "%s";
extern const char g_szErrorHandlerError_009cd654[] = "Error Handler Error: %s";
extern const char g_szMemoryAllocationError_009cd638[] = "Memory Allocation Error: %s";
extern const char g_szRuntimeErrorS_009cd624[] = "Runtime Error: %s";
extern const char g_szQuicktraceback_009cd614[] = "quicktraceback";

class FCriticalSection {
public:
    void Enter();
    void Leave();
};
extern FCriticalSection g_kLuaLock_05efc994;
FCriticalSection g_kLuaLock_05efc994;

#ifdef _WIN32
static CRITICAL_SECTION* Lock()
{
    static CRITICAL_SECTION* const lock = [] {
        static CRITICAL_SECTION section;
        InitializeCriticalSection(&section);
        return &section;
    }();
    return lock;
}
void FCriticalSection::Enter() { EnterCriticalSection(Lock()); }
void FCriticalSection::Leave() { LeaveCriticalSection(Lock()); }
#else
// The web build has one thread.
void FCriticalSection::Enter() {}
void FCriticalSection::Leave() {}
#endif

// f_0086ac00 of the decomp takes the data pointer for a size.
bool CallProtected_0086ac00(lua_State* L, lua_CFunction function, void* data)
{
    g_kLuaLock_05efc994.Enter();
    const int error = lua_cpcall(L, function, data);
    if (error) {
        LogLuaError_0086ac00(L, error);
        lua_pop(L, 1);
    }
    g_kLuaLock_05efc994.Leave();
    return error == 0;
}

// f_0077cb70 of the decomp keeps pointers in an int.
struct GlobalLoader_0077cae0 {
    lua_State* thread;
    const char* name;
    lua_CFunction load;
};
int LoadGlobal_0077cae0(lua_State* L);

void RegisterLuaLib_0077cb70(lua_State* L, lua_State* thread, const char* name, lua_CFunction open)
{
    GlobalLoader_0077cae0 loader = {thread, name, open};
    CallProtected_0086ac00(L, LoadGlobal_0077cae0, &loader);
}

// 0077ca40
int l_NewIndex_0078e9c0(lua_State* L)
{
    return luaL_error(L, "Attempt to modify read-only table");
}
