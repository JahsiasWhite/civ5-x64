// The decomp's header has only two of these.
#pragma once

struct lua_State;

namespace Database {
class Connection;
class Results;

namespace Scripting {

class Lua {
public:
    static int lCollectMemoryUsage(lua_State* L);
    static int lGetMemoryUsage(lua_State* L);
    static Results* PushDatabaseQuery(lua_State* L, Connection* pConnection, const char* szSQL);
    static void PushDatabaseRow(lua_State* L, Results* pResults);
    static void PushDatabaseTable(lua_State* L, Connection& kDB, const char* szTableName);
    static void PushDatabase(lua_State* L, Connection& kDB);
};

}
}
