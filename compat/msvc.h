// Visual C++ keywords and library calls, for compilers without them. Force-included.
#pragma once

#if !defined(_WIN32)
#define __declspec(x)
#define __int64 long long
#define __forceinline inline __attribute__((always_inline))

#define _CRTIMP
#define DECLSPEC_DEPRECATED
#define __checkReturn
#define _Check_return_

#ifdef __cplusplus
#include "msvc_crt.h"
#endif
#endif

// Source annotations: checked by Visual C++'s analyzer only.
#ifndef _In_
#define _In_
#endif
#ifndef _In_opt_
#define _In_opt_
#endif
#ifndef _In_opt_z_
#define _In_opt_z_
#endif
#ifndef _In_z_
#define _In_z_
#endif
#ifndef _Ret_maybenull_
#define _Ret_maybenull_
#endif
#ifndef _Ret_opt_
#define _Ret_opt_
#endif
#ifndef _Ret_opt_z_
#define _Ret_opt_z_
#endif
#ifndef _Ret_z_
#define _Ret_z_
#endif
#ifndef _In_bytecount_
#define _In_bytecount_(size)
#endif
#ifndef _Inout_z_cap_
#define _Inout_z_cap_(size)
#endif
#ifndef _Inout_z_cap_c_
#define _Inout_z_cap_c_(size)
#endif
#if !defined(__int64) && !defined(_MSC_EXTENSIONS)
#define __int64 long long
#endif
