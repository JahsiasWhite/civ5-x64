// Runs map scripts. Gameplay hooks for mods aren't called yet.
#pragma once
#include "CvGameCoreDLLPCH.h"
#include "generated/NullEngine.h"
#include <string>
#include <vector>

class ScriptSystem : public NullScriptSystem {
public:
    // Folders searched for a script, in order.
    void SetFolders(const std::vector<std::string>& folders) { m_folders = folders; }
    int Errors() const { return m_errors; }

    lua_State* CreateLuaThread(const char* name) override;
    void FreeLuaThread(lua_State* L) override;
    bool LoadFile(lua_State* L, const char* name) override;
    bool CallCFunction(lua_State* L, lua_CFunction function, void* args) override;
    bool CallFunction(lua_State* L, unsigned int args, unsigned int results) override;

    ICvEngineScriptSystemArgs1* CreateArgs() override;
    ICvEngineScriptSystemArgs1* CreateArgs(uint) override { return CreateArgs(); }
    void DestroyArgs(ICvEngineScriptSystemArgs1* args) override { delete args; }

private:
    static int Include(lua_State* L);
    void Fail(const std::string& message);
    bool Check(lua_State* L, int status);

    std::vector<std::string> m_folders;
    int m_errors = 0;
};
