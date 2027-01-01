#include "Engine/Mods.h"
#include "Engine/Packages.h"
#include "Database/BinaryIO.h"
#include "Database/Results.h"
#include "Database/XMLSerializer.h"
#include "Localization/Language.h"
#include "art_files.h"
#include <windows.h>
#include <algorithm>

namespace Localization {
CVLOCALIZATION_API bool InitializeDictionary(Database::Connection& database, const char* languageTable, const char* language, bool localizedText);
CVLOCALIZATION_API bool ShutdownDictionary();
}

bool LoadStrategicViewArt_004a5200(Database::Connection* database, const char* file, const char* tileType);
bool ReadLandmarkTypes_004a5100(Database::Connection* database, XmlDocument_004fed30& document);
bool ReadLandmarks_004a5410(Database::Connection* database, XmlDocument_004fed30& document);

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

// These are laid out as f_004a5850 and f_004a4e30 declare them.
class Path_004a5850 {
public:
    const char* GetUtf8Path();
    char m_ac[0x218];
};
const char* Path_004a5850::GetUtf8Path() { return m_ac; }

static Path_004a5850 MakePath_004a5850(const std::string& name)
{
    Path_004a5850 path = {};
    name.copy(path.m_ac, sizeof(path.m_ac) - 1);
    return path;
}

class PathW_004a4e30 {
public:
    const wchar_t* c_str();
    wchar_t m_szPath[MAX_PATH];
};
const wchar_t* PathW_004a4e30::c_str() { return m_szPath; }

bool IsFileCached_004a4e30(Database::Results& query, PathW_004a4e30& path);
bool IsFileCached_004a5850(Database::Results& query, Path_004a5850& path)
{
    PathW_004a4e30 wide = {};
    Wide(path.m_ac).copy(wide.m_szPath, MAX_PATH - 1);
    return IsFileCached_004a4e30(query, wide);
}

class Version_004a5850 {
public:
    int CompareNoCase(const char* other) const;
    const char* m_szText;
};
int Version_004a5850::CompareNoCase(const char* other) const { return _stricmp(m_szText, other); }

struct EngineOwner_004a5850 {
    char m_ac00[0x6c];
    Version_004a5850 m_kVersion;
};
static EngineOwner_004a5850 s_owner = {{}, {"1.0.3.279 (403694)"}};
EngineOwner_004a5850* g_pEngineOwner_004a5850 = &s_owner;
// Raised when the packages or mods change.
bool g_bCacheOff_004a5850;

bool IsCacheCurrent_004a5850(Path_004a5850& database, std::vector<Path_004a5850>& files, bool checkVersion);

