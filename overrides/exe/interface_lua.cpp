// What scripts can do with the interface's controls, read from the original. Left out: what needs a part that isn't
// ported, such as typing into an edit box, the replay's map, meters and textures of the 3D engine.
#include "interface_lua.h"
#include "interface_sort.h"
#include "Localization/String.h"
#include "Localization/StringDictionary.h"
#include <algorithm>
#include <cstring>

namespace Engine {
namespace UI {

ScriptReference::ScriptReference(lua_State* L, int index)
    : main(Manager::Get().scripts->GetState()), thread(L)
{
    lua_pushvalue(L, index);
    function = luaL_ref(L, LUA_REGISTRYINDEX);
    lua_pushthread(L);
    threadReference = luaL_ref(L, LUA_REGISTRYINDEX);
}

ScriptReference::~ScriptReference()
{
    luaL_unref(main, LUA_REGISTRYINDEX, function);
    luaL_unref(main, LUA_REGISTRYINDEX, threadReference);
}

ScriptFunction MakeScriptFunction(lua_State* L, int index)
{
    return lua_isfunction(L, index) ? std::make_shared<ScriptReference>(L, index) : nullptr;
}

// f_00674bf0
static int ObjectToString(lua_State* L)
{
    if (!lua_getmetatable(L, -1)) {
        LogError("Missing metatable for table representing a C Object.");
        lua_pushstring(L, "Malformed C Reflection");
        return 1;
    }
    lua_getfield(L, -1, "CTypeName");
    lua_getfield(L, -3, "CData");
    const void* const object = lua_touserdata(L, -1);
    lua_pop(L, 1);
    lua_pushfstring(L, ": %p", object);
    lua_concat(L, 2);
    lua_remove(L, -2);
    return 1;
}

// 00674d00
static int ObjectsEqual(lua_State* L)
{
    lua_getfield(L, 1, "CData");
    lua_getfield(L, 2, "CData");
    lua_pushboolean(L, lua_touserdata(L, -1) == lua_touserdata(L, -2));
    return 1;
}

static void PushRegistryTable(lua_State* L, const char* name)
{
    lua_getfield(L, LUA_REGISTRYINDEX, name);
    if (!lua_isnil(L, -1))
        return;
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, LUA_REGISTRYINDEX, name);
}

// f_00674dc0
static int FindMember(lua_State* L)
{
    PushRegistryTable(L, "ExposedMembers");
    if (!lua_getmetatable(L, -3)) {
        lua_pop(L, 1);
        lua_pushnil(L);
        return 1;
    }
    for (;;) {
        lua_pushvalue(L, -1);
        lua_rawget(L, -3);
        if (lua_istable(L, -1)) {
            lua_pushvalue(L, -4);
            lua_rawget(L, -2);
            if (!lua_isnil(L, -1))
                return 1;
            lua_pop(L, 2);
        } else {
            lua_pop(L, 1);
        }
        lua_getfield(L, -1, "BaseType");
        if (!lua_istable(L, -1)) {
            lua_pushnil(L);
            return 1;
        }
        lua_remove(L, -2);
    }
}

// The type's metatable, made when it is first needed (f_00677760, f_0068ddd0)
static void PushType(lua_State* L, const ScriptType& type)
{
    lua_checkstack(L, 8);
    PushRegistryTable(L, "ExposedTypes");
    lua_getfield(L, -1, type.name);
    if (lua_istable(L, -1)) {
        lua_remove(L, -2);
        return;
    }
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushstring(L, type.name);
    lua_setfield(L, -2, "CTypeName");
    lua_pushcfunction(L, ObjectToString);
    lua_setfield(L, -2, "__tostring");
    lua_pushcfunction(L, ObjectsEqual);
    lua_setfield(L, -2, "__eq");
    lua_pushcfunction(L, FindMember);
    lua_setfield(L, -2, "__index");
    if (type.parent) {
        PushType(L, *type.parent);
        lua_setfield(L, -2, "BaseType");
    }
    lua_pushvalue(L, -1);
    lua_setfield(L, -3, type.name);
    PushRegistryTable(L, "ExposedMembers");
    lua_pushvalue(L, -2);
    lua_newtable(L);
    for (const Method* method = type.methods; method->name; ++method) {
        lua_pushlightuserdata(L, const_cast<Method*>(method));
        lua_pushcclosure(L, method->call, 1);
        lua_setfield(L, -2, std::strstr(method->name, "::") + 2);
    }
    lua_rawset(L, -3);
    lua_pop(L, 1);
    lua_remove(L, -2);
}

void PushObject(lua_State* L, const ScriptType& type, void* object)
{
    lua_newtable(L);
    lua_pushlightuserdata(L, object);
    lua_setfield(L, -2, "CData");
    PushType(L, type);
    lua_setmetatable(L, -2);
}

void* ToObject(lua_State* L, int index, const ScriptType& type)
{
    if (lua_islightuserdata(L, index))
        return lua_touserdata(L, index);
    if (!lua_istable(L, index)) {
        LogError("Incorrect type for pointer argument.  Using NULL instead.");
        return nullptr;
    }
    const int top = lua_gettop(L);
    lua_pushvalue(L, index);
    std::string name = "Unkown_Type";
    void* object = nullptr;
    bool found = false;
    if (lua_getmetatable(L, -1)) {
        lua_getfield(L, -1, "CTypeName");
        if (const char* const text = lua_tostring(L, -1))
            name = text;
        lua_pop(L, 1);
        PushType(L, type);
        lua_insert(L, -2);
        while (!found && lua_istable(L, -1)) {
            found = lua_rawequal(L, -1, -2) != 0;
            lua_getfield(L, -1, "BaseType");
            lua_remove(L, -2);
        }
    }
    if (found) {
        lua_getfield(L, top + 1, "CData");
        object = lua_touserdata(L, -1);
    } else {
        LogError("Cannot cast from %s to %s.  Using NULL instead.", name.c_str(), type.name);
    }
    lua_settop(L, top);
    return object;
}

void* CheckCall(lua_State* L, int arguments, const ScriptType& type)
{
    const char* const name = static_cast<const Method*>(lua_touserdata(L, lua_upvalueindex(1)))->name;
    if (lua_gettop(L) != arguments + 1) {
        char expected[32] = "no arguments";
        if (arguments)
            std::snprintf(expected, sizeof(expected), arguments == 1 ? "%d argument" : "%d arguments", arguments);
        LogError("%s could not be called: %i values on stack.  Expected 1 parent table and %s.", name, lua_gettop(L), expected);
        return nullptr;
    }
    void* const object = ToObject(L, 1, type);
    if (!object)
        LogError("%s could not be called: Call cannot be made on NULL", name);
    return object;
}

void LogInvalidArgument(lua_State* L)
{
    LogError("%s could not be called: received an invalid argument.", static_cast<const Method*>(lua_touserdata(L, lua_upvalueindex(1)))->name);
}

// Without a check of their number, as the original has it for some
template <class T> static T* Self(lua_State* L) { return ToControl<T>(L, 1); }

template <> bool To<bool>(lua_State* L, int index) { return lua_toboolean(L, index) != 0; }
template <> int To<int>(lua_State* L, int index) { return (int)lua_tointeger(L, index); }
template <> float To<float>(lua_State* L, int index) { return (float)lua_tonumber(L, index); }
template <> const char* To<const char*>(lua_State* L, int index) { return lua_tostring(L, index); }
template <> ScriptFunction To<ScriptFunction>(lua_State* L, int index)
{
    ScriptFunction function = MakeScriptFunction(L, index);
    if (!function)
        LogError("Bad argument: Expected function but got %s", lua_typename(L, lua_type(L, index)));
    return function;
}
template <> unsigned int To<unsigned int>(lua_State* L, int index)
{
    const double value = lua_tonumber(L, index);
    if (value < 0)
        LogError("Bad argument: Negative number passed for uint");
    return value > -9e18 && value < 9e18 ? (unsigned int)(long long)value : 0;
}

static float Field(lua_State* L, int index, const char* name)
{
    lua_getfield(L, index, name);
    const float value = (float)lua_tonumber(L, -1);
    lua_pop(L, 1);
    return value;
}

template <> Vec2 To<Vec2>(lua_State* L, int index)
{
    return lua_istable(L, index) ? Vec2(Field(L, index, "x"), Field(L, index, "y")) : Vec2();
}

template <> Color To<Color>(lua_State* L, int index)
{
    if (!lua_istable(L, index))
        return Color(0, 0, 0, 0);
    return Color(Field(L, index, "x"), Field(L, index, "y"), Field(L, index, "z"), Field(L, index, "w"));
}

void Push(lua_State* L, Vec2 value)
{
    lua_newtable(L);
    lua_pushnumber(L, value.x);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, value.y);
    lua_setfield(L, -2, "y");
}

