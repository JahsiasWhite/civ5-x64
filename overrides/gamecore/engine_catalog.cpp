// The engine's list of files and its archives (.fpk). Addresses are the DirectX 11 exe's.
#include <windows.h>
#include "engine_catalog.h"
#include "not_ported.h"
#include <cstring>
#include <algorithm>
#include <sys/stat.h>
#include <unordered_map>

std::wstring WindowsPath(const wchar_t* path)
{
    std::wstring text(path);
    for (wchar_t& c : text)
        c = c == L'/' ? L'\\' : c;
    return text;
}

// 004615b0
std::wstring Wide(const char* text)
{
    std::wstring wide(std::strlen(text) + 1, L'\0');
    wide.resize(MultiByteToWideChar(CP_ACP, 0, text, static_cast<int>(wide.size()), &wide[0], static_cast<int>(wide.size())));
    return wide.c_str();
}

// 004616c0
std::string Narrow(const wchar_t* text)
{
    std::string narrow(std::wcslen(text) * 4 + 1, '\0');
    narrow.resize(WideCharToMultiByte(CP_ACP, 0, text, -1, &narrow[0], static_cast<int>(narrow.size()), nullptr, nullptr));
    return narrow.c_str();
}

// 0046d930
bool HasFolder(const char* path) { return strchr(path, '\\') || strchr(path, '/'); }

// 06013120
static std::vector<std::wstring> s_kFolders;
// 00b48c60: the first spelling of each name
static std::unordered_map<unsigned int, std::string> s_kNames;
// 060274e0, 060274dc
static std::unique_ptr<FileList> s_pMain;
static std::vector<std::unique_ptr<FileList>> s_kExtra;
// 00b4933d
static bool s_bLooseFirst;
static FileList* s_pLowTextures;

static std::string Lower(std::string text)
{
    for (char& c : text)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return text;
}

static std::string Backslashes(const char* path)
{
    std::string text(path);
    for (char& c : text)
        c = c == '/' ? '\\' : c;
    return text;
}

// 0045eee0, and what is in front of it
static size_t NameStart(const std::string& path)
{
    const size_t slash = path.rfind('\\');
    return slash != std::string::npos ? slash + 1 : path.find(':') + 1;
}

// 00480a30
static unsigned int NameKey(const std::string& name)
{
    static unsigned int table[256];
    if (!table[1]) {
        for (unsigned int i = 0; i < 256; ++i) {
            unsigned int value = i;
            for (int bit = 0; bit < 8; ++bit)
                value = value & 1 ? value >> 1 ^ 0xedb88320u : value >> 1;
            table[i] = value;
        }
    }
    unsigned int key = 0xffffffff;
    for (const char c : Lower(name))
        key = key >> 8 ^ table[(key ^ static_cast<unsigned char>(c)) & 0xff];
    return key;
}

// 00480940
static unsigned int StoreName(const std::string& name)
{
    const unsigned int key = NameKey(name);
    s_kNames.emplace(key, name);
    return key;
}

// 0047fad0, then 0047fbb0
static unsigned int FolderIndex(const std::wstring& folder)
{
    for (size_t i = 0; i < s_kFolders.size(); ++i) {
        if (s_kFolders[i] == folder)
            return static_cast<unsigned int>(i);
    }
    s_kFolders.push_back(folder);
    return static_cast<unsigned int>(s_kFolders.size() - 1);
}

// 0045e710, without case
static bool MatchesOne(const char* text, const char* pattern)
{
    const auto same = [](char a, char b) { return toupper(static_cast<unsigned char>(a)) == toupper(static_cast<unsigned char>(b)); };
    for (; *text && *pattern != '*'; ++text, ++pattern) {
        if (!same(*text, *pattern) && *pattern != '?')
            return false;
    }
    const char* again = nullptr;
    const char* next = nullptr;
    while (*text) {
        if (*pattern == '*') {
            if (!*++pattern)
                return true;
            again = pattern;
            next = text + 1;
        } else if (same(*text, *pattern) || *pattern == '?') {
            ++pattern;
            ++text;
        } else {
            pattern = again;
            text = next++;
        }
    }
    // A name without an ending still matches ".*".
    while (pattern[0] == '.' && pattern[1] == '*') {
        ++pattern;
        while (*pattern == '*')
            ++pattern;
    }
    while (*pattern == '*')
        ++pattern;
    return !*pattern;
}

