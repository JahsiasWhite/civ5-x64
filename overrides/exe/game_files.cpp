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

// MD5, the decomp's.
struct MD5Context_00485820 {
    void Init();
};
class Md5_004859c0 {
public:
    void Update(const void* pvData, unsigned int uiSize);
    void Finish();

    unsigned int m_auiState[4];
    unsigned int m_auiBitCount[2];
    unsigned char m_aucBuffer[64];
    unsigned char m_aucDigest[16];
};
unsigned char g_aucPadding_00b41b30[64] = {0x80};
// Read from the game when this is built.
extern const unsigned char g_akKey_00625440[16];

namespace Engine {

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

// 006212b0, 00621370, 00621420
static bool ReadHex(const std::string& text, size_t& at, int digits, unsigned int& number)
{
    at = std::min(text.find_first_not_of("{- ", at), text.size());
    number = 0;
    if (at == text.size())
        return false;
    for (; digits != 0 && at < text.size(); --digits, ++at) {
        const char digit[] = {text[at], 0};
        if (!std::isxdigit((unsigned char)digit[0]))
            return false;
        number = number * 16 + std::strtoul(digit, nullptr, 16);
    }
    return true;
}

// 00621550, with the bytes in the order they have in memory
static bool ReadGuid(const std::string& text, std::string& bytes)
{
    size_t at = 0;
    unsigned int number;
    for (int size : {4, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1}) {
        if (!ReadHex(text, at, size * 2, number))
            return false;
        for (int i = 0; i < size; ++i)
            bytes += (char)(number >> (8 * i));
    }
    return true;
}

// 006230b0
static bool ReadHexBytes(const std::string& text, std::string& bytes)
{
    for (size_t i = 0; i < text.size(); i += 2) {
        std::string pair = text.substr(i, 2);
        if (!std::all_of(pair.begin(), pair.end(), [](unsigned char c) { return std::isxdigit(c); }))
            return false;
        pair.resize(2, '0');
        bytes += (char)std::strtoul(pair.c_str(), nullptr, 16);
    }
    return true;
}

static bool FindChild(XmlElement_10076390 parent, const std::string& name, XmlElement_10076390& child)
{
    if (!parent.FirstChild(&child))
        return false;
    do {
        if (Name(child) == name)
            return true;
    } while (child.NextSibling(&child));
    return false;
}

static bool FindNext(XmlElement_10076390& element, const std::string& name)
{
    while (element.NextSibling(&element)) {
        if (Name(element) == name)
            return true;
    }
    return false;
}

struct SignedTag {
    enum Kind { Text, Hex, File, Guid };
    std::string name;
    Kind kind;
    bool needed;
};

// 00623370: what the key covers, in the order of the tags
static bool SignedBytes(const XmlElement_10076390& root, const std::vector<SignedTag>& tags, std::string& bytes)
{
    bool good = true;
    for (const SignedTag& tag : tags) {
        bool found = false;
        XmlElement_10076390 element;
        if (!tag.name.empty() && FindChild(root, tag.name, element)) {
            do {
                const std::string text = Value(element);
                if (tag.kind == SignedTag::Text) {
                    bytes += text;
                    good = true;
                } else if (tag.kind == SignedTag::Hex) {
                    good = ReadHexBytes(text, bytes);
                } else if (tag.kind == SignedTag::File) {
                    std::string checksum;
                    element.GetAttribute(checksum, "Checksum", 8);
                    bytes += Upper(text) + Upper(checksum);
                    good = true;
                } else {
                    good = ReadGuid(text, bytes);
                }
                found |= good;
            } while (FindNext(element, tag.name) && good);
        }
        if (tag.needed && !found)
            return false;
    }
    return good;
}

// 00623630: whether the package is one of the game's own
static bool KeyFits(const std::string& key, const std::string& bytes)
{
    std::string mixed;
    const size_t count = std::max(bytes.size() * 2, bytes.size() + 16);
    size_t used = 0;
    for (size_t i = 0, next = 0; i < count; ++i) {
        if (used < bytes.size() && i % 2 == 0)
            mixed += bytes[used++];
        else
            mixed += (char)g_akKey_00625440[next++ % 16];
    }
    Md5_004859c0 sum;
    reinterpret_cast<MD5Context_00485820*>(&sum)->Init();
    sum.Update(mixed.data(), (unsigned int)mixed.size());
    sum.Finish();
    return key.size() == 16 && std::memcmp(sum.m_aucDigest, key.data(), 16) == 0;
}

// The end of 00625440
static bool IsOfficial(const XmlElement_10076390& root)
{
    std::vector<SignedTag> tags = {
        {"GUID", SignedTag::Guid, true}, {"SteamApp", SignedTag::Text, true}, {"Version", SignedTag::Text, true}};
    XmlElement_10076390 list, tag;
    if (FindChild(root, "PTags", list) && FindChild(list, "Tag", tag)) {
        do {
            const std::string name = Value(tag);
            if (std::any_of(tags.begin(), tags.end(), [&](const SignedTag& t) { return Lower(t.name) == Lower(name); }))
                continue;
            std::string type;
            tag.GetAttribute(type, "Type", 4);
            type = Lower(type);
            tags.push_back({name, type == "text" ? SignedTag::Text : type == "hex" ? SignedTag::Hex
                    : type == "guid" ? SignedTag::Guid : SignedTag::File, false});
        } while (FindNext(tag, "Tag"));
    }
    XmlElement_10076390 element;
    std::string bytes, key;
    return FindChild(root, "Key", element) && SignedBytes(root, tags, bytes) && ReadHexBytes(Value(element), key)
        && KeyFits(key, bytes);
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

    if (Lower(Name(root)) != "civ5package")
        return false;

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
            std::string bytes;
            if (!ReadGuid(Value(element), bytes))
                return false;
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
    package.official = IsOfficial(root);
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
