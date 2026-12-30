#include "Engine/GameDatabases.h"
#include "XmlElement_10076390.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

class XmlReaderOwner_1000b170 {
public:
    bool Read(void* pSource);
};
struct Handle_1000a970;
class Cursor_1000a970 {
public:
    bool Step18(Handle_1000a970* out);
};
class Host_100084d0 {
public:
    bool CallSlot1(void* a, void* b);
};

namespace Engine {

// The engine checks the signature in <Key>; these are the packages that pass.
static const char* const g_officialPackages[] = {
    "293C1EE3117644F6AC1F59663826DE74", "B685D5DE7CCA4E7581B42F60754E6330", "ECF7C605BA114CAC8D80D71306AAC471",
    "B3030D39C0D84BC791B17AD1CAF585AB", "112C22B2530842B6B734171CCAB3037B", "BBB0D085A0B14475B0073E549CF3ADC3",
    "EA67AED558594875BF3A360FE9E55D1B", "7459BA32576444AE8E9501AD0E0EFD48", "3F49DF5468B644D1A930A168628FAA59",
    "46EAEFFC7B1D443DBFC8F825DFEFB094", "4255F5F7D3AB4E55ACEE4670082040ED", "0E3751A1F8404E1B9706519BF484E59D",
    "6DA0763641234018B6436575B4EC336B", "8871E74829A449108C578C99E32D0167", "CBE91AF606834326BC7758BB489E509F",
};

static std::string Lower(std::string text)
{
    for (char& c : text)
        c = (char)std::tolower((unsigned char)c);
    return text;
}

static std::string Upper(std::string text)
{
    for (char& c : text)
        c = (char)std::toupper((unsigned char)c);
    return text;
}

static bool EndsWith(const std::string& text, const char* end)
{
    const size_t length = std::strlen(end);
    return text.size() >= length && Lower(text.substr(text.size() - length)) == end;
}

static std::string FileName(const std::string& path)
{
    return path.substr(path.find_last_of("\\/") + 1);
}

static std::string Name(XmlElement_10076390& element)
{
    const char* text = nullptr;
    unsigned int length = 0;
    element.Name(&text, &length);
    return text ? std::string(text, length) : std::string();
}

static std::string Value(XmlElement_10076390& element)
{
    const char* text = nullptr;
    unsigned int length = 0;
    reinterpret_cast<Host_100084d0*>(&element)->CallSlot1(&text, &length);
    std::string value = text ? std::string(text, length) : std::string();
    const char* const spaces = " \t\r\n";
    value.erase(0, value.find_first_not_of(spaces));
    value.erase(value.find_last_not_of(spaces) + 1);
    return value;
}

struct Entry {
    std::string name;
    bool folder;
};

static std::vector<Entry> ReadFolder(const std::string& path)
{
    std::vector<Entry> entries;
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA((path + "\\*").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE)
        return entries;
    do {
        if (std::strcmp(found.cFileName, ".") != 0 && std::strcmp(found.cFileName, "..") != 0)
            entries.push_back({found.cFileName, (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0});
    } while (FindNextFileA(search, &found));
    FindClose(search);
    // NTFS keeps names in this order, and the engine takes them as they come.
    std::sort(entries.begin(), entries.end(),
        [](const Entry& a, const Entry& b) { return Upper(a.name) < Upper(b.name); });
    return entries;
}

GameFiles::GameFiles(const std::string& gameFolder, bool officialOnly)
    : m_folder(gameFolder)
{
    // Everything but the packages.
    for (const Entry& entry : ReadFolder(m_folder + "/Assets")) {
        if (entry.folder && Lower(entry.name) != "dlc")
            AddFiles(List("Assets\\" + entry.name), -1);
    }
    for (const Entry& entry : ReadFolder(m_folder + "/Assets/DLC")) {
        Package package;
        if (!entry.folder || !ReadPackage("Assets\\DLC\\" + entry.name, package) || (officialOnly && !package.official))
            continue;
        package.files = List(package.folder);
        AddFiles(package.files, package.priority);
        m_packages.push_back(package);
    }
}

void GameFiles::AddFiles(const std::vector<std::string>& files, int priority)
{
    for (const std::string& path : files) {
        // The engine leaves these folders out of its search.
        const std::string lower = Lower(path);
        if (lower.find("\\scenarios\\") != std::string::npos || lower.find("\\sounds\\speech\\") != std::string::npos)
            continue;
        const std::string name = FileName(lower);
        const auto old = m_byName.find(name);
        if (old == m_byName.end())
            m_byName[name] = {path, priority};
        else if (old->second.priority <= priority)
            old->second = {path, priority};
    }
}

bool GameFiles::ReadPackage(const std::string& folder, Package& package) const
{
    std::string manifest;
    for (const Entry& entry : ReadFolder(m_folder + "/" + folder)) {
        if (!entry.folder && EndsWith(entry.name, ".civ5pkg"))
            manifest = folder + "\\" + entry.name;
    }
    std::string text;
    if (manifest.empty() || !Read(manifest, text))
        return false;
    package.folder = folder;

    XmlDoc_1000afe0 document;
    if (!reinterpret_cast<XmlReaderOwner_1000b170*>(&document)->Read(&text[0]))
        return false;
    XmlElement_10076390 root;
    reinterpret_cast<Cursor_1000a970*>(&document)->Step18(reinterpret_cast<Handle_1000a970*>(&root));

    std::vector<XmlElement_10076390> gameplay;
    const auto readList = [&package](XmlElement_10076390& element, const std::string& name) {
        if (name == "GameData")
            package.gameData.push_back(Value(element));
        else if (name == "TextData")
            package.textData.push_back(Value(element));
    };
    XmlElement_10076390 element;
    if (!root.FirstChild(&element))
        return false;
    do {
        const std::string name = Name(element);
        readList(element, name);
        if (name == "GUID") {
            for (char c : Value(element)) {
                if (std::isxdigit((unsigned char)c))
                    package.id += (char)std::toupper((unsigned char)c);
            }
        } else if (name == "Name") {
            XmlElement_10076390 value;
            if (element.FirstChild(&value))
                package.name = Value(value);
        } else if (name == "Version") {
            package.version = std::atoi(Value(element).c_str());
        } else if (name == "Priority") {
            package.priority = std::atoi(Value(element).c_str());
        } else if (name == "Ownership") {
            // Free packages count as upgrades of the base game.
            package.upgrade |= Lower(Value(element)) == "free";
        } else if (name == "Upgrade") {
            package.upgrade |= std::atoi(Value(element).c_str()) > 0;
            // The tablet interface, which the desktop game doesn't turn on.
            package.active = false;
        } else if (name == "Gameplay") {
            gameplay.push_back(element);
        }
    } while (element.NextSibling(&element));
    for (XmlElement_10076390& part : gameplay) {
        if (part.FirstChild(&element)) {
            do {
                readList(element, Name(element));
            } while (element.NextSibling(&element));
        }
    }
    for (const char* id : g_officialPackages)
        package.official |= package.id == id;
    return true;
}

std::string GameFiles::Find(const std::string& name) const
{
    const auto found = m_byName.find(Lower(name));
    return found == m_byName.end() ? std::string() : found->second.path;
}

std::vector<std::string> GameFiles::List(const std::string& folder) const
{
    std::vector<std::string> files;
    const std::vector<Entry> entries = ReadFolder(m_folder + "/" + folder);
    for (const Entry& entry : entries) {
        if (!entry.folder && EndsWith(entry.name, ".xml"))
            files.push_back(folder + "\\" + entry.name);
    }
    for (const Entry& entry : entries) {
        if (entry.folder) {
            const std::vector<std::string> inside = List(folder + "\\" + entry.name);
            files.insert(files.end(), inside.begin(), inside.end());
        }
    }
    return files;
}

bool GameFiles::Read(const std::string& path, std::string& data) const
{
    HANDLE file = CreateFileW(FullPath(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    data.resize(GetFileSize(file, nullptr));
    DWORD read = 0;
    const bool ok = data.empty() || (ReadFile(file, &data[0], (DWORD)data.size(), &read, nullptr) && read == data.size());
    CloseHandle(file);
    return ok;
}

std::wstring GameFiles::FullPath(const std::string& path) const
{
    const std::string full = m_folder + "/" + path;
    std::wstring wide(full.size() + 1, L'\0');
    wide.resize(MultiByteToWideChar(CP_ACP, 0, full.c_str(), (int)full.size(), &wide[0], (int)wide.size()));
    return wide;
}

std::vector<std::string> Package::FilesNamed(const std::string& name) const
{
    std::vector<std::string> named;
    for (const std::string& path : files) {
        if (Lower(FileName(path)) == Lower(name))
            named.push_back(path);
    }
    return named;
}

long long GameFiles::WriteTimeOf(const std::string& fullPath)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(fullPath.c_str(), GetFileExInfoStandard, &data))
        return 0;
    return ((long long)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
}

namespace {

class Logger : public Database::IDatabaseLogger {
public:
    explicit Logger(LogFunction log) : m_log(log) {}
    virtual void LogMessage(const char* message, int level) { m_log(message ? message : "", level); }

private:
    LogFunction m_log;
};

}

Database::IDatabaseLogger* NewLogger(LogFunction log)
{
    return new Logger(log);
}

bool StoreFileTime(Database::Results& insert, const std::string& path, long long time)
{
    return insert.Bind(1, path.c_str(), true) && insert.Bind(2, (__int64)time) && insert.Execute() && insert.Reset();
}

}