// f_0069a120
void LuaNames::Register(const char* name, Control* control)
{
    PushControl(m_state, control);
    lua_setfield(m_state, m_index, name);
}

Control* LuaNames::LookUpControl(const char* name) const
{
    lua_getfield(m_state, m_index, name);
    Control* const found = lua_isnil(m_state, -1) ? nullptr : ToControl<Control>(m_state, lua_gettop(m_state));
    lua_pop(m_state, 1);
    return found;
}

// A text and what goes into it, from the second argument on (f_00692a70)
static std::string Localize(lua_State* L)
{
    Localization::String text = Localization::Lookup(luaL_checkstring(L, 2));
    const int count = lua_gettop(L);
    for (int i = 3; i <= count; ++i) {
        switch (lua_type(L, i)) {
        case LUA_TBOOLEAN: text.PushArgument(lua_toboolean(L, i)); break;
        case LUA_TNUMBER: text.PushArgument((double)lua_tonumber(L, i)); break;
        case LUA_TSTRING: text.PushArgument(lua_tostring(L, i)); break;
        default: luaL_argerror(L, i, "Argument must be [boolean, number, or string]."); break;
        }
    }
    return text.toUTF8();
}

// Controls with a text. Without a text, it is taken away.
template <class T> static int LocalizeAndSetText(lua_State* L)
{
    T* const control = Self<T>(L);
    if (!control)
        return 0;
    if (lua_gettop(L) == 1)
        control->SetText(nullptr);
    else
        control->SetText(Localize(L).c_str());
    return 0;
}

static void SetFlag(Control& control, unsigned int flag, bool on) { control.flags = on ? control.flags | flag : control.flags & ~flag; }
template <unsigned int flag> static void Set(Control& c, bool on) { SetFlag(c, flag, on); }
template <unsigned int flag> static bool Has(Control& c) { return (c.flags & flag) != 0; }

// ControlBase
static void SetOffset(Control& c, Vec2 v) { c.SetOffset(v); }
static void SetOffsetX(Control& c, float x) { c.SetOffset(Vec2(x, c.offset.y)); }
static void SetOffsetY(Control& c, float y) { c.SetOffset(Vec2(c.offset.x, y)); }
static void SetOffsetVal(Control& c, float x, float y) { c.SetOffset(Vec2(x, y)); }
static float GetOffsetX(Control& c) { return c.offset.x; }
static float GetOffsetY(Control& c) { return c.offset.y; }
static int GetOffsetVal(lua_State* L)
{
    const Control* const c = Self<Control>(L);
    if (!c)
        return 0;
    lua_pushnumber(L, c->offset.x);
    lua_pushnumber(L, c->offset.y);
    return 2;
}
static void SetAnchor(Control& c, const char* text) { c.SetAnchor(text); }
static void SetHide(Control& c, bool hide) { c.SetHidden(hide); }
static int GetNumChildren(Control& c) { return (int)c.children.size(); }
static void ReprocessAnchoring(Control& c) { c.ReprocessAnchoring(); }
static Vec2 GetSize(Control& c) { return c.size; }
static float GetSizeX(Control& c) { return c.size.x; }
static float GetSizeY(Control& c) { return c.size.y; }
static int GetSizeVal(lua_State* L)
{
    const Control* const c = Self<Control>(L);
    if (!c)
        return 0;
    lua_pushnumber(L, c->size.x);
    lua_pushnumber(L, c->size.y);
    return 2;
}
static void SetSize(Control& c, Vec2 v) { c.SetSize(v); }
static void SetSizeX(Control& c, float x) { c.SetSize(Vec2(x, c.size.y)); }
static void SetSizeY(Control& c, float y) { c.SetSize(Vec2(c.size.x, y)); }
static void SetSizeVal(Control& c, float x, float y) { c.SetSize(Vec2(x, y)); }
static void SetColor(Control& c, Color color) { c.SetColor(color); }
static void SetAlpha(Control& c, float alpha) { c.branchAlpha = alpha; }
static float GetAlpha(Control& c) { return c.branchAlpha; }
static void BranchResetAnimation(Control& c) { c.Restart(); }
static const char* GetID(Control& c) { return c.name.c_str(); }
static void SetDisabled(Control& c, bool disabled) { c.SetDisabled(disabled); }
static void CalculateVisibilityBox(Control& c) { c.UpdateBounds(); }
static void SetToolTipCallback(Control& c, ScriptFunction function)
{
    if (!function)
        return;
    c.flags |= FLAG_HAS_TIP;
    c.tipScript = function;
}
static int SetToolTipType(lua_State* L)
{
    Control* const c = Self<Control>(L);
    if (c)
        c->SetTipType(lua_gettop(L) == 1 ? nullptr : lua_tostring(L, 2));
    return 0;
}
static int SetToolTipString(lua_State* L)
{
    Control* const c = Self<Control>(L);
    const char* const text = lua_gettop(L) == 1 ? nullptr : lua_tostring(L, 2);
    if (c)
        c->SetTip(text && *text ? text : nullptr);
    return 0;
}
static int LocalizeAndSetToolTip(lua_State* L)
{
    Control* const c = Self<Control>(L);
    if (!c)
        return 0;
    const std::string text = lua_isnoneornil(L, 2) ? std::string() : Localize(L);
    c->SetTip(text.empty() ? nullptr : text.c_str());
    return 0;
}
static const char* GetToolTipString(Control& c) { return c.hasTipText ? c.tip.c_str() : nullptr; }
static void ChangeParent(Control& c, Control* parent) { c.SetParent(parent); }
static void ReleaseChild(Control& c, Control* child) { c.RemoveChild(child); }
static void DestroyAllChildren(Control& c) { c.RemoveChildren(); }
// f_0069ff40
static void SortChildren(Control& c, ScriptFunction compare)
{
    if (!compare)
        return;
    std::vector<Control*> sorted = c.children;
    SortLikeOriginal(sorted.data(), sorted.data() + sorted.size(), [&compare](Control* a, Control* b) {
        if (!CallScript(compare, 1, a, b))
            return false;
        const bool before = lua_toboolean(compare->thread, -1) != 0;
        lua_pop(compare->thread, 1);
        return before;
    });
    if (sorted.size() == c.children.size())
        c.children = sorted;
}