// 0045e650
bool MatchesPatterns(const char* text, const std::string& patterns)
{
    for (size_t start = 0;;) {
        const size_t end = patterns.find(';', start);
        if (MatchesOne(text, patterns.substr(start, end == std::string::npos ? end : end - start).c_str()))
            return true;
        if (end == std::string::npos)
            return false;
        start = end + 1;
    }
}

static bool ReadSizeAndTime(const char* path, unsigned int& size, long long& time)
{
#ifdef _WIN32
    struct _stat64i32 info;
    if (_stat64i32(path, &info) != 0)
        return false;
#else
    char name[4 * MAX_PATH];
    struct stat info;
    if (stat(WasiPath(name, path), &info) != 0)
        return false;
#endif
    size = static_cast<unsigned int>(info.st_size);
    time = info.st_mtime;
    return true;
}

class Archive {
public:
    // 004827e0
    Archive() : m_bPreferred(true), m_hFile(INVALID_HANDLE_VALUE), m_bBigEndian(false), m_iTime(0) { InitializeCriticalSection(&m_kLock); }
    ~Archive()
    {
        if (m_hFile != INVALID_HANDLE_VALUE)
            CloseHandle(m_hFile);
        DeleteCriticalSection(&m_kLock);
    }

    struct Item {
        std::string m_sName;
        unsigned int m_uiSize;
        unsigned int m_uiOffset;
    };

    // 004828d0, 004829a0: reads what is in it
    bool Open(const std::string& path, std::vector<Item>& items)
    {
        unsigned int size;
        ReadSizeAndTime(path.c_str(), size, m_iTime);
        m_hFile = CreateFileW(Wide(path.c_str()).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
            FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, nullptr);
        unsigned int count;
        if (m_hFile == INVALID_HANDLE_VALUE || !ReadHeader() || !ReadNumber(count))
            return false;
        // The count is the one number that never has its bytes swapped.
        const bool swap = m_bBigEndian;
        for (unsigned int i = 0; i < count; ++i) {
            char name[128] = {};
            unsigned int length;
            Item item;
            if (!ReadNumber(length, swap) || length >= sizeof(name) || ReadNow(name, length) != length)
                return false;
            // Names are filled up to four bytes. The next eight bytes are skipped.
            SetFilePointer(m_hFile, ((length + 3) & ~3u) - length + 8, nullptr, FILE_CURRENT);
            if (!ReadNumber(item.m_uiSize, swap) || !ReadNumber(item.m_uiOffset, swap))
                return false;
            item.m_sName = name;
            items.push_back(item);
        }
        return true;
    }

    // 00482cf0
    unsigned int Read(const FileEntry& entry, unsigned int& position, void* data, unsigned int size)
    {
        if (!data)
            return 0;
        if (size == 0)
            size = entry.m_uiSize;
        if (position + size > entry.m_uiSize)
            size = entry.m_uiSize - position;
        if (size == 0)
            return 0;
        EnterCriticalSection(&m_kLock);
        SetFilePointer(m_hFile, entry.m_uiOffset + position, nullptr, FILE_BEGIN);
        const unsigned int done = ReadNow(data, size);
        position += done;
        LeaveCriticalSection(&m_kLock);
        return done;
    }

    long long GetTime() const { return m_iTime; }

