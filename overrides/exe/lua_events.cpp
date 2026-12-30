// What scripts share: LuaEvents, GameEvents, and the gameplay DLL's own functions. Read from the original.
#include "lua_calls.h"

int l_AppendUpvalue_00758840(lua_State* L);
int l_UpvalueLen_006e7300(lua_State* L);
int lClearUpvalueArray_006ec0e0(lua_State* L);
void SetupTable_0044a3e0(lua_State* L);
void SetCallableMetatable_0076e070(lua_State* L);
void RegisterLuaEvents_006cb4e0(lua_State* L, int table, int callUpvalue, int upvalue);
void RegisterEventMethods_0076e100(lua_State* L, int table, int callUpvalue, int upvalue);
int GetLuaEvent_0076e260(lua_State* L);
int InstallGameEvents_00759990(lua_State* L);
int InstallLuaEvents_0076e3b0(lua_State* L);

extern const char* g_pszGameEventFactory_00b24ea4;
const char* g_pszGameEventFactory_00b24ea4 = "GameEventFactory";
extern const char g_szGameEvents_009973b0[] = "GameEvents";
extern const char g_szIndex_009973c8[] = "__index";
extern const char g_szMode_009973d0[] = "__mode";
extern const char g_szWeakValues_009973d8[] = "v";
extern const char g_szMode_0099d078[] = "__mode";
extern const char g_szV_0099d080[] = "v";
extern const char g_szAdd_0099cf84[] = "Add";
extern const char g_szCall_0099cf88[] = "Call";
extern const char g_szCount_0099cf90[] = "Count";
extern const char g_szRemove_0099cf98[] = "Remove";
extern const char g_szRemoveAll_0099cfa0[] = "RemoveAll";
extern const char g_str_newindex_0099cfac[] = "__newindex";
extern const char g_str_metatable_0099cfb8[] = "__metatable";
extern const char g_str_call_0099cfc4[] = "__call";
extern const char g_str_Call_0099cfcc[] = "Call";

int l_Add(lua_State* L) { return l_AppendUpvalue_00758840(L); }
int l_Count(lua_State* L) { return l_UpvalueLen_006e7300(L); }
int LuaEventFactory_Index_0076e260(lua_State* L) { return GetLuaEvent_0076e260(L); }
int l_RemoveAll(lua_State* L) { return lClearUpvalueArray_006ec0e0(L); }

namespace FLua {
namespace Details {
bool CallWithErrorHandling(lua_State* L, unsigned int arguments, unsigned int results)
{
    return CallProtected_0086a2a0(L, arguments, results);
}
}
}

// 0076dfe0: takes a function out of the list
int l_Remove(lua_State* L)
{
    const int count = static_cast<int>(lua_objlen(L, lua_upvalueindex(1)));
    int index = 0;
    lua_pushnil(L);
    do {
        if (lua_rawequal(L, -2, -1) == 1) {
            for (int i = index; i <= count; ++i) {
                lua_rawgeti(L, lua_upvalueindex(1), i + 1);
                lua_rawseti(L, lua_upvalueindex(1), i);
            }
        }
        lua_pop(L, 1);
        ++index;
        lua_rawgeti(L, lua_upvalueindex(1), index);
    } while (lua_type(L, -1) != LUA_TNIL);
    return 0;
}

// 00758870: true if every function in the last list gives true
int l_Call(lua_State* L)
{
    const int arguments = lua_gettop(L);
    bool ran = false;
    bool all = false;
    lua_pushnil(L);
    while (lua_next(L, lua_upvalueindex(1))) {
        if (lua_type(L, -1) == LUA_TTABLE) {
            const unsigned int count = static_cast<unsigned int>(lua_objlen(L, -1));
            all = count != 0;
            for (unsigned int i = 1; i <= count; ++i) {
                ran = true;
                lua_State* thread = lua_newthread(L);
                lua_rawgeti(L, -2, i);
                lua_getfenv(L, -1);
                lua_setfenv(L, -3);
                for (int argument = 1; argument <= arguments; ++argument)
                    lua_pushvalue(L, argument);
                lua_xmove(L, thread, arguments + 1);
                if (CallProtected_0086a2a0(thread, arguments, 1))
                    all &= lua_toboolean(thread, -1) != 0;
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }
    if (ran)
        lua_pushboolean(L, all);
    else
        lua_pushnil(L);
    return 1;
}

// 0076df20: the same for LuaEvents, which give nothing back and don't keep errors in
int l_Call_0076df20(lua_State* L)
{
    const int arguments = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, lua_upvalueindex(1))) {
        if (lua_type(L, -1) == LUA_TTABLE) {
            const unsigned int count = static_cast<unsigned int>(lua_objlen(L, -1));
            for (unsigned int i = 1; i <= count; ++i) {
                lua_rawgeti(L, -1, i);
                for (int argument = 1; argument <= arguments; ++argument)
                    lua_pushvalue(L, argument);
                lua_call(L, arguments, 0);
            }
        }
        lua_pop(L, 1);
    }
    return 0;
}

// 006e8eb0: event(...) is event.Call(...)
int l_CallWrapper_0073b5c0(lua_State* L)
{
    const int arguments = lua_gettop(L) - 1;
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 2);
    lua_call(L, arguments, 0);
    return 0;
}

// An event: its functions are kept in a list of their own, in the event's list of lists (upvalue 1).
static int NewList(lua_State* L)
{
    const int count = static_cast<int>(lua_objlen(L, lua_upvalueindex(1)));
    lua_newtable(L);
    const int event = lua_gettop(L);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_rawseti(L, lua_upvalueindex(1), count + 1);
    return event;
}

// 00759190
int lUnk_00759190(lua_State* L)
{
    const int event = NewList(L);
    RegisterLuaEvents_006cb4e0(L, event, lua_upvalueindex(1), lua_gettop(L));
    lua_pop(L, 1);
    SetupTable_0044a3e0(L);
    return 1;
}

// 0076e1e0
int LuaEventCall_006e4350(lua_State* L)
{
    const int event = NewList(L);
    RegisterEventMethods_0076e100(L, event, lua_upvalueindex(1), lua_gettop(L));
    lua_pop(L, 1);
    SetCallableMetatable_0076e070(L);
    return 1;
}

void GiveLuaEvents_0076e410(lua_State* L, lua_State* thread) { CallProtected_0086ac00(L, InstallLuaEvents_0076e3b0, thread); }

namespace Engine {

// 007599f0
void LuaHost::GiveGameEvents(lua_State* thread)
{
    CallProtected_0086ac00(m_state, InstallGameEvents_00759990, thread);
}

}
