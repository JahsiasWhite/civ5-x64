// Checks the saved rules database: its art tables, what map scripts add, and how the engine tells that a saved database is up to date.
// usage: rules_database <game folder> <databases folder, as a full path>
#include "Engine/GameDatabases.h"
#include "Engine/LuaHost.h"
#include "Engine/Packages.h"
#include "Database/BinaryIO.h"
#include "Database/Results.h"
#include <windows.h>
#include <cctype>
#include <cstdio>
#include <unistd.h>

static bool g_passed = true;
static void Check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        g_passed = false;
    }
}

static void Log(const char* message, int) { std::printf("%s\n", message); }

static int Count(Database::Connection& database, const std::string& from)
{
    Database::Results results;
    return database.Execute(results, ("SELECT count(*) FROM " + from).c_str(), -1) && results.Step() ? results.GetInt(0) : -1;
}

static bool Copy(const std::string& from, const std::string& to)
{
    std::FILE* in = std::fopen(from.c_str(), "rb");
    std::FILE* out = in ? std::fopen(to.c_str(), "wb") : nullptr;
    if (!out)
        return false;
    std::vector<char> data(1 << 20);
    while (const size_t count = std::fread(data.data(), 1, data.size(), in))
        std::fwrite(data.data(), 1, count, out);
    std::fclose(in);
    return std::fclose(out) == 0;
}

// The browser gives file names in small letters.
static bool Has(const std::string& name, const char* part)
{
    std::string small;
    for (const char c : name)
        small += (char)std::tolower((unsigned char)c);
    return small.find(part) != std::string::npos;
}

// Every way a map script can describe itself.
static const char* const mapScripts[][2] = {
    {"full", R"(
include("FLuaVector")
assert(math.floor(1.5) == 1 and not io and not debug and not rawget)
assert(loadstring("return 7")() == 7 and GameInfo.Units[0])
shared = (shared or 0) + 1
function GetMapScriptInfo()
    return {
        Name = "N" .. shared, Description = "D", IsAdvancedMap = false, SupportsSinglePlayer = 0, SupportsMultiplayer = true,
        DefaultCityStates = 5, Hidden = 1, IconIndex = 3, IconAtlas = "A",
        CustomOptions = {
            {Name = "First", Description = "Help", ReadOnly = true, Hidden = true, DefaultValue = 2, SortPriority = -9,
                Values = {"One", {"Two", "Two's help"}, 3, {"Four"}}},
            {DefaultValue = true}, {},
            named = {Name = "Last", Values = "none"},
        },
        RequiredDLC = {"P1", "P2"},
    }
end)"},
    {"plain.name", "function GetMapScriptInfo() return 1 end"},
    {"table", "GetMapScriptInfo = {Name = 'T' .. tostring(shared)}"},
    {"silent", "x = 1"},
    {"broken", "x = = 1"},
    {"failing", "function GetMapScriptInfo() error('no') end"},
};

static std::vector<std::string> g_scriptLog;
static void LogScript(const char* text) { g_scriptLog.push_back(text); }

// All rows of a query, with | between the values.
static std::string GetRows(Database::Connection& database, const char* sql, int columns)
{
    std::string text;
    Database::Results results;
    Check(database.Execute(results, sql, -1), sql);
    while (results.Step()) {
        for (int i = 0; i < columns; ++i) {
            const char* value = results.GetText(i);
            text += std::string(value ? value : "-") + "|";
        }
        text += "\n";
    }
    return text;
}

