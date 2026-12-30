#include "Engine/GameDatabases.h"
#include "Database/Results.h"
#include "Database/XMLSerializer.h"

// Laid out as f_004a6bf0 of the decomp declares it.
struct Path_004a6bf0 {
    char m_ac[0x218];
};
void AddGameFiles_004a6bf0(std::vector<Path_004a6bf0>& files);

// It declares its own copy of this; the room it makes changes nothing else.
template <> void std::vector<Path_004a6bf0>::reserve(size_type) {}

static const Engine::GameFiles* g_files;

// f_004a6b90 of the decomp: a file that isn't found is left out.
void AddFile_004a6bf0(std::vector<Path_004a6bf0>& files, const char* name)
{
    const std::string path = g_files->Find(name);
    if (path.empty())
        return;
    Path_004a6bf0 file = {};
    path.copy(file.m_ac, sizeof(file.m_ac) - 1);
    files.push_back(file);
}

namespace Engine {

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
        std::vector<Path_004a6bf0> paths;
        g_files = &files;
        AddGameFiles_004a6bf0(paths);
        for (const Path_004a6bf0& file : paths) {
            const std::string path = file.m_ac;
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
