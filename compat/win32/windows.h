// The parts of the Windows API the gameplay DLL uses, for WASM.
#pragma once
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned short USHORT;
typedef unsigned int DWORD;
typedef unsigned int UINT;
typedef int INT;
typedef int LONG;
typedef unsigned int ULONG;
typedef long long LONGLONG;
typedef long long LONG64;
typedef unsigned long long ULONGLONG;
typedef unsigned long long DWORD64;
typedef uintptr_t UINT_PTR;
typedef intptr_t LONG_PTR;
typedef uintptr_t DWORD_PTR;
typedef int8_t INT8;
typedef uint8_t UINT8;
typedef int16_t INT16;
typedef uint16_t UINT16;
typedef int32_t INT32;
typedef uint32_t UINT32;
typedef long long INT64;
typedef unsigned long long UINT64;
typedef char CHAR;
typedef char TCHAR;
typedef wchar_t WCHAR;
typedef float FLOAT;
typedef void* PVOID;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef char* LPTSTR;
typedef const char* LPCTSTR;
typedef wchar_t* LPWSTR;
typedef const wchar_t* LPCWSTR;
typedef DWORD* LPDWORD;
typedef void* HANDLE;
typedef void* HMODULE;
typedef void* HINSTANCE;
typedef void* HWND;
typedef int HRESULT;
typedef UINT_PTR WPARAM;
typedef LONG_PTR LPARAM;
typedef UINT MMRESULT;

struct GUID {
    uint32_t Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t Data4[8];
};
inline bool operator==(const GUID& a, const GUID& b) { return memcmp(&a, &b, sizeof(GUID)) == 0; }
inline bool operator!=(const GUID& a, const GUID& b) { return !(a == b); }
typedef GUID IID;
typedef const GUID& REFGUID;
typedef const GUID& REFIID;

struct POINT { LONG x, y; };
struct RECT { LONG left, top, right, bottom; };
union LARGE_INTEGER { LONGLONG QuadPart; };
struct FILETIME { DWORD dwLowDateTime, dwHighDateTime; };
struct SYSTEMTIME {
    WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
};
struct CRITICAL_SECTION { int unused; };

#define TRUE 1
#define FALSE 0
#define WINAPI
#define APIENTRY
#define CALLBACK
#define CONST const
#define S_OK 0
#define E_FAIL ((HRESULT)0x80004005)
#define MAX_PATH 260
#define CP_ACP 0
#define CP_UTF8 65001
#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1
#define DLL_THREAD_ATTACH 2
#define DLL_THREAD_DETACH 3
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define _T(text) text
#define TEXT(text) text
#define __forceinline inline __attribute__((always_inline))
#define __cdecl
#define __stdcall

#define ZeroMemory(p, size) memset((p), 0, (size))
#define CopyMemory(d, s, size) memcpy((d), (s), (size))

// One thread, so nothing to guard.
inline void InitializeCriticalSection(CRITICAL_SECTION*) {}
inline void DeleteCriticalSection(CRITICAL_SECTION*) {}
inline void EnterCriticalSection(CRITICAL_SECTION*) {}
inline void LeaveCriticalSection(CRITICAL_SECTION*) {}
template <class T> T InterlockedIncrement(volatile T* p) { return *p = *p + 1; }
template <class T> T InterlockedDecrement(volatile T* p) { return *p = *p - 1; }
template <class T> T InterlockedIncrement64(volatile T* p) { return *p = *p + 1; }
template <class T> T InterlockedDecrement64(volatile T* p) { return *p = *p - 1; }
template <class T, class U> T InterlockedExchangeAdd(volatile T* p, U add)
{
    T old = *p;
    *p = old + add;
    return old;
}
template <class T, class U, class V> T InterlockedCompareExchange(volatile T* p, U value, V expected)
{
    T old = *p;
    if (old == expected)
        *p = value;
    return old;
}

inline void OutputDebugStringA(const char*) {}
#define OutputDebugString OutputDebugStringA
inline void Sleep(DWORD ms) { usleep(ms * 1000); }
inline HANDLE GetCurrentThread() { return nullptr; }

inline BOOL QueryPerformanceFrequency(LARGE_INTEGER* out)
{
    out->QuadPart = 1000000000;
    return TRUE;
}
inline BOOL QueryPerformanceCounter(LARGE_INTEGER* out)
{
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    out->QuadPart = now.tv_sec * 1000000000LL + now.tv_nsec;
    return TRUE;
}
inline DWORD GetTickCount()
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (DWORD)(now.QuadPart / 1000000);
}

inline LONG CompareFileTime(const FILETIME* a, const FILETIME* b)
{
    if (a->dwHighDateTime != b->dwHighDateTime)
        return a->dwHighDateTime < b->dwHighDateTime ? -1 : 1;
    if (a->dwLowDateTime != b->dwLowDateTime)
        return a->dwLowDateTime < b->dwLowDateTime ? -1 : 1;
    return 0;
}

// UTF-8 only. Returns the characters written, or 0 if they don't fit.
inline int MultiByteToWideChar(UINT, DWORD, const char* text, int length, wchar_t* out, int size)
{
    if (length < 0)
        length = (int)strlen(text) + 1;
    int count = 0;
    for (int i = 0; i < length;) {
        unsigned char c = text[i++];
        uint32_t code = c;
        int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        if (more)
            code = c & (0x3f >> more);
        for (; more && i < length; --more)
            code = (code << 6) | (text[i++] & 0x3f);
        if (size != 0) {
            if (count >= size)
                return 0;
            out[count] = (wchar_t)code;
        }
        ++count;
    }
    return count;
}

// No Windows files on the web: every open fails as "not found".
#define GENERIC_READ 0x80000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define OPEN_EXISTING 3
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000
#define INVALID_FILE_SIZE ((DWORD)-1)
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define ERROR_FILE_NOT_FOUND 2
#define GetFileExInfoStandard 0
struct WIN32_FILE_ATTRIBUTE_DATA { DWORD dwFileAttributes; };
inline HANDLE CreateFileW(LPCWSTR, DWORD, DWORD, void*, DWORD, DWORD, HANDLE) { return INVALID_HANDLE_VALUE; }
inline DWORD GetFileSize(HANDLE, DWORD*) { return INVALID_FILE_SIZE; }
inline BOOL ReadFile(HANDLE, void*, DWORD, DWORD*, void*) { return FALSE; }
inline BOOL CloseHandle(HANDLE) { return TRUE; }
inline BOOL DeleteFileW(LPCWSTR) { return FALSE; }
inline DWORD GetFileAttributesExW(LPCWSTR, int, void*) { return INVALID_FILE_ATTRIBUTES; }
inline DWORD GetLastError() { return ERROR_FILE_NOT_FOUND; }

#define HeapCompatibilityInformation 0
inline HANDLE HeapCreate(DWORD, size_t, size_t) { return (HANDLE)1; }
inline BOOL HeapDestroy(HANDLE) { return TRUE; }
inline BOOL HeapSetInformation(HANDLE, int, void*, size_t) { return TRUE; }
inline void* HeapAlloc(HANDLE, DWORD, size_t size) { return malloc(size); }
inline BOOL HeapFree(HANDLE, DWORD, void* p)
{
    free(p);
    return TRUE;
}

#define MAXINT 0x7fffffff
#define UNREFERENCED_PARAMETER(p) (void)(p)
