#include "Engine/GameDatabases.h"
#include "Engine/Packages.h"
#include "Database/Results.h"
#include "Database/XMLSerializer.h"
#include <windows.h>

// Laid out as f_004a6bf0 of the decomp declares it.
struct Path_004a6bf0 {
    char m_ac[0x218];
};
void AddGameFiles_004a6bf0(std::vector<Path_004a6bf0>& files);

// It declares its own copy of this; the room it makes changes nothing else.
template <> void std::vector<Path_004a6bf0>::reserve(size_type) {}

// f_004a6b90 of the decomp: a file that isn't found is left out.
void AddFile_004a6bf0(std::vector<Path_004a6bf0>& files, const char* name)
{
    Archive* archive;
    const FileEntry* entry = FindFileEntry(name, &archive);
    if (!entry)
        return;
    const std::string path = Narrow(GetEntryPath(*entry).c_str());
    Path_004a6bf0 file = {};
    path.copy(file.m_ac, sizeof(file.m_ac) - 1);
    files.push_back(file);
}

namespace Engine {

namespace {

class Logger : public Database::IDatabaseLogger {
public:
    explicit Logger(LogFunction log) : m_log(log) {}
    virtual void LogMessage(const char* message, int level) { m_log(message ? message : "", level); }

private:
    LogFunction m_log;
};

}

Database::IDatabaseLogger* NewLogger(LogFunction log)
{
    return new Logger(log);
}

// 004a4db0. The time is in 100 ns steps since 1601, 0 if unknown.
bool StoreFileTime(Database::Results& insert, const std::string& path)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    __int64 time = 0;
    if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data))
        time = ((__int64)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
    return insert.Bind(1, path.c_str(), true) && insert.Bind(2, time) && insert.Execute() && insert.Reset();
}

// Not decompiled yet. The engine also reads the art and landmark definitions here, which only the graphics use.
bool CreateCoreDatabase(Database::Connection& database, LogFunction log)
{
    std::string schema;
    if (!ReadGameFile("Assets/SQL/Civ5EngineDatabaseSchema.sql", schema)
        || !database.ExecuteMultiple(schema.c_str(), (int)schema.size()))
        return false;

    {
        Database::Results insert;
        if (!database.Execute(insert, "Insert into ScannedFiles(Path, DateTime) values(?,?)", -1))
            return false;
        Database::XMLSerializer serializer(database);
        std::vector<Path_004a6bf0> paths;
        AddGameFiles_004a6bf0(paths);
        for (const Path_004a6bf0& file : paths) {
            const std::string path = file.m_ac;
            if (!serializer.Load(Wide(path.c_str()).c_str()))
                log(("Failed to read gameplay xml! - " + path).c_str(), 2);
            StoreFileTime(insert, path);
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
bool LoadPackages(Database::Connection& database, LogFunction log)
{
    Database::Results insert;
    if (!database.Execute(insert, "INSERT INTO DownloadableContent(PackageID, FriendlyNameKey, DescriptionKey, Version, "
            "IsFiraxisContent, IsActive, IsBaseContentUpgrade) VALUES(?,?,?,?,?,?,?);", -1))
        return false;
    for (const Package& package : GetPackages()) {
        if (!package.IsOfficial())
            continue;
        insert.Bind(1, package.id.c_str(), true);
        insert.Bind(2, ("TXT_KEY_" + package.id + "_NAME").c_str(), true);
        insert.Bind(3, ("TXT_KEY_" + package.id + "_DESCRIPTION").c_str(), true);
        insert.Bind(4, package.version);
        insert.Bind(5, package.IsOfficial());
        insert.Bind(6, package.IsOn(SET_GAMEPLAY));
        insert.Bind(7, (package.flags & PACKAGE_UPGRADE) != 0);
        insert.Execute();
        insert.Reset();
    }

    bool ok = true;
    Database::XMLSerializer serializer(database);
    serializer.AddTableToPackageTagList("Civilizations");
    serializer.AddTableToPackageTagList("Leaders");
    for (Package& package : GetPackages()) {
        if (!package.IsOn(SET_GAMEPLAY))
            continue;
        serializer.SetPackageTag(package.id.c_str());
        std::vector<std::string> files;
        package.GetFiles("GameData", &files, FILES_OF_OFFICIAL, SET_ANY, 0, nullptr);
        for (const std::string& file : files) {
            if (!serializer.Load(Wide(file.c_str()).c_str())) {
                log(("Failed to load " + file).c_str(), 2);
                ok = false;
            }
        }
    }
    return ok;
}

}
