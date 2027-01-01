// Switches each of the game's scenarios on and off from Lua, and uses the other functions of Modding.
// usage: mod_switching <game folder> <folder for databases, as a full path> [first scenario] [last scenario]
#include "Engine/LuaHost.h"
#include "Engine/Mods.h"
#include "Engine/Packages.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
extern "C" {
#include "lua.h"
#include "lauxlib.h"
}

namespace Localization {
bool Initialize(const wchar_t* icuData, Database::Connection& database, const char* languageTable, const char* language, bool localizedText);
}

extern bool g_bCacheOff_004a5850;

static std::string s_log;
static void Log(const char* text, int level) { s_log += level > 0 ? std::string(text) + "\n" : ""; }
static void LogScript(const char* text) { Log(text, 2); }

static int Fail(const std::string& what)
{
    std::printf("FAILED: %s\n%s", what.c_str(), s_log.c_str());
    return 1;
}

// Every table of the rules
static std::string Dump(const Database::Connection& database)
{
    std::string out;
    Database::Results tables(nullptr);
    database.Execute(tables, "SELECT name FROM main.sqlite_master WHERE type = 'table' ORDER BY name", -1);
    while (tables.Step()) {
        const std::string name = tables.GetText(0);
        out += "== " + name + "\n";
        Database::Results rows(nullptr);
        database.Execute(rows, ("SELECT * FROM main.\"" + name + "\" ORDER BY rowid").c_str(), -1);
        while (rows.Step()) {
            for (int i = 0; i < rows.ColumnCount(); ++i) {
                const char* const text = rows.GetText(i);
                out += std::string(text ? text : "(null)") + "|";
            }
            out += "\n";
        }
    }
    return out;
}

