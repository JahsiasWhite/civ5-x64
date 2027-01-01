// The parts of the Windows API the gameplay DLL uses, for WASM.
#pragma once
#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <vector>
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
union LARGE_INTEGER {
    struct { DWORD LowPart; LONG HighPart; };
    LONGLONG QuadPart;
};
union ULARGE_INTEGER {
    struct { DWORD LowPart; DWORD HighPart; };
    ULONGLONG QuadPart;
};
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
inline BOOL TryEnterCriticalSection(CRITICAL_SECTION*) { return 1; }
inline DWORD GetCurrentThreadId() { return 1; }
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

// To UTF-8 only. Returns the bytes written, or 0 if they don't fit.
inline int WideCharToMultiByte(UINT, DWORD, const wchar_t* text, int length, char* out, int size, const char*, BOOL*)
{
    if (length < 0)
        length = (int)wcslen(text) + 1;
    int count = 0;
    for (int i = 0; i < length; ++i) {
        const uint32_t code = text[i];
        const int more = code < 0x80 ? 0 : code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
        if (size != 0) {
            if (count + more >= size)
                return 0;
            out[count] = (char)(more ? (0xff00 >> (more + 1)) | (code >> (6 * more)) : code);
            for (int part = 1; part <= more; ++part)
                out[count + part] = (char)(0x80 | ((code >> (6 * (more - part))) & 0x3f));
        }
        count += more + 1;
    }
    return count;
}

