// Switching packages and mods on and off.
#include "Engine/LuaHost.h"
#include "Engine/Mods.h"
#include "Engine/Packages.h"
#include "Database/BinaryIO.h"
#include "Localization/StringDictionary.h"
#include <algorithm>

namespace Localization { CVLOCALIZATION_API const StringDictionary& GetStringDictionary(); }

namespace Engine {

// Mods write a package's ID with dashes: 8-4-4-4-12.
static std::string WithDashes(const std::string& id)
{
    std::string text = id;
    for (const size_t place : {20, 16, 12, 8}) {
        if (text.size() > place)
            text.insert(place, "-");
    }
    return text;
}

static std::string WithoutDashes(std::string id)
{
    id.erase(std::remove(id.begin(), id.end(), '-'), id.end());
    return id;
}

// f_00623970
static std::vector<std::string> FindPackages(unsigned int flags)
{
    std::vector<std::string> ids;
    for (const Package& package : GetPackages()) {
        if ((package.flags & flags) == flags && std::find(ids.begin(), ids.end(), package.id) == ids.end())
            ids.push_back(package.id);
    }
    return ids;
}

static std::vector<std::string> Without(std::vector<std::string> ids, const std::vector<std::string>& others)
{
    ids.erase(std::remove_if(ids.begin(), ids.end(),
        [&](const std::string& id) { return std::find(others.begin(), others.end(), id) != others.end(); }), ids.end());
    return ids;
}

static ModList AsMods(const std::vector<std::string>& packages)
{
    ModList mods;
    for (const std::string& id : packages)
        mods.push_back({WithDashes(id), 1});
    return mods;
}

ModList Mods::GetInstalledPackages() { return AsMods(FindPackages(PACKAGE_OFFICIAL)); }

// f_007aea40
std::vector<std::string> Mods::GetUsualPackages() const { return Without(FindPackages(PACKAGE_OFFICIAL | PACKAGE_ENABLED), switchedOff); }

// 007b1220, read from the original
bool Mods::ActivateWithPackages(const ModList& mods)
{
    const ModList installed = GetInstalledPackages();
    const ModList usual = AsMods(Without(FindPackages(PACKAGE_OFFICIAL), switchedOff));
    ModQueries queries(database.connection, installed, usual);
    std::vector<std::string> packages;
    for (const ModId& package : queries.GetPackages(mods))
        packages.push_back(WithoutDashes(package.id));
    return SetActive(packages, mods, false);
}

// f_007b6620, f_007b6480, f_007b5530
bool Mods::ActivateMod(const ModId& mod) { return ActivateWithPackages({mod}); }
bool Mods::ActivateEnabledMods() { return ActivateWithPackages(database.GetEnabled()); }
bool Mods::DeactivateMods() { return SetActive(GetUsualPackages(), {}, false); }

// f_004a5a60
bool Mods::SaveRules() const
{
    return database.rules && Database::BinaryIO((m_cacheFolder + "/Civ5DebugDatabase.db").c_str()).Save(*database.rules);
}

void Mods::ReadMapScripts(const std::vector<std::string>& scripts)
{
    if (lua)
        ParseMapScripts(*lua, *database.rules, scripts);
}

static bool SameLists(const std::vector<std::string>& first, const std::vector<std::string>& second)
{
    return first.size() == second.size() && Without(first, second).empty();
}

// f_007b47c0, without what belongs to the graphics, the sound and the setup of a game
bool Mods::SetActive(const std::vector<std::string>& packages, const ModList& mods, bool always)
{
    const bool newPackages = !SameLists(m_packages, packages) || always;
    const bool hadMods = !m_mods.empty();
    if (!newPackages && m_mods == mods)
        return true;
    m_log("Changing active DLC and Mods.", 0);
    for (const std::string& id : packages) {
        if (std::none_of(GetPackages().begin(), GetPackages().end(), [&](const Package& package) { return package.id == id; }))
            m_log(("Attempting to load invalid DLC - " + WithDashes(id)).c_str(), 2);
    }
    if (newPackages || hadMods) {
        if (lua)
            lua->ForgetDatabase();
        if (leaveGame)
            leaveGame();
        database.DeactivateAll();
        ReleaseModFiles();
        SetActivePackages(packages);
        if (reloadInterface)
            reloadInterface();
        ReloadRules(*database.rules, m_cacheFolder, m_log);
        LoadPackages(*database.rules, m_log);
        ReadMapScripts(FindMapScripts(userMaps));
    }
    for (const ModId& mod : mods)
        database.Activate(mod);
    ImportModFiles(database.connection);
    database.PerformActions("OnModActivated");
    Localization::GetStringDictionary().NotifyDatabaseUpdated();
    if (reloadGameCore)
        reloadGameCore();
    if (lua)
        lua->RefreshIncludes();
    if (!mods.empty())
        ReadMapScripts(database.GetMapScripts());
    if (folders.UpdatePackages())
        folders.FindMods();
    SaveRules();
    m_packages = packages;
    m_mods = mods;
    return true;
}

// f_007b55c0, without the graphics and the sound
void Mods::PostProcessActions()
{
    Localization::GetStringDictionary().NotifyDatabaseUpdated();
    if (reloadGameCore)
        reloadGameCore();
    if (lua)
        lua->RefreshIncludes();
    ReadMapScripts(database.GetMapScripts());
}

}
