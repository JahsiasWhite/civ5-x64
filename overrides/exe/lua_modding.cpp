// The Modding library: f_0076a770, f_00766510, f_00768e10 and the files each function names.
#include "lua_calls.h"
#include "Database/Lua.h"
#include "Database/Results.h"
#include "Engine/Mods.h"
#include <cctype>
#include <new>
#include <windows.h>

int l_QueryIterator_006e3c90(lua_State* L);

using Database::Scripting::Lua;
using Engine::ModId;
using Engine::ModList;

static Engine::Mods* g_mods;

namespace {

Database::Connection& Base() { return g_mods->database.connection; }

// A mod's ID and version, as the first two arguments
ModId CheckMod(lua_State* L) { return {luaL_checkstring(L, 1), (int)luaL_checkinteger(L, 2)}; }

ModId ToMod(lua_State* L)
{
    const char* const id = lua_tostring(L, 1);
    return {id ? id : "", (int)lua_tointeger(L, 2)};
}

int PushBool(lua_State* L, bool value)
{
    lua_pushboolean(L, value);
    return 1;
}

int PushMod(lua_State* L, const ModId& mod, const char* name)
{
    lua_createtable(L, 0, 2);
    lua_pushstring(L, mod.id.c_str());
    lua_setfield(L, -2, name);
    lua_pushinteger(L, mod.version);
    lua_setfield(L, -2, "Version");
    return 1;
}

void SetNumber(lua_State* L, const char* name, int value)
{
    lua_pushinteger(L, value);
    lua_setfield(L, -2, name);
}

void SetText(lua_State* L, const char* name, const char* value)
{
    lua_pushstring(L, value);
    lua_setfield(L, -2, name);
}

bool Ask(Database::Results& results, const char* query, const ModId& mod)
{
    if (!Base().Execute(results, query, -1))
        return false;
    results.Bind(1, mod.id.c_str(), true);
    results.Bind(2, mod.version);
    return true;
}

int GetListingsState(lua_State* L)
{
    lua_pushinteger(L, g_mods->database.changes);
    return 1;
}

int DiscoverMods(lua_State*)
{
    g_mods->folders.FindMods();
    return 0;
}

int HasPendingInstalls(lua_State* L) { return PushBool(L, g_mods->folders.HasPacked()); }

int ActivateSpecificMod(lua_State* L)
{
    return g_mods->database.HasActivated() ? 0 : PushBool(L, g_mods->ActivateMod(ToMod(L)));
}

int ActivateEnabledMods(lua_State* L)
{
    return g_mods->database.HasActivated() ? 0 : PushBool(L, g_mods->ActivateEnabledMods());
}

int DeactivateMods(lua_State* L) { return PushBool(L, g_mods->DeactivateMods()); }

// f_007694b0. It says it returns a value, but gives none.
int DeactivateDLC(lua_State*)
{
    g_mods->SetActive({}, {}, false);
    return 1;
}

// f_007696c0
int ActivateDLC(lua_State*)
{
    g_mods->SetActive(g_mods->GetUsualPackages(), {}, false);
    return 0;
}

int PerformActions(lua_State* L)
{
    const char* const event = lua_tostring(L, 1);
    PushBool(L, g_mods->database.PerformActions(event ? event : ""));
    g_mods->SaveRules();
    return 1;
}

// f_00766730
int PostProcessModActions(lua_State*)
{
    g_mods->PostProcessActions();
    return 0;
}

int EnableMod(lua_State* L) { return PushBool(L, g_mods->database.Enable(ToMod(L))); }
int DisableMod(lua_State* L) { return PushBool(L, g_mods->database.Disable(ToMod(L))); }

int AllActivatedHave(lua_State* L) { return PushBool(L, g_mods->database.AllActivatedHave(luaL_checkstring(L, 1), luaL_checkstring(L, 2))); }
int AnyActivatedHas(lua_State* L) { return PushBool(L, g_mods->database.AnyActivatedHas(luaL_checkstring(L, 1), luaL_checkstring(L, 2))); }
int AllEnabledHave(lua_State* L) { return PushBool(L, g_mods->database.AllEnabledHave(luaL_checkstring(L, 1), luaL_checkstring(L, 2))); }
int AnyEnabledHas(lua_State* L) { return PushBool(L, g_mods->database.AnyEnabledHas(luaL_checkstring(L, 1), luaL_checkstring(L, 2))); }

// f_00766f20
int GetActivatedMods(lua_State* L)
{
    lua_newtable(L);
    int place = 1;
    for (const ModId& mod : g_mods->database.GetActivated()) {
        PushMod(L, mod, "ID");
        lua_rawseti(L, -2, place++);
    }
    return 1;
}

// f_00767030
int GetActivatedModVersion(lua_State* L)
{
    const char* const id = luaL_checkstring(L, 1);
    lua_pushnil(L);
    Database::Results results(nullptr);
    if (Base().Execute(results, "SELECT Version from Mods where ModID = ? and Activated = 1 LIMIT 1", -1)) {
        results.Bind(1, id, -1, false);
        while (results.Step())
            lua_pushinteger(L, results.GetInt(0));
    }
    return 1;
}

int GetActivatedModEntryPoints(lua_State* L)
{
    const char* const type = luaL_checkstring(L, 1);
    if (Database::Results* const results = Lua::PushDatabaseQuery(L, &Base(), "SELECT * FROM ModEntryPoints inner join Mods on "
            "ModEntryPoints.ModID = Mods.ModID and ModEntryPoints.Version = Mods.Version WHERE Mods.Activated = 1 AND ModEntryPoints.Type = ?"))
        results->Bind(1, type, true);
    lua_pushcclosure(L, l_QueryIterator_006e3c90, 1);
    return 1;
}

int GetModEntryPoints(lua_State* L)
{
    const ModId mod = CheckMod(L);
    const char* const type = luaL_checkstring(L, 3);
    if (Database::Results* const results = Lua::PushDatabaseQuery(L, &Base(), "SELECT * FROM ModEntryPoints WHERE ModID = ? AND Version = ? AND Type = ?")) {
        results->Bind(1, mod.id.c_str(), true);
        results->Bind(2, mod.version);
        results->Bind(3, type, true);
    }
    lua_pushcclosure(L, l_QueryIterator_006e3c90, 1);
    return 1;
}

int GetInstalledFiraxisScenarios(lua_State* L)
{
    Lua::PushDatabaseQuery(L, &Base(), "SELECT ModEntryPoints.ModID, ModEntryPoints.Version, ModEntryPoints.Name, ModEntryPoints.Description, "
        "ModEntryPoints.File FROM ModEntryPoints inner join Mods on ModEntryPoints.ModID = Mods.ModID and ModEntryPoints.Version = Mods.Version "
        "WHERE Mods.Installed = 1 AND ModEntryPoints.Type = 'Custom' AND EXISTS (SELECT * from ModProperties where ModID = Mods.ModID and "
        "Version = Mods.Version and Name = 'FiraxisScenario' and Value = '1')");
    lua_pushcclosure(L, l_QueryIterator_006e3c90, 1);
    return 1;
}

int GetLatestInstalledModVersion(lua_State* L)
{
    lua_pushinteger(L, g_mods->database.GetLatestVersion(luaL_checkstring(L, 1)));
    return 1;
}

// Always false: the original loses the answer for an ID alone, and never gives its query the version (f_00412000).
int IsModInstalled(lua_State* L)
{
    const int count = lua_gettop(L);
    if (count == 1 || count == 2)
        luaL_checkstring(L, 1);
    if (count == 2)
        luaL_checkinteger(L, 2);
    return PushBool(L, false);
}

// f_00766e30, f_00767430
int GetModProperties(lua_State* L)
{
    const ModId mod = CheckMod(L);
    lua_newtable(L);
    Database::Results results(nullptr);
    if (Ask(results, "SELECT Name, Value from ModProperties where ModID = ? and Version = ?", mod)) {
        while (results.Step())
            SetText(L, results.GetText(0), results.GetText(1));
    }
    return 1;
}

// f_00767340
int GetModProperty(lua_State* L)
{
    const ModId mod = CheckMod(L);
    const char* const name = luaL_checkstring(L, 3);
    Database::Results results(nullptr);
    if (!Ask(results, "SELECT Value FROM ModProperties WHERE ModID = ? AND Version = ? AND Name = ? LIMIT 1", mod))
        return 0;
    results.Bind(3, name, -1, false);
    if (!results.Step())
        return 0;
    lua_pushstring(L, results.GetText(0));
    return 1;
}

// f_00767520. The list starts at 2.
int GetInstalledMods(lua_State* L)
{
    lua_newtable(L);
    Database::Results results(nullptr);
    if (!Base().Execute(results, "SELECT ModID,  Mods.Version, Name, Value, Mods.Enabled from ModProperties natural join Mods where "
            "Mods.Installed = 1 order by ModID, Mods.Version", -1))
        return 1;
    std::string id;
    int version = -1, place = 1;
    while (results.Step()) {
        if (id != results.GetText(0) || version != results.GetInt(1)) {
            id = results.GetText(0);
            version = results.GetInt(1);
            PushMod(L, {id, version}, "ID");
            lua_pushboolean(L, results.GetBool(4));
            lua_setfield(L, -2, "Enabled");
            lua_pushvalue(L, -1);
            lua_rawseti(L, -3, ++place);
        } else {
            lua_rawgeti(L, -1, place);
        }
        SetText(L, results.GetText(2), results.GetText(3));
        lua_pop(L, 1);
    }
    return 1;
}

int GetModBrowserInstalledListings(lua_State* L)
{
    bool showPackages = false;
    Database::Results setting(nullptr);
    if (Base().Execute(setting, "SELECT Value from ModSystemSettings where Name = ? LIMIT 1", -1)) {
        setting.Bind(1, "ShowDLCMods", true);
        showPackages = setting.Step() && setting.GetInt(0) == 1;
    }
    Database::Results mods(nullptr), properties(nullptr), updates(nullptr);
    Base().Execute(mods, showPackages
        ? "SELECT ModId, Version, Enabled from Mods where Installed = 1 and not exists (select 1 from ModProperties where ModID = Mods.ModID and "
          "Version = Mods.Version and Name=\"ShowInBrowser\" and Value=\"0\")"
        : "SELECT ModId, Version, Enabled from Mods where Installed = 1 and not exists (select 1 from ModProperties where ModID = Mods.ModID and "
          "Version = Mods.Version and ((Name='ShowInBrowser' and Value='0') or (Name='FiraxisScenario' and Value='1')))", -1);
    Base().Execute(properties, "SELECT Name, Value from ModProperties where ModId = ? and Version = ? and (Name = 'Name' or Name = 'Teaser')", -1);
    Base().Execute(updates, "SELECT 1 from SteamWorkshopMods inner join SteamWorkshopSubscribedFiles on SteamWorkshopMods.PublishedFileId = "
        "SteamWorkshopSubscribedFiles.PublishedFileId where SteamWorkshopMods.ModId = ? and SteamWorkshopMods.Version = ? and "
        "SteamWorkshopSubscribedFiles.State = 'NeedsUpdate'", -1);
    lua_newtable(L);
    for (int place = 1; mods.Step(); ++place) {
        const ModId mod = {mods.GetText(0), mods.GetInt(1)};
        PushMod(L, mod, "ModId");
        lua_pushboolean(L, mods.GetInt(2) == 1);
        lua_setfield(L, -2, "Enabled");
        properties.Bind(1, mod.id.c_str(), true);
        properties.Bind(2, mod.version);
        while (properties.Step())
            SetText(L, properties.GetText(0), properties.GetText(1));
        properties.Reset();
        updates.Bind(1, mod.id.c_str(), true);
        updates.Bind(2, mod.version);
        SetText(L, "State", updates.Step() ? "NeedsUpdate" : "Installed");
        updates.Reset();
        lua_rawseti(L, -2, place);
    }
    return 1;
}

// f_00767140. The decomp's file has a space at the end of "md5" and "EvaluatedPath"; the original doesn't.
int GetEvaluatedFilePath(lua_State* L)
{
    const ModId mod = CheckMod(L);
    const char* const path = luaL_checkstring(L, 3);
    Database::Results results(nullptr);
    if (!Ask(results, "SELECT md5,EvaluatedPath FROM ModFiles where ModID = ? and Version = ? and Path = ? LIMIT 1", mod))
        return 0;
    results.Bind(3, path, -1, false);
    if (!results.Step())
        return 0;
    lua_createtable(L, 0, 5);
    static const char* const names[] = {"ModID", "Version", "Path"};
    for (int i = 0; i < 3; ++i) {
        lua_pushvalue(L, i + 1);
        lua_setfield(L, -2, names[i]);
    }
    SetText(L, "md5", results.GetText("md5"));
    SetText(L, "EvaluatedPath", results.GetText("EvaluatedPath"));
    return 1;
}

// f_00767d60
int GetModAssociations(lua_State* L)
{
    const ModId mod = CheckMod(L);
    Database::Results results(nullptr);
    if (!Ask(results, "SELECT Type, RelModId, RelModTitle, MinVersion, MaxVersion from ModRelationships where ModID = ? and Version = ?", mod))
        return 0;
    lua_newtable(L);
    for (int place = 1; results.Step(); ++place) {
        const std::string id = results.GetText(1);
        const char* const title = results.GetText(2);
        lua_newtable(L);
        SetNumber(L, "Type", results.GetInt(0));
        SetText(L, "ModID", id.c_str());
        SetText(L, "ModTitle", title ? title : id.c_str());
        SetNumber(L, "MinVersion", results.GetInt(3));
        SetNumber(L, "MaxVersion", results.GetInt(4));
        lua_rawseti(L, -2, place);
    }
    return 1;
}

// f_00767f20
int GetDlcAssociations(lua_State* L)
{
    const ModId mod = CheckMod(L);
    Database::Results results(nullptr);
    if (!Ask(results, "SELECT Type, PackageId, MinVersion, MaxVersion from DlcRelationships where ModID = ? and Version = ?", mod))
        return 0;
    lua_newtable(L);
    for (int place = 1; results.Step(); ++place) {
        lua_newtable(L);
        SetNumber(L, "Type", results.GetInt(0));
        SetText(L, "PackageID", results.GetText(1));
        SetNumber(L, "MinVersion", results.GetInt(2));
        SetNumber(L, "MaxVersion", results.GetInt(3));
        lua_rawseti(L, -2, place);
    }
    return 1;
}

// f_007680b0. Versions such as 1.0.3.142 become 1.
int GetGameVersionAssociations(lua_State* L)
{
    const ModId mod = CheckMod(L);
    Database::Results results(nullptr);
    if (!Ask(results, "SELECT Type, MinVersion, MaxVersion from GameVersionRelationships where ModID = ? and Version = ?", mod))
        return 0;
    lua_newtable(L);
    for (int place = 1; results.Step(); ++place) {
        lua_newtable(L);
        SetNumber(L, "Type", results.GetInt(0));
        SetNumber(L, "MinVersion", results.GetInt(1));
        SetNumber(L, "MaxVersion", results.GetInt(2));
        lua_rawseti(L, -2, place);
    }
    return 1;
}

int GetEnabledModsByActivationOrder(lua_State* L)
{
    const ModList installed = Engine::Mods::GetInstalledPackages();
    Engine::ModQueries queries(Base(), installed, installed);
    lua_newtable(L);
    int place = 1;
    for (const ModId& mod : queries.GetOrder(g_mods->database.GetEnabled())) {
        PushMod(L, mod, "ModId");
        lua_rawseti(L, -2, place++);
    }
    return 1;
}

// The mod itself, and the enabled ones that need it
int GetModsRequiredToDisableMod(lua_State* L)
{
    const ModId wanted = CheckMod(L);
    const ModList installed = Engine::Mods::GetInstalledPackages();
    Engine::ModQueries queries(Base(), installed, installed);
    const ModList mods = g_mods->database.GetEnabled();
    lua_newtable(L);
    PushMod(L, wanted, "ModId");
    lua_rawseti(L, -2, 1);
    int place = 2;
    for (const ModId& mod : mods) {
        for (const ModId& needed : queries.GetNeeded(mod, mods)) {
            if (needed == wanted) {
                PushMod(L, mod, "ModId");
                lua_rawseti(L, -2, place++);
            }
        }
    }
    return 1;
}

// 006652a0: gives nothing.
int GetModsRequiredToEnableMod(lua_State*) { return 0; }

// Whether a mod, or each of a table of them, goes with the enabled ones: 0, or why not (ModQueries::Check)
int CanEnableMod(lua_State* L)
{
    const ModList installed = Engine::Mods::GetInstalledPackages();
    Engine::ModQueries queries(Base(), installed, installed);
    ModList mods = g_mods->database.GetEnabled();
    if (lua_type(L, 1) == LUA_TSTRING) {
        mods.push_back(CheckMod(L));
        lua_pushinteger(L, queries.Check(mods));
        return 1;
    }
    if (!lua_istable(L, 1))
        return 0;
    const int count = (int)lua_objlen(L, 1);
    lua_createtable(L, count, 0);
    const int answers = lua_gettop(L);
    for (int i = 1; i <= count; ++i) {
        lua_rawgeti(L, 1, i);
        lua_rawgeti(L, -1, 1);
        lua_rawgeti(L, -2, 2);
        const char* const id = luaL_checkstring(L, -2);
        mods.push_back({id, (int)luaL_checkinteger(L, -1)});
        lua_pushinteger(L, queries.Check(mods));
        lua_rawseti(L, answers, i);
        lua_pop(L, 3);
        mods.pop_back();
    }
    return 1;
}

// f_0076a5c0
int GetMapFiles(lua_State* L)
{
    lua_newtable(L);
    int place = 1;
    for (const std::string& file : Engine::FindMaps(g_mods->userMaps)) {
        lua_createtable(L, 0, 1);
        SetText(L, "File", file.c_str());
        lua_rawseti(L, -2, place++);
    }
    Database::Results maps(nullptr);
    if (Base().Execute(maps, "SELECT Name, Description, ModFiles.EvaluatedPath FROM ModEntryPoints inner join Mods on ModEntryPoints.ModID = "
            "Mods.ModID and ModEntryPoints.Version = Mods.Version inner join ModFiles on ModEntryPoints.ModID = ModFiles.ModID and "
            "ModEntryPoints.Version = ModFiles.Version and ModEntryPoints.File = ModFiles.Path WHERE ModEntryPoints.Type='Map' and Mods.Activated = 1", -1)) {
        while (maps.Step()) {
            lua_createtable(L, 0, 3);
            SetText(L, "Name", maps.GetText(0));
            SetText(L, "Description", maps.GetText(1));
            SetText(L, "File", maps.GetText(2));
            lua_rawseti(L, -2, place++);
        }
    }
    return 1;
}

// The original also reads on after the end of an ID shorter than 38 characters.
int GetDlcNameDescriptionKeys(lua_State* L)
{
    const char* const package = luaL_checkstring(L, 1);
    std::string id;
    for (int i = 0; i < 38 && package[i]; ++i) {
        if (std::isalnum((unsigned char)package[i]))
            id += package[i];
    }
    lua_pushstring(L, ("TXT_KEY_" + id + "_NAME").c_str());
    lua_pushstring(L, ("TXT_KEY_" + id + "_DESCRIPTION").c_str());
    return 2;
}

// f_00768210
int GetSystemProperty(lua_State* L)
{
    Database::Results results(nullptr);
    if (!Base().Execute(results, "SELECT Value from ModSystemSettings where Name = ?", -1))
        return 0;
    results.Bind(1, luaL_checkstring(L, 1), true);
    if (!results.Step())
        return 0;
    lua_pushstring(L, results.GetText(0));
    return 1;
}

// f_007682c0
int SetSystemProperty(lua_State* L)
{
    const char* const name = luaL_checkstring(L, 1);
    const char* const value = luaL_checkstring(L, 2);
    Database::Results results(nullptr);
    if (Base().Execute(results, "INSERT OR REPLACE INTO ModSystemSettings(Name, Value) VALUES (?,?)", -1)) {
        results.Bind(1, name, true);
        results.Bind(2, value, true);
        results.Step();
    }
    return 0;
}

// f_007679c0, f_00767a10
int CanUnsubscribeMod(lua_State* L) { return PushBool(L, g_mods->database.HasPublishedFile(CheckMod(L))); }
int CanDeleteMod(lua_State* L) { return PushBool(L, g_mods->folders.CanDelete(CheckMod(L))); }

int PublishedFileIdsMatch(lua_State* L)
{
    const unsigned __int64* const first = static_cast<const unsigned __int64*>(lua_touserdata(L, 1));
    const unsigned __int64* const second = static_cast<const unsigned __int64*>(lua_touserdata(L, 2));
    return PushBool(L, first && second && *first == *second); // without them, the original crashes
}

// f_007667f0
int DeleteUserData(lua_State* L) { return PushBool(L, g_mods->database.DeleteUserData(CheckMod(L))); }

// f_00766840
int HasUserData(lua_State* L)
{
    const ModId mod = CheckMod(L);
    Database::Connection data;
    return PushBool(L, g_mods->database.OpenUserData(mod, data, true));
}

Database::Connection& GetData(lua_State* L) { return *static_cast<Database::Connection*>(lua_touserdata(L, lua_upvalueindex(1))); }

int CloseData(lua_State* L)
{
    GetData(L).~Connection();
    return 0;
}

// 0076b490 in f_0076afa0
int GetValue(lua_State* L)
{
    const char* const name = luaL_checkstring(L, 1);
    if (lua_gettop(L) > 2)
        luaL_error(L, "SetValue takes 2 arguments; Name and Value");
    lua_pushnil(L);
    Database::Results results(nullptr);
    if (!GetData(L).Execute(results, "SELECT Value from SimpleValues where Name = ?", -1))
        return 1;
    results.Bind(1, name, -1, false);
    if (!results.Step())
        return 1;
    switch (results.ColumnType(0)) {
    case Database::CT_NONE:
        lua_pushnil(L);
        break;
    case Database::CT_INTEGER:
        lua_pushinteger(L, results.GetInt(0));
        break;
    case Database::CT_FLOAT:
        lua_pushnumber(L, results.GetFloat(0));
        break;
    case Database::CT_TEXT:
        lua_pushstring(L, results.GetText(0));
        break;
    case Database::CT_BOOL:
        lua_pushboolean(L, results.GetBool(0));
        break;
    default:
        break;
    }
    return 1;
}

bool BindArgument(lua_State* L, int argument, Database::Results& results, int place)
{
    switch (lua_type(L, argument)) {
    case LUA_TNIL:
        results.BindNULL(place);
        return true;
    case LUA_TBOOLEAN:
        results.Bind(place, lua_toboolean(L, argument));
        return true;
    case LUA_TNUMBER:
        results.Bind(place, lua_tonumber(L, argument));
        return true;
    case LUA_TSTRING:
        results.Bind(place, lua_tostring(L, argument), true);
        return true;
    default:
        return false;
    }
}

// 0076b5e0. Without a second argument, the original stores the false it has just pushed.
int SetValue(lua_State* L)
{
    const char* const name = luaL_checkstring(L, 1);
    if (lua_gettop(L) > 2)
        luaL_error(L, "SetValue takes 2 arguments; Name and Value");
    lua_pushboolean(L, false);
    const int type = lua_type(L, 2);
    if (type != LUA_TNIL && type != LUA_TBOOLEAN && type != LUA_TNUMBER && type != LUA_TSTRING)
        luaL_argerror(L, 2, "Must be of type boolean, nil, number, or string");
    Database::Results results(nullptr);
    if (GetData(L).Execute(results, "INSERT OR REPLACE Into SimpleValues(Name, Value) VALUES(?,?)", -1)) {
        results.Bind(1, name, -1, false);
        BindArgument(L, 2, results, 2);
        lua_pushboolean(L, results.Execute());
    }
    return 1;
}

// 0076b7b0
int Query(lua_State* L)
{
    const char* const query = luaL_checkstring(L, 1);
    const int count = lua_gettop(L);
    if (Database::Results* const results = Lua::PushDatabaseQuery(L, &GetData(L), query)) {
        for (int i = 2; i <= count; ++i) {
            if (!BindArgument(L, i, *results, i - 1))
                luaL_argerror(L, i, "Invalid argument for database query.");
        }
    }
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_pushcclosure(L, l_QueryIterator_006e3c90, 2);
    return 1;
}

// f_0076b9f0, f_0076b8e0
int OpenUserData(lua_State* L)
{
    const ModId mod = CheckMod(L);
    const bool mustExist = ToBoolOr_00596c00(L, 3, false);
    Database::Connection* const data = new (lua_newuserdata(L, sizeof(Database::Connection))) Database::Connection;
    const int object = lua_gettop(L);
    const auto add = [&](const char* name, lua_CFunction function) {
        lua_pushvalue(L, object);
        lua_pushcclosure(L, function, 1);
        lua_setfield(L, -2, name);
    };
    lua_newtable(L);
    add("__gc", CloseData);
    lua_newtable(L);
    add("GetValue", GetValue);
    add("SetValue", SetValue);
    add("Query", Query);
    lua_pushvalue(L, -1);
    lua_setfield(L, -3, "__newindex");
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, object);
    return g_mods->database.OpenUserData(mod, *data, mustExist) ? 1 : 0;
}

