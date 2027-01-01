// The mods' database: opening it, and filling it from the mods' descriptions (*.modinfo).
#include "Engine/Mods.h"
#include "Engine/Packages.h"
#include "art_xml.h"
#include <climits>
#include <cstring>
#include <windows.h>
#include <shlwapi.h>

namespace Engine {

// 00a148f0
static const char s_tables[] =
    "CREATE TABLE SteamWorkshopSubscribedFiles('PublishedFileId' INTEGER PRIMARY KEY, 'FileName' TEXT, 'Title' TEXT, 'State' "
    "TEXT, 'LastUpdated' INTEGER);"
    "CREATE TABLE SteamWorkshopMods('PublishedFileId' INTEGER NOT NULL, 'ModId' TEXT NOT NULL, 'Version' INTEGER NOT NULL);"
    "CREATE TABLE Mods('RowID' INTEGER PRIMARY KEY  AUTOINCREMENT  NOT NULL , 'ModID' TEXT NOT NULL , 'Version' TEXT, 'Type' "
    "INTEGER DEFAULT 1, 'Installed' BOOL DEFAULT 0, 'Enabled' BOOL DEFAULT 0, 'Activated' BOOL DEFAULT 0, 'LastRetrieved' "
    "DATETIME);"
    "CREATE TABLE ModActions('ModID' TEXT NOT NULL , 'Version' INTEGER NOT NULL, 'Location' TEXT NOT NULL , 'Action' TEXT "
    "NOT NULL , 'Param1' TEXT, FOREIGN KEY (ModID, Version) REFERENCES Mods(ModID, Version));"
    "CREATE TABLE ModRelationships('ModID' TEXT NOT NULL, 'Version' INTEGER NOT NULL, 'Type' INTEGER NOT NULL, 'RelModId' "
    "TEXT NOT NULL, MinVersion INTEGER DEFAULT 0, MaxVersion INTEGER DEFAULT 2147483647, RelModTitle TEXT, FOREIGN "
    "KEY(ModID, Version) REFERENCES Mods(ModID, Version));"
    "CREATE TABLE DlcRelationships('ModID' TEXT NOT NULL, 'Version' INTEGER NOT NULL, 'Type' INTEGER NOT NULL, 'PackageId' "
    "TEXT NOT NULL, MinVersion INTEGER DEFAULT 0, MaxVersion INTEGER DEFAULT 1, FOREIGN KEY(ModID, Version) REFERENCES "
    "Mods(ModID, Version));"
    "CREATE TABLE GameVersionRelationships('ModID' TEXT NOT NULL, 'Version' INTEGER NOT NULL, 'Type' INTEGER NOT NULL, "
    "MinVersion DEFAULT '1.0.0.0', MaxVersion NOT NULL, FOREIGN KEY(ModID, Version) REFERENCES Mods(ModID, Version));"
    "CREATE TABLE ModEntryPoints('ModID' TEXT NOT NULL , 'Version' INTEGER NOT NULL, 'Name' TEXT NOT NULL , 'Description' "
    "TEXT NOT NULL, 'Type' TEXT NOT NULL, 'File' TEXT, FOREIGN KEY (ModID, Version) REFERENCES Mods(ModID, Version));"
    "CREATE TABLE ModRatings('RecordID');"
    "CREATE TABLE ModFiles('ModID' TEXT NOT NULL , 'Version' INTEGER NOT NULL, 'Path' TEXT NOT NULL , 'md5' TEXT, "
    "'EvaluatedPath' TEXT, Import INTEGER DEFAULT 0, PRIMARY KEY ('ModID', 'Version', 'Path'), FOREIGN KEY (ModID, Version) "
    "REFERENCES Mods(ModID, Version));"
    "CREATE TABLE ModProperties('ModID' TEXT NOT NULL , 'Version' INTEGER NOT NULL, 'Name' TEXT NOT NULL , 'Value' TEXT, "
    "PRIMARY KEY ('ModID', 'Version', 'Name'), FOREIGN KEY (ModID, Version) REFERENCES Mods(ModID, Version));"
    "CREATE TABLE ModSystemSettings('Name' TEXT PRIMARY KEY NOT NULL, 'Value' TEXT);"
    "CREATE TABLE ScannedFiles('FileName' TEXT PRIMARY KEY NOT NULL, 'HighDateTime' INTEGER NOT NULL, 'LowDateTime' INTEGER "
    "NOT NULL);"
    "CREATE TRIGGER OnDeleteMod AFTER DELETE ON Mods BEGIN DELETE from ModProperties where ModID = old.ModID and Version = "
    "old.Version; DELETE from ModFiles where ModID = old.ModID and Version = old.Version; DELETE from ModActions where ModID "
    "= old.ModID and Version = old.Version; DELETE from ModEntryPoints where ModID = old.ModID and Version = old.Version; "
    "DELETE from ModRelationships where ModID = old.ModID and Version = old.Version; DELETE from DlcRelationships where "
    "ModID = old.ModID and Version = old.Version; DELETE from GameVersionRelationships where ModID = old.ModID and Version = "
    "old.Version; DELETE from SteamWorkshopMods where ModId = old.ModID and Version = old.Version;END;"
    "CREATE TRIGGER OnDeleteScannedFile AFTER DELETE ON ScannedFiles BEGIN DELETE FROM Mods WHERE EXISTS (SELECT 1 FROM "
    "ModFiles WHERE EvaluatedPath = old.FileName AND ModID = Mods.ModID AND Version = Mods.Version);END;"
    "CREATE TRIGGER OnDeleteSteamWorkshopMod AFTER DELETE On SteamWorkshopMods BEGIN Update SteamWorkshopSubscribedFiles SET "
    "State = 'Invalid' WHERE PublishedFileId = old.PublishedFileId; END; "
    "CREATE INDEX ModsEnabledIndex On Mods('Enabled');"
    "CREATE INDEX ModActionsIndex On ModActions('ModID', 'Version', 'Location');"
    "CREATE INDEX ModRelationshipsIndex ON ModRelationships('ModID', 'Version', 'Type');"
    "CREATE INDEX DlcRelationshipsIndex ON DlcRelationships('ModID', 'Version', 'Type');"
    "CREATE INDEX GameVersionRelationshipsIndex ON GameVersionRelationships('ModID', 'Version', 'Type');"
    "INSERT INTO ModSystemSettings('Name', 'Value') VALUES('Version', '14');";

static std::string ToUtf8(const std::wstring& text)
{
    char utf8[4 * MAX_PATH] = "";
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, utf8, sizeof(utf8), nullptr, nullptr);
    return utf8;
}

