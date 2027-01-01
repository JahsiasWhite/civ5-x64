// The path functions that the port uses.
#pragma once
#include <string>
#include <vector>
#include <windows.h>

// Takes out the spaces before and after.
inline void PathRemoveBlanksW(LPWSTR path)
{
    std::wstring text = path;
    text.erase(0, std::min(text.find_first_not_of(L' '), text.size()));
    text.erase(text.find_last_not_of(L' ') + 1);
    wcscpy(path, text.c_str());
}
// Takes out "." and "..". Only backslashes separate folders.
inline BOOL PathCanonicalizeW(LPWSTR out, LPCWSTR path)
{
    const std::wstring text = path;
    size_t start = text.size() > 2 && text[1] == L':' && text[2] == L'\\' ? 2 : 0;
    if (start < text.size() && text[start] == L'\\')
        ++start;
    if (start == 1 && text.size() > 1 && text[1] == L'\\')
        start = 2;
    std::vector<std::wstring> parts;
    bool rooted = false;  // ".." from the first folder leaves a backslash
    for (size_t at = start; at <= text.size();) {
        const size_t end = std::min(text.find(L'\\', at), text.size());
        const std::wstring part = text.substr(at, end - at);
        if (part == L"..") {
            if (!parts.empty()) {
                parts.pop_back();
                rooted = rooted || parts.empty();
            }
            if (end == text.size() && !parts.empty())
                break;
        } else if (part != L".") {
            parts.push_back(part);
        }
        at = end + 1;
    }
    std::wstring result = text.substr(0, start);
    if (rooted && start == 0)
        result = L"\\";
    for (size_t i = 0; i < parts.size(); ++i)
        result += (i ? L"\\" : L"") + parts[i];
    while (!result.empty() && result.back() == L'.')
        result.pop_back();
    if (result.empty() || (result.size() == 2 && result[1] == L':'))
        result += L'\\';
    if (result.size() >= MAX_PATH)
        return FALSE;
    wcscpy(out, result.c_str());
    return TRUE;
}
// A name that starts with a backslash needs a folder with a root.
inline LPWSTR PathCombineW(LPWSTR out, LPCWSTR folder, LPCWSTR name)
{
    std::wstring path = folder ? folder : L"";
    const std::wstring file = name ? name : L"";
    const bool drive = path.size() > 1 && path[1] == L':';
    *out = 0;
    if (path.empty() || file.compare(0, 2, L"\\\\") == 0 || (file.size() > 1 && file[1] == L':')) {
        path = file;
    } else if (file[0] == L'\\') {
        if (!drive && path[0] != L'\\')
            return nullptr;
        path = (drive ? path.substr(0, 2) : L"") + file;
    } else if (!file.empty()) {
        path += path.back() == L'\\' ? file : L"\\" + file;
    }
    return PathCanonicalizeW(out, path.c_str()) ? out : nullptr;
}
inline BOOL PathAppendW(LPWSTR path, LPCWSTR more)
{
    if (more[0] == L'\\' && more[1] != L'\\')
        ++more;
    const std::wstring folder = path;
    return PathCombineW(path, folder.c_str(), more) != nullptr;
}
