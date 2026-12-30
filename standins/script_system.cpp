#include "script_system.h"
#include "CvGameDatabase.h"
#include <cstdio>

extern "C" ICvGameContext1* DllGetGameContext();

namespace {

// What the engine adds to Lua: two helpers, and database access on top of DB.Rows.
const char kLibrary[] = R"lua(
-- table.fill(value, count) gives a new table; table.fill(t, value, count) fills one.
function table.fill(...)
    local filled, value, count = ...
    if count == nil then filled, value, count = {}, ... end
    for i = 1, count do filled[i] = value end
    return filled
end

function math.clamp(value, low, high)
    return math.max(low, math.min(high, value))
end

DB = DB or {}

function DB.Query(sql, ...)
    local rows, i = DB.Rows(sql, ...), 0
    return function()
        i = i + 1
        return rows[i]
    end
end

local function where(filter)
    if filter == nil then return "" end
    if type(filter) == "string" then return " WHERE " .. filter end
    local names, tests, values = {}, {}, {}
    for name in pairs(filter) do names[#names + 1] = name end
    table.sort(names)
    for i, name in ipairs(names) do
        tests[i] = name .. " = ?"
        values[i] = filter[name]
    end
    if #names == 0 then return "" end
    return " WHERE " .. table.concat(tests, " AND "), unpack(values)
end

-- GameInfo.Units() and GameInfo.Units{Class = "X"} give rows; GameInfo.Units[3] and GameInfo.Units.UNIT_SETTLER one row.
local function openTable(name)
    local cache = {}
    return setmetatable({}, {
        __call = function(_, filter)
            local function query(condition, ...)
                return DB.Query("SELECT * FROM " .. name .. condition, ...)
            end
            return query(where(filter))
        end,
        __index = function(_, key)
            if cache[key] == nil then
                local column = type(key) == "number" and "ID" or "Type"
                cache[key] = DB.Rows("SELECT * FROM " .. name .. " WHERE " .. column .. " = ? LIMIT 1", key)[1] or false
            end
            return cache[key] or nil
        end,
    })
end

GameInfo = setmetatable({}, {
    __index = function(tables, name)
        local found = DB.Rows("SELECT name FROM sqlite_master WHERE type IN ('table', 'view') AND name = ? COLLATE NOCASE", name)
        if not found[1] then return nil end
        local opened = openTable(name)
        rawset(tables, name, opened)
        return opened
    end,
})

GameDefines = {}
for row in DB.Query("SELECT Name, Value FROM Defines") do
    GameDefines[row.Name] = row.Value
end

-- Text isn't ported: a key stands for its own text.
Locale = {
    Lookup = function(key) return key end,
    ConvertTextKey = function(key) return key end,
    IsNilOrWhitespace = function(text) return text == nil or not string.find(text, "%S") end,
}

Path = {
    GetFileNameWithoutExtension = function(path)
        return (string.gsub(string.match(path, "[^/\\]*$"), "%.[^.]*$", ""))
    end,
}
)lua";

int Print(lua_State* L)
{
    std::string line;
    for (int i = 1; i <= lua_gettop(L); ++i) {
        const char* text = lua_tostring(L, i);
        line += (i > 1 ? "\t" : "") + std::string(text ? text : luaL_typename(L, i));
    }
    OutputDebugString((line + "\n").c_str());
    return 0;
}

// DB.Rows(sql, ...): every row, as a list of tables.
int Rows(lua_State* L)
{
    const char* sql = luaL_checkstring(L, 1);
    const int last = lua_gettop(L);
    bool ok;
    {
        Database::Results results;
        ok = GC.GetGameDatabase()->Execute(results, sql);
        for (int i = 2; ok && i <= last; ++i) {
            if (lua_type(L, i) == LUA_TNUMBER)
                ok = results.Bind(i - 1, (int)lua_tointeger(L, i));
            else if (lua_type(L, i) == LUA_TBOOLEAN)
                ok = results.Bind(i - 1, (int)lua_toboolean(L, i));
            else
                ok = results.Bind(i - 1, lua_tostring(L, i), false);
        }
        if (ok) {
            lua_newtable(L);
            for (int row = 1; results.Step(); ++row) {
                lua_newtable(L);
                for (int column = 0; column < results.ColumnCount(); ++column) {
                    switch (results.ColumnType(column)) {
                    case Database::COLTYPE_BOOL: lua_pushboolean(L, results.GetInt(column) != 0); break;
                    case Database::COLTYPE_INT: lua_pushinteger(L, results.GetInt(column)); break;
                    case Database::COLTYPE_FLOAT: lua_pushnumber(L, results.GetFloat(column)); break;
                    case Database::COLTYPE_TEXT: lua_pushstring(L, results.GetText(column)); break;
                    default: continue;
                    }
                    lua_setfield(L, -2, results.ColumnName(column));
                }
                lua_rawseti(L, -2, row);
            }
        }
    }
    return ok ? 1 : luaL_error(L, "query failed: %s", sql);
}

int RegisterGame(lua_State* L)
{
    DllGetGameContext()->GetScriptSystemUtility()->RegisterScriptLibraries(L);
    return 0;
}

int Traceback(lua_State* L)
{
    const std::string message = lua_tostring(L, 1) ? lua_tostring(L, 1) : "unknown error";
    lua_getglobal(L, "debug");
    lua_getfield(L, -1, "traceback");
    lua_pushstring(L, message.c_str());
    lua_pushinteger(L, 2);
    lua_call(L, 2, 1);
    return 1;
}

// Nothing listens to hooks yet, so what is passed to them is dropped.
class NoArgs : public ICvEngineScriptSystemArgs1 {
public:
    unsigned int Push(bool) override { return 0; }
    unsigned int Push(const char*, size_t) override { return 0; }
    unsigned int Push(int) override { return 0; }
    unsigned int Push(float) override { return 0; }
    unsigned int PushNULL() override { return 0; }
    unsigned int Count() override { return 0; }
    ArgType GetType(unsigned int) override { return ARGTYPE_NONE; }
    bool GetBool(unsigned int, bool&) override { return false; }
    bool GetFloat(unsigned int, float&) override { return false; }
    bool GetInt(unsigned int, int&) override { return false; }
    bool GetString(unsigned int, char*&) override { return false; }
};

bool Exists(const std::string& path)
{
    FILE* file = std::fopen(path.c_str(), "rb");
    if (file)
        std::fclose(file);
    return file != nullptr;
}

}  // namespace

