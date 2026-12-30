// The steps the engine takes to build the game's databases from its XML files. OpenGameFiles and OpenPackages come first.
#pragma once
#include <string>
#include "Database/Connection.h"
#include "Database/Results.h"

namespace Engine {

// Gets every message of the databases. Level 2 is an error.
typedef void (*LogFunction)(const char* message, int level);

// Civ5CoreDatabase.db: the rules without the packages' own additions.
bool CreateCoreDatabase(Database::Connection& database, LogFunction log);
// Adds what the active packages list in their manifests.
bool LoadPackages(Database::Connection& database, LogFunction log);

// Localization-BaseGame.db, one database for each package with texts, and Localization-Merged.db.
bool CreateTextDatabases(const std::string& outputFolder, LogFunction log);

// A connection deletes its logger.
Database::IDatabaseLogger* NewLogger(LogFunction log);
// Adds a file to ScannedFiles, through a statement that takes its path and time.
bool StoreFileTime(Database::Results& insert, const std::string& path);

}
