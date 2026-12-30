// GameInfo's Lua functions that have no source yet, read from the original DLL.
#include <cstdio>
#include <cstring>
#include "Database/Connection.h"
#include "Database/Lua.h"
#include "Database/Results.h"
#include "LuaApi.h"

// 1000b1e0
int ResultsGC_1000b1e0(lua_State* L)
{
    delete *static_cast<Database::Results**>(lua_touserdata(L, 1));
    return 0;
}

namespace Database {
namespace Scripting {

int LuaRowLookup_1000bfa0(lua_State* L);
int LuaDBIndex_1000bfa0(lua_State* L) { return LuaRowLookup_1000bfa0(L); }
int LuaTableIndexRow_1000bb10(lua_State* L);
int LuaTableCount_1000b300(lua_State* L);

// 1000b200: a missing column gives nil, and a message if it isn't one of the query's.
int LuaRowIndex_1000b200(lua_State* L)
{
    const char* key = lua_tostring(L, 2);
    lua_pushvalue(L, 2);
    lua_rawget(L, 1);
    if (lua_isnil(L, -1)) {
        lua_pushvalue(L, 2);
        lua_rawget(L, lua_upvalueindex(1));
        if (lua_isnil(L, -1)) {
            luaL_where(L, 1);
            const char* where = lua_tostring(L, -1);
            lua_getglobal(L, "print");
            if (lua_isfunction(L, -1)) {
                lua_pushfstring(L, "%s Cannot find key - %s", where, key);
                lua_call(L, 1, 0);
            } else {
                lua_pop(L, 1);
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    return 1;
}

// 1000b2e0
int LuaRowNewIndex_1000b2e0(lua_State* L)
{
    return luaL_error(L, "Database row is read-only from Lua.");
}

// 1000b390
int LuaTableNewIndex_1000b390(lua_State* L)
{
    return luaL_error(L, "Database table is read-only from Lua.");
}

struct Table {
    Connection* database;
    const char* name;
};
// Both stay on the stack.
static Table PushTable(lua_State* L)
{
    lua_getfield(L, lua_upvalueindex(1), "__db");
    Connection* database = static_cast<Connection*>(lua_touserdata(L, -1));
    lua_getfield(L, lua_upvalueindex(1), "__tablename");
    return {database, lua_tostring(L, -1)};
}

// 1000bcb0: makes the real __index on first use.
int LuaTableIndex_1000bcb0(lua_State* L)
{
    const Table table = PushTable(L);
    lua_getfield(L, lua_upvalueindex(1), "__rowdata");
    const int rows = lua_gettop(L);
    char byID[256];
    sprintf_s(byID, "select * from %s where ROWID = ? LIMIT 1", table.name);
    char byType[256];
    sprintf_s(byType, "select * from %s where Type = ? LIMIT 1", table.name);
    if (!Lua::PushDatabaseQuery(L, table.database, byID))
        luaL_error(L, "Failed to generate id query - ", table.database->ErrorMessage());
    Lua::PushDatabaseQuery(L, table.database, byType);
    lua_pushvalue(L, rows);
    lua_pushcclosure(L, LuaTableIndexRow_1000bb10, 3);
    lua_pushvalue(L, -1);
    lua_setfield(L, lua_upvalueindex(1), "__index");
    lua_pushvalue(L, 1);
    lua_pushvalue(L, 2);
    lua_call(L, 2, 1);
    return 1;
}

// 1000bdd0: the same for __len.
int LuaTableLen_1000bdd0(lua_State* L)
{
    const Table table = PushTable(L);
    char count[256];
    sprintf_s(count, "select count(*) from %s", table.name);
    Lua::PushDatabaseQuery(L, table.database, count);
    lua_pushcclosure(L, LuaTableCount_1000b300, 1);
    lua_pushvalue(L, -1);
    lua_setfield(L, lua_upvalueindex(1), "__len");
    lua_pushvalue(L, 1);
    lua_call(L, 1, 1);
    return 1;
}

// 1000b6f0: the next row of a query (upvalue 1), from the cache (upvalue 2) if it's there.
static int NextRow(lua_State* L)
{
    Results** query = static_cast<Results**>(lua_touserdata(L, lua_upvalueindex(1)));
    if (!query) {
        lua_pushstring(L, "Failed to iterate table due to query error.  Check Database.log for more details.");
        lua_error(L);
    }
    Results& results = **query;
    lua_checkstack(L, 5);
    if (!results.Step()) {
        results.Reset();
        results.Release();
        lua_pushnil(L);
        return 1;
    }
    const bool hasID = results.HasColumn("ID");
    const bool hasType = results.HasColumn("Type");
    int id = 0;
    const char* type = nullptr;
    if (hasID) {
        id = results.GetInt("ID");
        lua_pushinteger(L, id);
        lua_rawget(L, lua_upvalueindex(2));
    } else {
        lua_pushnil(L);
    }
    if (lua_isnil(L, -1)) {
        if (hasType) {
            type = results.GetText("Type");
            lua_pushstring(L, type);
            lua_rawget(L, lua_upvalueindex(2));
        }
        if (lua_isnil(L, -1)) {
            Lua::PushDatabaseRow(L, &results);
            if (hasID) {
                lua_pushinteger(L, id);
                lua_pushvalue(L, -2);
                lua_rawset(L, lua_upvalueindex(2));
            }
            if (hasType) {
                lua_pushstring(L, type);
                lua_pushvalue(L, -2);
                lua_rawset(L, lua_upvalueindex(2));
            }
        }
    }
    return 1;
}

// 1000b870: GameInfo.Table(), or with a condition as text, or a table of columns and values.
int LuaTableCall_1000b870(lua_State* L)
{
    const char* filter = nullptr;
    if (lua_gettop(L) >= 2) {
        const int argument = lua_type(L, 2);
        if (argument == LUA_TSTRING) {
            filter = lua_tostring(L, 2);
        } else if (argument == LUA_TTABLE) {
            const int top = lua_gettop(L);
            lua_pushnil(L);
            while (lua_next(L, 2)) {
                const int key = lua_gettop(L) - 1;
                const int value = lua_type(L, -1);
                if (lua_type(L, key) == LUA_TSTRING
                    && (value == LUA_TBOOLEAN || value == LUA_TNUMBER || value == LUA_TSTRING)) {
                    if (key != top + 1)
                        lua_pushstring(L, " and ");
                    lua_pushvalue(L, key);
                    lua_pushstring(L, " = ?");
                    lua_concat(L, lua_gettop(L) - key - 1);
                    lua_insert(L, -3);
                }
                lua_pop(L, 1);
            }
            lua_concat(L, lua_gettop(L) - top);
            filter = lua_tostring(L, -1);
        } else {
            lua_pushstring(L, "Filter must be of type 'string' or 'table'");
            lua_error(L);
        }
    }

    const Table table = PushTable(L);
    char select[512];
    if (filter)
        sprintf_s(select, "select * from %s where %s", table.name, filter);
    else
        sprintf_s(select, "select * from %s", table.name);
    Results* results = Lua::PushDatabaseQuery(L, table.database, select);
    if (results && lua_type(L, 2) == LUA_TTABLE) {
        int index = 1;
        lua_pushnil(L);
        while (lua_next(L, 2)) {
            if (lua_type(L, -2) == LUA_TSTRING) {
                switch (lua_type(L, -1)) {
                case LUA_TBOOLEAN:
                case LUA_TNUMBER:
                    results->Bind(index, static_cast<int>(lua_tointeger(L, -1)));
                    break;
                case LUA_TSTRING: {
                    const char* text = lua_tostring(L, -1);
                    results->Bind(index, text, static_cast<int>(strlen(text)), true);
                    break;
                }
                }
            }
            lua_pop(L, 1);
            ++index;
        }
    }
    lua_getfield(L, lua_upvalueindex(1), "__rowdata");
    lua_pushcclosure(L, NextRow, 2);
    return 1;
}

}
}