    bool m_bPreferred;

private:
    // 00482e30
    bool ReadHeader()
    {
        unsigned int version, mark;
        unsigned char zero, bigEndian;
        if (!ReadNumber(version))
            return false;
        if (version == 0x374b5046)
            NotPorted("archives that start with FPK7");
        if (version != 6 || !ReadNumber(mark) || mark != 0x5f4b5046 || ReadNow(&zero, 1) != 1 || zero || ReadNow(&bigEndian, 1) != 1)
            return false;
        m_bBigEndian = bigEndian != 0;
        return true;
    }

    // 004825d0
    bool ReadNumber(unsigned int& value, bool swap = false)
    {
        unsigned char bytes[4];
        if (ReadNow(bytes, 4) != 4)
            return false;
        value = swap ? bytes[0] << 24 | bytes[1] << 16 | bytes[2] << 8 | bytes[3] : bytes[3] << 24 | bytes[2] << 16 | bytes[1] << 8 | bytes[0];
        return true;
    }

    unsigned int ReadNow(void* data, unsigned int size)
    {
        DWORD done = 0;
        return ReadFile(m_hFile, data, size, &done, nullptr) ? done : 0;
    }

    HANDLE m_hFile;
    bool m_bBigEndian;
    long long m_iTime;
    CRITICAL_SECTION m_kLock;
};

unsigned int ReadArchived(Archive& archive, const FileEntry& entry, unsigned int& position, void* data, unsigned int size)
{
    return archive.Read(entry, position, data, size);
}

// 0046e1b0, with the sizes from 00491a20
FileList::FileList() : m_kBuckets(0x3fff), m_uiKinds(0), m_uiRank(0), m_bOn(true) {}
FileList::~FileList() {}

FileEntry* FileList::FindKey(unsigned int key) const
{
    FileEntry* entry = m_kBuckets[key * 127 % m_kBuckets.size()];
    while (entry && entry->m_uiName != key)
        entry = entry->m_pNext;
    return entry;
}

// 00480320
const FileEntry* FileList::Find(const char* name) const
{
    const std::string path = Backslashes(name);
    return FindKey(NameKey(path.substr(NameStart(path))));
}

// 00491aa0, 00491d90: files stay in the order they came
void FileList::Insert(unsigned int key, unsigned int folder, unsigned int size, unsigned int offset)
{
    m_kEntries.push_back({key, size, offset, folder, nullptr});
    FileEntry** place = &m_kBuckets[key * 127 % m_kBuckets.size()];
    while (*place)
        place = &(*place)->m_pNext;
    *place = &m_kEntries.back();
}

// 00480680. False if the old file stays.
bool FileList::Remove(FileEntry* old, unsigned int priority, long long time)
{
    if (!(priority & PRIORITY_OVER_LOOSE) || old->m_uiOffset != 0) {
        switch (priority & 0xe) {
        case 0:
            return false;
        case PRIORITY_OVER_ARCHIVED:
            if (old->m_uiOffset == 0)
                return false;
            break;
        case PRIORITY_OVER_ARCHIVED | PRIORITY_OVER_ALL: {
            if (old->m_uiOffset == 0)
                return false;
            const Archive* archive = FindArchive(*old);
            if (archive && time < archive->GetTime())
                return false;
            break;
        }
        }
    }
    FileEntry** place = &m_kBuckets[old->m_uiName * 127 % m_kBuckets.size()];
    while (*place != old)
        place = &(*place)->m_pNext;
    *place = old->m_pNext;
    return true;
}

// 00480730
bool FileList::Add(const std::string& name, unsigned int folder, unsigned int priority, unsigned int size, long long time)
{
    if (folder >= 0x1000 || name.empty())
        return false;
    if (FileEntry* old = FindKey(NameKey(name))) {
        if (!Remove(old, priority, time))
            return false;
    } else if (priority & PRIORITY_KNOWN_ONLY) {
        return false;
    }
    Insert(StoreName(name), folder, size, 0);
    return true;
}

