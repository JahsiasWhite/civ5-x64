#include "Engine/GameDatabases.h"
#include "Database/Results.h"
#include "Database/XMLSerializer.h"

namespace Engine {

// The engine's own list, in its order.
static const char* const g_gameplayFiles[] = {
    "GlobalDefines.xml", "GlobalAIDefines.xml", "GlobalDiplomacyAIDefines.xml", "CIV5AICityStrategies.xml",
    "CIV5AIGrandStrategies.xml", "CIV5AIEconomicStrategies.xml", "CIV5AIMilitaryStrategies.xml",
    "CIV5CitySpecializations.xml", "CIV5TacticalMoves.xml", "CIV5Attitudes.xml", "CIV5Calendars.xml",
    "CIV5CitySizes.xml", "CIV5Concepts.xml", "CIV5Contacts.xml", "CIV5DenialInfos.xml", "CIV5Domains.xml",
    "CIV5InvisibleInfos.xml", "CIV5MajorCivApproachTypes.xml", "CIV5MemoryInfos.xml", "CIV5MinorCivApproachTypes.xml",
    "CIV5MinorCivTraits.xml", "CIV5Months.xml", "CIV5Seasons.xml", "CIV5UnitAIInfos.xml", "CIV5UnitCombatInfos.xml",
    "CIV5BuildingClasses.xml", "CIV5Buildings.xml", "CIV5Civilizations.xml", "CIV5MinorCivilizations.xml",
    "CIV5Regions.xml", "CIV5Traits.xml", "Civ5Diplomacy_Responses.xml", "CIV5ArtStyleTypes.xml", "CIV5Climates.xml",
    "CIV5Cursors.xml", "CIV5EmphasizeInfos.xml", "CIV5Eras.xml", "CIV5Flavors.xml", "CIV5GameOptions.xml",
    "CIV5GameSpeeds.xml", "CIV5HandicapInfos.xml", "CIV5HurryInfos.xml", "CIV5IconFontMapping.xml",
    "CIV5IconTextureAtlases.xml", "CIV5MultiplayerOptions.xml", "CIV5PlayerOptions.xml", "CIV5Policies.xml",
    "CIV5PolicyBranchTypes.xml", "CIV5Processes.xml", "CIV5Projects.xml", "CIV5Replays.xml", "CIV5SeaLevels.xml",
    "CIV5SmallAwards.xml", "CIV5Specialists.xml", "CIV5Trades.xml", "CIV5TurnTimers.xml", "CIV5GoodyHuts.xml",
    "CIV5Victories.xml", "CIV5Votes.xml", "CIV5VoteSources.xml", "CIV5Worlds.xml", "CIV5Colors.xml",
    "CIV5InterfaceModes.xml", "CIV5PlayerColors.xml", "CIV5LeaderTables.xml", "CIV5Leader_Alexander.xml",
    "CIV5Leader_Askia.xml", "CIV5Leader_Augustus.xml", "CIV5Leader_Barbarian.xml", "CIV5Leader_Bismark.xml",
    "CIV5Leader_Catherine.xml", "CIV5Leader_Darius.xml", "CIV5Leader_Elizabeth.xml", "CIV5Leader_Gandhi.xml",
    "CIV5Leader_HarunAlRashid.xml", "CIV5Leader_Hiawatha.xml", "CIV5Leader_Montezuma.xml", "CIV5Leader_Napoleon.xml",
    "CIV5Leader_OdaNobunaga.xml", "CIV5Leader_Ramesses.xml", "CIV5Leader_Ramkhamhaeng.xml", "CIV5Leader_Suleiman.xml",
    "CIV5Leader_Washington.xml", "CIV5Leader_WuZetian.xml", "CIV5Routes.xml", "Notifications.xml",
    "Civ5Religions.xml", "CIV5Beliefs.xml", "CIV5Technologies.xml", "CIV5Features.xml", "CIV5Improvements.xml",
    "CIV5Resources.xml", "CIV5ResourceClasses.xml", "CIV5Terrains.xml", "CIV5Yields.xml",
    "Civ5AnimationCategories.xml", "Civ5AnimationPaths.xml", "CIV5Automates.xml", "CIV5Builds.xml",
    "CIV5Commands.xml", "CIV5Controls.xml", "Civ5EntityEvents.xml", "CIV5Missions.xml", "CIV5MultiUnitFormations.xml",
    "CIV5SpecialUnits.xml", "CIV5UnitMovementRates.xml", "CIV5Units.xml", "CIV5UnitClasses.xml",
    "CIV5UnitPromotions.xml", "CIV5Resolutions.xml", "UnitGameplay.xml",
};

// Not decompiled yet. The engine also reads the art and landmark definitions here, which only the graphics use.
bool CreateCoreDatabase(Database::Connection& database, const GameFiles& files, LogFunction log)
{
    std::string schema;
    if (!files.Read("Assets/SQL/Civ5EngineDatabaseSchema.sql", schema)
        || !database.ExecuteMultiple(schema.c_str(), (int)schema.size()))
        return false;

    {
        Database::Results insert;
        if (!database.Execute(insert, "Insert into ScannedFiles(Path, DateTime) values(?,?)", -1))
            return false;
        Database::XMLSerializer serializer(database);
        for (const char* name : g_gameplayFiles) {
            const std::string path = files.Find(name);
            if (path.empty())
                continue;
            if (!serializer.Load(files.FullPath(path).c_str()))
                log(("Failed to read gameplay xml! - " + path).c_str(), 2);
            StoreFileTime(insert, path, files.WriteTime(path));
        }
    }
    {
        Database::Results insert;
        if (!database.Execute(insert, "Insert into ApplicationInfo(Version) values(?)", -1)
            || !insert.Bind(1, "1.0.3.279 (403694)", true) || !insert.Execute())
            return false;
    }
    return database.Execute("VACUUM", -1) && database.Execute("ANALYZE", -1);
}

// The port of f_004a5f70 of the decomp.
bool LoadPackages(Database::Connection& database, const GameFiles& files, LogFunction log)
{
    Database::Results insert;
    if (!database.Execute(insert, "INSERT INTO DownloadableContent(PackageID, FriendlyNameKey, DescriptionKey, Version, "
            "IsFiraxisContent, IsActive, IsBaseContentUpgrade) VALUES(?,?,?,?,?,?,?);", -1))
        return false;
    for (const Package& package : files.Packages()) {
        if (!package.official)
            continue;
        insert.Bind(1, package.id.c_str(), true);
        insert.Bind(2, ("TXT_KEY_" + package.id + "_NAME").c_str(), true);
        insert.Bind(3, ("TXT_KEY_" + package.id + "_DESCRIPTION").c_str(), true);
        insert.Bind(4, package.version);
        insert.Bind(5, package.official);
        insert.Bind(6, package.active);
        insert.Bind(7, package.upgrade);
        insert.Execute();
        insert.Reset();
    }

    bool ok = true;
    Database::XMLSerializer serializer(database);
    serializer.AddTableToPackageTagList("Civilizations");
    serializer.AddTableToPackageTagList("Leaders");
    for (const Package& package : files.Packages()) {
        if (!package.active)
            continue;
        serializer.SetPackageTag(package.id.c_str());
        for (const std::string& name : package.gameData) {
            const std::string path = files.Find(name);
            if (!serializer.Load(files.FullPath(path.empty() ? package.folder + "\\" + name : path).c_str())) {
                log(("Failed to load " + name).c_str(), 2);
                ok = false;
            }
        }
    }
    return ok;
}

}