static std::wstring ToWide(const std::string& text)
{
    wchar_t wide[MAX_PATH] = L"";
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide, MAX_PATH);
    return wide;
}

static std::string Join(const std::string& folder, const std::string& name)
{
    wchar_t path[MAX_PATH] = L"";
    PathCombineW(path, ToWide(folder).c_str(), ToWide(name).c_str());
    return ToUtf8(path);
}

static bool StartsWith(const std::string& text, const std::string& start)
{
    return _strnicmp(text.c_str(), start.c_str(), start.size()) == 0;
}

// f_00407f90
bool ModsDatabase::Open(const std::wstring& path, const std::string& userData, LogFunction log)
{
    m_userData = userData;
    m_log = log;
    connection.SetLogger(NewLogger(log));
    if (!OpenFile(path))
        return false;
    const bool good = connection.Execute(actions,
        "SELECT ModID, Version, Action, Param1 from ModActions where ModID = ? and Version = ? and Location = ?", -1);
    DeactivateAll();
    return good;
}

// f_00408490
bool ModsDatabase::OpenFile(const std::wstring& path)
{
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES && connection.Open(ToUtf8(path).c_str(), 0x10002)) {
        Database::Results results(nullptr);
        if (connection.Execute(results, "SELECT Value from ModSystemSettings where Name = 'Version'", -1) && results.Step()
            && results.GetInt(0) == 14)
            return true;
        results.Release();
        connection.Close();
    }
    if (!DeleteFileW(path.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND)
        return false;
    return Create(path);
}

// f_00408610
bool ModsDatabase::Create(const std::wstring& path)
{
    if (!connection.Open(ToUtf8(path).c_str(), 0x10006))
        return false;
    connection.BeginTransaction();
    const bool good = connection.ExecuteMultiple(s_tables, -1);
    connection.EndTransaction();
    return good;
}

