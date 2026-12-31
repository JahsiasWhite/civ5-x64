// Builds the game's databases from the player's own install, in the game's own steps.
// usage: build_databases <Civ V folder> <output folder> [all]
//
// Makes Civ5CoreDatabase.db, Civ5DebugDatabase.db (the finished rules) and the Localization-*.db files.
// The output folder is a full path. "all" also opens packages that aren't the game's own, as the engine does. The result holds game data, so keep it out of the repo.
#include "Engine/GameDatabases.h"
#include "Engine/LuaHost.h"
#include "Engine/Packages.h"
#include "Database/BinaryIO.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>

static int g_errors;

static void Log(const char* message, int level)
{
    std::printf("%s\n", message);
    g_errors += level == 2;
}

static void LogScript(const char* text) { Log(text, 2); }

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
    if (chdir(argv[1]) != 0) {
        std::printf("FAILED: no folder %s\n", argv[1]);
        return 1;
    }
    OpenGameFiles(false, false);
    Engine::OpenPackages(argc < 4 || std::strcmp(argv[3], "all") != 0);
    // In the game this depends on what the player owns. The tablet interface is never on.
    std::vector<std::string> active;
    for (const Engine::Package& package : Engine::GetPackages()) {
        if (package.IsOfficial() && package.id != "CBE91AF606834326BC7758BB489E509F")
            active.push_back(package.id);
    }
    Engine::SetActivePackages(active);

    // Everything is made anew here.
    std::vector<std::string> names = {"Civ5CoreDatabase.db", "Localization-BaseGame.db", "Localization-Merged.db"};
    for (const Engine::Package& package : Engine::GetPackages())
        names.push_back("Localization-" + package.name + ".db");
    for (const std::string& name : names)
        std::remove((output + "/" + name).c_str());

    Database::Connection rules;
    if (!rules.Open(":memory:", 0x8006))
        return 1;
    rules.SetLogger(Engine::NewLogger(Log));
    // The player's own map scripts aren't looked at.
    if (!Engine::FillDatabase(rules, output, output + "/Maps", Log)) {
        std::printf("FAILED: can't build the rules from %s\n", argv[1]);
        return 1;
    }
    Engine::LoadPackages(rules, Log);
    {
        Engine::LuaHost lua(rules, LogScript);
        Engine::ParseMapScripts(lua, rules, Engine::FindMapScripts(output + "/Maps"));
    }
    if (!Save(rules, output + "/Civ5DebugDatabase.db") || !Engine::CreateTextDatabases(output, Log)) {
        std::printf("FAILED: can't write the databases to %s\n", argv[2]);
        return 1;
    }
    std::printf("%d packages, %d rules files, %d errors\n", (int)Engine::GetPackages().size(),
        Count(rules, "SELECT count(*) FROM ScannedFiles"), g_errors);
    return 0;
}