// 004807f0
int FileList::AddArchived(const std::string& name, unsigned int folder, unsigned int priority, unsigned int size, unsigned int offset)
{
    FileEntry* old = FindKey(NameKey(name));
    if (name.empty() || (old && !Remove(old, priority, 0)))
        return 0;
    Insert(StoreName(name), folder & 0xfff, size, offset);
    return 1;
}

// 0046e490. Archives are known by their name alone.
int FileList::OpenArchive(const char* path, unsigned int priority)
{
    const std::string name = Lower(path + NameStart(path));
    if (m_kArchives.count(name))
        return 0;
    std::unique_ptr<Archive> archive(new Archive);
    std::vector<Archive::Item> items;
    if (!archive->Open(path, items))
        return 0;
    const unsigned int folder = FolderIndex(WindowsPath(Wide(path).c_str()));
    int count = 0;
    for (const Archive::Item& item : items)
        count += AddArchived(item.m_sName, folder, priority != 0 ? PRIORITY_OVER_ALL : 0, item.m_uiSize, item.m_uiOffset);
    if (count)
        m_kArchives[name] = std::move(archive);
    return count;
}

// 0046f100
Archive* FileList::FindArchive(const FileEntry& entry) const
{
    if (entry.m_uiFolder >= s_kFolders.size())
        return nullptr;
    const std::string path = Narrow(s_kFolders[entry.m_uiFolder].c_str());
    const auto found = m_kArchives.find(Lower(path.substr(NameStart(path))));
    return found != m_kArchives.end() ? found->second.get() : nullptr;
}

// 0046f020
bool FileList::PreferArchive(const char* path, bool preferred)
{
    const auto found = m_kArchives.find(Lower(path + NameStart(path)));
    if (found == m_kArchives.end())
        return false;
    found->second->m_bPreferred = preferred;
    return true;
}

// 0046f570
bool FileList::Covers(const char* path) const
{
    for (const std::string& folder : m_kFolders) {
        if (Lower(std::string(path).substr(0, folder.size())) == Lower(folder))
            return true;
    }
    return false;
}

// 0047ff80
bool FileList::AddOnePath(const std::string& path, unsigned int priority)
{
    unsigned int size;
    long long time;
    if (!ReadSizeAndTime(path.c_str(), size, time))
        return false;
    const size_t name = NameStart(path);
    return Add(path.substr(name), FolderIndex(Wide(path.substr(0, name).c_str())), priority, size, time);
}

// 00480170
bool FileList::AddFile(const wchar_t* path, unsigned int priority)
{
    return path && *path && AddOnePath(Backslashes(Narrow(path).c_str()), priority);
}

// 0046ec90
int FileList::AddPlainFile(const std::string& path, unsigned int priority)
{
    const std::string folder = path.substr(0, NameStart(path));
    if (!Covers(folder.c_str()))
        m_kFolders.push_back(folder);
    if (!AddOnePath(path, priority))
        return 0;
    const size_t dot = path.rfind('.');
    if (dot != std::string::npos && dot >= folder.size() && Lower(path.substr(dot + 1)) == "fpk")
        OpenArchive(path.c_str(), priority);
    return 1;
}

// Everything but folders, hidden files and system files.
template <class Function> static void ForEachFile(const std::string& pattern, Function function)
{
    WIN32_FIND_DATAA found;
    const HANDLE search = FindFirstFileA(pattern.c_str(), &found);
    if (search == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!(found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)))
            function(found.cFileName);
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

// 0046e970
int FileList::AddFile(const char* file, unsigned int priority)
{
    const std::string path = Backslashes(file);
    const size_t name = NameStart(path);
    if (path.find('*', name) == std::string::npos)
        return AddPlainFile(path, priority);
    int count = 0;
    ForEachFile(path, [&](const char* found) { count += AddPlainFile(path.substr(0, name) + found, priority); });
    return count;
}

// 00461a30
static std::string FolderPath(const char* folder)
{
    std::string path = Backslashes(folder);
    if (!path.empty() && path.back() != '\\')
        path += '\\';
    return path;
}