// 0040f110, in f_0040f2b0
bool ModFolders::Add(const std::string& folder, bool own)
{
    for (const Folder& known : m_folders) {
        if (StartsWith(folder, known.path))
            return false;
    }
    m_folders.push_back({folder, own});
    return true;
}

// 0040f200
bool ModFolders::Remove(const std::string& folder)
{
    for (size_t i = 0; i < m_folders.size(); ++i) {
        if (StartsWith(folder, m_folders[i].path)) {
            m_folders.erase(m_folders.begin() + i);
            return true;
        }
    }
    return false;
}

// f_007b0420
bool ModFolders::UpdatePackages()
{
    bool changed = false;
    for (const Package& package : GetPackages()) {
        const std::string folder = package.PathBeside("Scenarios\\");
        if (package.flags & PACKAGE_ENABLED && !(package.flags & PACKAGE_BROKEN) && package.IsOn(SET_GAMEPLAY))
            changed |= Add(folder);
        else
            changed |= Remove(folder);
    }
    return changed;
}

// 00417600, in f_0041b340: a folder's own files first, then its subfolders'
void ModFolders::FindFiles(const std::string& folder, const char* pattern, std::vector<std::string>& files)
{
    WIN32_FIND_DATAW found;
    HANDLE search = FindFirstFileW(ToWide(Join(folder, pattern)).c_str(), &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            const DWORD unseen = FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM;
            if ((found.dwFileAttributes & unseen) != unseen && !(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                files.push_back(Join(folder, ToUtf8(found.cFileName)));
        } while (FindNextFileW(search, &found));
        FindClose(search);
    }
    search = FindFirstFileW(ToWide(Join(folder, "*")).c_str(), &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && wcscmp(found.cFileName, L".") != 0 && wcscmp(found.cFileName, L"..") != 0)
                FindFiles(Join(folder, ToUtf8(found.cFileName)), pattern, files);
        } while (FindNextFileW(search, &found));
        FindClose(search);
    }
}

bool ModFolders::GetTime(const std::string& path, FileTime& time)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(ToWide(path).c_str(), GetFileExInfoStandard, &data))
        return false;
    time.high = (int)data.ftLastWriteTime.dwHighDateTime;
    time.low = (int)data.ftLastWriteTime.dwLowDateTime;
    return true;
}

// 004101c0
bool ModFolders::IsUnchanged(Database::Results& known, const std::string& path)
{
    FileTime time;
    if (!GetTime(path, time))
        return false;
    known.Bind(1, path.c_str(), -1, false);
    const bool same = known.Step() && known.GetInt(0) == time.high && known.GetInt(1) == time.low;
    known.Reset();
    return same;
}

// f_0040f2b0
void ModFolders::FindMods()
{
    std::vector<std::string> descriptions, packed;
    for (const Folder& folder : m_folders) {
        FindFiles(folder.path, "*.modinfo", descriptions);
        FindFiles(folder.path, "*.civ5mod", packed);
    }
    Database::Connection& database = m_mods.connection;
    const int changes = database.TotalChanges();
    DropChanged(descriptions, packed);
    Database::Results insert(nullptr), known(nullptr);
    database.Execute(insert, "INSERT INTO ScannedFiles('FileName', 'HighDateTime', 'LowDateTime') VALUES(?,?,?)", -1);
    database.Execute(known, "SELECT HighDateTime, LowDateTime FROM ScannedFiles WHERE FileName = ?", -1);
    database.BeginDeferredTransaction();
    for (const std::string& path : descriptions) {
        if (IsUnchanged(known, path))
            continue;
        std::string text;
        if (ReadFromDisk(ToWide(path), text)) {
            AddMod(text, path);
            ++m_mods.changes;
        }
        FileTime time;
        if (GetTime(path, time)) {
            insert.Bind(1, path.c_str(), -1, false);
            insert.Bind(2, time.high);
            insert.Bind(3, time.low);
            insert.Execute();
            insert.Reset();
        }
    }
    database.CommitTransaction();
    for (const std::string& path : packed) {
        if (!IsUnchanged(known, path)) {
            m_hasPacked = true;
            ++m_mods.changes;
            break;
        }
    }
    if (changes != database.TotalChanges()) {
        database.Analyze();
        database.Vacuum();
    }
}

