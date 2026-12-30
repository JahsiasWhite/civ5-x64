#pragma once
#include <cstdio>
#include <cstdlib>

// The original does something here that hasn't been ported.
[[noreturn]] inline void NotPorted(const char* name)
{
    std::fprintf(stderr, "Not ported: %s\n", name);
    std::abort();
}
