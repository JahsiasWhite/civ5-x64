// The gameplay DLL's way into the engine's Lua (table 009848fc), read from the original.
#include "CvGameCoreDLLPCH.h"
#include "FTempHeap.h"
#include "ICvDLLScriptSystem.h"
#include "game_core.h"
#include "../include/Engine/LuaHost.h"
#include <cstring>
#include <new>
#include <vector>

// The engine's calls that keep errors in
bool CallProtected_0086a2a0(lua_State* L, int arguments, int results);
bool CallProtected_0086ac00(lua_State* L, lua_CFunction function, void* data);
bool RunFile_0086a750(lua_State* L, const char* path);

// Table 009848cc
class ScriptArguments : public ICvEngineScriptSystemArgs1 {
public:
    explicit ScriptArguments(unsigned int reserve) { m_kItems.reserve(reserve); }

    unsigned int Push(bool value) override
    {
        Item item(ARGTYPE_BOOL);
        item.m_bValue = value;
        return Add(item);
    }
    unsigned int Push(const char* text, size_t length) override
    {
        Item item(ARGTYPE_STRING);
        item.m_kText.assign(length + 1, '\0');
        std::memcpy(item.m_kText.data(), text, length);
        return Add(item);
    }
    unsigned int Push(int value) override
    {
        Item item(ARGTYPE_INT);
        item.m_iValue = value;
        return Add(item);
    }
    unsigned int Push(float value) override
    {
        Item item(ARGTYPE_FLOAT);
        item.m_fValue = value;
        return Add(item);
    }
    unsigned int PushNULL() override { return Add(Item(ARGTYPE_NULL)); }

    unsigned int Count() override { return static_cast<unsigned int>(m_kItems.size()); }
    ArgType GetType(unsigned int index) override { return index < m_kItems.size() ? m_kItems[index].m_eType : ARGTYPE_NONE; }

    bool GetBool(unsigned int index, bool& value) override
    {
        if (GetType(index) != ARGTYPE_BOOL)
            return false;
        value = m_kItems[index].m_bValue;
        return true;
    }
    bool GetFloat(unsigned int index, float& value) override
    {
        if (GetType(index) != ARGTYPE_FLOAT)
            return false;
        value = m_kItems[index].m_fValue;
        return true;
    }
    bool GetInt(unsigned int index, int& value) override
    {
        if (GetType(index) != ARGTYPE_INT)
            return false;
        value = m_kItems[index].m_iValue;
        return true;
    }
    bool GetString(unsigned int index, char*& value) override
    {
        if (GetType(index) != ARGTYPE_STRING)
            return false;
        value = m_kItems[index].m_kText.data();
        return true;
    }

private:
    struct Item {
        explicit Item(ArgType type) : m_eType(type), m_iValue(0) {}
        ArgType m_eType;
        union {
            bool m_bValue;
            int m_iValue;
            float m_fValue;
        };
        std::vector<char> m_kText;
    };
    // Gives the item's index.
    unsigned int Add(const Item& item)
    {
        m_kItems.push_back(item);
        return static_cast<unsigned int>(m_kItems.size()) - 1;
    }

    std::vector<Item> m_kItems;
};

// 00759210
static void PushArguments(lua_State* L, ICvEngineScriptSystemArgs1* arguments)
{
    for (unsigned int i = 0; arguments && i < arguments->Count(); ++i) {
        switch (arguments->GetType(i)) {
        case ICvEngineScriptSystemArgs1::ARGTYPE_NULL:
            lua_pushnil(L);
            break;
        case ICvEngineScriptSystemArgs1::ARGTYPE_BOOL: {
            bool value = false;
            arguments->GetBool(i, value);
            lua_pushboolean(L, value);
            break;
        }
        case ICvEngineScriptSystemArgs1::ARGTYPE_STRING: {
            char* value = nullptr;
            arguments->GetString(i, value);
            lua_pushstring(L, value);
            break;
        }
        case ICvEngineScriptSystemArgs1::ARGTYPE_INT: {
            int value = 0;
            arguments->GetInt(i, value);
            lua_pushinteger(L, value);
            break;
        }
        case ICvEngineScriptSystemArgs1::ARGTYPE_FLOAT: {
            float value = 0.0f;
            arguments->GetFloat(i, value);
            lua_pushnumber(L, value);
            break;
        }
        default:
            break;
        }
    }
}

struct EventCall {
    const char* m_szEvent;
    const char* m_szMethod;
    ICvEngineScriptSystemArgs1* m_pkArguments;
    bool m_bHasResult;
    bool m_bResult;
    int m_iResult;
    float m_fResult;
};