// 0047fc20
int FileList::AddFiles(const std::string& folder, unsigned int priority, const char* skip, const char* always)
{
    const std::string path = FolderPath(folder.c_str());
    if (path.empty() || GetFileAttributesW(Wide(path.c_str()).c_str()) == INVALID_FILE_ATTRIBUTES || (skip && MatchesPatterns(path.c_str(), skip)))
        return 0;
    const unsigned int index = FolderIndex(Wide(path.c_str()));
    int count = 0;
    WIN32_FIND_DATAA found;
    const HANDLE search = FindFirstFileA((path + "*.*").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if (found.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))
            continue;
        const std::string name = found.cFileName;
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (name != "." && name != "..")
                count += AddFiles(path + name, priority, skip, always);
            continue;
        }
        unsigned int size = 0;
        long long time = 0;
        ReadSizeAndTime((path + name).c_str(), size, time);
        const bool replace = always && MatchesPatterns(name.c_str(), always);
        count += Add(name, index, replace ? (priority & ~0xdu) | PRIORITY_OVER_ALL : priority, size, time);
    } while (FindNextFileA(search, &found));
    FindClose(search);
    return count;
}

// 0046e640
void FileList::AddFolder(const char* folder, unsigned int priority, const char* skip, const char* always)
{
    const std::string path = FolderPath(folder);
    m_kFolders.push_back(folder);
    if (!path.empty())
        AddFiles(path, priority, skip, always);
    ForEachFile(path + "*.FPK", [&](const char* name) { OpenArchive((path + name).c_str(), priority); });
}

// 0046f210. The order is the table's.
int FileList::FindFiles(std::vector<const FileEntry*>& files, const char* pattern) const
{
    int count = 0;
    for (const FileEntry* entry : m_kBuckets) {
        for (; entry; entry = entry->m_pNext) {
            if (pattern && !MatchesPatterns(s_kNames[entry->m_uiName].c_str(), pattern))
                continue;
            files.push_back(entry);
            ++count;
        }
    }
    return count;
}
// 0046f3c0
int FileList::FindFiles(std::vector<std::string>& names, const char* pattern) const
{
    std::vector<const FileEntry*> files;
    const int count = FindFiles(files, pattern);
    for (const FileEntry* entry : files)
        names.push_back(s_kNames[entry->m_uiName]);
    return count;
}

// 0046d980, 00462f10
FileList& StartFileLists()
{
    CloseFileLists();
    s_pMain.reset(new FileList);
    return *s_pMain;
}
void CloseFileLists()
{
    s_pMain.reset();
    s_kExtra.clear();
    s_pLowTextures = nullptr;
}
FileList* GetMainFileList() { return s_pMain.get(); }

// 00464300
FileList* CreateFileList()
{
    s_kExtra.emplace_back(new FileList);
    return s_kExtra.back().get();
}
// 004644d0
void ReleaseFileList(FileList* list)
{
    for (size_t i = 0; i < s_kExtra.size(); ++i) {
        if (s_kExtra[i].get() == list) {
            s_kExtra.erase(s_kExtra.begin() + i);
            return;
        }
    }
}

// 00464400
void RankFileList(FileList* list, unsigned int kinds, unsigned int rank)
{
    list->m_uiKinds = kinds;
    list->m_uiRank = rank;
    if (kinds == 0 && rank == 0)
        return;
    const auto old = std::find_if(s_kExtra.begin(), s_kExtra.end(), [&](const std::unique_ptr<FileList>& other) { return other.get() == list; });
    if (old == s_kExtra.end())
        return;
    std::unique_ptr<FileList> moved = std::move(*old);
    s_kExtra.erase(old);
    size_t place = s_kExtra.size();
    for (size_t i = 0; i < s_kExtra.size(); ++i) {
        if (s_kExtra[i]->m_uiKinds != kinds)
            continue;
        place = i;
        if (s_kExtra[i]->m_uiRank > rank)
            break;
        ++place;
    }
    s_kExtra.insert(s_kExtra.begin() + place, std::move(moved));
}

