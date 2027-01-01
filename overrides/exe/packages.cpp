// Packages: reading manifests, and what they add to the engine's list of files. Addresses are the DirectX 11 exe's.
#include "Engine/Packages.h"
#include "Database/Connection.h"
#include "Database/Results.h"
#include "XmlElement_10076390.h"
#include "XmlParser_1000b080.h"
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

// 0045eee0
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

// 00623ca0
static Attributes GetAttributes(const XmlElement_10076390& element)
{
    Attributes attributes;
    const XmlAttribute_1000b080* attribute = static_cast<const XmlNode_1000b080*>(element.m_node)->m_firstAttribute;
    for (; attribute; attribute = attribute->m_next)
        attributes.push_back({std::string(attribute->m_name, attribute->m_nameSize), std::string(attribute->m_value, attribute->m_valueSize)});
    return attributes;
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
static bool IsOfficial_00625440(const XmlElement_10076390& root)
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

struct Manifest {
    std::string text;
    XmlDoc_1000afe0 document;
    XmlElement_10076390 root;
};

static std::vector<Package> s_packages;
static std::vector<std::string> s_active;
static FileList* s_speech;
static std::string s_spokenLanguage;
static FileList* s_modFiles;

static bool Same(const std::string& a, const std::string& b) { return Lower(a) == Lower(b); }

static std::string Backslashes(std::string text)
{
    std::replace(text.begin(), text.end(), '/', '\\');
    return text;
}

// 0045f130
static std::string FileTitle(const std::string& path)
{
    const std::string name = FileName(path);
    return name.substr(0, name.rfind('.'));
}

// 004637e0
std::vector<std::string> ListFolder(const std::string& folder, const char* pattern, bool folders)
{
    std::vector<std::string> files;
    WIN32_FIND_DATAA found;
    const auto isFolder = [&found] {
        return (found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) == FILE_ATTRIBUTE_DIRECTORY
            && std::string(found.cFileName) != "." && std::string(found.cFileName) != "..";
    };
    HANDLE search = folders ? FindFirstFileA((folder + "\\" + pattern).c_str(), &found) : INVALID_HANDLE_VALUE;
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (isFolder())
                files.push_back(folder + "\\" + found.cFileName + "\\");
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    search = FindFirstFileA((folder + "\\" + pattern).c_str(), &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (!(found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)))
                files.push_back(folder + "\\" + found.cFileName);
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    search = FindFirstFileA((folder + "\\*.*").c_str(), &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (!isFolder())
                continue;
            const std::vector<std::string> inside = ListFolder(folder + "\\" + found.cFileName, pattern, folders);
            files.insert(files.end(), inside.begin(), inside.end());
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    return files;
}

// 006211a0
void FileSet::SwitchOn(bool on)
{
    if (m_list)
        m_list->SwitchOn(on);
}

// 00621160. The engine has room for a second list here, which nothing fills.
FileList& FileSet::Get()
{
    if (!m_list)
        m_list = CreateFileList();
    return *m_list;
}

// f_006223c0
void FileSet::AddPacks(const std::vector<std::string>& packs)
{
    if (m_list)
        return;
    FileList& list = Get();
    for (const std::string& pack : packs) {
        const std::string title = FileTitle(pack);
        if (list.OpenArchive(("Resource\\DX9\\" + title + ".fpk").c_str(), PRIORITY_OVER_ARCHIVED) == 0)
            list.OpenArchive(("Resource\\Common\\" + title + ".fpk").c_str(), PRIORITY_OVER_ARCHIVED);
    }
    if (HasLowLeaderTextures()) {
        for (const std::string& pack : packs)
            list.OpenArchive(("Resource\\DX9_LOW\\" + FileTitle(pack) + "DX9Low.fpk").c_str(), PRIORITY_OVER_ARCHIVED);
    }
}

// 006227a0
void FileSet::PreferPacks(const std::vector<std::string>& packs, bool preferred)
{
    for (const std::string& pack : packs) {
        if (!m_list)
            return;
        // The low textures only follow if the archive itself is open.
        if (m_list->PreferArchive(pack.c_str(), preferred))
            m_list->PreferArchive(("Resource\\DX9_LOW\\" + FileTitle(pack) + "DX9Low.fpk").c_str(), preferred);
    }
}

// 006211d0
void FileSet::Rank(unsigned int kinds, int rank)
{
    if (m_list)
        RankFileList(m_list, kinds, static_cast<unsigned int>(rank * 2));
}

// 00621e80, for a player whose language is English
static std::string EnglishText(const XmlElement_10076390& root, const char* tag)
{
    XmlElement_10076390 element, value;
    if (!FindChild(root, tag, element))
        return std::string();
    std::string text;
    bool found = false;
    if (FindChild(element, "Value", value)) {
        do {
            std::string language;
            value.GetAttribute(language, "language", 8);
            if (Same(language, "en_US") || (!found && Same(language, "english"))) {
                text = Value(value);
                found = true;
            }
        } while (FindNext(value, "Value"));
    }
    return found ? text : Value(element);
}

// 00621c70, 00625440
bool Package::Load(const std::string& file)
{
    path = file;
    m_manifest = std::make_shared<Manifest>();
    std::string& text = m_manifest->text;
    if (!ReadGameFile(path.c_str(), text) || text.empty()
        || !reinterpret_cast<XmlReaderOwner_1000b170*>(&m_manifest->document)->Read(&text[0]))
        return false;
    XmlElement_10076390& root = m_manifest->root;
    reinterpret_cast<Cursor_1000a970*>(&m_manifest->document)->Step18(reinterpret_cast<Handle_1000a970*>(&root));
    if (!Same(Name(root), "Civ5Package"))
        return false;
    XmlElement_10076390 element;
    if (FindChild(root, "GUID", element)) {
        std::string bytes;
        if (!ReadGuid(Value(element), bytes))
            return false;
        for (char c : Value(element)) {
            if (std::isxdigit((unsigned char)c))
                id += (char)std::toupper((unsigned char)c);
        }
    }
    if (FindChild(root, "Version", element))
        version = std::atoi(Value(element).c_str());
    if (FindChild(root, "Priority", element))
        priority = std::atoi(Value(element).c_str());
    if (FindChild(root, "Ownership", element) && Same(Value(element), "free"))
        flags |= PACKAGE_FREE;
    if (FindChild(root, "Upgrade", element) && std::atoi(Value(element).c_str()) > 0)
        flags |= PACKAGE_UPGRADE;
    if (IsOfficial_00625440(root))
        flags |= PACKAGE_OFFICIAL;
    name = EnglishText(root, "Name");
    return true;
}

// 00621d80
std::string Package::PathBeside(const char* file) const
{
    const std::string folder = path.substr(0, path.find_last_of("\\/") + 1);
    return file ? folder + file : folder.substr(0, folder.size() - 1);
}

// 00624120
int Package::AddFile(const std::string& file, std::vector<std::string>* files, unsigned int kind, int set)
{
    if (file.empty())
        return 0;
    if (kind & FILES_IN_FOLDER) {
        if (!m_folderFiles)
            m_folderFiles = std::make_shared<std::vector<std::string>>(ListFolder(PathBeside(nullptr), "*.*"));
        int count = 0;
        for (const std::string& found : *m_folderFiles) {
            if (!MatchesPatterns(FileName(found).c_str(), file))
                continue;
            if (files)
                files->push_back(found);
            ++count;
        }
        return count;
    }
    if (files) {
        const FileEntry* entry = nullptr;
        if (kind & FILES_IN_SET) {
            // Without a set, the engine looks in the wrong place. It never asks for that.
            if (set != SET_ANY && m_sets[set].IsOn())
                entry = m_sets[set].Get().Find(file.c_str());
        } else {
            Archive* archive;
            entry = FindFileEntry(file.c_str(), &archive);
        }
        if (!entry)
            files->push_back(Backslashes(PathBeside(file.c_str())));
        else
            files->push_back(Backslashes(entry->m_uiOffset == 0 ? Narrow(GetEntryPath(*entry).c_str()) : file));
    }
    return 1;
}

static const char* const s_setNames[SET_COUNT] = {"Common", "Gameplay", "UISkin"};

// 006245a0: the files that the elements at a path like "Skin/Directory" name
template <class Function> static int ForEachFile(XmlElement_10076390 element, const std::string& tag, Function add)
{
    std::string part;
    for (size_t start = 0;;) {
        const size_t end = tag.find('/', start);
        part = tag.substr(start, end == std::string::npos ? end : end - start);
        if (!FindChild(element, part, element))
            return 0;
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    int count = 0;
    do {
        XmlElement_10076390 child;
        if (!element.FirstChild(&child)) {
            count += add(Value(element));
        } else if (FindChild(element, "File", child)) {
            do {
                count += add(Value(child));
            } while (FindNext(child, "File"));
        }
    } while (FindNext(element, part));
    return count;
}

// 00624860
int Package::GetFiles(const char* tag, std::vector<std::string>* files, unsigned int kind, int set, int place, Attributes* attributes)
{
    if (!tag || !(flags & (PACKAGE_OFFICIAL | PACKAGE_ENABLED)) || (flags & PACKAGE_BROKEN))
        return 0;
    const unsigned int needed = kind & ~(FILES_IN_FOLDER | FILES_IN_SET);
    if (needed && !(needed & flags))
        return 0;
    const auto add = [&](const std::string& file) { return AddFile(file, files, kind, set); };
    XmlElement_10076390& root = m_manifest->root;
    XmlElement_10076390 part;
    if (set == SET_ANY) {
        int count = ForEachFile(root, tag, add);
        for (int other : {SET_GAMEPLAY, SET_SKIN, SET_COMMON}) {
            if (IsOn(other) && FindChild(root, s_setNames[other], part))
                count += ForEachFile(part, tag, add);
        }
        return count;
    }
    if (!IsOn(set))
        return 0;
    int count = 0;
    bool found = FindChild(root, s_setNames[set], part);
    for (; found && place > 0; --place)
        found = FindNext(part, s_setNames[set]);
    if (found) {
        if (attributes)
            *attributes = GetAttributes(part);
        count = ForEachFile(part, tag, add);
    }
    if (set == SET_COMMON)
        count += ForEachFile(root, tag, add);
    return count;
}

// 006216e0
unsigned int Package::Count(int set, bool evenIfOff) const
{
    if (!(flags & (PACKAGE_OFFICIAL | PACKAGE_ENABLED)) || (flags & PACKAGE_BROKEN) || (!IsOn(set) && !evenIfOff))
        return 0;
    XmlElement_10076390 part;
    unsigned int count = 0;
    if (FindChild(m_manifest->root, s_setNames[set], part)) {
        do {
            ++count;
        } while (FindNext(part, s_setNames[set]));
    }
    return count == 0 && set == SET_GAMEPLAY && FindChild(m_manifest->root, "GameData", part) ? 1 : count;
}

// 00622090
static bool FilesExist(const std::vector<std::string>& files)
{
    for (const std::string& file : files) {
        if (GameFileExists(file.c_str()))
            continue;
        const std::string name = FileName(file);
        if (name.rfind('.') == std::string::npos || !Same(name.substr(name.rfind('.')), ".fpk"))
            return false;
        if (!GameFileExists(("Resource\\DX9\\" + FileTitle(file) + ".fpk").c_str())
            && !GameFileExists(("Resource\\Common\\" + FileTitle(file) + ".fpk").c_str()))
            return false;
    }
    return true;
}

// 00625ab0
bool Package::CheckFiles()
{
    std::vector<std::string> modules, packs;
    GetFiles("GameCore", &modules, FILES_IN_LISTS, SET_ANY, 0, nullptr);
    if (FilesExist(modules)) {
        GetFiles("Paks", &packs, FILES_IN_LISTS, SET_ANY, 0, nullptr);
        if (FilesExist(packs))
            return true;
    }
    flags |= PACKAGE_BROKEN;
    Close(SET_ANY);
    return false;
}

// 00624b60
bool Package::Open(int set)
{
    if (set < 0 || set >= SET_COUNT || (flags & PACKAGE_BROKEN))
        return false;
    FileSet& files = m_sets[set];
    if (files.IsOpen()) {
        files.SwitchOn(true);
        return true;
    }
    std::vector<std::string> packs;
    GetFiles("Paks", &packs, FILES_IN_LISTS, set, 0, nullptr);
    files.AddPacks(packs);

    std::string skip = "*\\Sounds\\Speech\\*;*\\Scenarios\\*";
    for (int other = 0; other < SET_COUNT; ++other) {
        if (other == set)
            continue;
        std::vector<std::string> folders;
        if (other == SET_SKIN) {
            const int count = Count(SET_SKIN, false);
            for (int i = 0; i < count; ++i) {
                GetFiles("Skin/Directory", &folders, FILES_IN_LISTS, SET_SKIN, i, nullptr);
                GetFiles("GameplaySkin/Directory", &folders, FILES_IN_LISTS, SET_SKIN, i, nullptr);
            }
        } else {
            GetFiles("Directory", &folders, FILES_IN_LISTS, other, 0, nullptr);
            GetFiles("MapDirectory", &folders, FILES_IN_LISTS, other, 0, nullptr);
        }
        for (const std::string& folder : folders)
            skip += ";" + folder + "\\*";
    }
    static const char* const always = "*.xml;*.ggxml";
    std::vector<std::string> folders;
    GetFiles("Directory", &folders, FILES_IN_LISTS, set, 0, nullptr);
    GetFiles("MapDirectory", &folders, FILES_IN_LISTS, set, 0, nullptr);
    if (folders.empty() && set == SET_COMMON)
        folders.push_back(PathBeside(nullptr));
    for (const std::string& folder : folders)
        files.Get().AddFolder(folder.c_str(), 7, skip.c_str(), always);

    std::vector<std::string> single;
    GetFiles("File", &single, FILES_IN_LISTS, set, 0, nullptr);
    for (const std::string& file : single)
        files.Get().AddFile(file.c_str(), 7);

    packs.clear();
    const int count = Count(SET_SKIN, false);
    for (int i = 0; i < count; ++i)
        GetFiles("Skin/Paks", &packs, FILES_IN_LISTS, SET_SKIN, i, nullptr);
    files.PreferPacks(packs, false);
    files.Rank(0, 0);
    return true;
}

// 00621230
bool Package::Close(int set)
{
    bool closed = false;
    for (int i = 0; i < SET_COUNT; ++i) {
        if ((set == SET_ANY || set == i) && m_sets[i].IsOn()) {
            m_sets[i].SwitchOn(false);
            closed = true;
        }
    }
    return closed;
}

// 00625390
bool Package::SwitchOn(int set, bool on)
{
    bool changed = false;
    for (int i = 0; i < SET_COUNT; ++i) {
        if ((set != SET_ANY && set != i) || IsOn(i) == on)
            continue;
        sets ^= 1u << i;
        changed |= on ? Open(i) : Close(i);
    }
    return changed;
}

// An interface that a package brings. The interface reads its styles and colours.
struct Skin {
    // 006295b0
    Skin(size_t package, int place) : m_package(package), m_place(place)
    {
        s_packages[m_package].GetFiles("Skin/Directory", nullptr, FILES_IN_LISTS, SET_SKIN, m_place, &m_options);
        for (int i = 0; i < 2; ++i) {
            m_present[i] = GetFiles(i, "Directory", nullptr, FILES_IN_LISTS) + GetFiles(i, "Paks", nullptr, FILES_IN_LISTS)
                + GetFiles(i, "File", nullptr, FILES_IN_SET) > 0;
        }
    }

    int GetFiles(int kind, const char* tag, std::vector<std::string>* files, unsigned int how) const
    {
        static const char* const kinds[] = {"GameplaySkin", "Skin"};
        return s_packages[m_package].GetFiles((std::string(kinds[kind]) + "/" + tag).c_str(), files, how, SET_SKIN, m_place, nullptr);
    }

    // 00621ad0
    const std::string* Find(const std::string& name) const
    {
        for (const auto& option : m_options) {
            if (MatchesPatterns(option.first.c_str(), name))
                return &option.second;
        }
        return nullptr;
    }

    // 006277e0
    bool Fits(const std::string& set, const std::string& platform) const
    {
        const std::string* own = Find("set");
        const std::string* ownPlatform = Find("platform");
        return own && MatchesPatterns(own->c_str(), set) && ownPlatform && MatchesPatterns(ownPlatform->c_str(), platform);
    }

    // 00628a20
    void SwitchOn(int only)
    {
        for (int i = 0; i < 2; ++i) {
            if (only != -1 && only != i)
                continue;
            FileSet& files = m_files[i];
            if (files.IsOpen()) {
                if (!files.IsOn()) {
                    files.SwitchOn(true);
                    m_on[i] = true;
                }
                continue;
            }
            std::vector<std::string> folders, packs, single;
            GetFiles(i, "Directory", &folders, FILES_IN_LISTS);
            GetFiles(i, "Paks", &packs, FILES_IN_LISTS);
            if (!folders.empty() || !packs.empty()) {
                files.AddPacks(packs);
                for (const std::string& folder : folders)
                    files.Get().AddFolder(folder.c_str(), 7, nullptr, "*.xml;*.ggxml");
            }
            GetFiles(i, "File", &single, FILES_IN_SET);
            for (const std::string& file : single)
                files.Get().AddFile(file.c_str(), 7);
            files.Rank(0xfcfce8f9, s_packages[m_package].priority);
            m_on[i] = true;
        }
    }

    void SwitchOff(int kind)
    {
        if (m_on[kind])
            m_files[kind].SwitchOn(false);
        m_on[kind] = false;
    }

    size_t m_package;
    int m_place;
    Attributes m_options;
    FileSet m_files[2];
    bool m_on[2] = {false, false};
    bool m_present[2];
};
static std::vector<Skin> s_skins;

// 00629140
static void SwitchSkinsOn(const std::string& set, const std::string& platform, int kind)
{
    for (Skin& skin : s_skins) {
        if (skin.Fits(set, platform))
            skin.SwitchOn(kind);
    }
}

// 006279a0: the set of the interface that belongs to the package with the highest priority
static std::string FindSkinSet(int kind)
{
    int best = -1;
    std::string set;
    for (const Skin& skin : s_skins) {
        const Package& package = s_packages[skin.m_package];
        if (!skin.m_present[kind] || !(package.flags & PACKAGE_ENABLED) || (package.flags & PACKAGE_BROKEN)
            || (package.Count(SET_GAMEPLAY, true) && !package.IsOn(SET_GAMEPLAY)) || package.priority <= best)
            continue;
        const std::string* name = skin.Find("set");
        set = name ? *name : std::string();
        best = package.priority;
    }
    return set;
}

// 00629290
static void PickSkins()
{
    static const char* const platforms[] = {"Common", "PC"};
    for (int kind = 0; kind < 2; ++kind) {
        std::string set = FindSkinSet(kind);
        if (Same(set, "BaseGame"))
            set.clear();
        for (Skin& skin : s_skins) {
            bool wanted = false;
            for (const char* platform : platforms)
                wanted |= skin.Fits("BaseGame", platform) || (!set.empty() && skin.Fits(set, platform));
            if (!wanted)
                skin.SwitchOff(kind);
        }
        if (!set.empty()) {
            for (const char* platform : platforms)
                SwitchSkinsOn(set, platform, kind);
        }
    }
}

std::vector<InterfaceFiles> GetInterfaceFiles(const char* tag)
{
    std::vector<InterfaceFiles> found;
    for (int kind = 0; kind < 2; ++kind) {
        for (size_t i = 0; i < s_skins.size(); ++i) {
            InterfaceFiles files = {i, kind, {}};
            if (s_skins[i].m_on[kind] && s_skins[i].GetFiles(kind, tag, &files.files, FILES_IN_SET) > 0)
                found.push_back(files);
        }
    }
    return found;
}

std::vector<Package>& GetPackages() { return s_packages; }

void ClosePackages()
{
    s_skins.clear();
    s_packages.clear();
    s_speech = nullptr;
    s_spokenLanguage.clear();
    s_modFiles = nullptr;
}

// The rest of 0049d230, without the fonts
void OpenPackages(bool officialOnly)
{
    ClosePackages();
    // 00625ba0. The engine does this before it lists any files.
    for (const std::string& path : ListFolder("Assets", "*.civ5pkg")) {
        Package package;
        if (package.Load(path) && (package.IsOfficial() || !officialOnly))
            s_packages.push_back(package);
    }
    for (Package& package : s_packages) {
        if (package.id == "8871E74829A449108C578C99E32D0167") {
            package.flags |= PACKAGE_UPGRADE;
            break;
        }
    }
    for (Package& package : s_packages)
        package.CheckFiles();
    // 006252c0
    for (Package& package : s_packages) {
        package.Open(SET_COMMON);
        package.Open(SET_GAMEPLAY);
    }
    // 00629b50, 00629880
    for (size_t i = 0; i < s_packages.size(); ++i) {
        const int count = s_packages[i].Count(SET_SKIN, false);
        for (int place = 0; place < count; ++place)
            s_skins.emplace_back(i, place);
    }
    // 0049d170
    SwitchSkinsOn("BaseGame", "Common", -1);
    SwitchSkinsOn("BaseGame", "PC", -1);
    PickSkins();
    for (const Package& package : s_packages) {
        if (package.IsOfficial())
            GetMainFileList()->AddFolder(package.PathBeside("Sounds\\Speech\\Shared").c_str(), GetLoosePriority(), nullptr, nullptr);
    }
}

// Part of 007b47c0
const std::vector<std::string>& GetActivePackages() { return s_active; }

void SetActivePackages(const std::vector<std::string>& ids)
{
    s_active = ids;
    for (Package& package : s_packages)
        package.SwitchOn(SET_GAMEPLAY, std::find(ids.begin(), ids.end(), package.id) != ids.end());
    PickSkins();
}

// 00494510
void SetSpokenLanguage(const char* language, bool force)
{
    if (Same(s_spokenLanguage, language) && !force)
        return;
    if (s_speech)
        ReleaseFileList(s_speech);
    s_speech = CreateFileList();
    const auto add = [](const std::string& name, unsigned int priority) {
        s_speech->AddFolder(("Assets\\Sounds\\Speech\\" + name).c_str(), priority, nullptr, nullptr);
        for (const Package& package : s_packages) {
            if (package.IsOfficial())
                s_speech->AddFolder(package.PathBeside(("Sounds\\Speech\\" + name).c_str()).c_str(), priority, nullptr, nullptr);
        }
    };
    add("English", PRIORITY_OVER_ARCHIVED);
    s_spokenLanguage = language;
    if (!Same(s_spokenLanguage, "English"))
        add(s_spokenLanguage, PRIORITY_OVER_ALL);
}

// Part of 007b47c0
void ReleaseModFiles()
{
    if (s_modFiles)
        ReleaseFileList(s_modFiles);
    s_modFiles = nullptr;
}

bool ImportModFiles(const Database::Connection& mods)
{
    ReleaseModFiles();
    s_modFiles = CreateFileList();
    Database::Results results;
    if (!mods.Execute(results, "Select EvaluatedPath from ModFiles natural join Mods where Mods.Activated = 1 and Import = 1", -1))
        return false;
    while (results.Step()) {
        // 004d6df0
        const char* const path = results.GetText(0);
        wchar_t wide[MAX_PATH] = L"";
        if (path)
            MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, MAX_PATH);
        s_modFiles->AddFile(wide, PRIORITY_OVER_ALL);
    }
    results.Reset();
    return true;
}

FileList* GetModFiles() { return s_modFiles; }

}