static const Method s_baseMethods[] = {
    {"ControlBase::SetOffset", Bind<SetOffset>}, {"ControlBase::SetOffsetX", Bind<SetOffsetX>}, {"ControlBase::SetOffsetY", Bind<SetOffsetY>},
    {"ControlBase::SetOffsetVal", Bind<SetOffsetVal>}, {"ControlBase::GetOffsetX", Bind<GetOffsetX>}, {"ControlBase::GetOffsetY", Bind<GetOffsetY>},
    {"ControlBase::GetOffsetVal", GetOffsetVal}, {"ControlBase::SetAnchor", Bind<SetAnchor>}, {"ControlBase::SetHide", Bind<SetHide>},
    {"ControlBase::SetNoClip", Bind<Set<FLAG_NO_CLIP>>}, {"ControlBase::IsHidden", Bind<Has<FLAG_HIDDEN>>},
    {"ControlBase::GetNumChildren", Bind<GetNumChildren>}, {"ControlBase::ReprocessAnchoring", Bind<ReprocessAnchoring>},
    {"ControlBase::GetSize", Bind<GetSize>}, {"ControlBase::GetSizeX", Bind<GetSizeX>}, {"ControlBase::GetSizeY", Bind<GetSizeY>},
    {"ControlBase::GetSizeVal", GetSizeVal}, {"ControlBase::SetSize", Bind<SetSize>}, {"ControlBase::SetSizeX", Bind<SetSizeX>},
    {"ControlBase::SetSizeY", Bind<SetSizeY>}, {"ControlBase::SetSizeVal", Bind<SetSizeVal>}, {"ControlBase::SetColor", Bind<SetColor>},
    {"ControlBase::SetAlpha", Bind<SetAlpha>}, {"ControlBase::GetAlpha", Bind<GetAlpha>}, {"ControlBase::SortChildren", Bind<SortChildren>},
    {"ControlBase::BranchResetAnimation", Bind<BranchResetAnimation>}, {"ControlBase::GetID", Bind<GetID>},
    {"ControlBase::SetDisabled", Bind<SetDisabled>}, {"ControlBase::IsDisabled", Bind<Has<FLAG_DISABLED>>},
    {"ControlBase::SetModal", Bind<Set<FLAG_MODAL>>}, {"ControlBase::IsModal", Bind<Has<FLAG_MODAL>>},
    {"ControlBase::CalculateVisibilityBox", Bind<CalculateVisibilityBox>}, {"ControlBase::SetToolTipCallback", Bind<SetToolTipCallback>},
    {"ControlBase::IsToolTipEnabled", Bind<Has<FLAG_HAS_TIP>>}, {"ControlBase::EnableToolTip", Bind<Set<FLAG_HAS_TIP>>},
    {"ControlBase::SetToolTipType", SetToolTipType}, {"ControlBase::SetToolTipString", SetToolTipString},
    {"ControlBase::LocalizeAndSetToolTip", LocalizeAndSetToolTip}, {"ControlBase::GetToolTipString", Bind<GetToolTipString>},
    {"ControlBase::ChangeParent", Bind<ChangeParent>}, {"ControlBase::HasMouseOver", Bind<Has<FLAG_UNDER_MOUSE>>},
    {"ControlBase::ReleaseChild", Bind<ReleaseChild>}, {"ControlBase::SetConsumeMouseOver", Bind<Set<FLAG_TAKES_MOVES>>},
    {"ControlBase::SetConsumeMouseButton", Bind<Set<FLAG_TAKES_BUTTONS>>}, {"ControlBase::SetConsumeMouseWheel", Bind<Set<FLAG_TAKES_WHEEL>>},
    {"ControlBase::GetConsumeMouseOver", Bind<Has<FLAG_TAKES_MOVES>>}, {"ControlBase::GetConsumeMouseButton", Bind<Has<FLAG_TAKES_BUTTONS>>},
    {"ControlBase::GetConsumeMouseWheel", Bind<Has<FLAG_TAKES_WHEEL>>}, {"ControlBase::DestroyAllChildren", Bind<DestroyAllChildren>},
    {nullptr, nullptr},
};
static const ScriptType s_base = {"ControlBase", nullptr, s_baseMethods};
const ScriptType& TypeOf<Control>::Get() { return s_base; }

