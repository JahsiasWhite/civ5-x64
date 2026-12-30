// The steps the engine takes to build the game's databases from its XML files.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "Database/Connection.h"
#include "Database/Results.h"

namespace Engine {

// A folder in Assets/DLC with a manifest (*.Civ5Pkg).
struct Package {
    std::string id;  // its GUID, without punctuation
    std::string name;
    std::string folder;
    int version = 0;
    int priority = 0;
    bool official = false;
    bool active = true;
    bool upgrade = false;
    std::vector<std::string> gameData;  // file names, as listed
    std::vector<std::string> textData;
    std::vector<std::string> files;     // paths of all its XML files

    // Every file of the package with this name: one for each language, for texts.
    std::vector<std::string> FilesNamed(const std::string& name) const;
};

// The game's XML files. Paths are relative to the game's folder.
class GameFiles {
public:
    // The game's own packages, or every installed one.
    GameFiles(const std::string& gameFolder, bool officialOnly);

    const std::string& Folder() const { return m_folder; }
    const std::vector<Package>& Packages() const { return m_packages; }

    // The file with this name; the package with the highest priority wins, or the last of them. Empty if there is none.
    std::string Find(const std::string& name) const;
    // XML files under a folder: each folder's own files first, then its subfolders.
    std::vector<std::string> List(const std::string& folder) const;
    bool Read(const std::string& path, std::string& data) const;
    std::wstring FullPath(const std::string& path) const;
    // As the engine stores it: 100 ns steps since 1601, 0 if unknown.
    long long WriteTime(const std::string& path) const { return WriteTimeOf(m_folder + "/" + path); }
    static long long WriteTimeOf(const std::string& fullPath);

private:
    void AddFiles(const std::vector<std::string>& files, int priority);
    bool ReadPackage(const std::string& folder, Package& package) const;

    struct Found {
        std::string path;
        int priority;
    };
    std::string m_folder;
    std::vector<Package> m_packages;
    std::map<std::string, Found> m_byName;
};

// Gets every message of the databases. Level 2 is an error.
typedef void (*LogFunction)(const char* message, int level);

// Civ5CoreDatabase.db: the rules without the packages' own additions.
bool CreateCoreDatabase(Database::Connection& database, const GameFiles& files, LogFunction log);
// Adds what the packages list in their manifests.
bool LoadPackages(Database::Connection& database, const GameFiles& files, LogFunction log);

// Localization-BaseGame.db, one database for each package with texts, and Localization-Merged.db.
bool CreateTextDatabases(const GameFiles& files, const std::string& outputFolder, LogFunction log);

// A connection deletes its logger.
Database::IDatabaseLogger* NewLogger(LogFunction log);
// Adds a file to ScannedFiles, through a statement that takes its path and time.
bool StoreFileTime(Database::Results& insert, const std::string& path, long long time);

}
