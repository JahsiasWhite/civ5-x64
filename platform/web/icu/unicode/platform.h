/* ICU's platform settings for WASI, which its configure script would write. */
#ifndef _PLATFORM_H
#define _PLATFORM_H

#define UCLN_NO_AUTO_CLEANUP 1
#define U_HAVE_DIRENT_H 1
#define U_HAVE_INTTYPES_H 1
#define U_IOSTREAM_SOURCE 0
#define U_HAVE_STD_STRING 1

#define U_HAVE_INT8_T 1
#define U_HAVE_UINT8_T 1
#define U_HAVE_INT16_T 1
#define U_HAVE_UINT16_T 1
#define U_HAVE_INT32_T 1
#define U_HAVE_UINT32_T 1
#define U_HAVE_INT64_T 1
#define U_HAVE_UINT64_T 1

#define U_HAVE_NAMESPACE 1
#define U_IS_BIG_ENDIAN 0
#define ICU_USE_THREADS 0
#define U_DEBUG 0
#define U_RELEASE 1
#define U_DISABLE_RENAMING 0
#define U_OVERRIDE_CXX_ALLOCATION 1
#define U_HAVE_PLACEMENT_NEW 1
#define U_ENABLE_TRACING 0
#define U_ENABLE_DYLOAD 0
#define U_CHECK_DYLOAD 0
#define U_DEFAULT_SHOW_DRAFT 1

#define U_HAVE_WCHAR_H 1
#define U_SIZEOF_WCHAR_T 4
#define U_HAVE_WCSCPY 1
#define U_GNUC_UTF16_STRING 0

#define U_HAVE_NL_LANGINFO_CODESET 0
#define U_HAVE_MMAP 0
#define U_HAVE_POPEN 0
#define U_HAVE_GCC_ATOMICS 0

#define U_EXPORT
#define U_EXPORT2
#define U_IMPORT
#ifdef __cplusplus
#define U_INLINE inline
#else
#define U_INLINE static __inline
#endif
#define U_ALIGN_CODE(n)

#endif
