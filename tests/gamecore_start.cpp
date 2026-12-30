// Starts the gameplay DLL as the engine does, with the game's databases, and calls its scripts both ways.
// usage: gamecore_start <game folder> <databases folder, as a full path>
#include "gamecore_run.h"
#include "CvEnumSerialization.h"
#include "ICvDLLScriptSystem.h"

static void Log(const char* text)
{
    std::printf("  %s\n", text);
    g_passed = false;
}

// The DLL keeps a place for every ID, unused ones too.
static int CountRows(const Database::Connection& database, const char* table)
{
    Database::Results results;
    const std::string query = std::string("select max(ID) + 1 from ") + table;
    return database.Execute(results, query.c_str()) && results.Step() ? results.GetInt(0) : -1;
}

static const char* const events = R"(
GameEvents.TestSum.Add(function(a, b) return a + b end)
GameEvents.TestSum.Add(function(a, b) return a * b end)
GameEvents.TestTypes.Add(function(a, b, c, d, e)
  called = true
  return a == true and b == "text" and c == 7 and d == 0.5 and e == nil
end)
GameEvents.TestBoth.Add(function() return true end)
GameEvents.TestBoth.Add(function() return false end)
local function gone() return true end
GameEvents.TestGone.Add(gone)
GameEvents.TestGone.Remove(gone)
assert(GameEvents.TestGone.Count() == 0 and GameEvents.TestBoth.Count() == 2)
LuaEvents.Told.Add(function(value) told = value end)
LuaEvents.Told(5)
assert(told == 5)
)";

// Runs in a thread that the DLL makes, with its own functions.
static const char* const scripts = R"(
assert(Game and Map and Players and Teams and Fractal and MapModData)
assert(GameInfoTypes.UNIT_SETTLER == GameInfo.Units.UNIT_SETTLER.ID)
assert(PlotTypes.PLOT_OCEAN == 3)
LuaEvents.Told(6)
)";

static void RunScript(ICvEngineScriptSystem1* system, lua_State* L, const char* text, const char* name)
{
    Check(luaL_loadstring(L, text) == 0 && system->CallFunction(L, 0, 0), name);
}

static void CheckScripts(Engine::LuaHost& lua)
{
    ICvEngineScriptSystem1* system = GetEngineScriptSystem();
    lua_State* interfaceThread = system->CreateLuaThread("Interface");
    lua.GiveGameEvents(interfaceThread);
    RunScript(system, interfaceThread, events, "a script that adds to GameEvents");
    lua_State* thread = system->CreateLuaThread("Rules");
    RunScript(system, thread, scripts, "a script that uses the DLL's functions");
    lua_getglobal(interfaceThread, "told");
    Check(lua_tointeger(interfaceThread, -1) == 6, "scripts share LuaEvents");

    ICvEngineScriptSystemArgs1* arguments = system->CreateArgs();
    arguments->Push(3);
    arguments->Push(4);
    int sum = 100;
    Check(system->CallAccumulator("TestSum", arguments, sum) && sum == 119, "GameEvents that add up");
    float total = 0.5f;
    Check(system->CallAccumulator("TestSum", arguments, total) && total == 19.5f, "the same with fractions");
    system->DestroyArgs(arguments);

    arguments = system->CreateArgs(20);
    arguments->Push(true);
    arguments->Push("text and more", 4);
    arguments->Push(7);
    arguments->Push(0.5f);
    arguments->PushNULL();
    char* text = nullptr;
    int number = 0;
    Check(arguments->Count() == 5 && arguments->GetString(1, text) && std::strcmp(text, "text") == 0
        && !arguments->GetInt(1, number) && arguments->GetType(5) == ICvEngineScriptSystemArgs1::ARGTYPE_NONE, "arguments");
    bool value = false;
    Check(system->CallTestAll("TestTypes", arguments, value) && value, "GameEvents get every type of argument");
    // Call's own result is the last list's, and the engine's is empty.
    lua_pushnil(interfaceThread);
    lua_setglobal(interfaceThread, "called");
    Check(system->CallHook("TestTypes", arguments, value) && !value, "a hook");
    lua_getglobal(interfaceThread, "called");
    Check(lua_toboolean(interfaceThread, -1) != 0, "a hook reaches the script");
    system->DestroyArgs(arguments);

    value = false;
    Check(system->CallTestAny("TestBoth", nullptr, value) && value, "any function gives true");
    Check(system->CallTestAll("TestBoth", nullptr, value) && !value, "all functions give true");
    Check(!system->CallHook("NobodyListens", nullptr, value), "an event without functions");
    system->FreeLuaThread(thread);
    system->FreeLuaThread(interfaceThread);
}

int main(int argc, char** argv)
{
    if (argc != 3)
        return std::printf("usage: gamecore_start <game folder> <databases folder>\n"), 1;
    LOGFILEMGR.DisableLogging(); // as config.ini's default does
    if (!StartEngine(argv[1], argv[2], "gamecore_start"))
        return 1;
    {
        Database::Connection& rules = g_databases->m_kRules;
        Engine::LuaHost lua(rules, Log);
        ICvGameContext1* context = StartDLL(lua, argv[2], "gamecore_start");
        if (!context)
            return 1;

        const struct { const char* table; int count; } counts[] = {
            {"Units", context->GetNumUnitInfos()}, {"Buildings", context->GetNumBuildingInfos()},
            {"Technologies", context->GetNumTechInfos()}, {"Civilizations", context->GetNumCivilizationInfos()},
            {"Policies", context->GetNumPolicyInfos()}, {"UnitPromotions", context->GetNumPromotionInfos()},
            {"Resources", context->GetNumResourceInfos()}, {"Improvements", context->GetNumImprovementInfos()},
            {"Terrains", context->GetNumTerrainInfos()}, {"Features", context->GetNumFeatureInfos()},
            {"Eras", context->GetNumEraInfos()}, {"Worlds", context->GetNumWorldInfos()},
            {"MinorCivilizations", context->GetNumMinorCivInfos()},
        };
        for (const auto& count : counts) {
            const int rows = CountRows(rules, count.table);
            std::printf("%s: %d\n", count.table, count.count);
            Check(rows > 0 && rows == count.count, count.table);
        }
        Check(context->GetMAX_CITY_HIT_POINTS() == 200 && context->GetNUM_CITY_PLOTS() == 37, "defines");

        ICvPreGame1* pregame = context->GetPreGame();
        Check(pregame->versionString() == "UNKNOWN_VERSION FINAL_RELEASE", "the version");
        Check(pregame->mapScriptName() == "Assets\\Maps\\Continents.lua", "the map script from config.ini's defaults");
        Check(pregame->worldSize() == context->GetInfoTypeForString("WORLDSIZE_SMALL"), "the world size");
        Check(pregame->syncRandomSeed() != 0 && pregame->mapRandomSeed() != 0, "random seeds");
        delete pregame;

        CheckScripts(lua);
        context->Uninit();
    }
    return Finish("Gameplay DLL start");
}