// Goes through the lists in the order they are searched, until one gives something.
template <class Function> static auto SearchLists(Function function) -> decltype(function(*s_pMain))
{
    if (!s_pMain)
        return {};
    for (size_t i = s_kExtra.size(); i-- > 0;) {
        if (!s_kExtra[i]->IsOn())
            continue;
        if (const auto found = function(*s_kExtra[i]))
            return found;
    }
    return function(*s_pMain);
}

// 00462a00
const FileEntry* FindFileEntry(const char* path, Archive** archive)
{
    *archive = nullptr;
    if (!*path)
        return nullptr;
    const FileEntry* second = nullptr;
    Archive* secondArchive = nullptr;
    const FileEntry* first = SearchLists([&](const FileList& list) -> const FileEntry* {
        const FileEntry* entry = list.Find(path);
        *archive = entry && entry->m_uiOffset != 0 ? list.FindArchive(*entry) : nullptr;
        if (!*archive || (*archive)->m_bPreferred || &list == s_pMain.get())
            return entry;
        second = entry;
        secondArchive = *archive;
        return nullptr;
    });
    if (first)
        return first;
    *archive = secondArchive;
    return second;
}

// 00462e20
Archive* FindArchive(const FileEntry& entry)
{
    return SearchLists([&](const FileList& list) { return entry.m_uiOffset != 0 ? list.FindArchive(entry) : nullptr; });
}

// 00462ce0
bool IsListedFolder(const char* path)
{
    return *path && SearchLists([&](const FileList& list) { return list.Covers(path); });
}

// 0047f3a0
std::wstring GetEntryPath(const FileEntry& entry)
{
    const std::wstring name = Wide(s_kNames[entry.m_uiName].c_str());
    return entry.m_uiFolder < s_kFolders.size() ? s_kFolders[entry.m_uiFolder] + name : name;
}

// 00463410, 004634f0
template <class File> int FindListedFiles(std::vector<File>& files, const char* pattern)
{
    int count = 0;
    SearchLists([&](const FileList& list) {
        count += list.FindFiles(files, pattern);
        return false;
    });
    return count;
}
template int FindListedFiles(std::vector<std::string>&, const char*);
template int FindListedFiles(std::vector<const FileEntry*>&, const char*);

// 0046d570
bool GameFileExists(const char* path)
{
    if (GetFileAttributesW(WindowsPath(Wide(path).c_str()).c_str()) != INVALID_FILE_ATTRIBUTES)
        return true;
    Archive* archive;
    return FindFileEntry(path, &archive) != nullptr;
}

