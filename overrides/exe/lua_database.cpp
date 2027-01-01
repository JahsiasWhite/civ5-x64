// The GameInfo, GameDefines and DB libraries: what has no source yet, and what the decomp's files link to.
#include <cstddef>
#include "Database/Lua.h"
#include "Database/Results.h"
#include "lua_calls.h"
#include "Database/Connection.h"

using Database::Scripting::Lua;

static Database::Connection* g_database;

// The engine's object that holds the database, as each of these files declares it.
struct Global_0076d160 {
    unsigned char m_pad[0x944];
    Database::Connection m_kGameDatabase;
};
struct EngineOwner_006e3e40 {
    char m_pad[0x944];
    Database::Connection m_db;
};
struct EngineOwner_0076c1c0 {
    char m_pad0000[0x944];
    Database::Connection m_kLocDb;
};
Global_0076d160* g_global_0076d160;
EngineOwner_006e3e40* g_pEngineOwner_00cc8e74;
EngineOwner_0076c1c0* g_pEngineOwner_0076c1c0;

extern const char g_szType_009998b8[] = "Type";
extern const char g_str_GetMemoryUsage_00a5711c[] = "GetMemoryUsage";
extern const char g_str_CollectMemoryUsage_00a5712c[] = "CollectMemoryUsage";
extern const char g_str_StatementCount_00a57140[] = "StatementCount";
extern const char g_str_StatementSQL_00a57150[] = "StatementSQL";
extern const char g_str_Query_00a57160[] = "Query";
extern const char g_str_CreateQuery_00a57168[] = "CreateQuery";

void SetGameDatabase(Database::Connection& database)
{
    g_database = &database;
    char* const owner = reinterpret_cast<char*>(&database) - offsetof(Global_0076d160, m_kGameDatabase);
    g_global_0076d160 = reinterpret_cast<Global_0076d160*>(owner);
    g_pEngineOwner_00cc8e74 = reinterpret_cast<EngineOwner_006e3e40*>(owner);
    g_pEngineOwner_0076c1c0 = reinterpret_cast<EngineOwner_0076c1c0*>(owner);
}

// The DLL's own heap, which these measure, isn't ported.
int Lua::lGetMemoryUsage(lua_State* L) { return luaL_error(L, "Not ported: DB.GetMemoryUsage"); }
int Lua::lCollectMemoryUsage(lua_State* L) { return luaL_error(L, "Not ported: DB.CollectMemoryUsage"); }

int LuaGetStatementSQL_006e3e40(lua_State* L);
int Lua_DbStatementSQL_006ddee0(lua_State* L) { return LuaGetStatementSQL_006e3e40(L); }

// f_006e3e10
int Lua_DbStatementCount_00663810(lua_State* L)
{
    lua_pushinteger(L, g_database->StatementCount());
    return 1;
}

static Database::Results& GetQuery(lua_State* L)
{
    void* query = lua_touserdata(L, lua_upvalueindex(1));
    if (!query) {
        lua_pushstring(L, "Failed to iterate table due to query error.  Check Database.log for more details.");
        lua_error(L);
    }
    return **static_cast<Database::Results**>(query);
}

// 006e3c90: the next row of a query.
int l_QueryIterator_006e3c90(lua_State* L)
{
    Database::Results& results = GetQuery(L);
    if (results.Step()) {
        Lua::PushDatabaseRow(L, &results);
    } else {
        results.Reset();
        lua_pushnil(L);
    }
    return 1;
}

// f_006e3d00: runs a query made by CreateQuery with these arguments.
static int RunQuery(lua_State* L)
{
    const int count = lua_gettop(L);
    Database::Results& results = GetQuery(L);
    results.Reset();
    for (int i = 1; i <= count; ++i) {
        switch (lua_type(L, i)) {
        case LUA_TNIL:
            results.BindNULL(i);
            break;
        case LUA_TBOOLEAN:
            results.Bind(i, lua_toboolean(L, i));
            break;
        case LUA_TNUMBER:
            results.Bind(i, lua_tonumber(L, i));
            break;
        case LUA_TSTRING:
            results.Bind(i, lua_tostring(L, i), true);
            break;
        default:
            luaL_argerror(L, i, "Invalid argument for database query.");
            break;
        }
    }
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_pushcclosure(L, l_QueryIterator_006e3c90, 1);
    return 1;
}

// 006e4080
int Lua_DbCreateQuery_00672db0(lua_State* L)
{
    Lua::PushDatabaseQuery(L, g_database, luaL_checkstring(L, 1));
    lua_pushcclosure(L, RunQuery, 1);
    return 1;
}

// f_006e3b60
int Lua_RegisterGameInfo_006e3b60(lua_State* L)
{
    Lua::PushDatabase(L, *g_database);
    return 1;
}

int lCachedLookup_006e3b80(lua_State* L);

// f_006e3e80
int Lua_RegisterGameDefines_006e3e80(lua_State* L)
{
    lua_newtable(L);
    lua_newtable(L);
    Lua::PushDatabaseQuery(L, g_database, "SELECT Value FROM Defines WHERE Name = ? LIMIT 1");
    lua_pushcclosure(L, lCachedLookup_006e3b80, 1);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    return 1;
}
