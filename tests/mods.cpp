// Fills the mods' database from made-up mods and from the game's scenarios.
// usage: mods test <folder with mods> <database, as a full path> <expected dump> <game folder>
//        mods scan <folder to start in> <database, as a full path> <mod folder>...
//        mods dump <database>
//        mods act <folder to start in> <database> <folder for saved values> <rules database> <script>
//        mods actions <folder with mods.sql and script.txt> <folder for databases> <expected output, or "prepare">
#include "Engine/Mods.h"
#include "Engine/Packages.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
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
        if (!mods.Open(WidePath(argv[3]), "", Log))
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
    Engine::Mods mods;
    const Database::Connection& connection = mods.database.connection;
    std::string cache = argv[3];
    cache = cache.substr(0, cache.find_last_of("\\/"));
    if (!mods.Start(WidePath(cache.c_str()), WidePath((cache + "/no mods").c_str()), WidePath(cache.c_str()), Log) || !s_out.empty())
        return Fail("the game's own");
    const int count = Count(connection, "SELECT count(*) FROM Mods WHERE Installed = 1");
    // The Mongols' scenario comes with every copy of the game.
    if (count < 2 || Count(connection, "SELECT count(*) FROM ModEntryPoints") < count
        || Count(connection, "SELECT count(*) FROM ModFiles WHERE EvaluatedPath LIKE 'Tutorials%'") < 2)
        return Fail("the game's own mods");
    std::printf("OK: the made-up mods are the same as the original's; %d of the game's own\n", count);
    return 0;
}

static Engine::ModList ParseMods(const std::string& text)
{
    Engine::ModList mods;
    for (size_t start = 0; start < text.size();) {
        const size_t end = std::min(text.find(';', start), text.size());
        const std::string part = text.substr(start, end - start);
        const size_t comma = part.rfind(',');
        mods.push_back({part.substr(0, comma), std::atoi(part.c_str() + comma + 1)});
        start = end + 1;
    }
    return mods;
}

static std::string Show(const Engine::ModList& mods)
{
    std::string text;
    for (const Engine::ModId& mod : mods)
        text += (text.empty() ? "" : " ") + mod.id + "," + std::to_string(mod.version);
    return text;
}

// Does one line of a script, whose parts have a tab between them.
static std::string Act(Engine::ModsDatabase& mods, Engine::ModFolders& folders, std::vector<std::string> parts)
{
    parts.resize(5);
    const std::string &what = parts[0], &first = parts[1], &second = parts[2], &third = parts[3];
    const Engine::ModId mod = {first, std::atoi(second.c_str())};
    const char* const value = second.c_str();
    if (what == "activate") return std::to_string(mods.Activate(mod));
    if (what == "enable") return std::to_string(mods.Enable(mod));
    if (what == "disable") return std::to_string(mods.Disable(mod));
    if (what == "deluser") return std::to_string(mods.DeleteUserData(mod));
    if (what == "published") return std::to_string(mods.HasPublishedFile(mod));
    if (what == "candelete") return std::to_string(folders.CanDelete(mod));
    if (what == "folder") return std::to_string(folders.Add(first, second == "1"));
    if (what == "hasactive") return std::to_string(mods.HasActivated());
    if (what == "allact") return std::to_string(mods.AllActivatedHave(first.c_str(), value));
    if (what == "anyact") return std::to_string(mods.AnyActivatedHas(first.c_str(), value));
    if (what == "allen") return std::to_string(mods.AllEnabledHave(first.c_str(), value));
    if (what == "anyen") return std::to_string(mods.AnyEnabledHas(first.c_str(), value));
    if (what == "latest") return std::to_string(mods.GetLatestVersion(first.c_str()));
    if (what == "perform") return std::to_string(mods.PerformActions(first.c_str()));
    if (what == "library") return mods.library;
    if (what == "deactivate") {
        mods.DeactivateAll();
        return "";
    }
    if (what == "user") {
        Database::Connection data;
        return std::to_string(mods.OpenUserData(mod, data, third == "1"));
    }
    if (what == "read") {
        std::string text;
        const bool good = mods.ReadModFile(mod, third, text);
        return std::to_string(good) + " " + std::to_string(text.size()) + (text.empty() ? "" : " " + text);
    }
    const Engine::ModList none;
    if (what == "refs" || what == "needed") {
        Engine::ModQueries queries(mods.connection, none, none);
        const Engine::ModId one = ParseMods(first)[0];
        return Show(what == "refs" ? queries.GetReferences(one, ParseMods(second)) : queries.GetNeeded(one, ParseMods(second)));
    }
    const Engine::ModList installed = ParseMods(first), usual = ParseMods(second), list = ParseMods(third);
    Engine::ModQueries queries(mods.connection, installed, usual);
    if (what == "check") return std::to_string(queries.Check(list));
    if (what == "order") return Show(queries.GetOrder(list));
    if (what == "packages") return Show(queries.GetPackages(list));
    return "?";
}