// 00759330, 00759400 and 007594c0: calls GameEvents.<event>.<method>
static int RunEvent(lua_State* L)
{
    EventCall* call = static_cast<EventCall*>(lua_touserdata(L, 1));
    if (!call)
        return 0;
    lua_getglobal(L, "GameEvents");
    if (lua_type(L, -1) != LUA_TTABLE)
        return 0;
    lua_getfield(L, -1, call->m_szEvent);
    if (lua_type(L, -1) != LUA_TTABLE)
        return 0;
    lua_getfield(L, -1, call->m_szMethod);
    if (lua_type(L, -1) != LUA_TFUNCTION)
        return 0;
    PushArguments(L, call->m_pkArguments);
    lua_call(L, call->m_pkArguments ? call->m_pkArguments->Count() : 0, 1);
    call->m_bHasResult = lua_type(L, -1) != LUA_TNIL;
    call->m_bResult = lua_toboolean(L, -1) != 0;
    call->m_iResult = static_cast<int>(lua_tointeger(L, -1));
    call->m_fResult = static_cast<float>(lua_tonumber(L, -1));
    return 0;
}

// 007761a0
static int LoadScript(lua_State* L)
{
    const char* path = static_cast<const char*>(lua_touserdata(L, 1));
    if (!RunFile_0086a750(L, path))
        luaL_error(L, "Error loading %s.", path);
    return 0;
}

class ScriptSystem : public ICvEngineScriptSystem1 {
public:
    lua_State* CreateLuaThread(const char* name) override { return Lua().CreateThread(name); }
    void FreeLuaThread(lua_State* L) override
    {
        if (L)
            Lua().DestroyThread(L);
    }
    bool LoadFile(lua_State* L, const char* path) override
    {
        return CallProtected_0086ac00(L, LoadScript, const_cast<char*>(path));
    }

    // 006c7330 and 006c76a0
    ICvEngineScriptSystemArgs1* CreateArgs() override { return CreateArgs(16); }
    ICvEngineScriptSystemArgs1* CreateArgs(uint reserve) override
    {
        void* memory = GetTempHeap()->Allocate(sizeof(ScriptArguments));
        if (!memory)
            memory = malloc(sizeof(ScriptArguments));
        return new (memory) ScriptArguments(reserve);
    }
    // 006c6ef0
    void DestroyArgs(ICvEngineScriptSystemArgs1* arguments) override
    {
        if (!arguments)
            return;
        byte* memory = reinterpret_cast<byte*>(static_cast<ScriptArguments*>(arguments));
        arguments->~ICvEngineScriptSystemArgs1();
        if (GetTempHeap()->OwnsAllocation(memory))
            GetTempHeap()->DeAllocate(memory);
        else
            free(memory);
    }

    bool CallCFunction(lua_State* L, lua_CFunction function, void* data) override
    {
        return CallProtected_0086ac00(L, function, data);
    }
    bool CallFunction(lua_State* L, unsigned int arguments, unsigned int results) override
    {
        return CallProtected_0086a2a0(L, arguments, results);
    }

    // 00759580
    bool CallHook(const char* name, ICvEngineScriptSystemArgs1* arguments, bool& value) override
    {
        value = false;
        return CallBool(name, "Call", arguments, value);
    }
    // 007595e0
    bool CallAccumulator(const char* name, ICvEngineScriptSystemArgs1* arguments, int& value) override
    {
        EventCall call = {name, "AccumulateINT", arguments};
        if (Run(call))
            value += call.m_iResult;
        return call.m_bHasResult;
    }
    // 00759630
    bool CallAccumulator(const char* name, ICvEngineScriptSystemArgs1* arguments, float& value) override
    {
        EventCall call = {name, "Accumulate", arguments};
        if (Run(call))
            value += call.m_fResult;
        return call.m_bHasResult;
    }
    // 00759690
    bool CallTestAll(const char* name, ICvEngineScriptSystemArgs1* arguments, bool& value) override
    {
        return CallBool(name, "TestAll", arguments, value);
    }
    // 007596e0
    bool CallTestAny(const char* name, ICvEngineScriptSystemArgs1* arguments, bool& value) override
    {
        return CallBool(name, "TestAny", arguments, value);
    }

private:
    static Engine::LuaHost& Lua() { return *GetGameCoreOwner().m_pLua; }
    static bool Run(EventCall& call)
    {
        return CallProtected_0086ac00(Lua().GetState(), RunEvent, &call) && call.m_bHasResult;
    }
    static bool CallBool(const char* name, const char* method, ICvEngineScriptSystemArgs1* arguments, bool& value)
    {
        EventCall call = {name, method, arguments};
        if (Run(call))
            value = call.m_bResult;
        return call.m_bHasResult;
    }
};

// 006c91a0
ICvEngineScriptSystem1* GetEngineScriptSystem()
{
    static ScriptSystem system;
    return &system;
}