static void CheckMapScripts(const std::string& folder)
{
    Database::Connection rules;
    rules.Open(":memory:", 0x8006);
    rules.SetLogger(Engine::NewLogger(Log));
    Check(Engine::LoadCoreDatabase(rules, folder), "load the saved database for map scripts");
    std::vector<std::string> files;
    for (const auto& script : mapScripts) {
        files.push_back(folder + "/" + script[0] + ".lua");
        std::FILE* file = std::fopen(files.back().c_str(), "wb");
        Check(file && std::fputs(script[1], file) >= 0 && std::fclose(file) == 0, "write a map script");
    }
    {
        Engine::LuaHost lua(rules, LogScript);
        Check(Engine::ParseMapScripts(lua, rules, files), "parse map scripts");
    }
    Check(GetRows(rules, "SELECT Name, Description, IsAdvancedMap, SupportsSinglePlayer, SupportsMultiplayer, DefaultCityStates, "
        "Hidden, IconIndex, IconAtlas, FolderType FROM MapScripts ORDER BY rowid", 10)
        == "N1|D|0|0|1|5|1|3|A|-|\nplain.name|-|1|1|1|-|0|0|WORLDTYPE_ATLAS|-|\nTnil|-|1|1|1|-|0|0|WORLDTYPE_ATLAS|-|\n", "map scripts' rows");
    Check(GetRows(rules, "SELECT OptionID, Name, Description, ReadOnly, Hidden, DefaultValue, SortPriority FROM MapScriptOptions "
        "ORDER BY rowid", 7) == "1|First|Help|1|1|2|-9|\n2|Option 1|-|0|0|1|0|\n3|Option 2|-|0|0|0|0|\nnamed|Last|-|0|0|0|0|\n",
        "map scripts' options");
    Check(GetRows(rules, "SELECT OptionID, Name, Description, Value, SortIndex FROM MapScriptOptionPossibleValues ORDER BY rowid", 5)
        == "1|One|-|1|1|\n1|Two|Two's help|2|2|\n1|Four|-|4|4|\n", "map scripts' values");
    Check(GetRows(rules, "SELECT PackageID FROM MapScriptRequiredDLC ORDER BY rowid", 1) == "P1|\nP2|\n", "map scripts' packages");
    int syntax = 0, failed = 0;
    for (const std::string& line : g_scriptLog) {
        std::printf("%s\n", line.c_str());
        syntax += line.find("Syntax Error: ") == 0;
        failed += line.find("Runtime Error: ") == 0 && Has(line, ":1: no");
    }
    Check(syntax == 1 && failed == 1, "map scripts with errors");
}

static bool IsOnDisk(const std::string& file)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    return GetFileAttributesExA(file.c_str(), GetFileExInfoStandard, &data) != 0;
}