static bool ReadFromDisk(const std::wstring& path, std::string& text)
{
    const HANDLE file = CreateFileW(WindowsPath(path.c_str()).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    text.resize(GetFileSize(file, nullptr));
    DWORD done = 0;
    const bool ok = text.empty() || (ReadFile(file, &text[0], static_cast<DWORD>(text.size()), &done, nullptr) && done == text.size());
    CloseHandle(file);
    return ok;
}

// Finds the file as 00461dd0 does.
bool ReadGameFile(const char* path, std::string& text)
{
    if (HasFolder(path) && !IsListedFolder(path)) {
        if (ReadFromDisk(Wide(path), text))
            return true;
        if (!s_pMain)
            return false;
    }
    Archive* archive;
    const FileEntry* entry = FindFileEntry(path, &archive);
    if (!entry)
        return ReadFromDisk(Wide(path), text);
    if (!archive)
        return ReadFromDisk(GetEntryPath(*entry), text);
    text.resize(entry->m_uiSize);
    unsigned int position = 0;
    return text.empty() || archive->Read(*entry, position, &text[0], entry->m_uiSize) == entry->m_uiSize;
}

// 00494260
void UseLowLeaderTextures(bool low)
{
    static const char* const names[] = {"AmericanWashington", "ArabiaHarunAl-Rashid", "AztecMontezuma", "ChineseWu", "City",
        "EgyptianRamesses", "EnglandElizabeth", "FrenchNapoleon", "GermanBismarck", "GreeceAlexander", "IndianGandhi", "IroquoisHiawatha",
        "JapaneseOdaNobunuga", "Misc", "OttomanSulieman", "PersiaDarius", "RomanCaesar", "RussianCatherine", "SiamRamkhamaeng",
        "SonghaiAskia", "Terrain", "UI"};
    if (low && !s_pLowTextures) {
        s_pLowTextures = CreateFileList();
        for (const char* name : names)
            s_pLowTextures->OpenArchive((std::string("Resource\\DX9_LOW\\") + name + "TexturesDX9Low.fpk").c_str(), PRIORITY_OVER_ARCHIVED);
    } else if (!low && s_pLowTextures) {
        ReleaseFileList(s_pLowTextures);
        s_pLowTextures = nullptr;
    }
}

bool HasLowLeaderTextures() { return s_pLowTextures != nullptr; }

unsigned int GetLoosePriority() { return s_bLooseFirst ? PRIORITY_OVER_ARCHIVED | PRIORITY_OVER_ALL : PRIORITY_OVER_LOOSE; }

// 00494360
void AddGameFolder(const char* folder, int priority, const char* skip, const char* always)
{
    if (!folder)
        return;
    if (priority == -1)
        priority = GetLoosePriority();
    const auto join = [](const char* first, const char* more) {
        return std::string(first) + (more && *more ? (*more == ';' ? "" : ";") + std::string(more) : "");
    };
    const std::string skipped = join("*\\Sounds\\Speech\\*;*\\Scenarios\\*", skip);
    const std::string first = join("*.xml;*.ggxml", always);
    s_pMain->AddFolder(folder, priority, skipped.c_str(), first.c_str());
    if (s_pLowTextures)
        s_pLowTextures->AddFolder(folder, priority | PRIORITY_KNOWN_ONLY, skipped.c_str(), first.c_str());
}

// 0049d230 up to the packages
bool OpenGameFiles(bool looseFirst, bool lowLeaderTextures)
{
    static const char* const textures[] = {"AmericanWashington", "ArabiaHarunAl-Rashid", "AztecMontezuma", "Building", "ChineseWu", "City",
        "Decal", "Effect", "EgyptianRamesses", "EnglandElizabeth", "Feature", "FrenchNapoleon", "GermanBismarck", "GreeceAlexander",
        "HutsBarbarianFort", "Improvement", "IndianGandhi", "IroquoisHiawatha", "JapaneseOdaNobunuga", "Leaders", "Misc", "OttomanSulieman",
        "PersiaDarius", "RomanCaesar", "RussianCatherine", "SiamRamkhamaeng", "SonghaiAskia", "StrategicView", "Terrain", "UI", "Units",
        "Wonder"};
    static const char* const common[] = {"BuildingModels", "CityModels", "EffectData", "FeatureModels", "HutsBarbarianFortModels",
        "ImprovementModels", "LeaderModels", "MiscData", "SoundData", "TempModels", "TerrainModels", "UnitModels", "WonderModels"};
    FileList& files = StartFileLists();
    s_bLooseFirst = looseFirst;
    for (const char* name : textures)
        files.OpenArchive((std::string("Resource\\DX9\\") + name + "Textures.fpk").c_str(), 0);
    UseLowLeaderTextures(lowLeaderTextures);
    for (const char* name : common)
        files.OpenArchive((std::string("Resource\\Common\\") + name + ".fpk").c_str(), 0);
    files.AddFolder("Resource\\Overrides", PRIORITY_OVER_ARCHIVED, nullptr, nullptr);
    AddGameFolder("Assets", -1, "*\\DLC\\*", nullptr);
    files.AddFolder("Assets\\Sounds\\Speech\\Shared", GetLoosePriority(), nullptr, nullptr);
    return true;
}