// Files can be opened to read, or to write from scratch.
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define FILE_FLAG_RANDOM_ACCESS 0x10000000
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000
#define INVALID_FILE_SIZE ((DWORD)-1)
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define ERROR_FILE_NOT_FOUND 2
#define GetFileExInfoStandard 0
#define FILE_ATTRIBUTE_HIDDEN 2
#define FILE_ATTRIBUTE_SYSTEM 4
#define FILE_ATTRIBUTE_DIRECTORY 16
#define FILE_ATTRIBUTE_NORMAL 128
struct WIN32_FILE_ATTRIBUTE_DATA {
    DWORD dwFileAttributes;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh, nFileSizeLow;
};
struct WIN32_FIND_DATAA {
    DWORD dwFileAttributes;
    char cFileName[MAX_PATH];
};
// WASI paths only have forward slashes.
inline char* WasiPath(char (&out)[4 * MAX_PATH], const char* path)
{
    snprintf(out, sizeof(out), "%s", path);
    for (char* c = out; *c; ++c)
        *c = *c == '\\' ? '/' : *c;
    return out;
}
inline bool WasiPath(char (&out)[4 * MAX_PATH], const wchar_t* path)
{
    char name[4 * MAX_PATH];
    if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, name, sizeof(name), nullptr, nullptr))
        return false;
    WasiPath(out, name);
    return true;
}
inline HANDLE CreateFileW(LPCWSTR path, DWORD access, DWORD, void*, DWORD creation, DWORD, HANDLE)
{
    const bool read = access == GENERIC_READ && creation == OPEN_EXISTING;
    char name[4 * MAX_PATH];
    if ((!read && creation != CREATE_ALWAYS) || !WasiPath(name, path))
        return INVALID_HANDLE_VALUE;
    FILE* file = fopen(name, read ? "rb" : "wb");
    return file ? (HANDLE)file : INVALID_HANDLE_VALUE;
}
inline BOOL GetFileSizeEx(HANDLE file, LARGE_INTEGER* size)
{
    const long at = ftell((FILE*)file);
    if (fseek((FILE*)file, 0, SEEK_END) != 0)
        return FALSE;
    size->QuadPart = ftell((FILE*)file);
    return fseek((FILE*)file, at, SEEK_SET) == 0;
}
inline DWORD GetFileSize(HANDLE file, DWORD*)
{
    LARGE_INTEGER size;
    return GetFileSizeEx(file, &size) ? size.LowPart : INVALID_FILE_SIZE;
}
inline BOOL ReadFile(HANDLE file, void* out, DWORD size, DWORD* read, void*)
{
    *read = (DWORD)fread(out, 1, size, (FILE*)file);
    return !ferror((FILE*)file);
}
inline BOOL CloseHandle(HANDLE file) { return fclose((FILE*)file) == 0; }
inline BOOL WriteFile(HANDLE file, const void* data, DWORD size, DWORD* written, void*)
{
    *written = (DWORD)fwrite(data, 1, size, (FILE*)file);
    return *written == size;
}
inline DWORD SetFilePointer(HANDLE file, LONG offset, LONG*, DWORD origin)
{
    return fseek((FILE*)file, offset, (int)origin) == 0 ? (DWORD)ftell((FILE*)file) : INVALID_SET_FILE_POINTER;
}
inline BOOL SetEndOfFile(HANDLE) { return FALSE; }
inline BOOL DeleteFileW(LPCWSTR path)
{
    char name[4 * MAX_PATH];
    return WasiPath(name, path) && unlink(name) == 0;
}
inline DWORD GetFileAttributesW(LPCWSTR path)
{
    char name[4 * MAX_PATH];
    struct stat info;
    if (!WasiPath(name, path) || stat(name, &info) != 0)
        return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(info.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
inline BOOL CreateDirectoryW(LPCWSTR path, void*)
{
    char name[4 * MAX_PATH];
    return WasiPath(name, path) && mkdir(name, 0777) == 0;
}
// 100 ns steps since 1601.
inline FILETIME WriteTimeOf(const struct stat& info)
{
    const ULONGLONG time = info.st_mtim.tv_sec ? info.st_mtim.tv_sec * 10000000ull + info.st_mtim.tv_nsec / 100 + 116444736000000000ull : 0;
    return {(DWORD)time, (DWORD)(time >> 32)};
}
inline BOOL GetFileTime(HANDLE file, FILETIME*, FILETIME*, FILETIME* written)
{
    struct stat info;
    if (!file || fstat(fileno((FILE*)file), &info) != 0)
        return FALSE;
    *written = WriteTimeOf(info);
    return TRUE;
}
inline BOOL MoveFileW(LPCWSTR from, LPCWSTR to)
{
    char oldName[4 * MAX_PATH], newName[4 * MAX_PATH];
    struct stat info;
    return WasiPath(oldName, from) && WasiPath(newName, to) && stat(newName, &info) != 0 && rename(oldName, newName) == 0;
}
inline BOOL GetFileAttributesExA(LPCSTR path, int, void* out)
{
    char name[4 * MAX_PATH];
    struct stat info;
    if (stat(WasiPath(name, path), &info) != 0)
        return FALSE;
    WIN32_FILE_ATTRIBUTE_DATA* data = (WIN32_FILE_ATTRIBUTE_DATA*)out;
    data->dwFileAttributes = S_ISDIR(info.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    data->ftLastWriteTime = WriteTimeOf(info);
    data->nFileSizeHigh = (DWORD)((ULONGLONG)info.st_size >> 32);
    data->nFileSizeLow = (DWORD)info.st_size;
    return TRUE;
}
inline BOOL GetFileAttributesExW(LPCWSTR path, int level, void* out)
{
    char name[4 * MAX_PATH];
    return WasiPath(name, path) && GetFileAttributesExA(name, level, out);
}
// Names come in NTFS's order. Patterns know * and ?, and *.* is every file.
struct WasiSearch {
    std::vector<WIN32_FIND_DATAA> files;
    size_t next;
};
inline bool WasiMatches(const char* name, const char* pattern)
{
    if (*pattern == '*')
        return WasiMatches(name, pattern + 1) || (*name && WasiMatches(name + 1, pattern));
    if (!*name || !*pattern)
        return *name == *pattern;
    return (*pattern == '?' || toupper((unsigned char)*pattern) == toupper((unsigned char)*name)) && WasiMatches(name + 1, pattern + 1);
}
inline BOOL FindNextFileA(HANDLE search, WIN32_FIND_DATAA* out)
{
    WasiSearch* found = (WasiSearch*)search;
    if (found->next == found->files.size())
        return FALSE;
    *out = found->files[found->next++];
    return TRUE;
}
inline BOOL FindClose(HANDLE search)
{
    delete (WasiSearch*)search;
    return TRUE;
}
inline HANDLE FindFirstFileA(LPCSTR path, WIN32_FIND_DATAA* out)
{
    char folder[4 * MAX_PATH];
    char* slash = strrchr(WasiPath(folder, path), '/');
    const char* pattern = slash ? slash + 1 : folder;
    if (strcmp(pattern, "*.*") == 0)
        pattern = "*";
    if (slash)
        *slash = 0;
    DIR* entries = opendir(slash ? folder : ".");
    if (!entries)
        return INVALID_HANDLE_VALUE;
    WasiSearch* search = new WasiSearch();
    while (const dirent* entry = readdir(entries)) {
        if (!WasiMatches(entry->d_name, pattern))
            continue;
        WIN32_FIND_DATAA file;
        file.dwFileAttributes = entry->d_type == DT_DIR ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
        snprintf(file.cFileName, sizeof(file.cFileName), "%s", entry->d_name);
        search->files.push_back(file);
    }
    closedir(entries);
    std::sort(search->files.begin(), search->files.end(), [](const WIN32_FIND_DATAA& a, const WIN32_FIND_DATAA& b) {
        for (size_t i = 0;; ++i) {
            const int x = toupper((unsigned char)a.cFileName[i]), y = toupper((unsigned char)b.cFileName[i]);
            if (x != y || !x)
                return x < y;
        }
    });
    if (FindNextFileA((HANDLE)search, out))
        return (HANDLE)search;
    delete search;
    return INVALID_HANDLE_VALUE;
}
struct WIN32_FIND_DATAW {
    DWORD dwFileAttributes;
    wchar_t cFileName[MAX_PATH];
};
inline void WasiWiden(const WIN32_FIND_DATAA& file, WIN32_FIND_DATAW* out)
{
    out->dwFileAttributes = file.dwFileAttributes;
    MultiByteToWideChar(CP_UTF8, 0, file.cFileName, -1, out->cFileName, MAX_PATH);
}
inline BOOL FindNextFileW(HANDLE search, WIN32_FIND_DATAW* out)
{
    WIN32_FIND_DATAA file;
    if (!FindNextFileA(search, &file))
        return FALSE;
    WasiWiden(file, out);
    return TRUE;
}
inline HANDLE FindFirstFileW(LPCWSTR path, WIN32_FIND_DATAW* out)
{
    char name[4 * MAX_PATH];
    WIN32_FIND_DATAA file;
    const HANDLE search = WasiPath(name, path) ? FindFirstFileA(name, &file) : INVALID_HANDLE_VALUE;
    if (search != INVALID_HANDLE_VALUE)
        WasiWiden(file, out);
    return search;
}
inline DWORD GetLastError() { return ERROR_FILE_NOT_FOUND; }

// Dates and times go by the Windows user's settings, which the web doesn't have: no text.
#define LOCALE_USER_DEFAULT 0x0400
#define TIME_NOSECONDS 2
inline void GetSystemTime(SYSTEMTIME* time)
{
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    struct tm utc;
    gmtime_r(&now.tv_sec, &utc);
    time->wYear = static_cast<WORD>(utc.tm_year + 1900);
    time->wMonth = static_cast<WORD>(utc.tm_mon + 1);
    time->wDayOfWeek = static_cast<WORD>(utc.tm_wday);
    time->wDay = static_cast<WORD>(utc.tm_mday);
    time->wHour = static_cast<WORD>(utc.tm_hour);
    time->wMinute = static_cast<WORD>(utc.tm_min);
    time->wSecond = static_cast<WORD>(utc.tm_sec);
    time->wMilliseconds = static_cast<WORD>(now.tv_nsec / 1000000);
}
inline BOOL SystemTimeToFileTime(const SYSTEMTIME* time, FILETIME* file)
{
    struct tm utc = {};
    utc.tm_year = time->wYear - 1900;
    utc.tm_mon = time->wMonth - 1;
    utc.tm_mday = time->wDay;
    utc.tm_hour = time->wHour;
    utc.tm_min = time->wMinute;
    utc.tm_sec = time->wSecond;
    // 100 ns steps since 1601
    const unsigned long long ticks = (timegm(&utc) + 11644473600ull) * 10000000ull + time->wMilliseconds * 10000ull;
    file->dwLowDateTime = static_cast<DWORD>(ticks);
    file->dwHighDateTime = static_cast<DWORD>(ticks >> 32);
    return TRUE;
}
inline BOOL FileTimeToSystemTime(const FILETIME* file, SYSTEMTIME* time)
{
    const ULONGLONG ticks = (ULONGLONG)file->dwHighDateTime << 32 | file->dwLowDateTime;
    const time_t seconds = (time_t)(ticks / 10000000) - 11644473600LL;
    tm parts;
    if (!gmtime_r(&seconds, &parts))
        return FALSE;
    time->wYear = (WORD)(parts.tm_year + 1900);
    time->wMonth = (WORD)(parts.tm_mon + 1);
    time->wDayOfWeek = (WORD)parts.tm_wday;
    time->wDay = (WORD)parts.tm_mday;
    time->wHour = (WORD)parts.tm_hour;
    time->wMinute = (WORD)parts.tm_min;
    time->wSecond = (WORD)parts.tm_sec;
    time->wMilliseconds = (WORD)(ticks / 10000 % 1000);
    return TRUE;
}
inline BOOL SystemTimeToTzSpecificLocalTime(const void*, SYSTEMTIME*, SYSTEMTIME*) { return FALSE; }
inline int GetDateFormatW(DWORD, DWORD, const SYSTEMTIME*, LPCWSTR, LPWSTR, int) { return 0; }
inline int GetTimeFormatW(DWORD, DWORD, const SYSTEMTIME*, LPCWSTR, LPWSTR, int) { return 0; }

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
