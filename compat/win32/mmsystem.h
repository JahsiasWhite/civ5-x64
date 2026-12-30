#pragma once
#include "windows.h"

inline DWORD timeGetTime() { return GetTickCount(); }
inline MMRESULT timeBeginPeriod(UINT) { return 0; }
inline MMRESULT timeEndPeriod(UINT) { return 0; }
#define TIMERR_NOERROR 0