ICvEngineScriptSystemArgs1* ScriptSystem::CreateArgs()
{
    return new NoArgs;
}

void ScriptSystem::Fail(const std::string& message)
{
    std::fprintf(stderr, "script error: %s\n", message.c_str());
    ++m_errors;
}

bool ScriptSystem::Check(lua_State* L, int status)
{
    if (status == 0)
        return true;
    const char* message = lua_tostring(L, -1);
    Fail(message ? message : "unknown error");
    lua_pop(L, 1);
    return false;
}

lua_State* ScriptSystem::CreateLuaThread(const char*)
{
    lua_State* L = luaL_newstate();
    luaL_openlibs(L);
    lua_register(L, "print", Print);
    lua_pushlightuserdata(L, this);
    lua_pushcclosure(L, Include, 1);
    lua_setglobal(L, "include");
    lua_newtable(L);
    lua_pushcfunction(L, Rows);
    lua_setfield(L, -2, "Rows");
    lua_setglobal(L, "DB");
    if (Check(L, luaL_loadbuffer(L, kLibrary, sizeof(kLibrary) - 1, "=library")))
        CallFunction(L, 0, 0);
    Check(L, lua_cpcall(L, RegisterGame, nullptr));
    return L;
}

void ScriptSystem::FreeLuaThread(lua_State* L)
{
    lua_close(L);
}

bool ScriptSystem::LoadFile(lua_State* L, const char* name)
{
    const std::string file = std::string(name) + (std::string(name).find(".lua") == std::string::npos ? ".lua" : "");
    for (const std::string& folder : m_folders) {
        const std::string path = folder + "/" + file;
        if (Exists(path))
            return Check(L, luaL_loadfile(L, path.c_str())) && CallFunction(L, 0, 0);
    }
    Fail("script not found: " + file);
    return false;
}

int ScriptSystem::Include(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    // include(pattern, true) loads every match. No stock script needs one to exist.
    if (!lua_toboolean(L, 2))
        static_cast<ScriptSystem*>(lua_touserdata(L, lua_upvalueindex(1)))->LoadFile(L, name);
    return 0;
}

bool ScriptSystem::CallCFunction(lua_State* L, lua_CFunction function, void* args)
{
    return Check(L, lua_cpcall(L, function, args));
}

bool ScriptSystem::CallFunction(lua_State* L, unsigned int args, unsigned int results)
{
    const int handler = lua_gettop(L) - (int)args;
    lua_pushcfunction(L, Traceback);
    lua_insert(L, handler);
    const bool ok = Check(L, lua_pcall(L, args, results, handler));
    lua_remove(L, handler);
    if (!ok)
        lua_settop(L, lua_gettop(L) + (int)results);
    return ok;
}
