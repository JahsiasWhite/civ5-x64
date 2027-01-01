// The steps the engine takes to build the game's databases from its XML files. OpenGameFiles and OpenPackages come first.
#pragma once
#include <string>
#include <vector>
#include "Database/Connection.h"
#include "Database/Results.h"

namespace Engine {

class LuaHost;

// Gets every message of the databases. Level 2 is an error.
typedef void (*LogFunction)(const char* message, int level);

// The rules without the packages' own additions: Civ5CoreDatabase.db from the cache folder if it's up to date, else a new one.
bool FillDatabase(Database::Connection& database, const std::string& cacheFolder, const std::string& userMaps, LogFunction log);
bool CreateCoreDatabase(Database::Connection& database, const std::string& cacheFolder, LogFunction log);
bool LoadCoreDatabase(Database::Connection& database, const std::string& cacheFolder);
// Whether a saved database has the same version, number of files and file times.
bool IsCacheCurrent(const std::string& path, const std::vector<std::string>& files, bool checkVersion);
// The files that Civ5CoreDatabase.db is made from.
std::vector<std::string> GetCoreFiles();
// The map scripts of the game, the player and the active packages.
std::vector<std::string> FindMapScripts(const std::string& userMaps);
// Saved maps, in the same places
std::vector<std::string> FindMaps(const std::string& userMaps);
// Adds what the active packages list in their manifests.
bool LoadPackages(Database::Connection& database, LogFunction log);

// Runs the map scripts, and adds their names, options and the packages they need. Comes after LoadPackages.
bool ParseMapScripts(LuaHost& lua, Database::Connection& database, const std::vector<std::string>& scripts);

// Localization-BaseGame.db, one database for each package with texts, and Localization-Merged.db.
// Those that are up to date stay.
bool CreateTextDatabases(const std::string& outputFolder, LogFunction log);

// A connection deletes its logger.
Database::IDatabaseLogger* NewLogger(LogFunction log);
// Adds a file to ScannedFiles, through a statement that takes its path and time.
bool StoreFileTime(Database::Results& insert, const std::string& path);

}
