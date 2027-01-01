// The Events of the interface's scripts
#pragma once
#include "lua_calls.h"
#include <functional>
#include <string>

void GiveEvents_007582c0(lua_State* L, lua_State* thread);
// For the engine; runs before the scripts' functions
void OnEvent(const char* name, std::function<void()> handler);
// For events without arguments
void SendEvent(const char* name);
// Runs what was sent since the last time.
void DispatchEvents_004958b0();
void ForgetEvents();