static const char* const s_start = R"(
for unit in GameInfo.Units() do assert(unit.Cost) end
assert(GameInfo.Units.UNIT_SETTLER and #Modding.GetActivatedMods() == 0)
scenarios = {}
for row in Modding.GetInstalledFiraxisScenarios() do table.insert(scenarios, row) end
assert(#scenarios > 0)
local id, version = scenarios[1].ModID, scenarios[1].Version
assert(Modding.GetLatestInstalledModVersion(id) == tonumber(version) and Modding.GetLatestInstalledModVersion("none") == -1)
assert(Modding.GetModProperty(id, version, "FiraxisScenario") == "1" and Modding.GetModProperty(id, version, "none") == nil)
assert(Modding.GetModProperties(id, version).Name == Modding.GetInstalledModDetails(id, version).Name)
assert(not Modding.IsModInstalled(id, version) and not Modding.IsModInstalled(id))
assert(Modding.GetInstalledMods()[1] == nil and Modding.GetInstalledMods()[2].ID)
assert(Modding.CanEnableMod(id, version) == 0 and Modding.CanEnableMod({{id, version}, {id, version}})[2] == 0)
assert(#Modding.GetEnabledModsByActivationOrder() == 0 and Modding.EnableMod(id, version))
assert(Modding.GetEnabledModsByActivationOrder()[1].ModId == id and Modding.CanEnableMod(id, version) == 2)
assert(Modding.GetModsRequiredToDisableMod(id, version)[1].ModId == id and #Modding.GetModsRequiredToDisableMod(id, version) == 1)
assert(Modding.AllEnabledModsContainPropertyValue("FiraxisScenario", "1") and not Modding.AnyEnabledModsContainPropertyValue("Name", "none"))
assert(Modding.DisableMod(id, version) and not Modding.CanDeleteMod(id, version) and not Modding.CanUnsubscribeMod(id, version))
local _, point = next(scenarios)
local file = Modding.GetEvaluatedFilePath(id, version, point.File)
assert(file.Path == point.File and #file.EvaluatedPath > #file.Path)
local name, description = Modding.GetDlcNameDescriptionKeys("{8871E748-29A4-4910-8C57-8C99E32D0167}")
assert(name == "TXT_KEY_8871E74829A449108C578C99E32D0167_NAME" and description == "TXT_KEY_8871E74829A449108C578C99E32D0167_DESCRIPTION")
assert(Modding.GetSystemProperty("Test") == nil)
Modding.SetSystemProperty("Test", "a")
assert(Modding.GetSystemProperty("Test") == "a")
assert(#Modding.GetMapFiles() > 0 and Modding.GetMapFiles()[1].File:lower():find("%.civ5map$"))
assert(type(Modding.GetModAssociations(id, version)) == "table" and type(Modding.GetDlcAssociations(id, version)) == "table")

Modding.DeleteUserData("test", 1)
assert(not Modding.HasUserData("test", 1) and Modding.OpenUserData("test", 1, true) == nil)
local data = Modding.OpenUserData("test", 1)
assert(data.GetValue("a") == nil and data.SetValue("a", 1.5) and data.SetValue("b", "text") and data.SetValue("c", true))
assert(data.GetValue("a") == 1.5 and data.GetValue("b") == "text" and data.GetValue("c") == 1)
assert(data.SetValue("b", nil) and data.GetValue("b") == nil)
assert(not pcall(data.SetValue, "a", {}) and not pcall(data.GetValue, "a", 1, 2))
for row in data.Query("SELECT Value FROM SimpleValues WHERE Name = ?", "a") do assert(row.Value == 1.5) end
data = nil
collectgarbage()
assert(Modding.HasUserData("test", 1) and Modding.DeleteUserData("test", 1) and not Modding.HasUserData("test", 1))
)";

static const char* const s_activate = R"(
local id, version = scenarios[number].ModID, scenarios[number].Version
assert(Modding.ActivateSpecificMod(id, version) == true)
assert(Modding.ActivateSpecificMod(id, version) == nil)
assert(#Modding.GetActivatedMods() == 1 and Modding.GetActivatedMods()[1].ID == id)
assert(Modding.GetActivatedModVersion(id) == tonumber(version))
assert(Modding.AllActivatedModsContainPropertyValue("FiraxisScenario", "1"))
local count = 0
for row in Modding.GetActivatedModEntryPoints("Custom") do count = count + 1 assert(row.ModID == id) end
assert(count > 0)
name = Modding.GetModProperty(id, version, "Name")
for row in DB.Query("SELECT ID, Type, Combat, Cost FROM Units") do
    local unit = GameInfo.Units[row.ID]
    assert(unit.Type == row.Type and unit.Combat == row.Combat and unit.Cost == row.Cost)
end
for row in DB.Query("SELECT Text FROM Language_en_US WHERE Tag = 'TXT_KEY_UNIT_SETTLER'") do
    assert(Locale.ConvertTextKey("TXT_KEY_UNIT_SETTLER") == row.Text)
end
)";

static const char* const s_deactivate = R"(
assert(Modding.DeactivateMods() and #Modding.GetActivatedMods() == 0 and GameInfo.Units.UNIT_SETTLER)
assert(Locale.ConvertTextKey("TXT_KEY_UNIT_SETTLER") == "Settler")
)";

static bool Run(lua_State* L, const char* script)
{
    if (luaL_loadstring(L, script) == 0 && lua_pcall(L, 0, 0, 0) == 0)
        return true;
    s_log += std::string(lua_tostring(L, -1)) + "\n";
    return false;
}

static int s_leaves, s_reloads;

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3)
        return Fail("usage: mod_switching <game folder> <folder for databases>");
    const std::string game = argv[1], output = argv[2];
    if (chdir(game.c_str()) != 0)
        return Fail("the game's folder");
    std::remove((output + "/Civ5ModsDatabase.db").c_str());
    OpenGameFiles(false, false);
    Engine::OpenPackages(true);

    Database::Connection rules;
    g_bCacheOff_004a5850 = true;
    if (!rules.Open(":memory:", 0x8006) || !Engine::CreateCoreDatabase(rules, output, Log) || !Engine::CreateTextDatabases(output, Log))
        return Fail("make the rules");
    if (g_bCacheOff_004a5850)
        return Fail("trust the saved rules again");
    Database::Connection texts((output + "/Localization-Merged.db").c_str(), 1);
    const std::string icu = game + "/Locale/icudt44l.dat";
    if (!Localization::Initialize(std::wstring(icu.begin(), icu.end()).c_str(), texts, "Languages", "en_US", true))
        return Fail("start the localization library");

    Engine::LuaHost host(rules, LogScript);
    const std::wstring folder(output.begin(), output.end());
    Engine::Mods mods;
    mods.database.rules = &rules;
    mods.userMaps = output + "/Maps";
    mods.leaveGame = [] { ++s_leaves; };
    mods.reloadGameCore = [] { ++s_reloads; };
    if (!mods.Start(folder, folder + L"/no mods", folder, Log))
        return Fail("open the mods");
    host.SetMods(&mods);
    lua_State* const L = host.CreateThread("Test");
    if (!mods.DeactivateMods() || s_leaves != 1 || s_reloads != 1)
        return Fail("the first rules");
    texts.Close(); // the texts come with the rules now, and the file is replaced with each switch
    const std::string plain = Dump(rules);
    if (!mods.DeactivateMods() || s_leaves != 1)
        return Fail("nothing changes the second time");
    if (!Run(L, s_start))
        return Fail("before a mod is on");
    lua_getglobal(L, "scenarios");
    const int count = (int)lua_objlen(L, -1);
    lua_pop(L, 1);
    const int first = argc > 3 ? std::atoi(argv[3]) : 1, last = std::min(count, argc > 4 ? std::atoi(argv[4]) : count);
    int changed = 0;
    for (int i = first; i <= last; ++i) {
        lua_pushinteger(L, i);
        lua_setglobal(L, "number");
        if (!Run(L, s_activate))
            return Fail("switch on scenario " + std::to_string(i));
        lua_getglobal(L, "name");
        const std::string name = lua_tostring(L, -1);
        lua_pop(L, 1);
        const bool differs = Dump(rules) != plain;
        changed += differs;
        std::printf("%s: %s\n", name.c_str(), differs ? "changes the rules" : "the same rules");
        if (!Run(L, s_deactivate))
            return Fail("switch off " + name);
        if (Dump(rules) != plain)
            return Fail("the rules after " + name);
    }
    if (changed == 0)
        return Fail("no scenario changes the rules");
    std::printf("OK: %d of %d scenarios\n%s", last - first + 1, count, s_log.c_str());
    return 0;
}