// 0076a410: none without Steam
int GetDownloadingListings(lua_State* L)
{
    lua_newtable(L);
    return 1;
}
// 00766e30, 00767890, 007664f0: nothing is being downloaded or installed
int DoNothing(lua_State*) { return 0; }

// What the browser's pages for mods, Steam, and saved games and replays need isn't ported.
const luaL_Reg s_functions[] = {
    {"DiscoverMods", DiscoverMods},
    {"GetModBrowserInstalledListings", GetModBrowserInstalledListings},
    {"GetModsBrowserInstalledListingsState", GetListingsState},
    {"GetModBrowserDownloadingListings", GetDownloadingListings},
    {"UpdateModdingSystem", DoNothing},
    {"GetDownloadProgress", DoNothing},
    {"GetInstallProgress", DoNothing},
    {"GetInstalledModDetails", GetModProperties},
    {"HasPendingInstalls", HasPendingInstalls},
    {"GetActivatedMods", GetActivatedMods},
    {"GetInstalledMods", GetInstalledMods},
    {"GetLatestInstalledModVersion", GetLatestInstalledModVersion},
    {"IsModInstalled", IsModInstalled},
    {"GetInstalledFiraxisScenarios", GetInstalledFiraxisScenarios},
    {"GetActivatedModVersion", GetActivatedModVersion},
    {"GetActivatedModEntryPoints", GetActivatedModEntryPoints},
    {"GetEnabledModsByActivationOrder", GetEnabledModsByActivationOrder},
    {"GetEvaluatedFilePath", GetEvaluatedFilePath},
    {"GetModsRequiredToDisableMod", GetModsRequiredToDisableMod},
    {"GetModsRequiredToEnableMod", GetModsRequiredToEnableMod},
    {"GetModEntryPoints", GetModEntryPoints},
    {"GetModProperty", GetModProperty},
    {"GetModProperties", GetModProperties},
    {"GetMapFiles", GetMapFiles},
    {"ActivateSpecificMod", ActivateSpecificMod},
    {"ActivateEnabledMods", ActivateEnabledMods},
    {"DeactivateMods", DeactivateMods},
    {"DeactivateDLC", DeactivateDLC},
    {"ActivateDLC", ActivateDLC},
    {"PerformActions", PerformActions},
    {"PostProcessModActions", PostProcessModActions},
    {"CanEnableMod", CanEnableMod},
    {"EnableMod", EnableMod},
    {"DisableMod", DisableMod},
    {"CanUnsubscribeMod", CanUnsubscribeMod},
    {"CanDeleteMod", CanDeleteMod},
    {"OpenUserData", OpenUserData},
    {"DeleteUserData", DeleteUserData},
    {"HasUserData", HasUserData},
    {"AllActivatedModsContainPropertyValue", AllActivatedHave},
    {"AnyActivatedModsContainPropertyValue", AnyActivatedHas},
    {"AllEnabledModsContainPropertyValue", AllEnabledHave},
    {"AnyEnabledModsContainPropertyValue", AnyEnabledHas},
    {"GetDlcNameDescriptionKeys", GetDlcNameDescriptionKeys},
    {"GetModAssociations", GetModAssociations},
    {"GetDlcAssociations", GetDlcAssociations},
    {"GetGameVersionAssociations", GetGameVersionAssociations},
    {"GetSystemProperty", GetSystemProperty},
    {"SetSystemProperty", SetSystemProperty},
    {"PublishedFileIdsMatch", PublishedFileIdsMatch},
};