// f_004a5e80
static void LoadLandmarkArt(const std::vector<std::string>& files, Database::Connection& database)
{
    XmlDocuments documents;
    LoadXmlDocuments(files, documents);
    for (XmlDocument_004fed30& document : documents)
        ReadLandmarkTypes_004a5100(&database, document);
    for (XmlDocument_004fed30& document : documents)
        ReadLandmarks_004a5410(&database, document);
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

// f_00625240
static void CollectFiles(const char* kind, std::vector<std::string>& files, unsigned int how, int set)
{
    for (Package& package : GetPackages())
        package.GetFiles(kind, &files, how, set, 0, nullptr);
}

static std::vector<std::string> GetUnitArtFiles()
{
    std::vector<std::string> files = {"Assets\\Units\\Civ5ArtDefines_UnitMembers.xml", "Assets\\Units\\Civ5ArtDefines_Units.xml",
        "Assets\\Units\\Civ5ArtDefines_UnitMemberTemplates.xml"};
    CollectFiles("UnitArtDefines", files, FILES_OF_OFFICIAL, SET_ANY);
    return files;
}

static std::vector<std::string> GetLandmarkFiles()
{
    std::vector<std::string> files = {"Assets\\Buildings\\Civ5ArtDefines_Landmarks.xml",
        "Assets\\Buildings\\Civ5ArtDefines_LandmarkTypes.xml"};
    CollectFiles("LandmarkDefines", files, FILES_OF_OFFICIAL, SET_ANY);
    return files;
}

static std::vector<std::string> GetRuleFiles()
{
    std::vector<Path_004a6bf0> paths;
    AddGameFiles_004a6bf0(paths);
    std::vector<std::string> files;
    for (const Path_004a6bf0& path : paths)
        files.push_back(path.m_ac);
    return files;
}

static std::vector<std::string> FindInFolders(const std::vector<std::string>& folders, const char* pattern)
{
    std::vector<std::string> files;
    for (const std::string& folder : folders) {
        const std::vector<std::string> found = ListFolder(folder, pattern);
        files.insert(files.end(), found.begin(), found.end());
    }
    // f_004d6600: Windows cleans the paths, which leaves only backslashes.
    for (std::string& file : files)
        std::replace(file.begin(), file.end(), '/', '\\');
    return files;
}

// f_007b42b0
std::vector<std::string> FindMapScripts(const std::string& userMaps)
{
    std::vector<std::string> folders = {"Assets/Maps", userMaps};
    CollectFiles("MapDirectory", folders, FILES_IN_LISTS, SET_GAMEPLAY);
    return FindInFolders(folders, "*.lua");
}

// f_007b3dd0
std::vector<std::string> FindMaps(const std::string& userMaps)
{
    std::vector<std::string> folders = {"Assets/Maps"};
    CollectFiles("MapDirectory", folders, FILES_IN_LISTS, SET_GAMEPLAY);
    folders.push_back(userMaps);
    return FindInFolders(folders, "*.Civ5Map");
}

// f_004a7110
bool CreateCoreDatabase(Database::Connection& database, const std::string& cacheFolder, LogFunction log)
{
    std::string schema;
    if (ReadGameFile("Assets/SQL/Civ5EngineDatabaseSchema.sql", schema))
        database.ExecuteMultiple(schema.c_str(), (int)schema.size());

    const char* const addFile = "Insert into ScannedFiles(Path, DateTime) values(?,?)";
    {
        const std::vector<std::string> files = GetUnitArtFiles();
        LoadUnitArt(files, database);
        Database::Results insert;
        if (database.Execute(insert, addFile, -1)) {
            for (const std::string& file : files)
                StoreFileTime(insert, file);
        }
    }
    LoadStrategicViewArt_004a5200(&database, "Civ5ArtDefines_SV_Features.xml", "Feature");
    LoadStrategicViewArt_004a5200(&database, "Civ5ArtDefines_SV_Improvements.xml", "Improvement");
    LoadStrategicViewArt_004a5200(&database, "Civ5ArtDefines_SV_Resources.xml", "Resource");
    LoadStrategicViewArt_004a5200(&database, "Civ5ArtDefines_SV_Terrain.xml", "Terrain");
    LoadStrategicViewArt_004a5200(&database, "Civ5ArtDefines_SV_Units.xml", "Unit");

    Database::Results insert;
    database.Execute(insert, addFile, -1);
    {
        const std::vector<std::string> files = GetLandmarkFiles();
        LoadLandmarkArt(files, database);
        for (const std::string& file : files)
            StoreFileTime(insert, file);
    }
    {
        Database::XMLSerializer serializer(database);
        for (const std::string& file : GetRuleFiles()) {
            if (!serializer.Load(Wide(file.c_str()).c_str()))
                log(("Failed to read gameplay xml! - " + file).c_str(), 2);
            StoreFileTime(insert, file);
        }
    }
    {
        Database::Results version;
        if (database.Execute(version, "Insert into ApplicationInfo(Version) values(?)", -1)) {
            version.Bind(1, s_owner.m_kVersion.m_szText, true);
            version.Execute();
            version.Reset();
        }
    }
    database.Execute("VACUUM", -1);
    database.Execute("ANALYZE", -1);
    g_bCacheOff_004a5850 = false;
    return Database::BinaryIO((cacheFolder + "/Civ5CoreDatabase.db").c_str()).Save(database);
}

std::vector<std::string> GetCoreFiles()
{
    std::vector<std::string> files = GetRuleFiles();
    for (const std::vector<std::string>& more : {GetUnitArtFiles(), GetLandmarkFiles()})
        files.insert(files.end(), more.begin(), more.end());
    return files;
}

bool IsCacheCurrent(const std::string& path, const std::vector<std::string>& files, bool checkVersion)
{
    Path_004a5850 database = MakePath_004a5850(path);
    std::vector<Path_004a5850> paths;
    for (const std::string& file : files)
        paths.push_back(MakePath_004a5850(file));
    return IsCacheCurrent_004a5850(database, paths, checkVersion);
}

// f_004a5ad0
bool LoadCoreDatabase(Database::Connection& database, const std::string& cacheFolder)
{
    return Database::BinaryIO((cacheFolder + "/Civ5CoreDatabase.db").c_str()).Load(database);
}

static bool s_noFallback;

// The other half of f_004a5ad0
bool AttachTexts(Database::Connection& rules, const std::string& cacheFolder, const char* language, bool noFallback, LogFunction log)
{
    bool good = CreateTextDatabases(cacheFolder, log);
    Database::Results attach(nullptr);
    good &= rules.Execute(attach, "ATTACH ? AS Localization", -1);
    good &= attach.Bind(1, (cacheFolder + "/Localization-Merged.db").c_str(), true);
    good &= attach.Execute();
    Localization::InitializeDictionary(rules, "Languages", language, noFallback);
    s_noFallback = noFallback;
    return good;
}

// f_004a7e70, f_004a5ad0
bool ReloadRules(Database::Connection& rules, const std::string& cacheFolder, LogFunction log)
{
    g_bCacheOff_004a5850 = true;
    {
        Database::Connection plain;
        plain.SetLogger(NewLogger(log));
        if (!plain.Open(":memory:", 0x8006) || !CreateCoreDatabase(plain, cacheFolder, log))
            return false;
    }
    const std::string language = Localization::GetCurrentLanguage().GetType();
    Localization::ShutdownDictionary();
    rules.Execute("DETACH Localization", -1);
    bool good = LoadCoreDatabase(rules, cacheFolder);
    good &= AttachTexts(rules, cacheFolder, language.c_str(), s_noFallback, log);
    return good;
}

// f_004a7980. ScannedFiles never gets the map scripts, so if there are any, the counts differ and it builds a new one.
bool FillDatabase(Database::Connection& database, const std::string& cacheFolder, const std::string& userMaps, LogFunction log)
{
    std::vector<std::string> files = GetCoreFiles();
    const std::vector<std::string> scripts = FindMapScripts(userMaps);
    files.insert(files.end(), scripts.begin(), scripts.end());
    if (IsCacheCurrent(cacheFolder + "/Civ5CoreDatabase.db", files, true))
        return LoadCoreDatabase(database, cacheFolder);
    return CreateCoreDatabase(database, cacheFolder, log);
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
