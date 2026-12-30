// std::tr1 names, for libraries without them.
#pragma once
#ifdef __cplusplus
#include <memory>
namespace std { namespace tr1 { using std::shared_ptr; } }
#endif