int OpenModding(lua_State* L)
{
    lua_newtable(L);
    for (const luaL_Reg& function : s_functions) {
        lua_pushcfunction(L, function.func);
        lua_setfield(L, -2, function.name);
    }
    return 1;
}

// 006e3f00
int ForgetTables(lua_State* L)
{
    for (const char* name : {"GameInfo", "GameDefines"}) {
        lua_getglobal(L, name);
        ClearLuaTable_0077c8a0(L, -1);
    }
    lua_pushnil(L);
    lua_setglobal(L, "GameCore");
    lua_gc(L, LUA_GCCOLLECT, 0);
    return 0;
}

}

int lRefreshIncludeFileList_00777ec0(lua_State* L);

// f_0076ae30
void GiveModding_0076ae30(lua_State* L, lua_State* thread)
{
    if (g_mods)
        RegisterLuaLib_0077cb70(L, thread, "Modding", OpenModding);
}

namespace Engine {

void LuaHost::SetMods(Mods* mods)
{
    if (g_mods)
        g_mods->lua = nullptr;
    g_mods = mods;
    SetContentMods(mods);
    if (mods)
        mods->lua = this;
}

// f_006e40c0
void LuaHost::ForgetDatabase() { CallProtected_0086ac00(m_state, ForgetTables, nullptr); }

// f_00777b90
void LuaHost::RefreshIncludes() { CallProtected_0086ac00(m_state, lRefreshIncludeFileList_00777ec0, nullptr); }

}
