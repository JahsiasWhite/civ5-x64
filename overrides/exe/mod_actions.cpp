// What the mods' database tells about mods, and what mods do when they are switched on.
#include "Engine/Mods.h"
#include "Database/XMLSerializer.h"
#include "engine_catalog.h"
#include <algorithm>
#include <cstring>
#include <windows.h>
#include <shlwapi.h>

namespace Engine {

static const char* const CREATE_USER_DATA = "OnCreateModUserData";

static std::wstring ToWide(const std::string& text)
{
    wchar_t wide[2 * MAX_PATH] = L"";
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide, 2 * MAX_PATH);
    return wide;
}

// f_004d6df0, f_004d6600
std::string CleanPath(const std::string& path)
{
    wchar_t text[2 * MAX_PATH], clean[MAX_PATH] = L"";
    wcscpy(text, ToWide(path).c_str());
    PathRemoveBlanksW(text);
    char out[4 * MAX_PATH];
    WideCharToMultiByte(CP_UTF8, 0, PathCanonicalizeW(clean, text) ? clean : text, -1, out, sizeof(out), nullptr, nullptr);
    return out;
}

static std::string TextOf(Database::Results& results, int column)
{
    const char* const text = results.GetText(column);
    return text ? text : "";
}

ModList ModsDatabase::Select(const char* query) const
{
    ModList mods;
    Database::Results results(nullptr);
    if (connection.Execute(results, query, -1)) {
        while (results.Step())
            mods.push_back({TextOf(results, 0), results.GetInt(1)});
    }
    return mods;
}

ModList ModsDatabase::GetActivated() const { return Select("SELECT ModID, Version from Mods where Activated = 1"); }
ModList ModsDatabase::GetEnabled() const { return Select("SELECT ModID, Version from Mods where Enabled = 1"); }

// True even if there is no such mod.
bool ModsDatabase::Change(const char* statement, const ModId& mod)
{
    Database::Results results(nullptr);
    if (!connection.Execute(results, statement, -1))
        return false;
    results.Bind(1, mod.id.c_str(), -1, false);
    results.Bind(2, mod.version);
    results.Execute();
    return true;
}

// f_00408070, f_00408390, f_00408410
bool ModsDatabase::Activate(const ModId& mod) { return Change("UPDATE Mods Set Activated = 1 WHERE ModID = ? and Version = ?", mod); }
bool ModsDatabase::Enable(const ModId& mod) { return Change("UPDATE Mods Set Enabled = 1 WHERE ModID = ? and Version = ?", mod); }
bool ModsDatabase::Disable(const ModId& mod) { return Change("UPDATE Mods Set Enabled = 0 WHERE ModID = ? and Version = ?", mod); }

// 004080f0
void ModsDatabase::DeactivateAll() { connection.ExecuteMultiple("BEGIN; UPDATE Mods Set Activated = 0; END;", -1); }

// f_00408110
bool ModsDatabase::HasActivated() const
{
    Database::Results results(nullptr);
    return connection.Execute(results, "SELECT count(*) from Mods where Activated = 1", -1) && results.Step() && results.GetInt(0) > 0;
}

#define WITH_PROPERTY "from mods inner join ModProperties on Mods.ModID = ModProperties.ModID and Mods.Version = ModProperties.Version where Mods."
#define NAMED " = 1 and ModProperties.Name = ? and ModProperties.Value = ?"

bool ModsDatabase::AllHave(const char* count, const char* having, const char* property, const char* value) const
{
    int all = -1, some = -1;
    Database::Results mods(nullptr), properties(nullptr);
    if (connection.Execute(mods, count, -1) && mods.Step())
        all = mods.GetInt(0);
    if (connection.Execute(properties, having, -1)) {
        properties.Bind(1, property, -1, false);
        properties.Bind(2, value, -1, false);
        if (properties.Step())
            some = properties.GetInt(0);
    }
    return all != -1 && all == some;
}

bool ModsDatabase::AnyHas(const char* query, const char* property, const char* value) const
{
    Database::Results results(nullptr);
    if (!connection.Execute(results, query, -1))
        return false;
    results.Bind(1, property, -1, false);
    results.Bind(2, value, -1, false);
    return results.Step();
}