#define DECLARE_TYPE(type) template <> struct TypeOf<type> { static const ScriptType& Get(); };
#define DEFINE_TYPE(type, variable, name, parent) \
    static const ScriptType variable = {name, &parent, variable##Methods}; \
    const ScriptType& TypeOf<type>::Get() { return variable; }

DECLARE_TYPE(Animation)
DECLARE_TYPE(AlphaAnimation)
DECLARE_TYPE(ScrollAnimation)
DECLARE_TYPE(SlideAnimation)
DECLARE_TYPE(FlipAnimation)
DECLARE_TYPE(Bar)
DECLARE_TYPE(TextureBar)
DECLARE_TYPE(Meter)
DECLARE_TYPE(Box)
DECLARE_TYPE(BoxButton)
DECLARE_TYPE(ButtonBase)
DECLARE_TYPE(Button)
DECLARE_TYPE(GridButton)
DECLARE_TYPE(TextButton)
DECLARE_TYPE(RadioButton)
DECLARE_TYPE(Slider)
DECLARE_TYPE(Image)
DECLARE_TYPE(Line)
DECLARE_TYPE(PullDown)
DECLARE_TYPE(ScrollPanel)
DECLARE_TYPE(Stack)
DECLARE_TYPE(EditBox)
DECLARE_TYPE(WorldAnchor)

// AnimControl
static void RegisterAnimCallback(Animation& a, ScriptFunction function) { a.endScript = function; }
static void IncrementPause(Animation& a, float seconds) { a.pause += seconds; a.pauseLeft = a.pause; }
static void SetPauseTime(Animation& a, float seconds) { a.pause = a.pauseLeft = seconds; }
static void Play(Animation& a) { a.flags &= ~ANIMATION_STOPPED; }
static void Stop(Animation& a) { a.flags |= ANIMATION_STOPPED; }
static bool IsStopped(Animation& a) { return (a.flags & ANIMATION_STOPPED) != 0; }
static void Reverse(Animation& a)
{
    a.flags = (a.flags ^ ANIMATION_REVERSED) & ~ANIMATION_STOPPED;
    a.progress = 1.0f - a.progress;
}
static bool IsReversing(Animation& a) { return (a.flags & ANIMATION_REVERSED) != 0; }
static void SetToBeginning(Animation& a)
{
    a.pauseLeft = a.pause;
    a.flags = (a.flags & ~ANIMATION_REVERSED) | ANIMATION_STOPPED;
    a.progress = 0;
    a.SetProgress(0);
}
static void SetToEnd(Animation& a)
{
    a.flags |= ANIMATION_STOPPED;
    a.progress = 1;
    if (a.cycle == Animation::CYCLE_BOUNCE)
        a.flags |= ANIMATION_REVERSED;
    a.pauseLeft = a.endPause;
    a.SetProgress(1);
}
static float GetProgress(Animation& a) { return a.progress; }
static void SetProgress(Animation& a, float progress) { a.progress = progress; }
static const Method s_animationMethods[] = {
    {"AnimControl::RegisterAnimCallback", Bind<RegisterAnimCallback>}, {"AnimControl::IncrementPause", Bind<IncrementPause>}, {"AnimControl::SetPauseTime", Bind<SetPauseTime>}, {"AnimControl::Play", Bind<Play>},
    {"AnimControl::Stop", Bind<Stop>}, {"AnimControl::IsStopped", Bind<IsStopped>}, {"AnimControl::Reverse", Bind<Reverse>},
    {"AnimControl::IsReversing", Bind<IsReversing>}, {"AnimControl::SetToBeginning", Bind<SetToBeginning>}, {"AnimControl::SetToEnd", Bind<SetToEnd>},
    {"AnimControl::GetProgress", Bind<GetProgress>}, {"AnimControl::SetProgress", Bind<SetProgress>}, {nullptr, nullptr},
};
DEFINE_TYPE(Animation, s_animation, "AnimControl", s_base)

static const Texture* LoadTexture(const char* file) { return Manager::Get().LoadTexture(file ? file : ""); }
static bool SetPictureTexture(Picture& picture, const char* file)
{
    const Texture* const texture = LoadTexture(file);
    if (texture)
        picture.SetTexture(texture);
    return texture != nullptr;
}
static void SetPictureOffset(Picture& picture, Vec2 v) { picture.start = v; picture.Update(); }

// Without a picture, the original stops in SetTexture.
static bool SetAlphaTexture(AlphaAnimation& a, const char* file) { return a.picture && SetPictureTexture(*a.picture, file); }
static void SetAlphaTextureOffset(AlphaAnimation& a, Vec2 v) { if (a.picture) SetPictureOffset(*a.picture, v); }
static void SetAlphaTextureOffsetVal(AlphaAnimation& a, float x, float y) { SetAlphaTextureOffset(a, Vec2(x, y)); }
static void SetAlphaSize(AlphaAnimation& a, Vec2 v) { a.SetSize(v); }
static void SetAlphaSizeVal(AlphaAnimation& a, float x, float y) { a.SetSize(Vec2(x, y)); }
static const Method s_alphaMethods[] = {
    {"AlphaAnim::SetTexture", Bind<SetAlphaTexture>}, {"AlphaAnim::SetTextureOffset", Bind<SetAlphaTextureOffset>},
    {"AlphaAnim::SetTextureOffsetVal", Bind<SetAlphaTextureOffsetVal>}, {"AlphaAnim::SetSize", Bind<SetAlphaSize>},
    {"AlphaAnim::SetSizeVal", Bind<SetAlphaSizeVal>}, {nullptr, nullptr},
};
DEFINE_TYPE(AlphaAnimation, s_alpha, "AlphaAnim", s_animation)

static bool SetScrollTexture(ScrollAnimation& a, const char* file) { return SetPictureTexture(a.picture, file); }
static bool SetScrollMask(ScrollAnimation& a, const char* file)
{
    const Texture* const mask = LoadTexture(file);
    if (!mask)
        return false;
    a.picture.mask = mask;
    a.picture.Update();
    return true;
}
static bool SetTextureAndMask(ScrollAnimation& a, const char* file, const char* maskFile)
{
    const Texture* const texture = LoadTexture(file);
    const Texture* const mask = LoadTexture(maskFile);
    if (!texture)
        return false;
    a.picture.SetTexture(texture);
    if (mask)
        a.picture.mask = mask;
    return true;
}
static void SetScrollTextureOffset(ScrollAnimation& a, Vec2 v) { SetPictureOffset(a.picture, v); }
static void SetScrollTextureOffsetVal(ScrollAnimation& a, float x, float y) { SetPictureOffset(a.picture, Vec2(x, y)); }
static const Method s_scrollMethods[] = {
    {"ScrollAnim::SetTexture", Bind<SetScrollTexture>}, {"ScrollAnim::SetMask", Bind<SetScrollMask>},
    {"ScrollAnim::SetTextureAndMask", Bind<SetTextureAndMask>}, {"ScrollAnim::SetTextureOffset", Bind<SetScrollTextureOffset>},
    {"ScrollAnim::SetTextureOffsetVal", Bind<SetScrollTextureOffsetVal>}, {nullptr, nullptr},
};
DEFINE_TYPE(ScrollAnimation, s_scroll, "ScrollAnim", s_animation)
static void SetBeginVal(SlideAnimation& a, float x, float y) { a.slideStart = Vec2(x, y); }
static void SetSlideEndVal(SlideAnimation& a, float x, float y) { a.slideEnd = Vec2(x, y); }
static const Method s_slideMethods[] = {{"SlideAnim::SetBeginVal", Bind<SetBeginVal>}, {"SlideAnim::SetEndVal", Bind<SetSlideEndVal>}, {nullptr, nullptr}};
DEFINE_TYPE(SlideAnimation, s_slide, "SlideAnim", s_animation)
static void SetFrame(FlipAnimation& a, int frame) { a.SetFrame(frame); }
static const Method s_flipMethods[] = {{"FlipAnim::SetFrame", Bind<SetFrame>}, {nullptr, nullptr}};
DEFINE_TYPE(FlipAnimation, s_flip, "FlipAnim", s_animation)

static void SetBarForeground(Bar& b, Color color) { b.foreground.SetColor(color); }
static void SetBarBackground(Bar& b, Color color) { b.background.SetColor(color); }
static void SetBarPercent(Bar& b, float part) { b.SetPercent(part); }
static const Method s_barMethods[] = {
    {"BarControl::SetFGColor", Bind<SetBarForeground>}, {"BarControl::SetBGColor", Bind<SetBarBackground>}, {"BarControl::SetPercent", Bind<SetBarPercent>},
    {nullptr, nullptr},
};
DEFINE_TYPE(Bar, s_bar, "BarControl", s_base)

static void SetShadowColor(TextureBar& b, Color color) { b.shadow.color = color; }
static void SetPercent(TextureBar& b, float part) { b.SetPercent(part); }
static void SetShadowPercent(TextureBar& b, float part) { b.SetShadowPercent(part); }
static void SetPercents(TextureBar& b, float part, float shadow) { b.SetPercent(part); b.SetShadowPercent(shadow); }
static bool SetBarTexture(TextureBar& b, const char* file)
{
    const Texture* const texture = LoadTexture(file);
    if (!texture)
        return false;
    b.picture.SetTexture(texture);
    b.shadow.SetTexture(texture);
    b.SetPercent(b.percent);
    b.SetShadowPercent(b.shadowPercent);
    return true;
}
static const Method s_textureBarMethods[] = {
    {"TextureBarControl::SetShadowColor", Bind<SetShadowColor>}, {"TextureBarControl::SetPercent", Bind<SetPercent>},
    {"TextureBarControl::SetShadowPercent", Bind<SetShadowPercent>}, {"TextureBarControl::SetPercents", Bind<SetPercents>},
    {"TextureBarControl::SetTexture", Bind<SetBarTexture>}, {nullptr, nullptr},
};
DEFINE_TYPE(TextureBar, s_textureBar, "TextureBarControl", s_base)

static void SetMeterShadow(Meter& m, Color color) { m.color = m.shadowColor = color; } // f_006abe20
static void SetMeterPercent(Meter& m, float part) { m.SetPercent(part); }
static void SetMeterShadowPercent(Meter& m, float part) { m.SetShadowPercent(part); }
static void SetMeterPercents(Meter& m, float part, float shadow) { m.SetPercent(part); m.SetShadowPercent(shadow); }
static const Method s_meterMethods[] = {
    {"MeterControl::SetShadowColor", Bind<SetMeterShadow>}, {"MeterControl::SetPercent", Bind<SetMeterPercent>},
    {"MeterControl::SetShadowPercent", Bind<SetMeterShadowPercent>}, {"MeterControl::SetPercents", Bind<SetMeterPercents>},
    {nullptr, nullptr},
};
DEFINE_TYPE(Meter, s_meter, "MeterControl", s_base)

static void SetBoxColor(Box& b, Color color) { b.SetColor(color); }
static void SetBoxColorVal(Box& b, float red, float green, float blue, float alpha) { b.color = Color(red, green, blue, alpha); }
static void SetBoxColorChannel(Box& b, int channel, float value)
{
    float* const channels[] = {&b.color.r, &b.color.g, &b.color.b, &b.color.a};
    if (channel >= 0 && channel < 4) // the original writes wherever it says
        *channels[channel] = value;
}
static const Method s_boxMethods[] = {
    {"ColorBoxControl::SetColor", Bind<SetBoxColor>}, {"ColorBoxControl::SetColorVal", Bind<SetBoxColorVal>},
    {"ColorBoxControl::SetColorChannel", Bind<SetBoxColorChannel>}, {nullptr, nullptr},
};
DEFINE_TYPE(Box, s_box, "ColorBoxControl", s_base)

// ButtonControlBase
static void RegisterCallback(ButtonBase& b, unsigned int event, ScriptFunction function)
{
    if (function && event < ButtonBase::EVENTS)
        b.scripts[event] = function;
}
static void ClearCallback(ButtonBase& b, unsigned int event)
{
    if (event < ButtonBase::EVENTS)
        b.scripts[event].reset();
}
template <class T> static int GetVoid1(T& b) { return b.void1; }
template <class T> static int GetVoid2(T& b) { return b.void2; }
template <class T> static void SetVoid1(T& b, int value) { b.void1 = value; }
template <class T> static void SetVoid2(T& b, int value) { b.void2 = value; }
template <class T> static void SetVoids(T& b, int value1, int value2) { b.void1 = value1; b.void2 = value2; }
template <unsigned int flag> static bool IsTracking(ButtonBase& b) { return (b.flags & flag) != 0; }
static const Method s_buttonBaseMethods[] = {
    {"ButtonControlBase::RegisterCallback", Bind<RegisterCallback>}, {"ButtonControlBase::ClearCallback", Bind<ClearCallback>},
    {"ButtonControlBase::GetVoid1", Bind<GetVoid1<ButtonBase>>}, {"ButtonControlBase::GetVoid2", Bind<GetVoid2<ButtonBase>>},
    {"ButtonControlBase::SetVoid1", Bind<SetVoid1<ButtonBase>>}, {"ButtonControlBase::SetVoid2", Bind<SetVoid2<ButtonBase>>},
    {"ButtonControlBase::SetVoids", Bind<SetVoids<ButtonBase>>},
    {"ButtonControlBase::IsTrackingLeftMouseButton", Bind<IsTracking<BUTTON_LEFT_DOWN>>},
    {"ButtonControlBase::IsTrackingRightMouseButton", Bind<IsTracking<BUTTON_RIGHT_DOWN>>},
    {"ButtonControlBase::IsTrackingMiddleMouseButton", Bind<IsTracking<BUTTON_MIDDLE_DOWN>>}, {nullptr, nullptr},
};
DEFINE_TYPE(ButtonBase, s_buttonBase, "ButtonControlBase", s_base)

static void SetBoxButtonColor(BoxButton& b, Color color) { b.SetColor(color); }
static const Method s_boxButtonMethods[] = {{"ColorBoxButtonControl::SetColor", Bind<SetBoxButtonColor>}, {nullptr, nullptr}};
DEFINE_TYPE(BoxButton, s_boxButton, "ColorBoxButtonControl", s_buttonBase)

template <class T> static void SetText(T& c, const char* text) { c.SetText(text); }
template <class T> static const char* GetButtonText(T& b) { return b.label ? b.label->text.c_str() : nullptr; }
template <class T> static Label* GetTextControl(T& b)
{
    if (!b.label)
        b.SetText("");
    return b.label.get();
}

static bool SetButtonTexture(Button& b, const char* file) { return b.SetTexture(file ? file : ""); }
static void SetButtonTextureOffset(Button& b, Vec2 v) { b.SetTextureOffset(v); }
static void SetButtonTextureOffsetVal(Button& b, float x, float y) { b.SetTextureOffset(Vec2(x, y)); }
static void SetButtonSize(Button& b, Vec2 v) { b.SetSize(v); }
static void SetButtonSizeVal(Button& b, float x, float y) { b.SetSize(Vec2(x, y)); }
static const Method s_buttonMethods[] = {
    {"ButtonControl::SetTexture", Bind<SetButtonTexture>}, {"ButtonControl::SetTextureOffset", Bind<SetButtonTextureOffset>},
    {"ButtonControl::SetTextureOffsetVal", Bind<SetButtonTextureOffsetVal>}, {"ButtonControl::SetText", Bind<SetText<Button>>},
    {"ButtonControl::LocalizeAndSetText", LocalizeAndSetText<Button>}, {"ButtonControl::GetText", Bind<GetButtonText<Button>>},
    {"ButtonControl::GetTextControl", Bind<GetTextControl<Button>>}, {"ButtonControl::SetSize", Bind<SetButtonSize>},
    {"ButtonControl::SetSizeVal", Bind<SetButtonSizeVal>}, {nullptr, nullptr},
};
DEFINE_TYPE(Button, s_button, "ButtonControl", s_buttonBase)

static void SetGridButtonTextureOffset(GridButton& b, Vec2 v) { b.grid.SetTextureOffset(v); b.SetState(b.state); }
static void SetGridButtonTextureOffsetVal(GridButton& b, float x, float y) { SetGridButtonTextureOffset(b, Vec2(x, y)); }
static void AutoSizeGridButton(GridButton& b) { b.SizeToChildren(); }
static const Method s_gridButtonMethods[] = {
    {"GridButtonControl::DoAutoSize", Bind<AutoSizeGridButton>},
    {"GridButtonControl::SetTextureOffset", Bind<SetGridButtonTextureOffset>}, {"GridButtonControl::SetTextureOffsetVal", Bind<SetGridButtonTextureOffsetVal>},
    {"GridButtonControl::SetText", Bind<SetText<GridButton>>}, {"GridButtonControl::LocalizeAndSetText", LocalizeAndSetText<GridButton>},
    {"GridButtonControl::GetText", Bind<GetButtonText<GridButton>>}, {"GridButtonControl::GetTextControl", Bind<GetTextControl<GridButton>>},
    {nullptr, nullptr},
};
DEFINE_TYPE(GridButton, s_gridButton, "GridButtonControl", s_buttonBase)

static const Method s_textButtonMethods[] = {
    {"TextButtonControl::SetText", Bind<SetText<TextButton>>}, {"TextButtonControl::LocalizeAndSetText", LocalizeAndSetText<TextButton>}, {nullptr, nullptr},
};
DEFINE_TYPE(TextButton, s_textButton, "TextButtonControl", s_buttonBase)

static void SetCheck(CheckBox& b, bool checked) { b.SetCheck(checked); }
static void SetCheckAndCall(CheckBox& b, bool checked) { b.SetCheckAndTell(checked); }
static bool IsChecked(CheckBox& b) { return (b.flags & CHECK_BOX_CHECKED) != 0; }
static void RegisterCheckHandler(CheckBox& b, ScriptFunction function) { if (function) b.checkScript = function; }
static Button* GetCheckButton(CheckBox& b) { return &b.button; }
static TextButton* GetTextButton(CheckBox& b) { return &b.text; }
static const Method s_checkBoxMethods[] = {
    {"CheckBoxControl::SetCheck", Bind<SetCheck>}, {"CheckBoxControl::SetAndCall", Bind<SetCheckAndCall>}, {"CheckBoxControl::IsChecked", Bind<IsChecked>},
    {"CheckBoxControl::RegisterCheckHandler", Bind<RegisterCheckHandler>}, {"CheckBoxControl::GetButton", Bind<GetCheckButton>},
    {"CheckBoxControl::GetTextButton", Bind<GetTextButton>}, {nullptr, nullptr},
};
DEFINE_TYPE(CheckBox, s_checkBox, "CheckBoxControl", s_buttonBase)
static void SetRadioCheck(RadioButton& b, bool checked) { b.SetCheck(checked); }
static const Method s_radioButtonMethods[] = {{"RadioButtonControl::SetCheck", Bind<SetRadioCheck>}, {nullptr, nullptr}};
DEFINE_TYPE(RadioButton, s_radioButton, "RadioButtonControl", s_checkBox)

static void RegisterSliderCallback(Slider& s, ScriptFunction function) { if (function) s.valueScript = function; }
static float GetValue(Slider& s) { return s.value; }
static void SetValue(Slider& s, float value) { s.SetValue(value); }
static void SetValueAndCall(Slider& s, float value) { s.SetValueAndTell(value); }
static const Method s_sliderMethods[] = {
    {"SliderControl::RegisterSliderCallback", Bind<RegisterSliderCallback>}, {"SliderControl::GetValue", Bind<GetValue>},
    {"SliderControl::SetValue", Bind<SetValue>}, {"SliderControl::SetAndCall", Bind<SetValueAndCall>}, {nullptr, nullptr},
};
DEFINE_TYPE(Slider, s_slider, "SliderControl", s_buttonBase)

static void SetGridSizeVal(Grid& g, float x, float y) { g.SetSize(Vec2(x, y)); }
static void DoAutoSize(Grid& g) { g.UpdateGrid(); }
static void SetGridTextureOffset(Grid& g, Vec2 v) { g.SetTextureOffset(v); }
static void SetGridTextureOffsetVal(Grid& g, float x, float y) { g.SetTextureOffset(Vec2(x, y)); }
static const Method s_gridMethods[] = {
    {"GridControl::SetSizeVal", Bind<SetGridSizeVal>}, {"GridControl::DoAutoSize", Bind<DoAutoSize>},
    {"GridControl::SetTextureOffset", Bind<SetGridTextureOffset>}, {"GridControl::SetTextureOffsetVal", Bind<SetGridTextureOffsetVal>}, {nullptr, nullptr},
};
DEFINE_TYPE(Grid, s_grid, "GridControl", s_base)

static void SetImageSizeVal(Image& i, float x, float y) { i.SetSize(Vec2(x, y)); }
static void SetTextureSizeVal(Image& i, float x, float y) { i.picture.textureSize = Vec2(x, y); }
static void SetImageTextureOffset(Image& i, Vec2 v) { i.picture.start = v; i.picture.Update(); }
static void SetImageTextureOffsetVal(Image& i, float x, float y) { SetImageTextureOffset(i, Vec2(x, y)); }
static bool SetImageTexture(Image& i, const char* file) { return i.SetTexture(file ? file : ""); }
static bool SetTextureAndResize(Image& i, const char* file) { return i.SetTextureAndResize(file ? file : ""); }
// 006c4e20. The port keeps the texture, which others may show.
static void UnloadTexture(Image& i)
{
    if (i.picture.texture)
        i.picture.SetTexture(Manager::Get().LoadMissingTexture());
    i.picture.mask = nullptr;
}
static void NormalizeTexture(Image& i) { i.picture.Update(); }
static void Resize(Image& i, float x, float y) { i.Resize(Vec2(x, y)); i.picture.Update(); }
static const Method s_imageMethods[] = {
    {"ImageControl::SetSizeVal", Bind<SetImageSizeVal>}, {"ImageControl::SetTextureSizeVal", Bind<SetTextureSizeVal>},
    {"ImageControl::SetTextureOffset", Bind<SetImageTextureOffset>}, {"ImageControl::SetTextureOffsetVal", Bind<SetImageTextureOffsetVal>},
    {"ImageControl::SetTexture", Bind<SetImageTexture>}, {"ImageControl::SetTextureAndResize", Bind<SetTextureAndResize>},
    {"ImageControl::UnloadTexture", Bind<UnloadTexture>}, {"ImageControl::NormalizeTexture", Bind<NormalizeTexture>},
    {"ImageControl::Resize", Bind<Resize>}, {nullptr, nullptr},
};
DEFINE_TYPE(Image, s_image, "ImageControl", s_base)

static void SetStartVal(Line& l, float x, float y) { l.SetStart(Vec2(x, y)); }
static void SetLineEndVal(Line& l, float x, float y) { l.SetEnd(Vec2(x, y)); }
static void SetLineColorVal(Line& l, float red, float green, float blue, float alpha) { l.color = Color(red, green, blue, alpha); }
static void SetWidth(Line& l, float width) { l.SetWidth(width); }
static const Method s_lineMethods[] = {
    {"LineControl::SetStartVal", Bind<SetStartVal>}, {"LineControl::SetEndVal", Bind<SetLineEndVal>}, {"LineControl::SetColorVal", Bind<SetLineColorVal>},
    {"LineControl::SetWidth", Bind<SetWidth>}, {nullptr, nullptr},
};
DEFINE_TYPE(Line, s_line, "LineControl", s_base)

static void ClearEntries(PullDown& p) { p.stack.RemoveChildren(); }
// f_006afd30. The third argument is the table for the names.
static int BuildEntry(lua_State* L)
{
    PullDown* const p = static_cast<PullDown*>(static_cast<Control*>(CheckCall(L, 2, TypeOf<PullDown>::Get())));
    const char* const name = p ? lua_tostring(L, 2) : nullptr;
    if (name && lua_istable(L, 3)) {
        LuaNames names(L, 3);
        p->BuildEntry(name, names);
    }
    return 0;
}
static void CalculateInternals(PullDown& p) { p.CalculateInternals(); }
static void RegisterSelectionCallback(PullDown& p, ScriptFunction function) { if (function) p.selectionScript = function; }
static void SetPullDownDisabled(PullDown& p, bool disabled) { p.SetDisabled(disabled); }
static Grid* GetGrid(PullDown& p) { return &p.grid; }
static ScrollPanel* GetScrollPanel(PullDown& p) { return &p.panel; }
static Stack* GetStack(PullDown& p) { return &p.stack; }
static int GetPullDownButton(lua_State* L)
{
    const PullDown* const p = Self<PullDown>(L);
    if (!p || !p->button)
        return 0;
    PushControl(L, p->button.get());
    return 1;
}
static const Method s_pullDownMethods[] = {
    {"PullDownControl::ClearEntries", Bind<ClearEntries>}, {"PullDownControl::BuildEntry", BuildEntry},
    {"PullDownControl::CalculateInternals", Bind<CalculateInternals>}, {"PullDownControl::RegisterSelectionCallback", Bind<RegisterSelectionCallback>},
    {"PullDownControl::SetDisabled", Bind<SetPullDownDisabled>}, {"PullDownControl::GetGrid", Bind<GetGrid>},
    {"PullDownControl::GetScrollPanel", Bind<GetScrollPanel>}, {"PullDownControl::GetStack", Bind<GetStack>},
    {"PullDownControl::GetButton", GetPullDownButton}, {nullptr, nullptr},
};
DEFINE_TYPE(PullDown, s_pullDown, "PullDownControl", s_buttonBase)

static void CalculateInternalSize(ScrollPanel& p) { p.CalculateInternalSize(); }
static void RegisterUpEndCallback(ScrollPanel& p, ScriptFunction function) { p.upEndScript = function; }
static void RegisterDownEndCallback(ScrollPanel& p, ScriptFunction function) { p.downEndScript = function; }
static void HideScrollBar(ScrollPanel& p, bool hide) { SetFlag(p, PANEL_BAR_HIDDEN, hide); }
static void SetScrollValue(ScrollPanel& p, float value) { p.SetScrollValue(value); }
static float GetScrollValue(ScrollPanel& p) { return p.scrollValue; }
static Slider* GetScrollBar(ScrollPanel& p) { return p.scrollBar.get(); }
static Button* GetUpButton(ScrollPanel& p) { return p.upButton.get(); }
static Button* GetDownButton(ScrollPanel& p) { return p.downButton.get(); }
static float GetRatio(ScrollPanel& p) { return p.ratio; }
static const Method s_scrollPanelMethods[] = {
    {"ScrollPanelControl::RegisterUpEndCallback", Bind<RegisterUpEndCallback>},
    {"ScrollPanelControl::RegisterDownEndCallback", Bind<RegisterDownEndCallback>},
    {"ScrollPanelControl::CalculateInternalSize", Bind<CalculateInternalSize>}, {"ScrollPanelControl::HideScrollBar", Bind<HideScrollBar>},
    {"ScrollPanelControl::SetScrollValue", Bind<SetScrollValue>}, {"ScrollPanelControl::GetScrollValue", Bind<GetScrollValue>},
    {"ScrollPanelControl::GetScrollBar", Bind<GetScrollBar>}, {"ScrollPanelControl::GetUpButton", Bind<GetUpButton>},
    {"ScrollPanelControl::GetDownButton", Bind<GetDownButton>}, {"ScrollPanelControl::GetRatio", Bind<GetRatio>}, {nullptr, nullptr},
};
DEFINE_TYPE(ScrollPanel, s_scrollPanel, "ScrollPanelControl", s_base)

static void SetStackWrapWidth(Stack& s, int width) { s.wrapWidth = (short)width; }
static void CalculateSize(Stack& s) { s.CalculateSize(); }
static const Method s_stackMethods[] = {
    {"StackControl::SetWrapWidth", Bind<SetStackWrapWidth>}, {"StackControl::CalculateSize", Bind<CalculateSize>}, {nullptr, nullptr},
};
DEFINE_TYPE(Stack, s_stack, "StackControl", s_base)

static int SetLabelText(lua_State* L)
{
    if (Label* const label = Self<Label>(L))
        label->SetText(lua_gettop(L) == 1 ? nullptr : lua_tostring(L, 2));
    return 0;
}
static void SetLabelColor(Label& l, Color color, int number)
{
    if (number < 0 || number > 3) // the original writes wherever it says
        return;
    l.colors.colors[number] = color;
    l.flags |= LABEL_OWN_COLORS;
}
static void SetColorByName(Label& l, const char* name) { l.SetColorByName(name); }
static void SetFontByName(Label& l, const char* name) { l.font = name ? name : ""; } // 006bebd0
static const char* GetLabelText(Label& l) { return l.text.c_str(); }
static void SetLabelWrapWidth(Label& l, int width) { l.wrapWidth = (short)width; l.truncateWidth = -1; }
static void SetTruncateWidth(Label& l, int width) { l.truncateWidth = (short)width; l.wrapWidth = -1; }
static const Method s_labelMethods[] = {
    {"TextControl::SetString", SetLabelText}, {"TextControl::SetText", SetLabelText}, {"TextControl::LocalizeAndSetText", LocalizeAndSetText<Label>},
    {"TextControl::SetColor", Bind<SetLabelColor>}, {"TextControl::SetColorByName", Bind<SetColorByName>}, {"TextControl::GetText", Bind<GetLabelText>},
    {"TextControl::SetWrapWidth", Bind<SetLabelWrapWidth>}, {"TextControl::SetTruncateWidth", Bind<SetTruncateWidth>},
    {"TextControl::SetFontByName", Bind<SetFontByName>}, {nullptr, nullptr},
};
DEFINE_TYPE(Label, s_label, "TextControl", s_base)

static void SetEditText(EditBox& box, const char* text) { box.SetText(text); }
static void SetEditCallback(EditBox& box, ScriptFunction function)
{
    if (function)
        box.textScript = function;
}
static const char* GetEditText(EditBox& box) { return box.text.text.c_str(); }
// True for any other flag too, by a mistake of the original (006a03f0)
static bool HasFocus(EditBox& box) { return (box.flags & ~EDIT_FOCUSED) != 0; }
static void TakeFocus(EditBox& box) { box.TakeFocus(); }
static void ClearString(EditBox& box) { box.Clear(); }
static const Method s_editBoxMethods[] = {
    {"EditBoxControl::SetText", Bind<SetEditText>}, {"EditBoxControl::LocalizeAndSetText", LocalizeAndSetText<EditBox>},
    {"EditBoxControl::RegisterCallback", Bind<SetEditCallback>}, {"EditBoxControl::TakeFocus", Bind<TakeFocus>},
    {"EditBoxControl::HasFocus", Bind<HasFocus>}, {"EditBoxControl::ClearString", Bind<ClearString>},
    {"EditBoxControl::GetText", Bind<GetEditText>}, {"EditBoxControl::GetVoid1", Bind<GetVoid1<EditBox>>},
    {"EditBoxControl::GetVoid2", Bind<GetVoid2<EditBox>>}, {"EditBoxControl::SetVoid1", Bind<SetVoid1<EditBox>>},
    {"EditBoxControl::SetVoid2", Bind<SetVoid2<EditBox>>}, {"EditBoxControl::SetVoids", Bind<SetVoids<EditBox>>}, {nullptr, nullptr},
};
DEFINE_TYPE(EditBox, s_editBox, "EditBoxControl", s_buttonBase)

static int SetWorldPosition(lua_State* L)
{
    WorldAnchor* const anchor = Self<WorldAnchor>(L);
    if (!anchor)
        return 0;
    Vec3 place;
    if (lua_istable(L, 2)) {
        const struct { const char* name; float* value; } fields[] = {{"x", &place.x}, {"y", &place.y}, {"z", &place.z}};
        for (const auto& field : fields) {
            lua_getfield(L, 2, field.name);
            *field.value = (float)lua_tonumber(L, -1);
            lua_pop(L, 1);
        }
    }
    anchor->SetWorldPosition(place);
    return 0;
}
static void SetWorldPositionVal(WorldAnchor& a, float x, float y, float z) { a.SetWorldPosition({x, y, z}); }
static void SetHexPosition(WorldAnchor& a, int, int) { a.worldPosition = Vec3(); } // 006c5c90, without a drawn map
static const Method s_worldAnchorMethods[] = {
    {"WorldAnchorControl::SetWorldPosition", SetWorldPosition}, {"WorldAnchorControl::SetWorldPositionVal", Bind<SetWorldPositionVal>},
    {"WorldAnchorControl::SetHexPosition", Bind<SetHexPosition>}, {nullptr, nullptr},
};
static const ScriptType s_worldAnchor = {"WorldAnchorControl", &s_base, s_worldAnchorMethods};
const ScriptType& TypeOf<WorldAnchor>::Get() { return s_worldAnchor; }

void PushControl(lua_State* L, Control* control)
{
    if (!control) {
        lua_pushnil(L);
        return;
    }
    const ScriptType* type = &s_base;
    switch (control->GetType()) {
    case TYPE_BUTTON: type = &s_button; break;
    case TYPE_IMAGE: type = &s_image; break;
    case TYPE_TEXT: type = &s_label; break;
    case TYPE_SCROLL: type = &s_scroll; break;
    case TYPE_FLIP: type = &s_flip; break;
    case TYPE_SLIDE: type = &s_slide; break;
    case TYPE_ALPHA: type = &s_alpha; break;
    case TYPE_LUA: type = &TypeOf<Context>::Get(); break;
    case TYPE_STACK: type = &s_stack; break;
    case TYPE_GRID: type = &s_grid; break;
    case TYPE_CHECK_BOX: type = &s_checkBox; break;
    case TYPE_SCROLL_PANEL: type = &s_scrollPanel; break;
    case TYPE_BAR: type = &s_bar; break;
    case TYPE_COLOR_BOX: type = &s_box; break;
    case TYPE_BOX_BUTTON: type = &s_boxButton; break;
    case TYPE_TEXT_BUTTON: type = &s_textButton; break;
    case TYPE_WORLD_ANCHOR: type = &s_worldAnchor; break;
    case TYPE_RADIO: type = &s_radioButton; break;
    case TYPE_SLIDER: type = &s_slider; break;
    case TYPE_GRID_BUTTON: type = &s_gridButton; break;
    case TYPE_EDIT_BOX: type = &s_editBox; break;
    case TYPE_PULL_DOWN: type = &s_pullDown; break;
    case TYPE_TEXTURE_BAR: type = &s_textureBar; break;
    case TYPE_METER: type = &s_meter; break;
    case TYPE_LINE: type = &s_line; break;
    default: break;
    }
    PushObject(L, *type, control);
}

}
}
