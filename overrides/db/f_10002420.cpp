#include "Database/StringHashCompare_10002420.h"
#include <cstdint>

// FNV-1 over about ten characters spread across the string.
size_t StringHashCompare_10002420::HashKey(const std::string& key) const {
    uint32_t hash = 2166136261u;
    size_t len = key.size();
    size_t stride = len / 10 + 1;
    if (stride < len) {
        len -= stride;
    }
    for (size_t i = 0; i < len; i += stride) {
        hash = 16777619u * hash ^ (uint32_t)key[i];
    }
    return hash;
}