int main(int argc, char** argv)
{
    if (argc != 3 || chdir(argv[1]) != 0)
        return 2;
    const std::string folder = argv[2];
    OpenGameFiles(false, false);
    Engine::OpenPackages(true);
    std::vector<std::string> active;
    for (const Engine::Package& package : Engine::GetPackages()) {
        if (package.IsOfficial() && package.id != "CBE91AF606834326BC7758BB489E509F")
            active.push_back(package.id);
    }
    Engine::SetActivePackages(active);

    Database::Connection rules;
    rules.Open(":memory:", 0x8006);
    rules.SetLogger(Engine::NewLogger(Log));
    Check(Engine::LoadCoreDatabase(rules, folder), "load the saved database");
    for (const char* table : {"UnitInfos", "UnitInfoMemberInfos", "UnitMemberInfos", "UnitMemberCombats", "UnitMemberCombatWeapons",
             "StrategicView", "LandmarkTypes", "Landmarks"}) {
        const int count = Count(rules, std::string("ArtDefine_") + table);
        std::printf("%s: %d\n", table, count);
        Check(count > 0, table);
    }
    Check(Count(rules, "ArtDefine_UnitMemberCombats WHERE UnitMemberType NOT IN (SELECT Type FROM ArtDefine_UnitMemberInfos)") == 0,
        "every member that fights has a look");
    // The file says 0.5f and 0.75.f.
    Check(Count(rules, "ArtDefine_UnitMemberCombats WHERE UnitMemberType = 'ART_DEF_UNIT_MEMBER_CAVALRY' AND TurnRateMin = 0.5 "
        "AND TurnRateMax = 0.75") == 1, "numbers with a letter after them");

    const std::vector<std::string> all = Engine::GetCoreFiles();
    Check(Count(rules, "ScannedFiles") == (int)all.size(), "number of files");
    const std::vector<std::string> scripts = Engine::FindMapScripts(folder + "/Maps");
    std::printf("%d files, %d map scripts\n", (int)all.size(), (int)scripts.size());
    Check(!scripts.empty(), "map scripts");

    CheckMapScripts(folder);
    Database::Connection finished((folder + "/Civ5DebugDatabase.db").c_str(), 1);
    // Scripts that don't describe themselves have no row.
    int described = 0;
    for (const std::string& script : scripts) {
        std::string text;
        described += ReadGameFile(script.c_str(), text) && text.find("GetMapScriptInfo") != std::string::npos;
    }
    Check(described > 0 && Count(finished, "MapScripts") == described, "map scripts in the finished database");
    Check(Count(finished, "MapScripts WHERE FileName LIKE '%/%'") == 0, "map scripts' paths");
    Check(Count(finished, "MapScriptOptions WHERE FileName NOT IN (SELECT FileName FROM MapScripts)") == 0
        && Count(finished, "MapScriptOptions") > 0 && Count(finished, "MapScriptOptionPossibleValues") > 0, "map scripts' options");

    // Files that aren't on the disk by their stored path never count as up to date.
    std::vector<std::string> files;
    Database::Results remove;
    Check(rules.Execute(remove, "DELETE FROM ScannedFiles WHERE Path = ?", -1), "remove files");
    for (const std::string& file : all) {
        if (IsOnDisk(file)) {
            files.push_back(file);
        } else {
            remove.Bind(1, file.c_str(), true);
            remove.Execute();
            remove.Reset();
        }
    }
    const std::string path = folder + "/rules_database.db";
    const auto isCurrent = [&](const std::vector<std::string>& list, bool checkVersion) {
        std::remove(path.c_str());
        return Database::BinaryIO(path.c_str()).Save(rules) && Engine::IsCacheCurrent(path, list, checkVersion);
    };
    Check(isCurrent(files, true), "up to date");
    files.push_back(scripts[0]);
    Check(!isCurrent(files, true), "one more file");
    files.pop_back();
    rules.Execute("UPDATE ScannedFiles SET DateTime = DateTime + 1 WHERE rowid = (SELECT max(rowid) FROM ScannedFiles)", -1);
    Check(!isCurrent(files, true), "a file with another time");
    rules.Execute("UPDATE ScannedFiles SET DateTime = DateTime - 1 WHERE rowid = (SELECT max(rowid) FROM ScannedFiles)", -1);
    rules.Execute("UPDATE ApplicationInfo SET Version = 'other'", -1);
    Check(!isCurrent(files, true), "another version");
    Check(isCurrent(files, false), "another version, not checked");
    Check(!Engine::IsCacheCurrent(folder + "/none.db", files, true), "no database");

    // The text databases that are up to date stay. Three map packs have no text: merging makes empty files for them, so
    // what is merged is only up to date after the second time.
    const std::string texts = folder + "/rules_database";
    CreateDirectoryW(Wide(texts.c_str()).c_str(), nullptr);
    for (const std::string& file : Engine::ListFolder(texts, "*.db"))
        std::remove(file.c_str());
    for (const std::string& file : Engine::ListFolder(folder, "Localization-*.db")) {
        const std::string name = file.substr(file.find_last_of("\\/"));
        if (!Has(file, "rules_database") && !Has(name, "merged") && !Has(name, "maps"))
            Check(Copy(file, texts + name), name.c_str());
    }
    const auto times = [&](const char* pattern) {
        std::string text;
        for (const std::string& file : Engine::ListFolder(texts, pattern)) {
            WIN32_FILE_ATTRIBUTE_DATA data = {};
            GetFileAttributesExA(file.c_str(), GetFileExInfoStandard, &data);
            text += file + " " + std::to_string(data.ftLastWriteTime.dwHighDateTime) + " " + std::to_string(data.ftLastWriteTime.dwLowDateTime) + "\n";
        }
        return text;
    };
    const std::string base = times("*BaseGame.db");
    Check(Engine::CreateTextDatabases(texts, Log) && Engine::CreateTextDatabases(texts, Log), "text databases");
    Check(!base.empty() && times("*BaseGame.db") == base, "the base game's texts stay");
    const std::string merged = times("*.db");
    Check(Has(merged, "merged") && Engine::CreateTextDatabases(texts, Log) && times("*.db") == merged, "all texts stay");
    std::printf(g_passed ? "Rules database test: passed\n" : "Rules database test: failed\n");
    return g_passed ? 0 : 1;
}
