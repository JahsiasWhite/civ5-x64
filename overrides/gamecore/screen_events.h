// Sends the interface's scripts an event, if there are any scripts.
#pragma once
#include "not_ported.h"
#include "../include/Engine/LuaHost.h"

inline bool HasScreens() { return Engine::GetScreenState().sendEvent != nullptr; }
inline void SendToScreens(const char* name, const std::vector<EventValue>& values = {})
{
    if (HasScreens())
        Engine::GetScreenState().sendEvent(name, values);
    else
        MessageNotPorted(name);
}
// 004c03f0
inline EventValue HexOf(int x, int y) { return EventValue::Hex(x - (y >> 1), y); }
