// Fills the mods' database from made-up mods and from the game's scenarios.
// usage: mods test <folder with mods> <database, as a full path> <expected dump> <game folder>
//        mods scan <folder to start in> <database, as a full path> <mod folder>...
//        mods dump <database>
#include "Engine/Mods.h"
#include "Engine/Packages.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>

static std::string s_out;

static void Log(const char* message, int level) { s_out += "log " + std::to_string(level) + " " + message + "\n"; }

static std::string Dump(const Database::Connection& database)
{
    std::string out;
    Database::Results tables(nullptr);
    database.Execute(tables, "SELECT name, sql FROM sqlite_master ORDER BY rowid", -1);
    while (tables.Step()) {
        const std::string name = tables.GetText(0), sql = tables.GetText(1) ? tables.GetText(1) : "";
        out += "== " + name + " " + sql + "\n";
        if (sql.compare(0, 12, "CREATE TABLE") != 0 || name == "sqlite_stat1")
            continue;
        // File times differ from one computer to the next.
        const std::string columns = name == "ScannedFiles" ? "FileName" : "*";
        Database::Results rows(nullptr);
        database.Execute(rows, ("SELECT rowid, " + columns + " FROM " + name + " ORDER BY rowid").c_str(), -1);
        while (rows.Step()) {
            for (int i = 0; i < rows.ColumnCount(); ++i) {
                const char* const text = rows.GetText(i);
                out += (i ? "|" : "") + std::string(text ? text : "(null)");
            }
            out += "\n";
        }
    }
    return out;
}

static int Fail(const char* what)
{
    std::printf("FAILED: %s\n%s", what, s_out.c_str());
    return 1;
}

static int Count(const Database::Connection& database, const char* sql)
{
    Database::Results results(nullptr);
    return database.Execute(results, sql, -1) && results.Step() ? results.GetInt(0) : -1;
}

static std::wstring WidePath(const char* path) { return std::wstring(path, path + std::strlen(path)); }

static int Test(char** argv)
{
    std::string expected;
    if (std::FILE* const file = std::fopen(argv[4], "rb")) {
        char part[4096];
        while (const size_t size = std::fread(part, 1, sizeof(part), file))
            expected.append(part, size);
        std::fclose(file);
    }
    if (chdir(argv[2]) != 0)
        return Fail("no folder with mods");
    std::remove(argv[3]);
    for (int run = 0; run < 3; ++run) {
        Engine::ModsDatabase mods;
        if (!mods.Open(WidePath(argv[3]), Log))
            return Fail("open the database");
        Engine::ModFolders folders(mods);
        if (!folders.Add("made up\\") || folders.Add("Made Up\\inside\\") || !folders.Add("other") || !folders.Remove("OTHER\\x"))
            return Fail("the list of folders");
        folders.FindMods();
        if (run == 0 && (s_out += Dump(mods.connection)) != expected)
            return Fail("the made-up mods differ from the original's");
        // Nothing is new the second time, but packed mods are never in the database. The third time, one mod is.
        const int changes[] = {8, 1, 3};
        if (Count(mods.connection, "SELECT count(*) FROM ScannedFiles WHERE HighDateTime > 0") != 7)
            return Fail("the files' times");
        if (run == 1)
            mods.connection.ExecuteMultiple("UPDATE ScannedFiles SET LowDateTime = LowDateTime + 1 WHERE FileName LIKE '%Full%'", -1);
        if (mods.changes != changes[run] || !folders.HasPacked())
            return Fail("the number of changes");
    }
    s_out.clear();
    if (chdir(argv[5]) != 0)
        return Fail("no game folder");
    std::remove(argv[3]);
    OpenGameFiles(false, false);
    Engine::OpenPackages(true);
    Engine::ModsDatabase mods;
    Engine::ModFolders folders(mods);
    std::string cache = argv[3];
    cache = cache.substr(0, cache.find_last_of("\\/"));
    if (!Engine::StartMods(mods, folders, WidePath(cache.c_str()), WidePath((cache + "/no mods").c_str()), Log) || !s_out.empty())
        return Fail("the game's own");
    const int count = Count(mods.connection, "SELECT count(*) FROM Mods WHERE Installed = 1");
    // The Mongols' scenario comes with every copy of the game.
    if (count < 2 || Count(mods.connection, "SELECT count(*) FROM ModEntryPoints") < count
        || Count(mods.connection, "SELECT count(*) FROM ModFiles WHERE EvaluatedPath LIKE 'Tutorials%'") < 2)
        return Fail("the game's own mods");
    std::printf("OK: the made-up mods are the same as the original's; %d of the game's own\n", count);
    return 0;
}

int main(int argc, char** argv)
{
    const std::string mode = argc > 2 ? argv[1] : "";
    if (mode == "test" && argc == 6)
        return Test(argv);
    if (mode == "dump") {
        Database::Connection database;
        if (!database.Open(argv[2], 0x10002))
            return Fail("open the database");
        std::fputs(Dump(database).c_str(), stdout);
        return 0;
    }
    if (mode == "scan" && argc > 3 && chdir(argv[2]) == 0) {
        Engine::ModsDatabase mods;
        s_out += "open " + std::to_string(mods.Open(WidePath(argv[3]), Log)) + "\n";
        Engine::ModFolders folders(mods);
        for (int i = 4; i < argc; ++i)
            s_out += std::string(argv[i][0] == '-' ? "remove " : "add ")
                + std::to_string(argv[i][0] == '-' ? folders.Remove(argv[i] + 1) : folders.Add(argv[i])) + "\n";
        folders.FindMods();
        s_out += "changes " + std::to_string(mods.changes) + " packed " + std::to_string(folders.HasPacked()) + "\n";
        std::fputs(s_out.c_str(), stdout);
        return 0;
    }
    std::printf("See the top of tests/mods.cpp\n");
    return 2;
}
