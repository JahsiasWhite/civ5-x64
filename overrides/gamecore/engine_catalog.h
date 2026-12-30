// The engine's list of files, found by name alone, and its archives (.fpk).
#pragma once
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Archive;

struct FileEntry {
    unsigned int m_uiName;   // the name's checksum
    unsigned int m_uiSize;
    unsigned int m_uiOffset; // 0 for a file that isn't in an archive
    unsigned int m_uiFolder; // the archive, for a file that is in one
    FileEntry* m_pNext;
};

// Which file stays when a second one has the same name.
enum FilePriority {
    PRIORITY_OVER_LOOSE = 1,    // replaces files outside archives
    PRIORITY_OVER_ALL = 2,
    PRIORITY_OVER_ARCHIVED = 4, // replaces files in archives; with OVER_ALL, only if it's as new as the archive
    PRIORITY_KNOWN_ONLY = 0x10, // only if the name is in the list already
};

class FileList {
public:
    FileList();
    ~FileList();

    // How many files were added.
    int OpenArchive(const char* path, unsigned int priority);
    int AddFile(const char* path, unsigned int priority);
    bool AddFile(const wchar_t* path, unsigned int priority);
    // Patterns are split by semicolons. Folders that match "skip" are left out; files that match "always" replace any other.
    void AddFolder(const char* path, unsigned int priority, const char* skip, const char* always);

    const FileEntry* Find(const char* name) const;
    Archive* FindArchive(const FileEntry& entry) const;
    bool Covers(const char* path) const;
    int FindFiles(std::vector<const FileEntry*>& files, const char* pattern) const;
    int FindFiles(std::vector<std::string>& names, const char* pattern) const;

private:
    int AddPlainFile(const std::string& path, unsigned int priority);
    bool AddOnePath(const std::string& path, unsigned int priority);
    int AddFiles(const std::string& folder, unsigned int priority, const char* skip, const char* always);
    bool Add(const std::string& name, unsigned int folder, unsigned int priority, unsigned int size, long long time);
    int AddArchived(const std::string& name, unsigned int folder, unsigned int priority, unsigned int size, unsigned int offset);
    FileEntry* FindKey(unsigned int key) const;
    bool Remove(FileEntry* old, unsigned int priority, long long time);
    void Insert(unsigned int key, unsigned int folder, unsigned int size, unsigned int offset);

    std::vector<FileEntry*> m_kBuckets;
    std::deque<FileEntry> m_kEntries;
    std::map<std::string, std::unique_ptr<Archive>> m_kArchives;
    std::vector<std::string> m_kFolders;
};

// The game's list, and more that come before it, the newest first.
FileList& StartFileLists();
void CloseFileLists();
FileList* CreateFileList();
void ReleaseFileList(FileList* list);
FileList* GetMainFileList();

const FileEntry* FindFileEntry(const char* path, Archive** archive);
Archive* FindArchive(const FileEntry& entry);
bool IsListedFolder(const char* path);
std::wstring GetEntryPath(const FileEntry& entry);
template <class File> int FindListedFiles(std::vector<File>& files, const char* pattern);
unsigned int ReadArchived(Archive& archive, const FileEntry& entry, unsigned int& position, void* data, unsigned int size);

// The base game's archives and folders. Paths start at the current folder.
bool OpenGameFiles(bool looseFirst, bool lowLeaderTextures);
void AddGameFolder(const char* folder, int priority, const char* skip, const char* always);
void UseLowLeaderTextures(bool low);
