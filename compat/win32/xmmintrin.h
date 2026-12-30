#pragma once

#define _MM_HINT_T0 3
#define _MM_HINT_NTA 0
#define _mm_prefetch(p, hint) ((void)(p))
