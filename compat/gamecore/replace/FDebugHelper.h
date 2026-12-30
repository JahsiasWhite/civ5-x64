// Replaces the SDK's FDebugHelper.h, which needs dbghelp and x86 assembly. No call stacks.
#pragma once
#include <windows.h>

class FCallStack;

class FDebugHelper {
public:
    static FDebugHelper& GetInstance()
    {
        static FDebugHelper instance;
        return instance;
    }
    bool LoadSymbols() { return false; }
    bool LoadSymbols(HMODULE) { return false; }
    void UnloadSymbols(HMODULE) {}
    bool GetCallStack(FCallStack*, int = 0, int = 0) { return false; }
    bool GetSymbolName(unsigned long long, char*, unsigned int) { return false; }
    bool GetSymbolFileLine(unsigned long long, char*, DWORD*, unsigned int) { return false; }
};