// 00410240. Deleting a file here deletes its mod too, through the database's triggers.
void ModFolders::DropChanged(const std::vector<std::string>& descriptions, const std::vector<std::string>& packed)
{
    Database::Connection& database = m_mods.connection;
    Database::Results select(nullptr), remove(nullptr);
    database.Execute(select, "SELECT FileName, HighDateTime, LowDateTime from ScannedFiles", -1);
    database.Execute(remove, "DELETE FROM ScannedFiles WHERE FileName = ?", -1);
    std::vector<std::pair<std::string, FileTime>> files;
    while (select.Step()) {
        const char* const name = select.GetText(0);
        files.push_back({name ? name : "", {select.GetInt(1), select.GetInt(2)}});
    }
    select.Reset();
    database.BeginDeferredTransaction();
    bool changed = false;
    for (const auto& file : files) {
        const size_t dot = file.first.rfind('.');
        const std::string ending = dot == std::string::npos ? "" : file.first.substr(dot);
        const std::vector<std::string>* const present = StartsWith(ending, ".modinfo") ? &descriptions : StartsWith(ending, ".civ5mod") ? &packed : nullptr;
        bool found = false;
        for (size_t i = 0; present && i < present->size() && !found; ++i)
            found = StartsWith(file.first, (*present)[i]);
        FileTime time;
        if (found && GetTime(file.first, time) && time.high == file.second.high && time.low == file.second.low)
            continue;
        remove.Bind(1, file.first.c_str(), true);
        remove.Execute();
        remove.Reset();
        changed = true;
    }
    if (changed)
        ++m_mods.changes;
    database.CommitTransaction();
}

// A value of a mod's description, as it is in the file
struct Text {
    const char* start = nullptr;
    unsigned int length = 0;
    void Bind(Database::Results& results, int column, bool copy) const { results.Bind(column, start, (int)length, copy); }
};

static Text TextOf(XmlNode_004a5200& node)
{
    Text text;
    node.GetText(&text.start, &text.length);
    return text;
}

static Text TextOf(XmlAttribute_004a4ff0& attribute)
{
    Text text;
    attribute.GetText(&text.start, &text.length);
    return text;
}

static bool FirstChild(const XmlNode_004a5200& node, XmlNode_004a5200& child, const char* name)
{
    return node.FirstChild(&child, name, (unsigned int)strlen(name));
}

static bool NextSibling(XmlNode_004a5200& node, const char* name) { return node.NextSibling(&node, name, (unsigned int)strlen(name)); }

static bool FirstAttribute(const XmlNode_004a5200& node, XmlAttribute_004a4ff0& attribute, const char* name)
{
    return node.FirstAttribute(&attribute, name, (unsigned int)strlen(name));
}

template <class T> static void ReadAttribute(const XmlNode_004a5200& node, const char* name, T* value)
{
    XmlAttribute_004a4ff0 attribute;
    if (!FirstAttribute(node, attribute, name))
        return;
    if constexpr (sizeof(T) == sizeof(bool))
        attribute.ReadBool(value);
    else
        attribute.ReadInt(value);
}

// Statements that start with the mod's ID and version
class ModInsert {
public:
    ModInsert(const Database::Connection& database, const char* statement, const std::string& id, int version)
        : results(nullptr), m_id(id), m_version(version)
    {
        database.Execute(results, statement, -1);
    }
    void Begin()
    {
        results.Bind(1, m_id.c_str(), (int)m_id.size(), false);
        results.Bind(2, m_version);
    }
    void Finish()
    {
        results.Execute();
        results.Reset();
    }
    Database::Results results;

private:
    const std::string& m_id;
    int m_version;
};