// f_00408ef0, f_00408ff0, f_00409070, f_00409170
bool ModsDatabase::AllActivatedHave(const char* property, const char* value) const
{
    return AllHave("select count(*) from mods where Activated = 1", "select count(*) " WITH_PROPERTY "Activated" NAMED, property, value);
}
bool ModsDatabase::AnyActivatedHas(const char* property, const char* value) const
{
    return AnyHas("select 1 " WITH_PROPERTY "Activated" NAMED " LIMIT 1", property, value);
}
bool ModsDatabase::AllEnabledHave(const char* property, const char* value) const
{
    return AllHave("select count(*) from mods where Enabled = 1", "select count(*) " WITH_PROPERTY "Enabled" NAMED, property, value);
}
bool ModsDatabase::AnyEnabledHas(const char* property, const char* value) const
{
    return AnyHas("select 1 " WITH_PROPERTY "Enabled" NAMED " LIMIT 1", property, value);
}

// f_00411f00. Versions are compared as text.
int ModsDatabase::GetLatestVersion(const char* id) const
{
    Database::Results results(nullptr);
    if (!connection.Execute(results, "Select Version from Mods where ModID = ? order by Version DESC LIMIT 1", -1))
        return -1;
    results.Bind(1, id, -1, false);
    return results.Step() ? results.GetInt(0) : -1;
}

// f_00413fa0
bool ModsDatabase::HasPublishedFile(const ModId& mod) const
{
    Database::Results results(nullptr);
    if (!connection.Execute(results, "SELECT PublishedFileId from SteamWorkshopMods where ModId = ? and Version = ?", -1))
        return false;
    results.Bind(1, mod.id.c_str(), true);
    results.Bind(2, mod.version);
    return results.Step();
}

// 00414980 and 0040fda0. An empty file can't be read.
bool ModsDatabase::ReadModFile(const ModId& mod, const std::string& path, std::string& text) const
{
    std::string backward = path, forward = path;
    std::replace(backward.begin(), backward.end(), '/', '\\');
    std::replace(forward.begin(), forward.end(), '\\', '/');
    for (const std::string& name : {path, backward, forward}) {
        Database::Results results(nullptr);
        if (!connection.Execute(results, "SELECT EvaluatedPath FROM ModFiles where ModId = ? and Version = ? and Path = ? LIMIT 1", -1))
            continue;
        results.Bind(1, mod.id.c_str(), true);
        results.Bind(2, mod.version);
        results.Bind(3, name.c_str(), true);
        if (!results.Step())
            continue;
        const std::string file = TextOf(results, 0);
        if (!file.empty() && ReadFromDisk(ToWide(file), text) && !text.empty())
            return true;
    }
    return false;
}

// f_007b46f0
std::vector<std::string> ModsDatabase::GetMapScripts() const
{
    std::vector<std::string> scripts;
    Database::Results results(nullptr);
    if (connection.Execute(results, "SELECT ModFiles.EvaluatedPath FROM ModEntryPoints inner join Mods on ModEntryPoints.ModID = Mods.ModID and "
            "ModEntryPoints.Version = Mods.Version inner join ModFiles on ModEntryPoints.ModID = ModFiles.ModID and ModEntryPoints.Version = "
            "ModFiles.Version and ModEntryPoints.File = ModFiles.Path WHERE ModEntryPoints.Type='MapScript' and Mods.Activated = 1", -1)) {
        while (results.Step())
            scripts.push_back(TextOf(results, 0));
    }
    return scripts;
}

// f_00408170
bool ModsDatabase::OpenUserData(const ModId& mod, Database::Connection& data, bool mustExist)
{
    const std::string path = m_userData + "\\" + mod.id + "-" + std::to_string(mod.version) + ".db";
    if (data.Open(path.c_str(), 2))
        return true;
    return !mustExist && data.Open(path.c_str(), 6) && data.Execute("CREATE TABLE SimpleValues(Name TEXT Primary Key, Value VARIANT)", -1)
        && CreateUserData(mod);
}

