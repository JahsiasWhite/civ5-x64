// Force-included before every gameplay DLL source file.
#pragma once
#include "msvc.h"

#ifdef __cplusplus
#ifdef _WIN32
// clang forgets that libstdc++ uses this name when a precompiled header is loaded.
#define __is_pointer __is_pointer_
#endif
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <array>
#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace std { namespace tr1 { using namespace std; } }

typedef unsigned int uint;

// Visual C++ looked names up when a template was used, so the headers never include this.
#include "FMemHooks.h"
#endif
