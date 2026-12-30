// Running script files, and include(). The decomp's f_0086a750 asks the DLL's file system, which the engine's Lua is built without.
#include "lua_calls.h"
#include "Engine/Packages.h"
#include <windows.h>

extern const char g_szRefreshIncludeFileList_009a0118[] = "RefreshIncludeFileList";
extern const char g_szRefreshIncludeFileList_009a0130[] = "RefreshIncludeFileList";

// f_0086a750
bool RunFile_0086a750(lua_State* L, const char* path)
{
    enum { FILE_ERROR = LUA_ERRERR + 1 };
    lua_checkstack(L, 1);
    int error = FILE_ERROR;
    std::string text;
    // Compiled Lua starts with an escape character.
    const bool found = ReadGameFile(path, text);
    if (found && text.empty())
        return true;
    if (found && text[0] != 0x1b)
        error = luaL_loadbuffer(L, text.data(), text.size(), path);
    else
        lua_pushstring(L, path);
    switch (error) {
    case 0:
        return CallProtected_0086a2a0(L, 0, 0);
    case FILE_ERROR:
        LogError("File Error: %s", lua_tostring(L, -1));
        break;
    case LUA_ERRSYNTAX:
        LogError("Syntax Error: %s", lua_tostring(L, -1));
        break;
    case LUA_ERRMEM:
        LogError("Memory Allocation Error: %s", lua_tostring(L, -1));
        break;
    default:
        LogError("Error: %s", lua_tostring(L, -1));
        break;
    }
    lua_pop(L, 1);
    return false;
}

// 00777da0: adds the scripts of one list, or of all of them.
static int AddScripts(lua_State* L, int next, const FileList* list)
{
    std::vector<const FileEntry*> files;
    if (list)
        list->FindFiles(files, "*.lua");
    else
        FindListedFiles(files, "*.lua");
    for (const FileEntry* entry : files) {
        // 004d6b90
        char path[3 * MAX_PATH] = "";
        WideCharToMultiByte(CP_UTF8, 0, GetEntryPath(*entry).c_str(), -1, path, sizeof(path), nullptr, nullptr);
        lua_pushstring(L, path);
        lua_rawseti(L, -2, next++);
    }
    return next;
}

// 00777ec0
int lRefreshIncludeFileList_00777ec0(lua_State* L)
{
    lua_getglobal(L, "IncludeFileList");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setglobal(L, "IncludeFileList");
    }
    const int count = static_cast<int>(lua_objlen(L, -1));
    for (int i = 1; i <= count; ++i) {
        lua_pushnil(L);
        lua_rawseti(L, -2, i);
    }
    // The mods' files are in both. Without mods, the engine adds every script a second time.
    AddScripts(L, AddScripts(L, 1, nullptr), Engine::GetModFiles());
    return 0;
}

// 00777bb0: include(name, all) runs the first file whose path has the name in it, or all of them, and returns their paths.
int lInclude_00777bb0(lua_State* L)
{
    const bool all = ToBoolOr_00596c00(L, 2, false);
    lua_pushvalue(L, lua_upvalueindex(1));
    if (!lua_istable(L, -1))
        luaL_error(L, "An internal error has occurred.");
    const int list = lua_gettop(L);
    lua_getglobal(L, "string");
    lua_getfield(L, -1, "find");
    if (!lua_isfunction(L, -1))
        luaL_error(L, "string.find must be a valid function.");
    const int find = lua_gettop(L);
    lua_newtable(L);
    const int results = lua_gettop(L);
    int next = 1;
    const int count = static_cast<int>(lua_objlen(L, list));
    for (int i = 1; i <= count; ++i) {
        lua_rawgeti(L, list, i);
        if (lua_type(L, -1) != LUA_TSTRING) {
            lua_pop(L, 1);
            continue;
        }
        lua_pushvalue(L, find);
        lua_pushvalue(L, -2);
        lua_pushvalue(L, 1);
        lua_call(L, 2, 1);
        if (lua_isnil(L, -1)) {
            lua_pop(L, 2);
            continue;
        }
        lua_pop(L, 1);
        RunFile_0086a750(L, lua_tostring(L, -1));
        lua_rawseti(L, results, next++);
        if (!all)
            break;
    }
    lua_settop(L, results);
    return 1;
}
