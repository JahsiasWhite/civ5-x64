// The tip beside the mouse: which one is shown, and where.
#include "interface_lua.h"

namespace Engine {
namespace UI {

// The tip that is only text. An empty name isn't it.
static const std::string s_plain(1, '\0');

// f_0067bba0
void ToolTips::Reset()
{
    m_root = m_store = nullptr;
    m_text = nullptr;
    m_grid = nullptr;
    m_target = m_shown = nullptr;
    m_tips.clear();
    m_current = s_plain;
    m_ready = m_visible = false;
}

// f_0067bf20
void ToolTips::RegisterBasicControls(Control* root, Control* store, Label* text, Grid* grid)
{
    m_root = root;
    m_store = store;
    m_text = text;
    m_grid = grid;
    m_ready = true;
    m_tips[s_plain] = grid;
}

// f_0067c1b0
void ToolTips::AddType(const Node& node, Context* owner)
{
    if (!m_ready)
        return;
    std::string name;
    Node child;
    if (!node.GetAttribute(&name, "Name") || !node.FirstChild(&child, nullptr, 0))
        return;
    RemoveType(name);
    if (Control* const tip = Manager::Get().MakeControl(child, owner))
        AddType(name, tip);
}

void ToolTips::RemoveType(const std::string& name)
{
    const auto known = m_tips.find(name);
    if (known == m_tips.end())
        return;
    Control* const old = known->second;
    m_tips.erase(known);
    m_store->RemoveChild(old); // f_0069b830
}

void ToolTips::AddType(const std::string& name, Control* tip)
{
    tip->Layout();
    m_tips[name] = tip;
    m_store->AddChild(tip);
    tip->SetHidden(true);
}

// f_0067bf80
void ToolTips::GetTypeControls(const std::string& name, NameTable& table) const
{
    const auto known = m_tips.find(name);
    if (known != m_tips.end() && known->second)
        known->second->RegisterNames(table);
}

// f_0067c000
void ToolTips::Select(const std::string& name)
{
    if (Control* const old = m_tips[m_current])
        old->SetHidden(true);
    if (Control* const tip = m_tips[name])
        tip->SetHidden(false);
    m_current = name;
}

// f_0067c5e0, 0067c630. A type that isn't known leaves the last one.
void ToolTips::SetToolTipType(const std::string& name)
{
    if (m_ready && m_current != name && m_tips.count(name))
        Select(name);
}

// f_0067c6b0
void ToolTips::SetToolTipString(const char* text)
{
    if (!m_ready)
        return;
    Select(s_plain);
    m_text->SetText(text);
    m_grid->UpdateGrid();
}

// f_0067b2a0
void ToolTips::SetTarget(Control* target)
{
    if (!target)
        m_target = nullptr;
    else if (target->flags & FLAG_HAS_TIP && !m_target)
        m_target = target;
}

// f_0067b2d0
void ToolTips::RefreshIfShown(Control* control)
{
    if (control == m_shown)
        m_shown->ShowTip();
}

// f_0067b2f0
void ToolTips::Forget(const Control* control)
{
    if (control == m_target)
        m_target = nullptr;
    if (control != m_shown)
        return;
    m_shown = nullptr;
    m_root->SetHidden(true);
    m_visible = false;
}

// f_0067c520
void ToolTips::Follow()
{
    if (!m_ready)
        return;
    if (m_target != m_shown) {
        m_shown = m_target;
        if (m_shown) {
            m_visible = true;
            m_shown->ShowTip();
            m_root->SetHidden(false);
            m_root->Restart();
        } else {
            m_root->SetHidden(true);
            m_visible = false;
        }
    }
    m_target = nullptr;
    if (m_visible) {
        m_root->SetOffset(Manager::Get().mouse);
        Place();
    }
}

// f_0067c060
void ToolTips::Place()
{
    Control* const tip = m_tips[m_current];
    if (!tip)
        return;
    const Manager& manager = Manager::Get();
    const Vec2 mouse = manager.mouse, size = tip->size;
    tip->flags &= ~(FLAG_CENTER_X | FLAG_RIGHT | FLAG_CENTER_Y | FLAG_BOTTOM);
    Vec2 place(-mouse.x, -mouse.y);
    if (size.x + mouse.x + 30.0f <= (float)manager.GetWidth()) {
        place.x = 30;
    } else if (mouse.x - size.x >= 0) {
        place.x = 10;
        tip->flags |= FLAG_RIGHT;
    }
    if (size.y + mouse.y + 5.0f <= (float)manager.GetHeight()) {
        place.y = 5;
    } else if (mouse.y - size.y >= 0) {
        place.y = -5;
        tip->flags |= FLAG_BOTTOM;
    }
    tip->SetOffset(place);
    m_root->ReprocessAnchoring();
}

// f_006991f0
void Control::SetTip(const char* text)
{
    tip = text ? text : "";
    hasTipText = text != nullptr;
    if (!text) {
        flags &= ~FLAG_HAS_TIP;
        return;
    }
    flags |= FLAG_HAS_TIP;
    Manager::Get().tips->RefreshIfShown(this);
}

// f_00699e70
void Control::SetTipType(const char* type)
{
    tipType = type ? type : "";
    hasTipType = type != nullptr;
    flags = type ? flags | FLAG_HAS_TIP : flags & ~FLAG_HAS_TIP;
    Manager::Get().tips->RefreshIfShown(this);
}

// f_00699950
void Control::SetTipHandler(std::function<void(Control&)> handler)
{
    flags |= FLAG_HAS_TIP;
    tipHandler = std::move(handler);
}

// f_0069a090
void Control::ShowTip()
{
    if (!(flags & FLAG_HAS_TIP))
        return;
    ToolTips& tips = *Manager::Get().tips;
    if (hasTipType)
        tips.SetToolTipType(tipType);
    else if (hasTipText)
        tips.SetToolTipString(tip.c_str());
    if (tipHandler)
        tipHandler(*this);
    CallScript(tipScript, 0, this);
}

}
}
