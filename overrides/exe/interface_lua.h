// How scripts reach the interface: each object is a table with a pointer and its type's metatable.
#pragma once
#include "Engine/Interface.h"
#include "lua_calls.h"
#include <tuple>
#include <type_traits>

namespace Engine {
namespace UI {

// A function that a script gave, kept in the registry with its thread.
struct ScriptReference {
    ScriptReference(lua_State* L, int index);
    ~ScriptReference();
    lua_State* main;
    lua_State* thread;
    int function, threadReference;
};
ScriptFunction MakeScriptFunction(lua_State* L, int index); // empty if it isn't a function

struct Method {
    const char* name; // "ControlBase::SetHide"
    lua_CFunction call;
};
struct ScriptType {
    const char* name;
    const ScriptType* parent;
    const Method* methods; // ends with a null name
};

void PushObject(lua_State* L, const ScriptType& type, void* object);
// Null pushes nil.
void PushControl(lua_State* L, Control* control);
// Null if it isn't one; that is logged.
void* ToObject(lua_State* L, int index, const ScriptType& type);
template <class T> struct TypeOf;
template <> struct TypeOf<Control> { static const ScriptType& Get(); };
template <> struct TypeOf<Label> { static const ScriptType& Get(); };
template <> struct TypeOf<Grid> { static const ScriptType& Get(); };
template <> struct TypeOf<CheckBox> { static const ScriptType& Get(); };
template <> struct TypeOf<Context> { static const ScriptType& Get(); };
template <> struct TypeOf<Manager> { static const ScriptType& Get(); };
template <> struct TypeOf<ToolTips> { static const ScriptType& Get(); };
template <class T> T* ToControl(lua_State* L, int index)
{
    // A pull-down has a button's type, but isn't one.
    return dynamic_cast<T*>(static_cast<Control*>(ToObject(L, index, TypeOf<T>::Get())));
}

// Writes the names of controls into a table.
class LuaNames : public NameTable {
public:
    LuaNames(lua_State* L, int index) : m_state(L), m_index(index) {}
    void Register(const char* name, Control* control) override;
    Control* LookUpControl(const char* name) const override;
private:
    lua_State* m_state;
    int m_index;
};

inline void Push(lua_State* L, bool value) { lua_pushboolean(L, value); }
inline void Push(lua_State* L, int value) { lua_pushinteger(L, value); }
inline void Push(lua_State* L, float value) { lua_pushnumber(L, value); }
inline void Push(lua_State* L, const char* value) { lua_pushstring(L, value); }
inline void Push(lua_State* L, Control* value) { PushControl(L, value); }
void Push(lua_State* L, Vec2 value); // as a table
// A part of a control. Without one, an object without a pointer.
template <class T, class = std::enable_if_t<std::is_base_of<Control, T>::value && !std::is_same<Control, T>::value>> void Push(lua_State* L, T* value)
{
    PushObject(L, TypeOf<T>::Get(), static_cast<Control*>(value));
}

template <class T> T To(lua_State* L, int index);
template <> bool To<bool>(lua_State* L, int index);
template <> int To<int>(lua_State* L, int index);
template <> unsigned int To<unsigned int>(lua_State* L, int index);
template <> float To<float>(lua_State* L, int index);
template <> const char* To<const char*>(lua_State* L, int index);
template <> Vec2 To<Vec2>(lua_State* L, int index); // from a table
template <> Color To<Color>(lua_State* L, int index);
template <> ScriptFunction To<ScriptFunction>(lua_State* L, int index);
// Whether the method is called with it
template <class T> bool IsValid(lua_State*, int) { return true; }
template <> inline bool IsValid<unsigned int>(lua_State* L, int index) { return !(lua_tonumber(L, index) < 0); }
template <> inline bool IsValid<ScriptFunction>(lua_State* L, int index) { return lua_isfunction(L, index); }

template <class T> struct Argument {
    static T Get(lua_State* L, int index) { return To<T>(L, index); }
};
template <> struct Argument<Control*> {
    static Control* Get(lua_State* L, int index) { return ToControl<Control>(L, index); }
};
template <> struct Argument<Label*> {
    static Label* Get(lua_State* L, int index) { return ToControl<Label>(L, index); }
};
template <> struct Argument<Context*> {
    static Context* Get(lua_State* L, int index) { return ToControl<Context>(L, index); }
};
template <> struct Argument<Grid*> {
    static Grid* Get(lua_State* L, int index) { return ToControl<Grid>(L, index); }
};

// Calls the function under the arguments, with them. False if there is none.
template <class... A> bool CallScript(const ScriptFunction& function, int results, A... arguments)
{
    if (!function)
        return false;
    const ScriptFunction kept = function; // it can go away while it runs
    lua_State* const L = kept->thread;
    lua_checkstack(L, (int)sizeof...(A) + 4);
    lua_rawgeti(L, LUA_REGISTRYINDEX, kept->function);
    (Push(L, arguments), ...);
    return CallProtected_0086a2a0(L, sizeof...(A), results);
}

// The object of a method, or null after logging what is wrong with the call
void* CheckCall(lua_State* L, int arguments, const ScriptType& type);
void LogInvalidArgument(lua_State* L);

template <class T> T* Receive(lua_State* L, int arguments)
{
    void* const object = CheckCall(L, arguments, TypeOf<T>::Get());
    if constexpr (std::is_same<T, Manager>::value || std::is_same<T, ToolTips>::value)
        return static_cast<T*>(object);
    else
        return dynamic_cast<T*>(static_cast<Control*>(object));
}

template <class F> struct Binder;
template <class R, class T, class... A> struct Binder<R (*)(T&, A...)> {
    template <R (*F)(T&, A...), size_t... I> static int Call(lua_State* L, std::index_sequence<I...>)
    {
        T* const object = Receive<T>(L, sizeof...(A));
        if (!object)
            return 0;
        std::tuple<A...> arguments{Argument<A>::Get(L, (int)I + 2)...};
        (void)arguments;
        if (!(IsValid<A>(L, (int)I + 2) && ...)) {
            LogInvalidArgument(L);
            return 0;
        }
        if constexpr (std::is_void<R>::value) {
            F(*object, std::get<I>(arguments)...);
            return 0;
        } else {
            const R result = F(*object, std::get<I>(arguments)...);
            Push(L, result);
            return 1;
        }
    }
    template <R (*F)(T&, A...)> static int Run(lua_State* L) { return Call<F>(L, std::index_sequence_for<A...>()); }
};
// A method that is a function of the object and its arguments. Their number must be right.
template <auto F> constexpr lua_CFunction Bind = &Binder<decltype(F)>::template Run<F>;

}
}
