// Visual C++ library calls, for libraries without them.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>
#include <strings.h>

inline int vsprintf_s(char* dst, size_t size, const char* fmt, va_list args)
{
    return vsnprintf(dst, size, fmt, args);
}
template <size_t N> int vsprintf_s(char (&dst)[N], const char* fmt, va_list args)
{
    return vsnprintf(dst, N, fmt, args);
}
inline int sprintf_s(char* dst, size_t size, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int count = vsnprintf(dst, size, fmt, args);
    va_end(args);
    return count;
}
template <size_t N> int sprintf_s(char (&dst)[N], const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int count = vsnprintf(dst, N, fmt, args);
    va_end(args);
    return count;
}
#define fprintf_s fprintf

inline int strcpy_s(char* dst, size_t size, const char* src)
{
    snprintf(dst, size, "%s", src);
    return 0;
}
template <size_t N> int strcpy_s(char (&dst)[N], const char* src) { return strcpy_s(dst, N, src); }
inline int vswprintf_s(wchar_t* dst, size_t size, const wchar_t* fmt, va_list args)
{
    return vswprintf(dst, size, fmt, args);
}
inline int memcpy_s(void* dst, size_t size, const void* src, size_t count)
{
    if (count > size)
        return 34;  // ERANGE
    memcpy(dst, src, count);
    return 0;
}
inline int strncpy_s(char* dst, size_t size, const char* src, size_t count)
{
    snprintf(dst, size, "%.*s", (int)count, src);
    return 0;
}
template <size_t N> int strncpy_s(char (&dst)[N], const char* src, size_t count)
{
    return strncpy_s(dst, N, src, count);
}
inline int strcat_s(char* dst, size_t size, const char* src)
{
    size_t used = strlen(dst);
    return strcpy_s(dst + used, size - used, src);
}
template <size_t N> int strcat_s(char (&dst)[N], const char* src) { return strcat_s(dst, N, src); }

// aligned_alloc wants a size that is a multiple of the alignment.
inline void* _aligned_malloc(size_t size, size_t alignment)
{
    return aligned_alloc(alignment, (size + alignment - 1) & ~(alignment - 1));
}
inline void _aligned_free(void* block) { free(block); }

inline char* _ultoa(unsigned long value, char* dst, int radix)
{
    char* end = dst;
    do {
        *end++ = "0123456789abcdefghijklmnopqrstuvwxyz"[value % radix];
        value /= radix;
    } while (value);
    *end = 0;
    std::reverse(dst, end);
    return dst;
}
inline char* _itoa(int value, char* dst, int radix)
{
    if (value < 0 && radix == 10) {
        *dst = '-';
        _ultoa(0ul - (unsigned long)(long)value, dst + 1, radix);
        return dst;
    }
    return _ultoa((unsigned int)value, dst, radix);
}
inline int _itoa_s(int value, char* dst, size_t size, int radix)
{
    char text[34];
    return strcpy_s(dst, size, _itoa(value, text, radix));
}
template <size_t N> int _itoa_s(int value, char (&dst)[N], int radix)
{
    return _itoa_s(value, dst, N, radix);
}
inline int _wtoi(const wchar_t* s) { return (int)wcstol(s, nullptr, 10); }

inline char* _strupr(char* s)
{
    for (char* p = s; *p; ++p) *p = (char)toupper((unsigned char)*p);
    return s;
}
inline char* _strlwr(char* s)
{
    for (char* p = s; *p; ++p) *p = (char)tolower((unsigned char)*p);
    return s;
}
inline char* _strrev(char* s)
{
    std::reverse(s, s + strlen(s));
    return s;
}
inline char* _strnset(char* s, int c, size_t count)
{
    for (char* p = s; *p && count; ++p, --count) *p = (char)c;
    return s;
}
inline wchar_t* _wcsupr(wchar_t* s)
{
    for (wchar_t* p = s; *p; ++p) *p = towupper(*p);
    return s;
}
inline wchar_t* _wcslwr(wchar_t* s)
{
    for (wchar_t* p = s; *p; ++p) *p = towlower(*p);
    return s;
}
inline wchar_t* _wcsrev(wchar_t* s)
{
    std::reverse(s, s + wcslen(s));
    return s;
}
inline wchar_t* _wcsnset(wchar_t* s, wchar_t c, size_t count)
{
    for (wchar_t* p = s; *p && count; ++p, --count) *p = c;
    return s;
}

inline int wcscpy_s(wchar_t* dst, size_t size, const wchar_t* src)
{
    swprintf(dst, size, L"%ls", src);
    return 0;
}
template <size_t N> int wcscpy_s(wchar_t (&dst)[N], const wchar_t* src) { return wcscpy_s(dst, N, src); }

// Always from the heap, so _freea has nothing to tell apart.
#define _malloca malloc
#define _freea free
#define _strdup strdup
#define _stricmp strcasecmp
#define stricmp strcasecmp
#define _strnicmp strncasecmp
#define _stricoll strcasecmp
#define _wcsicmp wcscasecmp
#define _wcsnicmp wcsncasecmp
#define _wcsicoll wcscasecmp
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#define _vsnwprintf vswprintf
