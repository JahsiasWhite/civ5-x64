// The database of the player's mods, Civ5ModsDatabase.db, and the folders they are found in.
#pragma once
#include "Engine/GameDatabases.h"

namespace Engine {

class ModsDatabase {
public:
    // Makes the file if it is missing or another version's. No mod is active after this.
    bool Open(const std::wstring& path, LogFunction log);

    Database::Connection connection;
    // The actions of a mod: takes its ID, its version and the place.
    Database::Results actions;
    int changes = 0; // goes up when mods were added or removed

private:
    bool OpenFile(const std::wstring& path);
    bool Create(const std::wstring& path);
};

// Paths are UTF-8.
class ModFolders {
public:
    explicit ModFolders(ModsDatabase& mods) : m_mods(mods) {}
    // False if the folder or one above it is there already.
    bool Add(const std::string& folder);
    bool Remove(const std::string& folder);
    // Adds the scenarios of the packages that are on, and removes the others'.
    bool UpdatePackages();
    // Reads every *.modinfo that is new or changed, and forgets the mods that are gone.
    void FindMods();
    // Whether FindMods saw a mod that is still packed (*.civ5mod).
    bool HasPacked() const { return m_hasPacked; }

private:
    struct FileTime {
        int high, low;
    };
    static void FindFiles(const std::string& folder, const char* pattern, std::vector<std::string>& files);
    static bool GetTime(const std::string& path, FileTime& time);
    static bool IsUnchanged(Database::Results& known, const std::string& path);
    void DropChanged(const std::vector<std::string>& descriptions, const std::vector<std::string>& packed);
    bool AddMod(const std::string& text, const std::string& path);

    ModsDatabase& m_mods;
    std::vector<std::string> m_folders;
    bool m_hasPacked = false;
};

// Opens the database in the cache folder and looks for mods in the player's folder, the tutorials and the packages.
// OpenPackages comes first.
bool StartMods(ModsDatabase& mods, ModFolders& folders, const std::wstring& cacheFolder, const std::wstring& modsFolder, LogFunction log);

}
