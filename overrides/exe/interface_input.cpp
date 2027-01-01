// What controls do with the mouse and the keyboard. Messages have Windows' numbers.
#include "Engine/Interface.h"
#include <algorithm>
#include <cmath>

namespace Engine {
namespace UI {

static Vec2 operator+(Vec2 a, Vec2 b) { return Vec2(a.x + b.x, a.y + b.y); }

enum Message : unsigned int {
    SET_FOCUS = 7, KEY_DOWN_MESSAGE = 0x100, KEY_UP = 0x101, SYSTEM_KEY_DOWN = 0x104, SYSTEM_KEY_UP = 0x105, LAST_KEY = 0x109,
    MOUSE_MOVE = 0x200, LEFT_DOWN = 0x201, LEFT_UP = 0x202, RIGHT_UP = 0x205, LAST_BUTTON = 0x209, WHEEL = 0x20a,
    LEFT_AGAIN = 0x203, RIGHT_DOWN = 0x204, RIGHT_AGAIN = 0x206, MIDDLE_DOWN = 0x207, MIDDLE_UP = 0x208, MIDDLE_AGAIN = 0x209,
    LAST_MOUSE = 0x20e,
    POINTER_MOVE = 0x245, POINTER_DOWN = 0x246, POINTER_UP = 0x247,
};
static const int KEY_SHIFT = 0x10, KEY_CONTROL = 0x11, KEY_ALT = 0x12, KEY_ESCAPE = 0x1b, KEY_LEFT = 0x25, KEY_DOWN = 0x28;
static const unsigned int HELD_BUTTONS = 0x13; // left, right and middle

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
    if ((message == MOUSE_MOVE || message == POINTER_MOVE) && flags & (FLAG_WATCHES_MOUSE | FLAG_HAS_TIP) && Contains(point)) {
        Manager& manager = Manager::Get();
        if (flags & FLAG_WATCHES_MOUSE)
            manager.hovered.push_back(this); // f_00687190
        manager.tips->SetTarget(this);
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

// f_00699d80
void Control::ApplyMouseOver(bool over)
{
    const auto show = [over](const std::vector<Control*>& controls, bool shown) {
        for (Control* control : controls) {
            control->flags = shown ? control->flags & ~FLAG_ONLY_UNDER_MOUSE : control->flags | FLAG_ONLY_UNDER_MOUSE;
            if (!over)
                control->Restart();
        }
    };
    show(shownUnderMouse, over);
    show(hiddenUnderMouse, !over);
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

// f_006c4f10
bool WorldAnchor::PassInput(unsigned int message, int wide, int extra, const Vec2& point)
{
    return !Manager::Get().hideWorldAnchors && !(flags & FLAG_ONLY_UNDER_MOUSE) && Control::PassInput(message, wide, extra, point);
}

// 00693c60
bool ButtonBase::PassInput(unsigned int message, int wide, int extra, const Vec2& point)
{
    if (DispatchInput(message, wide, extra, point))
        return true;
    const bool mouse = (message >= MOUSE_MOVE && message <= 0x20e) || (message >= 0x241 && message <= 0x24f);
    return (mouse && HandleMouse(message, Contains(point), point)) || FilterMessage(message, point);
}

// 00695240
bool ButtonBase::HandleMouse(unsigned int message, bool inside, const Vec2& point)
{
    if (inside && flags & FLAG_DISABLED && message != WHEEL && message != MOUSE_MOVE)
        return false;
    Manager& manager = Manager::Get();
    Event event;
    unsigned int down;
    bool up = false;
    switch (message) {
    case LEFT_UP:
    case POINTER_UP:
        up = true; // fall through
    case LEFT_DOWN:
    case LEFT_AGAIN:
        event = EVENT_LEFT_CLICK;
        down = BUTTON_LEFT_DOWN;
        break;
    case RIGHT_UP:
        up = true; // fall through
    case RIGHT_DOWN:
    case RIGHT_AGAIN:
        event = EVENT_RIGHT_CLICK;
        down = BUTTON_RIGHT_DOWN;
        break;
    case MIDDLE_UP:
        up = true; // fall through
    case MIDDLE_DOWN:
    case MIDDLE_AGAIN:
        event = EVENT_MIDDLE_CLICK;
        down = BUTTON_MIDDLE_DOWN;
        break;
    default:
        return false;
    }
    if (up) {
        if (!(flags & down))
            return false;
        manager.StopAwaitingMouseUp(this);
        flags &= ~down;
        if (inside) {
            clickPlace = Vec2(manager.mouse.x - point.x - position.x, manager.mouse.y - point.y - position.y);
            MouseEnter();
            Click(event);
            return true;
        }
        if (!(flags & BUTTONS_DOWN))
            MouseLeave();
        return false;
    }
    // The left button is taken even if nobody listens.
    if (!(flags & FLAG_UNDER_MOUSE) || !inside || (event != EVENT_LEFT_CLICK && !handlers[event]))
        return false;
    flags |= down;
    manager.AwaitMouseUp(this);
    if (handlers[event])
        SetState(2);
    return true;
}

// 00693cf0
void ButtonBase::OnMouseUp(unsigned int message)
{
    if (message == LEFT_UP || message == POINTER_UP)
        flags &= ~BUTTON_LEFT_DOWN;
    else if (message == RIGHT_UP)
        flags &= ~BUTTON_RIGHT_DOWN;
    else if (message == MIDDLE_UP)
        flags &= ~BUTTON_MIDDLE_DOWN;
    if (!(flags & BUTTONS_DOWN)) {
        flags |= BUTTON_LET_GO;
        MouseLeave();
    }
}

// f_00695150
void ButtonBase::Update(float seconds)
{
    Control::Update(seconds);
    if (flags & BUTTON_LET_GO) {
        Manager::Get().StopAwaitingMouseUp(this);
        flags &= ~BUTTON_LET_GO;
    }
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

// f_006957e0
void CheckBox::SetCheck(bool checked) { flags = checked ? flags | CHECK_BOX_CHECKED : flags & ~CHECK_BOX_CHECKED; }

// f_006968b0
void CheckBox::SetCheckAndTell(bool checked)
{
    SetCheck(checked);
    if (checkHandler)
        checkHandler(checked, void1, void2);
}

// f_006b01c0. One that is checked stays so.
void RadioButton::Click(Event event)
{
    if (flags & CHECK_BOX_CHECKED)
        SetState(1);
    else
        CheckBox::Click(event);
}

// 006b07a0
void RadioButton::SetCheck(bool checked)
{
    CheckBox::SetCheck(checked);
    if (!checked)
        return;
    const std::vector<RadioButton*>& all = Manager::Get().radioButtons;
    for (size_t i = 0; i < all.size(); ++i)
        all[i]->OnChecked(*this);
}

// f_006b01e0
void RadioButton::OnChecked(const RadioButton& other)
{
    const bool sameGroup = hasGroup == other.hasGroup && (!hasGroup || (group == other.group && context == other.context));
    if (sameGroup && &other != this && flags & CHECK_BOX_CHECKED)
        SetCheckAndTell(false);
}

// f_006b5b50
void Slider::SetValueAndTell(float wanted)
{
    SetValue(wanted);
    if (valueHandler)
        valueHandler(value, void1, void2);
}

// Part of 006b6270
void Slider::FollowMouse(const Vec2& place)
{
    if (range <= 0)
        return;
    const Vec2 mouse = Manager::Get().mouse;
    const float along = flags & SLIDER_VERTICAL ? mouse.y - place.y : mouse.x - place.x;
    SetValueAndTell((along - (float)grabbed - (float)gutter) / (float)range);
}

// 006b6270
bool Slider::PassInput(unsigned int message, int wide, int extra, const Vec2& point)
{
    Manager& manager = Manager::Get();
    const Vec2 place = Place(point);
    const bool onTrack = track.Contains(place), onShuttle = shuttle.Contains(place);
    if (flags & FLAG_DISABLED && onTrack)
        return false;
    const float step = 1.0f / (100.0f / wheelSteps);
    switch (message) {
    case KEY_UP:
        if (!(flags & FLAG_UNDER_MOUSE) || wide < KEY_LEFT || wide > KEY_DOWN)
            break;
        // Left and up, or right and down
        SetValueAndTell(wide < KEY_LEFT + 2 ? value - step : value + step);
        return true;
    case WHEEL:
        if (!(flags & FLAG_UNDER_MOUSE))
            break;
        SetValueAndTell((short)((unsigned int)wide >> 16) > 0 ? value - step : value + step);
        return true;
    case MOUSE_MOVE:
    case POINTER_MOVE:
        if (flags & BUTTON_LEFT_DOWN)
            FollowMouse(place);
        else if (!(onShuttle || onTrack) || manager.mouseButtons & HELD_BUTTONS)
            break;
        manager.hovered.push_back(this); // f_00687190
        break;
    case LEFT_DOWN:
    case LEFT_AGAIN:
    case POINTER_DOWN:
        if (!(flags & FLAG_UNDER_MOUSE && onTrack) && !onShuttle)
            break;
        manager.AwaitMouseUp(this);
        flags |= BUTTON_LEFT_DOWN;
        SetState(2);
        if (onShuttle) {
            grabbed = (short)(int)(flags & SLIDER_VERTICAL ? manager.mouse.y - place.y - shuttle.position.y
                                                           : manager.mouse.x - place.x - shuttle.position.x);
        } else {
            // The shuttle's middle goes there.
            grabbed = (short)((short)(int)(flags & SLIDER_VERTICAL ? shuttle.size.y : shuttle.size.x) / 2);
            FollowMouse(place);
        }
        return true;
    case LEFT_UP:
    case POINTER_UP:
        if (!(flags & BUTTON_LEFT_DOWN))
            break;
        manager.StopAwaitingMouseUp(this);
        if (onShuttle || onTrack)
            MouseEnter();
        else
            MouseLeave();
        flags &= ~BUTTON_LEFT_DOWN;
        SetValueAndTell(value);
        return true;
    }
    return Control::PassInput(message, wide, extra, point);
}

// f_006b4d20
void Slider::OnMouseUp(unsigned int message)
{
    if (message == LEFT_UP || message == POINTER_UP) {
        flags |= SLIDER_LET_GO;
        MouseLeave();
        flags &= ~BUTTON_LEFT_DOWN;
    }
}

// f_006b6200
void Slider::Update(float seconds)
{
    Control::Update(seconds);
    if (flags & SLIDER_LET_GO) {
        Manager::Get().StopAwaitingMouseUp(this);
        flags &= ~SLIDER_LET_GO;
    }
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

// 006aeea0, without the script
void PullDown::Choose(int void1, int void2)
{
    if (selectionHandler)
        selectionHandler(void1, void2);
    Toggle();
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
void Manager::PushModal(Control* control, bool sharesInput)
{
    if (!control)
        return;
    control->flags |= FLAG_MODAL | FLAG_ONLY_UNDER_MOUSE;
    control->flags = sharesInput ? control->flags | FLAG_SHARES_INPUT : control->flags & ~FLAG_SHARES_INPUT;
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

// f_00681d00. The original also has the window send where the mouse is every 0.4 seconds, and updates the popup.
void Manager::Update(float seconds)
{
    SendReleases();
    DropClosedModals();
    for (size_t i = 0; i < m_modals.size(); ++i)
        m_modals[i]->Update(seconds);
    for (size_t i = 0; i < m_screens.size(); ++i) {
        if (!(m_screens[i]->flags & FLAG_HIDDEN))
            m_screens[i]->Update(seconds);
    }
    tips->Update(seconds);
}

// f_006950a0, f_00695220
void Manager::AwaitMouseUp(ButtonBase* button)
{
    StopAwaitingMouseUp(button);
    m_awaitingMouseUp.push_back(button);
}

// f_00694f10
void Manager::StopAwaitingMouseUp(const Control* button)
{
    m_awaitingMouseUp.erase(std::remove(m_awaitingMouseUp.begin(), m_awaitingMouseUp.end(), button), m_awaitingMouseUp.end());
}

// 00686ab0. Left out: the control with the focus, popups, and handlers that go before the controls.
bool Manager::HandleMessage(unsigned int message, int wide, int extra)
{
    if (message == SET_FOCUS) {
        heldKeys = 0;
        return true;
    }
    const bool isMouse = message >= MOUSE_MOVE && message <= LAST_MOUSE;
    if (!isMouse && !(message >= KEY_DOWN_MESSAGE && message <= LAST_KEY))
        return false;
    if (isMouse)
        mouseButtons = wide;
    if (message == MOUSE_MOVE)
        MoveMouse(extra);
    else if (message == LEFT_UP || message == RIGHT_UP || message == MIDDLE_UP)
        m_releases.push_back(message);
    if (m_pressed && Drag(message, extra))
        return true;

    const unsigned int held = wide == KEY_CONTROL ? HELD_CONTROL : wide == KEY_ALT ? HELD_ALT : wide == KEY_SHIFT ? HELD_SHIFT : 0;
    if (message == KEY_DOWN_MESSAGE || message == SYSTEM_KEY_DOWN)
        heldKeys |= held;
    else if (message == KEY_UP || message == SYSTEM_KEY_UP)
        heldKeys &= ~held;

    const bool taken = PassMessage(message, wide, extra);
    if (!taken && message == LEFT_DOWN) {
        m_pressed = true;
        m_pressPlace = mouse;
        return true;
    }
    if (message == MOUSE_MOVE) {
        UpdateEntered();
        tips->Follow();
    }
    return taken;
}

void Manager::MoveMouse(int extra)
{
    const Vec2 old = mouse;
    const float width = (float)m_width, height = (float)m_height;
    mouse = Vec2((float)(short)extra, (float)(short)((unsigned int)extra >> 16));
    mouseChange = Vec2(old.x - mouse.x, old.y - mouse.y);
    mousePlace = Vec2(mouse.x * 2.0f / width - 1.0f, 1.0f - mouse.y * 2.0f / height);
    mousePlaceChange = Vec2(mouseChange.x * -2.0f / width, mouseChange.y * 2.0f / height);
}

// 0067f980
bool Manager::Drag(unsigned int message, int extra)
{
    if (message == MOUSE_MOVE) {
        if (!m_dragging) {
            const float x = (float)(short)extra, y = (float)(short)((unsigned int)extra >> 16);
            if (std::fabs(m_pressPlace.x - x) <= 4.0f && std::fabs(m_pressPlace.y - y) <= 4.0f)
                return false;
            m_dragging = true;
            if (captureHandler)
                captureHandler(true);
        }
        if (dragHandler)
            dragHandler(Vec2(mousePlace.x - mousePlaceChange.x, mousePlace.y - mousePlaceChange.y), mousePlace);
        return true;
    }
    if (message != LEFT_UP)
        return false;
    m_pressed = false;
    if (!m_dragging)
        return false;
    if (captureHandler)
        captureHandler(false);
    m_dragging = false;
    return true;
}

// Part of 00686ab0: to the modal on top, then to the screens
bool Manager::PassMessage(unsigned int message, int wide, int extra)
{
    if (!m_modals.empty() && m_modals.back()->flags & FLAG_MODAL) {
        Control* const top = m_modals.back();
        const bool taken = top->PassInput(message, wide, extra, Vec2());
        if (taken || !(top->flags & FLAG_SHARES_INPUT))
            return taken;
    }
    for (size_t i = 0; i < m_screens.size(); ++i) {
        if (!(m_screens[i]->flags & FLAG_HIDDEN) && m_screens[i]->PassInput(message, wide, extra, Vec2()))
            return true;
    }
    return false;
}

// Part of 00686ab0. Controls can leave the lists meanwhile.
void Manager::UpdateEntered()
{
    const auto tell = [](const std::vector<Control*>& list, const std::vector<Control*>& other, void (Control::*event)()) {
        for (size_t i = 0; i < list.size();) {
            Control* const control = list[i];
            if (std::find(other.begin(), other.end(), control) == other.end())
                (control->*event)();
            if (i < list.size() && list[i] == control)
                ++i;
        }
    };
    tell(hovered, entered, &Control::MouseEnter);
    tell(entered, hovered, &Control::MouseLeave);
    entered = hovered;
    hovered.clear();
}

// The original puts them in the engine's queue of messages, which is emptied once a frame (f_004958b0).
void Manager::SendReleases()
{
    std::vector<unsigned int> releases;
    releases.swap(m_releases);
    for (const unsigned int message : releases)
        ReleaseMouse(message);
}

void Manager::ReleaseMouse(unsigned int message)
{
    for (size_t i = 0; i < m_awaitingMouseUp.size(); ++i)
        m_awaitingMouseUp[i]->OnMouseUp(message);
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
    if (tips)
        tips->Forget(control);
    StopAwaitingMouseUp(control);
    m_screens.erase(std::remove(m_screens.begin(), m_screens.end(), control), m_screens.end());
}

}
}
