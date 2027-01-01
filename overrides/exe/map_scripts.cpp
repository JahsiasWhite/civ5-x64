// What the map scripts say about themselves: their names, options and the packages they need.
#include "lua_calls.h"
#include "Database/Connection.h"
#include "Database/Results.h"
#include "Engine/GameDatabases.h"
#include <cstdio>
#include <string>

void RegisterDatabaseLibs_006e41d0(lua_State* L, lua_State* thread);
int RegisterLocaleLib_00731960(lua_State* L);
const char* FindBaseName_004d67a0(const char* text, unsigned int length, unsigned int* outLength);

// f_004d6730: what follows the last slash.
const char* FindFileName_004d6730(const char* text, unsigned int length, unsigned int* outLength)
{
    *outLength = length;
    const char* name = text;
    if (!text)
        return name;
    for (unsigned int i = 0; i < length; ++i) {
        if (text[i] != '\\' && text[i] != '/')
            continue;
        if (i + 1 >= length) {
            *outLength = 0;
            return nullptr;
        }
        name = text + i + 1;
        *outLength = length - i - 1;
    }
    return name;
}

namespace {

struct MapScript {
    Database::Connection* database;
    const std::string* path;
};

// These leave the field on the stack, as the original does.
bool GetField(lua_State* L, int table, const char* name)
{
    lua_getfield(L, table, name);
    return !lua_isnoneornil(L, -1);
}

int GetFlag(lua_State* L, int table, const char* name, int otherwise)
{
    if (!GetField(L, table, name))
        return otherwise;
    return lua_isboolean(L, -1) ? lua_toboolean(L, -1) : static_cast<int>(lua_tointeger(L, -1));
}

int GetNumber(lua_State* L, int table, const char* name)
{
    return GetField(L, table, name) ? static_cast<int>(lua_tointeger(L, -1)) : 0;
}

void AddValues(lua_State* L, Database::Results& insert, const std::string& path, const std::string& option)
{
    const int values = lua_gettop(L);
    const int count = static_cast<int>(lua_objlen(L, -1));
    for (int i = 1; i <= count; ++i) {
        insert.Bind(1, path.c_str(), static_cast<int>(path.size()), false);
        insert.Bind(2, option.c_str(), false);
        insert.Bind(5, i);
        insert.Bind(6, i);
        lua_rawgeti(L, values, i);
        if (lua_type(L, -1) == LUA_TSTRING) {
            insert.Bind(3, lua_tostring(L, -1), true);
            insert.BindNULL(4);
            insert.Execute();
        } else if (lua_istable(L, -1)) {
            const int value = lua_gettop(L);
            lua_rawgeti(L, value, 1);
            lua_rawgeti(L, value, 2);
            insert.Bind(3, lua_tostring(L, -2), true);
            insert.Bind(4, lua_tostring(L, -1), true);
            insert.Execute();
            lua_settop(L, value);
        }
        insert.Reset();
        lua_pop(L, 1);
    }
}

// The original also prints the type of each key and value to a console it doesn't have.
void AddOptions(lua_State* L, Database::Connection& database, const std::string& path)
{
    Database::Results insert(nullptr);
    database.Execute(insert, "INSERT INTO MapScriptOptions(FileName, OptionID, Name, Description, ReadOnly, Hidden, DefaultValue, "
        "SortPriority) VALUES(?,?,?,?,?,?,?,?)", -1);
    Database::Results insertValue(nullptr);
    database.Execute(insertValue, "INSERT INTO MapScriptOptionPossibleValues(FileName,OptionID, Name, Description, Value, SortIndex) "
        "VALUES(?,?,?,?,?,?)", -1);
    const int options = lua_gettop(L);
    int unnamed = 1;
    lua_pushnil(L);
    while (lua_next(L, options)) {
        const int option = lua_gettop(L);
        lua_pushvalue(L, -2);
        if (const char* key = lua_tostring(L, -1)) {
            // The original keeps Lua's own text, which may be gone by the time the values are added.
            const std::string id = key;
            insert.Bind(1, path.c_str(), static_cast<int>(path.size()), false);
            insert.Bind(2, id.c_str(), false);
            char name[64];
            if (GetField(L, option, "Name")) {
                insert.Bind(3, lua_tostring(L, -1), false);
            } else {
                std::snprintf(name, sizeof(name), "Option %i", unnamed++);
                insert.Bind(3, name, true);
            }
            if (GetField(L, option, "Description"))
                insert.Bind(4, lua_tostring(L, -1), false);
            lua_getfield(L, option, "ReadOnly");
            insert.Bind(5, lua_toboolean(L, -1));
            lua_getfield(L, option, "Hidden");
            insert.Bind(6, lua_toboolean(L, -1));
            insert.Bind(7, GetFlag(L, option, "DefaultValue", 0));
            insert.Bind(8, GetNumber(L, option, "SortPriority"));
            insert.Execute();
            insert.Reset();
            lua_settop(L, option);
            lua_getfield(L, option, "Values");
            if (lua_istable(L, -1))
                AddValues(L, insertValue, path, id);
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
}

// f_007aedc0
int LoadMapScript(lua_State* L)
{
    const MapScript& script = *static_cast<MapScript*>(lua_touserdata(L, 1));
    Database::Connection& database = *script.database;
    const std::string& path = *script.path;
    const int length = static_cast<int>(path.size());
    Database::Results insert(nullptr);
    database.Execute(insert, "INSERT INTO MapScripts VALUES(?,?,?,?,?,?,?,?,?,?,?)", -1);
    Database::Results insertPackage(nullptr);
    database.Execute(insertPackage, "INSERT INTO MapScriptRequiredDLC (FileName, PackageID) VALUES (?,?);", -1);

    if (!GetField(L, LUA_GLOBALSINDEX, "GetMapScriptInfo"))
        return 0;
    if (lua_isfunction(L, -1))
        lua_call(L, 0, 1);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
    }
    const int info = lua_gettop(L);
    insert.Bind(1, path.c_str(), length, false);
    if (GetField(L, info, "Name")) {
        insert.Bind(2, lua_tostring(L, -1), true);
    } else {
        unsigned int nameLength = 0;
        const char* name = FindBaseName_004d67a0(path.c_str(), length, &nameLength);
        insert.Bind(2, name, static_cast<int>(nameLength), false);
    }
    if (GetField(L, info, "Description"))
        insert.Bind(3, lua_tostring(L, -1), true);
    insert.Bind(4, GetFlag(L, info, "IsAdvancedMap", 1));
    insert.Bind(5, GetFlag(L, info, "SupportsSinglePlayer", 1));
    insert.Bind(6, GetFlag(L, info, "SupportsMultiplayer", 1));
    if (GetField(L, info, "DefaultCityStates"))
        insert.Bind(7, static_cast<int>(lua_tointeger(L, -1)));
    else
        insert.BindNULL(7);
    insert.Bind(8, GetNumber(L, info, "Hidden"));
    insert.Bind(9, GetNumber(L, info, "IconIndex"));
    insert.Bind(10, GetField(L, info, "IconAtlas") ? lua_tostring(L, -1) : "WORLDTYPE_ATLAS", true);
    if (GetField(L, info, "Folder"))
        insert.Bind(11, lua_tostring(L, -1), true);
    else
        insert.BindNULL(11);
    insert.Execute();
    insert.Reset();
    lua_settop(L, info);

    if (GetField(L, info, "CustomOptions"))
        AddOptions(L, database, path);

    if (GetField(L, info, "RequiredDLC")) {
        const int count = static_cast<int>(lua_objlen(L, -1));
        for (int i = 1; i <= count; ++i) {
            lua_rawgeti(L, -1, i);
            if (const char* package = lua_tostring(L, -1)) {
                insertPackage.Bind(1, path.c_str(), length, false);
                insertPackage.Bind(2, package, false);
                insertPackage.Execute();
                insertPackage.Reset();
            }
            lua_pop(L, 1);
        }
    }
    return 0;
}

// 007761a0
int RunScript(lua_State* L)
{
    const std::string& path = *static_cast<const std::string*>(lua_touserdata(L, 1));
    if (!RunFile_0086a750(L, path.c_str()))
        luaL_error(L, "Error loading %s.", path.c_str());
    return 0;
}

// f_007af9e0: each script has globals of its own, and sees the thread's.
int ParseScript(lua_State* L)
{
    MapScript* script = static_cast<MapScript*>(lua_touserdata(L, 1));
    lua_State* thread = lua_newthread(L);
    lua_newtable(L);
    lua_newtable(L);
    lua_getfenv(L, -3);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_setfenv(L, -2);
    if (CallProtected_0086ac00(thread, RunScript, const_cast<std::string*>(script->path)))
        CallProtected_0086ac00(thread, LoadMapScript, script);
    lua_pop(L, 1);
    return 0;
}

}

namespace Engine {

// f_007b05c0. The engine also gives the thread the interface's enums, Network, Steam, ContentManager, ArtInfo,
// OptionsManager and UI; none of them are ported.
bool ParseMapScripts(LuaHost& lua, Database::Connection& database, const std::vector<std::string>& scripts)
{
    lua_State* const L = lua.GetState();
    lua_State* const thread = NewLuaThread(L);
    if (!thread)
        return false;
    CallProtected_0086ac00(L, OpenInterfaceThread_007781b0, thread);
    GiveLuaEvents_0076e410(L, thread);
    RegisterDatabaseLibs_006e41d0(L, thread);
    RegisterLuaLib_0077cb70(L, thread, "Locale", RegisterLocaleLib_00731960);
    GiveModding_0076ae30(L, thread);
    for (const std::string& path : scripts) {
        MapScript script = {&database, &path};
        CallProtected_0086ac00(thread, ParseScript, &script);
    }
    DestroyLuaThread(L, thread);
    return true;
}

}