static bool Play(char** argv, std::string& out)
{
    Engine::ModsDatabase mods;
    Engine::ModFolders folders(mods);
    Database::Connection rules;
    std::FILE* const script = std::fopen(argv[6], "rb");
    if (!script || chdir(argv[2]) != 0 || !rules.Open(argv[5], 6))
        return false;
    mods.rules = &rules;
    out = "open " + std::to_string(mods.Open(WidePath(argv[3]), argv[4], Log)) + "\n";
    char line[9000];
    while (std::fgets(line, sizeof(line), script)) {
        std::vector<std::string> parts(1);
        for (const char* at = line; *at && *at != '\n'; ++at) {
            if (*at == '\t')
                parts.emplace_back();
            else if (*at != '\r')
                parts.back() += *at;
        }
        s_out.clear();
        const std::string answer = Act(mods, folders, parts);
        out += s_out + parts[0] + (answer.empty() ? "" : " ") + answer + "\n";
    }
    std::fclose(script);
    return true;
}

static std::string DumpFile(const std::string& path)
{
    Database::Connection database;
    return database.Open(path.c_str(), 0x10002) ? Dump(database) : "no file\n";
}

static bool Read(const std::string& path, std::string& text)
{
    std::FILE* const file = std::fopen(path.c_str(), "rb");
    if (!file)
        return false;
    char part[4096];
    while (const size_t size = std::fread(part, 1, sizeof(part), file))
        text.append(part, size);
    std::fclose(file);
    return true;
}

// What made-up mods need and do, against what the original does. Takes the folder with the mods, one for databases and the expected output;
// with "prepare", only makes the databases.
static int Actions(const std::string& folder, const std::string& output, const char* expectedFile)
{
    std::string mods = output + "/mods.db", rules = output + "/rules.db", script = folder + "/script.txt", sql, expected, out;
    if (!Read(folder + "/mods.sql", sql))
        return Fail("read mods.sql");
    for (const std::string& old : {mods, rules, output + "/base-1.db", output + "/needs-1.db"})
        std::remove(old.c_str());
    {
        Engine::ModsDatabase database;
        Database::Connection table;
        if (!database.Open(WidePath(mods.c_str()), "", Log) || !database.connection.ExecuteMultiple(sql.c_str(), -1)
            || !table.Open(rules.c_str(), 6) || !table.Execute("CREATE TABLE T(A integer, B text)", -1))
            return Fail("make the databases");
    }
    if (std::strcmp(expectedFile, "prepare") == 0)
        return 0;
    std::string place = folder, values = output;
    char* const arguments[] = {nullptr, nullptr, &place[0], &mods[0], &values[0], &rules[0], &script[0]};
    if (!Play(const_cast<char**>(arguments), out))
        return Fail("run the script");
    out += DumpFile(rules) + DumpFile(output + "/base-1.db");
    if (!Read(expectedFile, expected) || out != expected) {
        std::fputs(out.c_str(), stdout);
        return Fail("the actions differ from the original's");
    }
    std::printf("OK: made-up mods do the same as with the original\n");
    return 0;
}

int main(int argc, char** argv)
{
    const std::string mode = argc > 2 ? argv[1] : "";
    if (mode == "test" && argc == 6)
        return Test(argv);
    if (mode == "act" && argc == 7) {
        std::string out;
        if (!Play(argv, out))
            return Fail("open the script, the folder and the rules");
        std::fputs(out.c_str(), stdout);
        return 0;
    }
    if (mode == "actions" && argc == 5)
        return Actions(argv[2], argv[3], argv[4]);
    if (mode == "dump") {
        Database::Connection database;
        if (!database.Open(argv[2], 0x10002))
            return Fail("open the database");
        std::fputs(Dump(database).c_str(), stdout);
        return 0;
    }
    if (mode == "scan" && argc > 3 && chdir(argv[2]) == 0) {
        Engine::ModsDatabase mods;
        s_out += "open " + std::to_string(mods.Open(WidePath(argv[3]), "", Log)) + "\n";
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
