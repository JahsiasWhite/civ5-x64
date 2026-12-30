// The engine's Lua: one main state, and a thread with its own globals for each script.
#pragma once
#include <string>
#include <vector>
#include "Database/Connection.h"

struct lua_State;

namespace Engine {

// The engine's file system isn't ported; this is what Lua asks of it.
class ScriptFiles {
public:
    virtual ~ScriptFiles() {}
    // Every *.lua file, in the order include() tries them.
    virtual std::vector<std::string> List() const = 0;
    virtual bool Read(const std::string& path, std::string& text) const = 0;
};

// The engine has one, and so must a program: the Lua functions reach it through globals.
class LuaHost {
public:
    // log gets errors and what scripts print.
    LuaHost(Database::Connection& gameDatabase, const ScriptFiles& files, void (*log)(const char* text));
    ~LuaHost();

    lua_State* CreateThread(const char* name);
    void DestroyThread(lua_State* thread);
    bool RunFile(lua_State* thread, const char* path);
    // Calls the function under its arguments; an error is logged.
    bool Call(lua_State* thread, int arguments, int results);

private:
    lua_State* m_state;
};

}
