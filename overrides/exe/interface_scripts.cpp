// The scripts of the interface's screens: when they run, and what they can do with their screen, the whole interface
// and the tips. Read from the original.
#include "interface_lua.h"
#include "Engine/Packages.h"

namespace Engine {
namespace UI {

static std::string FileName(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// f_0067a690
void Context::Layout()
{
    if (flags & CONTEXT_DEFERRED)
        return;
    Manager& manager = Manager::Get();
    if (manager.watchesFiles)
        flags |= CONTEXT_WATCHES_FILES;
    const int cursor = manager.SetCursor(1);
    size = Vec2((float)manager.GetWidth(), (float)manager.GetHeight());
    flags |= FLAG_FULL_WIDTH | FLAG_FULL_HEIGHT;
    manager.FollowScreenSize(this);
    if (manager.scripts && !m_thread) {
        m_thread = manager.scripts->CreateInterfaceThread(FileName(file).c_str());
        if (m_thread) {
            lua_newtable(m_thread);
            lua_setglobal(m_thread, "Controls");
        }
    }
    if (!LoadFile())
        manager.Log("Unable to load " + file + ".xml");
    Control::Layout();
    // The screen this one is in, or itself. Only paths know the name, not the script's Controls.
    Control*& outer = m_names[".."];
    if (!outer)
        outer = context ? context : this;
    if (m_thread)
        RunScript();
    manager.SetCursor(cursor);
    if (flags & CONTEXT_WATCHES_HIDING)
        CallScript(hideScript, 0, (flags & FLAG_HIDDEN) != 0, true);
}

// f_00679870
static int LookUpByPath(lua_State* L)
{
    const Context* const context = ToControl<Context>(L, 1);
    PushControl(L, context ? context->LookUpControl(lua_tostring(L, 2)) : nullptr);
    return 1;
}

// Part of f_0067a690
void Context::RunScript()
{
    lua_State* const L = m_thread;
    PushControl(L, this);
    lua_pushcfunction(L, LookUpByPath);
    lua_setfield(L, -2, "LookUpControl");
    lua_setglobal(L, "ContextPtr");
    PushObject(L, TypeOf<Manager>::Get(), &Manager::Get());
    lua_setglobal(L, "UIManager");
    PushObject(L, TypeOf<ToolTips>::Get(), Manager::Get().tips.get());
    lua_setglobal(L, "TTManager");
    const std::string path = file + ".lua";
    if (flags & CONTEXT_WATCHES_FILES) {
        Archive* archive;
        const FileEntry* const entry = FindFileEntry(path.c_str(), &archive);
        m_scriptWatch.Start(entry ? GetEntryPath(*entry) : L"");
    }
    Manager::Get().scripts->RunFile(L, path.c_str());
    lua_gc(L, LUA_GCSTEP, 500);
}

// f_006773a0
void Context::Shut()
{
    if (flags & CONTEXT_ENDS)
        CallScript(shutdownScript, 0);
    if (flags & FLAG_POPUP && Manager::Exists())
        Manager::Get().DequeuePopup(this);
    RemoveChildren();
    for (ScriptFunction* const script : {&updateScript, &shutdownScript, &startScript, &inputScript, &hideScript})
        script->reset();
    flags &= ~(CONTEXT_UPDATES | CONTEXT_STARTS | CONTEXT_ENDS | CONTEXT_TAKES_INPUT | CONTEXT_WATCHES_HIDING);
    if (m_thread && Manager::Exists())
        Manager::Get().scripts->DestroyThread(m_thread);
    m_thread = nullptr;
}

Context::~Context() { Shut(); }

// f_006774f0
void Context::Reload()
{
    Manager::Get().hotLoad = true;
    Shut();
    m_names.clear();
    m_templates.clear();
    m_colorSets.clear();
    m_hasStyles = false;
    Manager::Get().StopFollowing(this);
    flags &= ~FLAG_LAID_OUT;
    Layout();
}

// f_00675d10. A screen that waits is read when it is first shown.
void Context::SetHidden(bool hidden)
{
    Control::SetHidden(hidden);
    if (flags & FLAG_LAID_OUT)
        TellHidden(hidden);
    else if (!hidden)
        LoadDeferred();
}

void Context::LoadDeferred()
{
    if (flags & FLAG_LAID_OUT || !(flags & CONTEXT_DEFERRED))
        return;
    flags &= ~CONTEXT_DEFERRED;
    Layout();
}

// f_00675a80
void Context::TellHidden(bool hidden) { CallScript(hideScript, 0, hidden); }

// 00677550
bool Context::PassInput(unsigned int message, int wide, int extra, const Vec2& point)
{
    if (Control::PassInput(message, wide, extra, point))
        return true;
    const bool offered = (message >= 0x100 && message <= 0x109) || (message >= 0x241 && message <= 0x24f) || (message >= 0x200 && message <= 0x20e);
    if (!(flags & CONTEXT_TAKES_INPUT) || !offered)
        return false;
    const ScriptFunction script = inputScript;
    if (!CallScript(script, 1, (int)message, wide, extra))
        return false;
    const bool taken = lua_toboolean(script->thread, -1) != 0;
    lua_pop(script->thread, 1);
    return taken;
}

// f_006786e0
void Context::Update(float seconds)
{
    static float sinceCheck; // all screens share it
    if (flags & CONTEXT_WATCHES_FILES && (sinceCheck += seconds) > 1) {
        // f_00678680
        const bool changed = m_fileWatch.IsChanged(), scriptChanged = m_scriptWatch.IsChanged();
        if (changed)
            m_fileWatch.Reset();
        if (scriptChanged)
            m_scriptWatch.Reset();
        if (changed || scriptChanged)
            Reload();
        sinceCheck = 0;
    }
    if (flags & CONTEXT_STARTS && startScript) {
        CallScript(startScript, 0);
        startScript.reset();
    }
    if (flags & CONTEXT_UPDATES)
        CallScript(updateScript, 0, seconds);
    Control::Update(seconds);
}

// f_00679e80, f_00679f30, f_00679ff0
Control* Context::BuildInstance(const char* name, NameTable& table, Control* target, int place)
{
    const auto found = m_templates.find(name ? name : "");
    if (found == m_templates.end())
        return nullptr;
    Control* const control = Manager::Get().MakeControl(found->second, this);
    if (!control)
        return nullptr;
    if (!target)
        target = this;
    if (place < 0)
        target->AddChild(control);
    else
        target->InsertChild(control, (unsigned int)place);
    control->RegisterNames(table);
    control->Layout();
    return control;
}

// 0067ac70
Context* Context::LoadNewContext(const char* name)
{
    Context* const made = new Context;
    made->SetFile(name ? name : "");
    made->flags |= FLAG_LOADED;
    AddChild(made);
    return made;
}

template <ScriptFunction Context::*handler, unsigned int flag> static void SetHandler(Context& c, ScriptFunction function)
{
    if (!function)
        return;
    c.*handler = function;
    c.flags |= flag;
}
static void ClearUpdate(Context& c)
{
    c.updateScript.reset();
    c.flags &= ~CONTEXT_UPDATES;
}
static Control* LoadNewContext(Context& c, const char* file) { return c.LoadNewContext(file); }
static int Build(lua_State* L, int arguments)
{
    Context* const c = static_cast<Context*>(static_cast<Control*>(CheckCall(L, arguments, TypeOf<Context>::Get())));
    if (!c || !lua_istable(L, 3))
        return 0;
    LuaNames names(L, 3);
    Control* const target = arguments > 2 ? Argument<Control*>::Get(L, 4) : nullptr;
    Control* const made = c->BuildInstance(lua_tostring(L, 2), names, target, arguments > 3 ? To<int>(L, 5) : -1);
    PushObject(L, TypeOf<Control>::Get(), made);
    return 1;
}
static int BuildInstance(lua_State* L) { return Build(L, 2); }
static int BuildInstanceForControl(lua_State* L) { return Build(L, 3); }
static int BuildInstanceForControlAtIndex(lua_State* L) { return Build(L, 4); }
static bool IsHotLoad(Context&) { return Manager::Get().hotLoad; }
static void CallShowHideHandler(Context& c, bool hidden) { c.TellHidden(hidden); }
static void CallParentShowHideHandler(Context& c, bool hidden)
{
    if (c.context)
        c.context->TellHidden(hidden);
}
static void DoDeferredLoad(Context& c) { c.LoadDeferred(); }
static void Reload(Context& c) { c.Reload(); }

static const Method s_contextMethods[] = {
    {"LuaContext::SetShutdown", Bind<SetHandler<&Context::shutdownScript, CONTEXT_ENDS>>},
    {"LuaContext::SetUpdate", Bind<SetHandler<&Context::updateScript, CONTEXT_UPDATES>>}, {"LuaContext::ClearUpdate", Bind<ClearUpdate>},
    {"LuaContext::SetPostInit", Bind<SetHandler<&Context::startScript, CONTEXT_STARTS>>},
    {"LuaContext::SetInputHandler", Bind<SetHandler<&Context::inputScript, CONTEXT_TAKES_INPUT>>},
    {"LuaContext::SetShowHideHandler", Bind<SetHandler<&Context::hideScript, CONTEXT_WATCHES_HIDING>>},
    {"LuaContext::LoadNewContext", Bind<LoadNewContext>}, {"LuaContext::BuildInstance", BuildInstance},
    {"LuaContext::BuildInstanceForControl", BuildInstanceForControl}, {"LuaContext::BuildInstanceForControlAtIndex", BuildInstanceForControlAtIndex},
    {"LuaContext::IsHotLoad", Bind<IsHotLoad>}, {"LuaContext::CallShowHideHandler", Bind<CallShowHideHandler>},
    {"LuaContext::CallParentShowHideHandler", Bind<CallParentShowHideHandler>}, {"LuaContext::DoDeferredLoad", Bind<DoDeferredLoad>},
    {"LuaContext::Reload", Bind<Reload>}, {nullptr, nullptr},
};
static const ScriptType s_context = {"LuaContext", &TypeOf<Control>::Get(), s_contextMethods};
const ScriptType& TypeOf<Context>::Get() { return s_context; }

// UIManager, without the 3D map, textures and resolutions
static int GetMousePos(lua_State* L)
{
    lua_pushinteger(L, (int)Manager::Get().mouse.x);
    lua_pushinteger(L, (int)Manager::Get().mouse.y);
    return 2;
}
static int GetMouseDelta(lua_State* L)
{
    lua_pushinteger(L, (int)Manager::Get().mouseChange.x);
    lua_pushinteger(L, (int)Manager::Get().mouseChange.y);
    return 2;
}
static int GetScreenSizeVal(lua_State* L)
{
    lua_pushinteger(L, Manager::Get().GetWidth());
    lua_pushinteger(L, Manager::Get().GetHeight());
    return 2;
}
// f_0067d840, f_0067cd80
static int GetResCount(lua_State* L)
{
    lua_pushinteger(L, (int)GetScreenState().modes.size());
    return 1;
}
static int GetResInfo(lua_State* L)
{
    const std::vector<ScreenMode>& modes = GetScreenState().modes;
    const unsigned int place = (unsigned int)lua_tointeger(L, 2);
    if (place > modes.size())
        return 0;
    // The original also gives the unused one after the last.
    const ScreenMode mode = place < modes.size() ? modes[place] : ScreenMode();
    for (const int value : {mode.width, mode.height, mode.refresh, mode.scaling, mode.output, mode.adapter})
        lua_pushinteger(L, value);
    return 6;
}
template <unsigned int key> static bool IsHeld(Manager& m) { return (m.heldKeys & key) != 0; }
static int SetUICursor(Manager& m, int type) { return m.SetCursor(type); }
static int PushModal(lua_State* L)
{
    Manager::Get().PushModal(ToControl<Control>(L, 2), lua_gettop(L) > 2 && lua_toboolean(L, 3));
    return 0;
}
static void PopModal(Manager& m, Control* control)
{
    if (control)
        m.PopModal(control);
}
static bool IsModal(Manager& m, Control* control)
{
    for (const Control* modal : m.GetModals()) {
        if (modal == control)
            return true;
    }
    return false;
}
static bool IsTopModal(Manager& m, Control* control) { return !m.GetModals().empty() && m.GetModals().back() == control; }
static void PopAllInterrupts(Manager& m) { m.PopAllInterrupts(); }
static void QueuePopup(Manager& m, Context* control, unsigned int priority) { m.QueuePopup(control, priority); }
static void DequeuePopup(Manager& m, Context* control) { m.DequeuePopup(control); }
static void SetHideWorldAnchors(Manager& m, bool hide) { m.hideWorldAnchors = hide; }
static void SetDrawControlBounds(Manager& m, bool show) { m.showBounds = show; }
static bool IsExtendedFont(Manager& m) { return m.extendedFont; }
static int GetVisibleNamedContext(lua_State* L)
{
    Context* const found = Manager::Get().GetVisibleNamedContext(lua_tostring(L, 2));
    if (!found)
        return 0;
    PushControl(L, found);
    return 1;
}
static int CountNamedContexts(Manager& m, const char* name) { return (int)m.CountNamedContexts(name); }
static int GetNamedContextByIndex(lua_State* L)
{
    Context* const found = Manager::Get().GetNamedContext(lua_tostring(L, 2), (unsigned int)lua_tointeger(L, 3));
    if (!found)
        return 0;
    PushControl(L, found);
    return 1;
}
static int GetNumPointers(lua_State* L) { lua_pushinteger(L, 0); return 1; } // 0067fe40: fingers on the screen, which aren't ported
static const Method s_managerMethods[] = {
    {"UIManager::GetMousePos", GetMousePos}, {"UIManager::GetMouseDelta", GetMouseDelta}, {"UIManager::GetScreenSizeVal", GetScreenSizeVal},
    {"UIManager::GetResCount", GetResCount}, {"UIManager::GetResInfo", GetResInfo},
    {"UIManager::GetControl", Bind<IsHeld<Manager::HELD_CONTROL>>}, {"UIManager::GetAlt", Bind<IsHeld<Manager::HELD_ALT>>},
    {"UIManager::GetNumPointers", GetNumPointers}, {"UIManager::GetShift", Bind<IsHeld<Manager::HELD_SHIFT>>}, {"UIManager::SetUICursor", Bind<SetUICursor>}, {"UIManager::PushModal", PushModal},
    {"UIManager::PopModal", Bind<PopModal>}, {"UIManager::IsModal", Bind<IsModal>}, {"UIManager::IsTopModal", Bind<IsTopModal>},
    {"UIManager::PopAllInterrupts", Bind<PopAllInterrupts>}, {"UIManager::QueuePopup", Bind<QueuePopup>}, {"UIManager::DequeuePopup", Bind<DequeuePopup>},
    {"UIManager::SetHideWorldAnchors", Bind<SetHideWorldAnchors>}, {"UIManager::SetDrawControlBounds", Bind<SetDrawControlBounds>},
    {"UIManager::IsExtendedFont", Bind<IsExtendedFont>}, {"UIManager::GetVisibleNamedContext", GetVisibleNamedContext},
    {"UIManager::GetNamedContextCount", Bind<CountNamedContexts>}, {"UIManager::GetNamedContextByIndex", GetNamedContextByIndex}, {nullptr, nullptr},
};
static const ScriptType s_manager = {"UIManager", nullptr, s_managerMethods};
const ScriptType& TypeOf<Manager>::Get() { return s_manager; }

// TTManager
static void SetToolTipString(ToolTips& t, const char* text) { t.SetToolTipString(text); }
static void SetToolTipType(ToolTips& t, const char* name) { t.SetToolTipType(name ? name : ""); }
static void RegisterBasicControls(ToolTips& t, Control* root, Control* store, Label* text, Grid* grid) { t.RegisterBasicControls(root, store, text, grid); }
static int GetTypeControlTable(lua_State* L)
{
    const ToolTips* const t = static_cast<ToolTips*>(CheckCall(L, 2, TypeOf<ToolTips>::Get()));
    const char* const name = t ? lua_tostring(L, 2) : nullptr;
    if (name && lua_istable(L, 3)) {
        LuaNames names(L, 3);
        t->GetTypeControls(name, names);
    }
    return 0;
}
static const Method s_tipsMethods[] = {
    {"ToolTipManager::SetToolTipString", Bind<SetToolTipString>}, {"ToolTipManager::RegisterBasicControls", Bind<RegisterBasicControls>},
    {"ToolTipManager::SetToolTipType", Bind<SetToolTipType>}, {"ToolTipManager::GetTypeControlTable", GetTypeControlTable}, {nullptr, nullptr},
};
static const ScriptType s_tips = {"ToolTipManager", nullptr, s_tipsMethods};
const ScriptType& TypeOf<ToolTips>::Get() { return s_tips; }

}
}
