// What controls do with the mouse and the keyboard. Messages have Windows' numbers.
#include "Engine/Interface.h"
#include <algorithm>

namespace Engine {
namespace UI {

static Vec2 operator+(Vec2 a, Vec2 b) { return Vec2(a.x + b.x, a.y + b.y); }

enum Message : unsigned int {
    KEY_UP = 0x101,
    MOUSE_MOVE = 0x200, LEFT_DOWN = 0x201, LEFT_UP = 0x202, RIGHT_UP = 0x205, LAST_BUTTON = 0x209, WHEEL = 0x20a,
    POINTER_MOVE = 0x245, POINTER_DOWN = 0x246, POINTER_UP = 0x247,
};
static const int KEY_ESCAPE = 0x1b;

// f_00695150
bool Control::Contains(const Vec2& point) const
{
    const Vec2 mouse = Manager::Get().mouse, place = Place(point);
    return mouse.x >= place.x && mouse.y >= place.y && place.x + size.x - 1.0f >= mouse.x && place.y + size.y - 1.0f >= mouse.y;
}

// f_0069d850
bool Control::PassInput(unsigned int message, int wide, int extra, const Vec2& point)
{
    return DispatchInput(message, wide, extra, point) || FilterMessage(message, point);
}

// f_0069ab30
bool Control::DispatchInput(unsigned int message, int wide, int extra, const Vec2& point)
{
    const Vec2 place = Place(point);
    for (size_t i = children.size(); i-- > 0;) {
        if (!(children[i]->flags & (FLAG_HIDDEN | FLAG_ONLY_UNDER_MOUSE)) && children[i]->PassInput(message, wide, extra, place))
            return true;
    }
    if ((message == MOUSE_MOVE || message == POINTER_MOVE) && flags & (FLAG_WATCHES_MOUSE | FLAG_TIP_TYPE) && Contains(point)) {
        Manager& manager = Manager::Get();
        if (flags & FLAG_WATCHES_MOUSE)
            manager.hovered.push_back(this); // f_00687190
        if (flags & FLAG_TIP_TYPE && !manager.tipControl)
            manager.tipControl = this; // f_0067b2a0
    }
    return false;
}

// f_00699110
bool Control::FilterMessage(unsigned int message, const Vec2& point) const
{
    const bool pointer = message == POINTER_UP || message == POINTER_DOWN;
    if ((flags & FLAG_TAKES_BUTTONS && ((message >= LEFT_DOWN && message <= LAST_BUTTON) || pointer))
        || (flags & FLAG_TAKES_MOVES && (message == MOUSE_MOVE || message == POINTER_MOVE || pointer))
        || (flags & FLAG_TAKES_WHEEL && message == WHEEL))
        return Contains(point);
    return false;
}

// f_00699d80. The original also starts the animations again that are in what it shows or hides (00699d40, 0068bf30).
void Control::ApplyMouseOver(bool over)
{
    for (Control* control : shownUnderMouse)
        control->flags = over ? control->flags & ~FLAG_ONLY_UNDER_MOUSE : control->flags | FLAG_ONLY_UNDER_MOUSE;
    for (Control* control : hiddenUnderMouse)
        control->flags = over ? control->flags | FLAG_ONLY_UNDER_MOUSE : control->flags & ~FLAG_ONLY_UNDER_MOUSE;
}

// f_0069aaf0
void Control::MouseEnter()
{
    flags |= FLAG_UNDER_MOUSE;
    if (!(flags & FLAG_DISABLED))
        ApplyMouseOver(true);
}

// f_0069ab10
void Control::MouseLeave()
{
    flags &= ~FLAG_UNDER_MOUSE;
    if (!(flags & FLAG_DISABLED))
        ApplyMouseOver(false);
}

// f_0069aaa0
void Control::SetDisabled(bool disabled)
{
    if (!disabled) {
        flags &= ~FLAG_DISABLED;
        return;
    }
    flags |= FLAG_DISABLED;
    if (flags & FLAG_UNDER_MOUSE) {
        flags &= ~FLAG_UNDER_MOUSE;
        Manager::Get().RemoveEntered(this);
        ApplyMouseOver(false);
    }
}

// f_006b7830
bool Stack::PassInput(unsigned int message, int wide, int extra, const Vec2& point)
{
    const Vec2 inner = start + point, place = Place(point);
    Vec2 next;
    for (size_t i = 0; i < children.size(); ++i) {
        Control* const child = children[i];
        const Vec2 at = PlaceChild(*child, next);
        if (child->flags & (FLAG_HIDDEN | FLAG_ONLY_UNDER_MOUSE) || child->size.x == 0 || child->size.y == 0)
            continue;
        const bool outside = child->flags & (FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y);
        if (child->PassInput(message, wide, extra, outside ? place : inner + at))
            return true;
    }
    return false;
}

// f_00694880, without the scripts
void ButtonBase::Tell(Event event)
{
    if (handlers[event])
        handlers[event](void1, void2);
}

// f_00694c70. The original also asks for the click's sound.
void ButtonBase::Click(Event event) { Tell(event); }

// f_00694c70
void ButtonBase::MouseEnter()
{
    if (!(flags & FLAG_DISABLED)) {
        const bool pressed = (flags & BUTTON_LEFT_DOWN && handlers[EVENT_LEFT_CLICK]) || (flags & BUTTON_RIGHT_DOWN && handlers[EVENT_RIGHT_CLICK])
            || (flags & BUTTON_MIDDLE_DOWN && handlers[EVENT_MIDDLE_CLICK]);
        SetState(pressed ? 2 : 1);
    }
    Tell(EVENT_MOUSE_ENTER);
    Control::MouseEnter();
}

// f_00694d80
void ButtonBase::MouseLeave()
{
    SetState(flags & FLAG_DISABLED ? 3 : 0);
    Tell(EVENT_MOUSE_LEAVE);
    Control::MouseLeave();
}

// f_00695f20
bool CheckBox::Contains(const Vec2& point) const
{
    const Vec2 place = Place(point);
    return button.Contains(place) || text.Contains(place);
}

// f_00696ce0
void CheckBox::Click(Event event)
{
    if (event == EVENT_LEFT_CLICK)
        SetCheckAndTell(!(flags & CHECK_BOX_CHECKED));
    ButtonBase::Click(event);
}

// f_006968b0, f_006957e0
void CheckBox::SetCheckAndTell(bool checked)
{
    flags = checked ? flags | CHECK_BOX_CHECKED : flags & ~CHECK_BOX_CHECKED;
    if (checkHandler)
        checkHandler(checked, void1, void2);
}

// f_006b5b50
void Slider::SetValueAndTell(float wanted)
{
    SetValue(wanted);
    if (valueHandler)
        valueHandler(value, void1, void2);
}

// f_006b3a90
bool ScrollPanel::PassInput(unsigned int message, int wide, int extra, const Vec2& point)
{
    Control* const parts[] = {scrollBar.get(), upButton.get(), downButton.get()};
    const Vec2 place = Place(point);
    bool taken = false;
    if (!(flags & FLAG_DISABLED)) {
        if (message == WHEEL) {
            bool inside = Contains(point);
            for (const Control* part : parts)
                inside = inside || (part && part->Contains(place));
            if (inside) {
                SetScrollValue((short)((unsigned int)wide >> 16) > 0 ? scrollValue - step : scrollValue + step);
                taken = true;
            }
        }
        if (!(flags & PANEL_BAR_HIDDEN)) {
            for (Control* part : parts)
                taken = taken || (part && part->PassInput(message, wide, extra, place));
        }
    }
    if (flags & PANEL_HAS_FIXED) {
        for (size_t i = children.size(); i-- > 0;) {
            Control* const child = children[i];
            if (child->flags & (FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y) && !(child->flags & (FLAG_HIDDEN | FLAG_ONLY_UNDER_MOUSE))
                && child->PassInput(message, wide, extra, place))
                return true;
        }
    }
    return taken || (Contains(point) && Control::PassInput(message, wide, extra, point + scroll));
}

// f_006ad800
void PullDown::Toggle()
{
    flags ^= PULL_DOWN_OPEN;
    if (flags & PULL_DOWN_OPEN)
        Manager::Get().PushModal(this, false);
    else
        Manager::Get().PopModal(this);
}

// f_006adf40
bool PullDown::PassInput(unsigned int message, int wide, int extra, const Vec2& point)
{
    Vec2 place = point + position;
    if (flags & PULL_DOWN_OPEN)
        place = place + m_keptPoint;
    else
        m_keptPoint = point;
    if (button && button->PassInput(message, wide, extra, place))
        return true;
    if (flags & PULL_DOWN_OPEN) {
        // The original asks the button twice.
        if ((button && button->PassInput(message, wide, extra, place)) || grid.PassInput(message, wide, extra, place))
            return true;
        if ((message == KEY_UP && wide == KEY_ESCAPE) || message == RIGHT_UP || message == WHEEL) {
            Toggle();
            return true;
        }
        const bool inside = grid.Contains(place) || (button && button->Contains(place));
        if (message == LEFT_DOWN && !inside) {
            flags |= PULL_DOWN_PRESSED;
            return true;
        }
        if (message == LEFT_UP) {
            // It closes even if the mouse wasn't pressed outside.
            flags &= ~PULL_DOWN_PRESSED;
            if (!inside)
                Toggle();
        }
    }
    return Control::PassInput(message, wide, extra, point);
}

// f_00683a30, without the scripts
void Manager::PushModal(Control* control, bool exclusive)
{
    if (!control)
        return;
    control->flags |= FLAG_MODAL | FLAG_ONLY_UNDER_MOUSE;
    control->flags = exclusive ? control->flags | FLAG_EXCLUSIVE : control->flags & ~FLAG_EXCLUSIVE;
    m_modals.push_back(control);
}

// f_00683a30, without the scripts
void Manager::PopModal(Control* control)
{
    if (std::find(m_closedModals.begin(), m_closedModals.end(), control) != m_closedModals.end())
        return;
    if (m_modals.size() > m_closedModals.size()) {
        m_closedModals.push_back(control);
        control->flags &= ~(FLAG_MODAL | FLAG_ONLY_UNDER_MOUSE);
    }
}

// Part of f_00681d00
void Manager::DropClosedModals()
{
    for (const Control* control : m_closedModals)
        m_modals.erase(std::remove(m_modals.begin(), m_modals.end(), control), m_modals.end());
    m_closedModals.clear();
}

// f_00682b40
void Manager::RemoveEntered(const Control* control)
{
    const auto found = std::find(entered.begin(), entered.end(), control);
    if (found != entered.end())
        entered.erase(found);
}

// In the original only buttons do this (f_006950c0), and only for those entered.
void Manager::Forget(const Control* control)
{
    for (std::vector<Control*>* const list : {&entered, &hovered, &m_modals, &m_closedModals})
        list->erase(std::remove(list->begin(), list->end(), control), list->end());
    if (tipControl == control)
        tipControl = nullptr;
}

}
}
