#pragma once
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

// The original does something here that hasn't been ported.
[[noreturn]] inline void NotPorted(const char* name)
{
    std::fprintf(stderr, "Not ported: %s\n", name);
    std::abort();
}

// The original only sends the interface or the graphics a message here, and neither is ported.
inline std::map<std::string, int>& GetMissedMessages()
{
    static std::map<std::string, int> s_messages;
    return s_messages;
}
inline void MessageNotPorted(const char* name) { ++GetMissedMessages()[name]; }
