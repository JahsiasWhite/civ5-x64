// The Events of the interface's scripts
#pragma once
#include "lua_calls.h"
#include "Engine/Events.h"
#include <functional>
#include <vector>

void GiveEvents_007582c0(lua_State* L, lua_State* thread);
// For the engine; runs before the scripts' functions
void OnEvent(const char* name, std::function<void()> handler);
void OnEvent(const char* name, std::function<void(const std::vector<EventValue>&)> handler);
// At the end of the frame
void SendEvent(const char* name, const std::vector<EventValue>& values = {});
// Runs what was sent since the last time.
void DispatchEvents_004958b0();
void ForgetEvents();