// What a mod needs, refers to or doesn't go with. A handle and the versions of a package stay as they were when the next
// element lacks them, as in the original.
static void AddRelations(const XmlNode_004a5200& root, const char* name, int type, ModInsert& mods, ModInsert& packages, ModInsert& games)
{
    XmlNode_004a5200 section, child;
    if (!FirstChild(root, section, name))
        return;
    if (FirstChild(section, child, "Mod")) {
        XmlAttribute_004a4ff0 id, title;
        do {
            int first = 0, last = INT_MAX;
            FirstAttribute(child, id, "id");
            ReadAttribute(child, "minversion", &first);
            ReadAttribute(child, "maxversion", &last);
            Text titleText;
            if (FirstAttribute(child, title, "title"))
                titleText = TextOf(title);
            mods.Begin();
            TextOf(id).Bind(mods.results, 3, false);
            mods.results.Bind(4, type);
            mods.results.Bind(5, first);
            mods.results.Bind(6, last);
            if (titleText.length > 0)
                titleText.Bind(mods.results, 7, false);
            else
                mods.results.BindNULL(7);
            mods.Finish();
        } while (NextSibling(child, "Mod"));
    }
    if (FirstChild(section, child, "Dlc")) {
        XmlAttribute_004a4ff0 id;
        int first = 0, last = 1;
        do {
            FirstAttribute(child, id, "id");
            ReadAttribute(child, "minversion", &first);
            ReadAttribute(child, "maxversion", &last);
            packages.Begin();
            TextOf(id).Bind(packages.results, 3, false);
            packages.results.Bind(4, type);
            packages.results.Bind(5, first);
            packages.results.Bind(6, last);
            packages.Finish();
        } while (NextSibling(child, "Dlc"));
    }
    if (FirstChild(section, child, "Game")) {
        XmlAttribute_004a4ff0 first, last;
        do {
            FirstAttribute(child, first, "minversion");
            FirstAttribute(child, last, "maxversion");
            games.Begin();
            games.results.Bind(3, type);
            TextOf(first).Bind(games.results, 4, false);
            TextOf(last).Bind(games.results, 5, false);
            games.Finish();
        } while (NextSibling(child, "Game"));
    }
}

// 0041a3a0, without the last slash
static std::string FolderOf(const std::string& path)
{
    const size_t slash = path.find_last_of("\\/");
    if (slash == std::string::npos)
        return std::string();
    return path.substr(0, slash);
}

