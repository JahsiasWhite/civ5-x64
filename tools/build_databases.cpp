// Builds the game's databases from the player's own install, in the game's own steps.
// usage: build_databases <Civ V folder> <output folder> [all]
//
// Makes Civ5CoreDatabase.db, Civ5DebugDatabase.db (the finished rules) and the Localization-*.db files.
// "all" also uses packages that aren't the game's own. The result holds game data, so keep it out of the repo.
#include "Engine/GameDatabases.h"
#include "Database/BinaryIO.h"
#include <cstdio>
#include <cstring>

static int g_errors;

static void Log(const char* message, int level)
{
    std::printf("%s\n", message);
    g_errors += level == 2;
}

static bool Save(Database::Connection& database, const std::string& path)
{
    std::remove(path.c_str());
    Database::BinaryIO file(path.c_str());
    return file.Save(database);
}

static int Count(Database::Connection& database, const char* sql)
{
    Database::Results results;
    return database.Execute(results, sql, -1) && results.Step() ? results.GetInt(0) : 0;
}

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::printf("usage: build_databases <Civ V folder> <output folder> [all]\n");
        return 2;
    }
    const std::string output = argv[2];
    const Engine::GameFiles files(argv[1], argc < 4 || std::strcmp(argv[3], "all") != 0);

    Database::Connection rules;
    if (!rules.Open(":memory:", 0x8006))
        return 1;
    rules.SetLogger(Engine::NewLogger(Log));
    if (!Engine::CreateCoreDatabase(rules, files, Log) || !Save(rules, output + "/Civ5CoreDatabase.db")) {
        std::printf("FAILED: can't build the rules from %s\n", argv[1]);
        return 1;
    }
    Engine::LoadPackages(rules, files, Log);
    if (!Save(rules, output + "/Civ5DebugDatabase.db") || !Engine::CreateTextDatabases(files, output, Log)) {
        std::printf("FAILED: can't write the databases to %s\n", argv[2]);
        return 1;
    }
    std::printf("%d packages, %d rules files, %d errors\n", (int)files.Packages().size(),
        Count(rules, "SELECT count(*) FROM ScannedFiles"), g_errors);
    return 0;
}
