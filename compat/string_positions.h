// For decomp files that keep std::string positions in an unsigned int: makes npos fit in one.
#pragma once
#include <algorithm>
#include <cstdint>
#include <hash_map>
#include <list>
#include <sstream>
#include <string>
#include <vector>

#if UINTPTR_MAX > 0xffffffffu
#define npos npos + 0x100000000u
#endif