// 004105e0
bool ModFolders::AddMod(const std::string& text, const std::string& path)
{
    const Database::Connection& database = m_mods.connection;
    XmlDocument_004fed30 document;
    if (!document.Parse(text))
        return false;
    XmlNode_004a5200 root;
    document.FindRoot(&root);
    std::string id;
    int version = -1;
    if (!root.GetAttribute(&id, "id"))
        return false;
    XmlAttribute_004a4ff0 versionAttribute;
    if (!FirstAttribute(root, versionAttribute, "version") || !versionAttribute.ReadInt(&version) || version < 0)
        return false;

    ModInsert remove(database, "DELETE FROM Mods where ModID = ? and Version = ?", id, version);
    remove.Begin();
    remove.Finish();
    ModInsert insert(database, "INSERT INTO Mods(ModID, Version, Installed) VALUES(?, ?, 1)", id, version);
    insert.Begin();
    insert.Finish();

    XmlNode_004a5200 section, child;
    if (FirstChild(root, section, "Properties") && section.FirstChild(&child, nullptr, 0)) {
        ModInsert properties(database, "INSERT INTO ModProperties(ModID, Version, Name, Value) VALUES(?, ?, ?, ?)", id, version);
        do {
            const std::string name = child.GetName();
            properties.Begin();
            properties.results.Bind(3, name.c_str(), (int)name.size(), false);
            TextOf(child).Bind(properties.results, 4, false);
            properties.Finish();
        } while (child.NextSibling(&child, nullptr, 0));
    }

    {
        ModInsert mods(database,
            "INSERT INTO ModRelationships(ModID, Version, RelModID, Type, MinVersion, MaxVersion, RelModTitle) VALUES(?,?,?,?,?,?,?)", id, version);
        ModInsert packages(database,
            "INSERT INTO DlcRelationships(ModID, Version, PackageId, Type, MinVersion, MaxVersion) VALUES(?,?,?,?,?,?)", id, version);
        ModInsert games(database,
            "INSERT INTO GameVersionRelationships(ModID, Version, Type, MinVersion, MaxVersion) VALUES(?,?,?,?,?)", id, version);
        AddRelations(root, "Dependencies", 2, mods, packages, games);
        AddRelations(root, "References", 1, mods, packages, games);
        AddRelations(root, "Blocks", -1, mods, packages, games);
    }

    ModInsert files(database, "INSERT INTO ModFiles(ModID, Version, Path, md5, EvaluatedPath, Import) VALUES(?, ?, ?, ?, ?, ?)", id, version);
    if (FirstChild(root, section, "Files") && FirstChild(section, child, "File")) {
        const std::string folder = FolderOf(path);
        XmlAttribute_004a4ff0 checksum;
        do {
            FirstAttribute(child, checksum, "md5");
            const Text name = TextOf(child);
            const std::string file(name.start ? name.start : "", name.length);
            bool import = true;
            ReadAttribute(child, "import", &import);
            wchar_t full[MAX_PATH] = L"";
            wcscpy(full, ToWide(folder).c_str());
            PathAppendW(full, ToWide(file).c_str());
            files.Begin();
            files.results.Bind(3, ToUtf8(ToWide(file)).c_str(), true);
            TextOf(checksum).Bind(files.results, 4, true);
            files.results.Bind(5, ToUtf8(full).c_str(), true);
            files.results.Bind(6, (int)import);
            files.Finish();
        } while (NextSibling(child, "File"));
    }

    if (FirstChild(root, section, "Actions") && section.FirstChild(&child, nullptr, 0)) {
        ModInsert actions(database, "INSERT INTO ModActions(ModID, Version, Location, Action, Param1) VALUES(?, ?, ?, ?, ?);", id, version);
        do {
            const std::string place = child.GetName();
            XmlNode_004a5200 action;
            if (!child.FirstChild(&action, nullptr, 0))
                continue;
            do {
                const std::string name = action.GetName();
                actions.Begin();
                actions.results.Bind(3, place.c_str(), (int)place.size(), false);
                actions.results.Bind(4, name.c_str(), (int)name.size(), false);
                TextOf(action).Bind(actions.results, 5, false);
                actions.Finish();
            } while (action.NextSibling(&action, nullptr, 0));
        } while (child.NextSibling(&child, nullptr, 0));
    }

    if (FirstChild(root, section, "EntryPoints") && section.FirstChild(&child, nullptr, 0)) {
        ModInsert points(database, "INSERT INTO ModEntryPoints(ModID, Version, Name, Description, Type, File) VALUES(?, ?, ?, ?, ?, ?)", id, version);
        XmlAttribute_004a4ff0 type, file;
        XmlNode_004a5200 name, description;
        do {
            FirstAttribute(child, type, "type");
            FirstAttribute(child, file, "file");
            FirstChild(child, name, "Name");
            FirstChild(child, description, "Description");
            points.Begin();
            TextOf(name).Bind(points.results, 3, false);
            TextOf(description).Bind(points.results, 4, false);
            TextOf(type).Bind(points.results, 5, false);
            TextOf(file).Bind(points.results, 6, false);
            points.Finish();
        } while (child.NextSibling(&child, nullptr, 0));
    }

    // The description itself: deleting it from ScannedFiles finds the mod by this.
    const std::string own = path.substr(path.find_last_of("\\/") + 1);
    files.Begin();
    files.results.Bind(3, own.c_str(), (int)own.size(), false);
    files.results.BindNULL(4);
    files.results.Bind(5, path.c_str(), (int)path.size(), false);
    files.results.Bind(6, 0);
    files.Finish();
    return true;
}

// f_0040ff20
bool ModFolders::CanDelete(const ModId& mod) const
{
    Database::Results files(nullptr);
    if (!m_mods.connection.Execute(files, "SELECT EvaluatedPath from ModFiles where ModId = ? and Version = ?", -1))
        return true;
    files.Bind(1, mod.id.c_str(), -1, false);
    files.Bind(2, mod.version);
    while (files.Step()) {
        const char* const path = files.GetText(0);
        bool found = false;
        for (const Folder& folder : m_folders)
            found |= folder.own && path && StartsWith(path, folder.path);
        if (!found)
            return false;
    }
    return true;
}

// Part of f_007b2970
bool Mods::Start(const std::wstring& cacheFolder, const std::wstring& modsFolder, const std::wstring& userData, LogFunction log)
{
    m_cacheFolder = ToUtf8(cacheFolder);
    m_log = log;
    if (!database.Open(ToWide(Join(m_cacheFolder, "Civ5ModsDatabase.db")), ToUtf8(userData), log))
        return false;
    folders.Add(ToUtf8(modsFolder), true);
    folders.Add("Tutorials\\");
    folders.UpdatePackages();
    folders.FindMods();
    return true;
}

}
