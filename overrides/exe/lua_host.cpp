// The engine's main Lua state and its script threads, read from the original.
#include "lua_calls.h"
#include <initializer_list>

void SetGameDatabase(Database::Connection& database);
void RegisterDatabaseLibs_006e41d0(lua_State* L, lua_State* thread);
int RegisterLocaleLib_00731960(lua_State* L);
void RegisterInclude_00777f70(lua_State* L);
void SetTracebackField_00777a70(lua_State* L);

void WrapReadOnlyTable_0049b410(lua_State* L);

int luaTableCount_00776740(lua_State* L);
int lNextIndex_00776850(lua_State* L);
int lIterStart_00776890(lua_State* L);
int l_Where_007768f0(lua_State* L);
int l_Clamp_00776a30(lua_State* L);
int ClearLuaUpvalueKey_007762d0(lua_State* L);
int LuaDestroyThread_007769c0(lua_State* L);

void (*g_scriptLog)(const char* text);

// 00776240: a thread with its own table of globals. Upvalues: Threads, WeakThreads.
static int CreateThread(lua_State* L)
{
    lua_pushvalue(L, lua_upvalueindex(2));
    const int weakThreads = lua_gettop(L);
    lua_pushvalue(L, lua_upvalueindex(1));
    const int threads = lua_gettop(L);
    lua_newthread(L);
    lua_pushvalue(L, -1);
    lua_pushvalue(L, -1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfenv(L, -3);
    lua_settable(L, threads);
    lua_pushboolean(L, 1);
    lua_settable(L, weakThreads);
    return 1;
}

// 00776910
int LuaThreadCleanup_00776910(lua_State* L)
{
    ClearLuaTable_0077c8a0(L, 1);
    return 0;
}

// 007767a0: table.fill([table,] value, count)
static int Fill(lua_State* L)
{
    int table = 0;
    int value = 0;
    int count = 0;
    switch (lua_gettop(L)) {
    case 2:
        count = luaL_checkinteger(L, 2);
        lua_newtable(L);
        table = lua_gettop(L);
        value = 1;
        break;
    case 3:
        table = 1;
        value = 2;
        count = luaL_checkinteger(L, 3);
        break;
    default:
        luaL_error(L, "Invalid arguments.");
        break;
    }
    for (int i = 1; i <= count; ++i) {
        lua_pushvalue(L, value);
        lua_rawseti(L, table, i);
    }
    lua_pushvalue(L, table);
    return 1;
}

// 00776e60
static int Print(lua_State* L)
{
    const int count = lua_gettop(L);
    lua_getglobal(L, "tostring");
    const int toString = lua_gettop(L);
    luaL_Buffer line;
    luaL_buffinit(L, &line);
    lua_getglobal(L, "StateName");
    if (lua_isstring(L, -1)) {
        luaL_addvalue(&line);
        luaL_addstring(&line, ": ");
    } else {
        lua_pop(L, 1);
    }
    for (int i = 1; i <= count; ++i) {
        if (i > 1)
            luaL_addstring(&line, "\t");
        lua_pushvalue(L, toString);
        lua_pushvalue(L, i);
        lua_call(L, 1, 1);
        if (lua_type(L, -1) != LUA_TSTRING)
            return luaL_error(L, "'tostring' must return a string to 'print'");
        luaL_addvalue(&line);
    }
    luaL_pushresult(&line);
    g_scriptLog(lua_tostring(L, -1));
    return 0;
}

// 00776fc0. The memory functions are left out: the heaps they measure aren't ported.
static int OpenMainState(lua_State* L)
{
    luaL_openlibs(L);
    lua_pushnil(L);
    lua_setglobal(L, "loadstring");
    lua_pushnil(L);
    lua_setglobal(L, "io");
    lua_getglobal(L, "os");
    if (!lua_isnil(L, -1)) {
        for (const char* name : {"execute", "exit", "getenv", "remove", "rename", "setlocale", "sleep"}) {
            lua_pushnil(L);
            lua_setfield(L, -2, name);
        }
    }
    lua_pop(L, 1);
    lua_getglobal(L, "math");
    lua_pushcfunction(L, l_Clamp_00776a30);
    lua_setfield(L, -2, "clamp");
    lua_pop(L, 1);
    lua_getglobal(L, "table");
    lua_pushcfunction(L, luaTableCount_00776740);
    lua_setfield(L, -2, "count");
    lua_pushcfunction(L, Fill);
    lua_setfield(L, -2, "fill");
    lua_pop(L, 1);
    lua_pushcfunction(L, Print);
    lua_setglobal(L, "print");
    lua_pushcfunction(L, lNextIndex_00776850);
    lua_pushcclosure(L, lIterStart_00776890, 1);
    lua_setglobal(L, "ipairs");
    lua_pushcfunction(L, l_Where_007768f0);
    lua_setglobal(L, "where");

    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setglobal(L, "Threads");
    lua_pushvalue(L, -1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_newtable(L);
    lua_pushlstring(L, "k", 1);
    lua_setfield(L, -2, "__mode");
    lua_setmetatable(L, -2);
    lua_setglobal(L, "WeakThreads");
    lua_pushcclosure(L, CreateThread, 2);
    lua_setglobal(L, "_CreateThread");
    lua_pushcclosure(L, ClearLuaUpvalueKey_007762d0, 1);
    lua_setglobal(L, "_DestroyThread");
    return 0;
}

// 00778000: what the gameplay DLL's scripts may use. Those of the interface get less.
static int OpenThread(lua_State* L)
{
    static const char* names[] = {
        "assert", "collectgarbage", "dofile", "error", "getfenv", "getmetatable", "ipairs", "load", "loadfile",
        "loadstring", "next", "pairs", "pcall", "print", "rawequal", "rawget", "rawset", "select", "setfenv",
        "setmetatable", "tonumber", "tostring", "type", "unpack", "_VERSION", "where", "xpcall", "coroutine", "module",
        "require", "package", "string", "table", "math", "io", "os", "debug", nullptr,
    };
    lua_State* thread = static_cast<lua_State*>(lua_touserdata(L, 1));
    lua_gc(L, LUA_GCSTOP, 0);
    FindThreadKey_0077c9d0(L, thread);
    CopyFields_006d36a0(L, LUA_GLOBALSINDEX, names);
    RegisterInclude_00777f70(L);
    SetTracebackField_00777a70(L);
    lua_gc(L, LUA_GCRESTART, 0);
    return 0;
}

// 00777b00: loadstring without compiled code.
static int LoadString(lua_State* L)
{
    size_t length = 0;
    const char* text = luaL_checklstring(L, 1, &length);
    const char* name = luaL_optstring(L, 2, text);
    if (length > 0 && text[0] == 0x1b) {
        lua_pushnil(L);
        lua_pushstring(L, "invalid");
        return 2;
    }
    if (luaL_loadbuffer(L, text, length, name) == 0)
        return 1;
    lua_pushnil(L);
    lua_insert(L, -2);
    return 2;
}

int OpenInterfaceThread_007781b0(lua_State* L)
{
    static const char* globals[] = {
        "assert", "collectgarbage", "error", "getmetatable", "ipairs", "next", "pairs", "pcall", "print", "select",
        "setmetatable", "tonumber", "tostring", "type", "unpack", "_VERSION", "where", "xpcall", nullptr,
    };
    static const char* coroutine[] = {"create", "resume", "running", "status", "wrap", "yield", nullptr};
    static const char* string[] = {
        "byte", "char", "find", "format", "gmatch", "gsub", "len", "lower", "match", "rep", "reverse", "sub", "upper", nullptr,
    };
    static const char* table[] = {"concat", "count", "fill", "insert", "maxn", "remove", "sort", nullptr};
    static const char* math[] = {
        "abs", "acos", "asin", "atan", "atan2", "ceil", "cos", "cosh", "clamp", "deg", "exp", "floor", "fmod", "frexp",
        "huge", "ldexp", "log", "log10", "max", "min", "modf", "pi", "pow", "rad", "random", "randomseed", "sin", "sinh",
        "sqrt", "tan", "tanh", nullptr,
    };
    static const char* os[] = {"clock", "date", "difftime", "time", "tmpname", nullptr};
    static const struct {
        const char* name;
        const char** fields;
    } libraries[] = {{"coroutine", coroutine}, {"string", string}, {"table", table}, {"math", math}, {"os", os}};

    lua_State* thread = static_cast<lua_State*>(lua_touserdata(L, 1));
    lua_gc(L, LUA_GCSTOP, 0);
    FindThreadKey_0077c9d0(L, thread);
    CopyFields_006d36a0(L, LUA_GLOBALSINDEX, globals);
    if (Engine::GetScreenState().debugLibrary) {
        static const char* debug[] = {"debug", nullptr};
        CopyFields_006d36a0(L, LUA_GLOBALSINDEX, debug);
    }
    for (const auto& library : libraries) {
        lua_getglobal(L, library.name);
        lua_newtable(L);
        CopyFields_006d36a0(L, -2, library.fields);
        lua_remove(L, -2);
        WrapReadOnlyTable_0049b410(L);
        lua_setfield(L, -2, library.name);
    }
    RegisterInclude_00777f70(L);
    SetTracebackField_00777a70(L);
    lua_pushcfunction(L, LoadString);
    lua_setfield(L, -2, "loadstring");
    lua_gc(L, LUA_GCRESTART, 0);
    return 0;
}

// f_007761f0 and f_00776970 of the decomp pass the thread through an int.
static int NewThread(lua_State* L)
{
    lua_State** thread = static_cast<lua_State**>(lua_touserdata(L, 1));
    lua_getglobal(L, "_CreateThread");
    if (CallProtected_0086a2a0(L, 0, 1))
        *thread = lua_tothread(L, -1);
    return 0;
}

lua_State* NewLuaThread(lua_State* L)
{
    lua_State* thread = nullptr;
    lua_cpcall(L, NewThread, &thread);
    return thread;
}

// f_00777390
void DestroyLuaThread(lua_State* L, lua_State* thread)
{
    lua_cpcall(L, LuaDestroyThread_007769c0, thread);
    lua_gc(L, LUA_GCCOLLECT, 0);
}

namespace Engine {

LuaHost::LuaHost(Database::Connection& gameDatabase, void (*log)(const char* text))
    : m_state(luaL_newstate())
{
    SetGameDatabase(gameDatabase);
    g_scriptLog = log;
    CallProtected_0086ac00(m_state, OpenMainState, nullptr);
    lua_gc(m_state, LUA_GCSETPAUSE, 0x8c);
    lua_gc(m_state, LUA_GCSETSTEPMUL, 0x78);
}

LuaHost::~LuaHost()
{
    SetGameCore(nullptr);
    SetMods(nullptr);
    lua_close(m_state);
}

// 006c7940. The engine also gives the thread ArtInfo, the interface's enums, Network, Steam, ContentManager, FLua,
// OptionsManager and UI; none of them are ported.
lua_State* LuaHost::CreateThread(const char* name)
{
    lua_State* thread = NewLuaThread(m_state);
    if (!thread)
        return nullptr;
    lua_pushstring(thread, name);
    lua_setglobal(thread, "StateName");
    CallProtected_0086ac00(m_state, OpenThread, thread);
    GiveLuaEvents_0076e410(m_state, thread);
    RegisterDatabaseLibs_006e41d0(m_state, thread);
    RegisterLuaLib_0077cb70(m_state, thread, "Locale", RegisterLocaleLib_00731960);
    GiveModding_0076ae30(m_state, thread);
    GiveGameCore_00758820(m_state, thread);
    return thread;
}

// The start of 0067a690, without Profiler
lua_State* LuaHost::CreateInterfaceThread(const char* name)
{
    lua_State* thread = NewLuaThread(m_state);
    if (!thread)
        return nullptr;
    lua_pushstring(thread, name);
    lua_setglobal(thread, "StateName");
    CallProtected_0086ac00(m_state, OpenInterfaceThread_007781b0, thread);
    GiveLuaEvents_0076e410(m_state, thread);
    RegisterDatabaseLibs_006e41d0(m_state, thread);
    RegisterLuaLib_0077cb70(m_state, thread, "Locale", RegisterLocaleLib_00731960);
    GiveModding_0076ae30(m_state, thread);
    GiveInterfaceLibs(m_state, thread);
    GiveMapFunctions(thread);
    if (GetScreenState().gameState == 2 || GetScreenState().gameState == 9) { // while loading and in a game
        GiveGameEvents(thread);
        GiveGameCore_00758820(m_state, thread);
    }
    return thread;
}

void LuaHost::DestroyThread(lua_State* thread)
{
    DestroyLuaThread(m_state, thread);
}

bool LuaHost::RunFile(lua_State* thread, const char* path)
{
    return RunFile_0086a750(thread, path);
}

bool LuaHost::Call(lua_State* thread, int arguments, int results)
{
    return CallProtected_0086a2a0(thread, arguments, results);
}

}