// 00408d50. It finds the mod's actions for this event, but then reads the row that PerformActions is at. Without one, the
// original crashes; the port does nothing.
bool ModsDatabase::CreateUserData(const ModId& mod)
{
    bool good = true;
    Database::Results own(nullptr);
    if (!connection.Execute(own, "SELECT ModID, Mods.Version, ModActions.Action, ModActions.Param1 from ModActions natural join Mods where "
            "Location = ? and Mods.Installed = 1 and Mods.ModID = ? and Mods.Version = ?", -1))
        return good;
    own.Bind(1, CREATE_USER_DATA, -1, false);
    own.Bind(2, mod.id.c_str(), -1, false);
    own.Bind(3, mod.version);
    while (own.Step() && actions.GetText(2))
        good &= RunAction(TextOf(actions, 2), CREATE_USER_DATA, {TextOf(actions, 0), actions.GetInt(1)}, TextOf(actions, 3));
    return good;
}

// f_00408280
bool ModsDatabase::DeleteUserData(const ModId& mod) const
{
    const std::string path = m_userData + "\\" + mod.id + "-" + std::to_string(mod.version) + ".db";
    return DeleteFileW(ToWide(path).c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
}

// f_00408740
bool ModsDatabase::PerformActions(const char* event)
{
    bool good = true;
    const ModList none;
    ModQueries queries(connection, none, none);
    for (const ModId& mod : queries.GetOrder(GetActivated())) {
        actions.Bind(1, mod.id.c_str(), -1, false);
        actions.Bind(2, mod.version);
        actions.Bind(3, event, -1, false);
        while (actions.Step())
            good &= RunAction(TextOf(actions, 2), event, {TextOf(actions, 0), actions.GetInt(1)}, TextOf(actions, 3));
        actions.Reset();
    }
    return good;
}

// f_007b6a20, f_007b6ad0. The original counts the zero at the end as text too.
bool ModsDatabase::LoadInto(Database::Connection& target, const std::string& file, std::string& text)
{
    if (_stricmp(file.c_str() + file.size() - 4, ".xml") == 0) {
        Database::XMLSerializer serializer(target);
        return serializer.LoadFromMemory(ToWide(file).c_str(), &text[0], (unsigned int)text.size() + 1);
    }
    target.BeginTransaction();
    const bool good = target.ExecuteMultiple(text.c_str(), (int)text.size() + 1);
    target.EndTransaction();
    return good;
}

// The actions of f_007b6880. An action with another name does nothing.
bool ModsDatabase::RunAction(const std::string& action, const char* event, const ModId& mod, const std::string& file)
{
    const char* const ending = file.size() < 4 ? "" : file.c_str() + file.size() - 4;
    const bool loads = _stricmp(ending, ".xml") == 0 || _stricmp(ending, ".sql") == 0;
    std::string text;
    if (action == "UpdateDatabase")
        return loads && rules && ReadModFile(mod, file, text) && LoadInto(*rules, file, text);
    // f_007b6d00, f_007b6de0
    if (action == "UpdateUserData") {
        if (!loads || (std::strcmp(event, "OnModActivated") != 0 && std::strcmp(event, CREATE_USER_DATA) != 0) || !ReadModFile(mod, file, text))
            return false;
        Database::Connection data;
        return OpenUserData(mod, data, false) && LoadInto(data, file, text);
    }
    if (action == "SetDllPath") {
        Database::Results results(nullptr);
        if (std::strcmp(event, "OnGetDLLPath") != 0
            || !connection.Execute(results, "SELECT EvaluatedPath FROM ModFiles where ModID = ? and Version = ? and Path = ? LIMIT 1", -1))
            return false;
        results.Bind(1, mod.id.c_str(), -1, false);
        results.Bind(2, mod.version);
        results.Bind(3, CleanPath(file).c_str(), -1, false);
        if (!results.Step())
            return false;
        library = CleanPath(TextOf(results, 0));
        return true;
    }
    if (action == "ExecuteScript" && m_log)
        m_log(("Not ported: ExecuteScript " + file).c_str(), 2);
    return true;
}

}
