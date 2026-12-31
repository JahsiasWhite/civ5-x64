// The ports of f_004b3080, f_004b33d0 and f_004b2940 of the decomp.
#include "Engine/GameDatabases.h"
#include "Engine/Packages.h"
#include "Database/BinaryIO.h"
#include "Database/Results.h"
#include "Database/ResultsCache.h"
#include "Database/XMLSerializer.h"
#include <cstdarg>
#include <cstdio>
#include <windows.h>

// Laid out as f_004b1c30 declares it.
struct LanguageTable_004b1c30 {
    std::string m_language;
    std::string m_table;
    std::string m_tagColumn;
    std::string m_textColumn;
    std::string m_pluralityColumn;
    std::string m_genderColumn;
};
bool __stdcall RegisterLanguageTables_004b1c30(Database::Connection& kDB, const std::vector<LanguageTable_004b1c30>& kTables);

static void Format(char* buffer, size_t size, const char* format, va_list arguments)
{
    std::vsnprintf(buffer, size, format, arguments);
}
#define FORMAT_FUNCTION(name, size)                 \
    void name(char* buffer, const char* format, ...) \
    {                                               \
        va_list arguments;                          \
        va_start(arguments, format);                \
        Format(buffer, size, format, arguments);    \
        va_end(arguments);                          \
    }
FORMAT_FUNCTION(FormatBuffer128_0062b610, 128)
FORMAT_FUNCTION(FormatBuffer256, 256)
FORMAT_FUNCTION(FormatBuffer512_0068a250, 512)

namespace Engine {

static const int OPEN_FLAGS = 0x8006;  // read, write, create, no mutex

static bool IsMerged(const Package& package)
{
    return package.IsOfficial() && !(package.flags & PACKAGE_BROKEN) && package.IsOn(SET_GAMEPLAY);
}

// f_004b2780 of the decomp, whose records have no usable definition there.
static bool ReadLanguageTables(const Database::Connection& database, std::vector<LanguageTable_004b1c30>& tables)
{
    Database::Results results;
    if (!database.Execute(results, "select Type, TableName, TagColumnName, TextColumnName, PluralityColumnName, "
            "GenderColumnName from Languages", -1))
        return false;
    while (results.Step()) {
        LanguageTable_004b1c30 table;
        table.m_language = results.GetText(0);
        table.m_table = results.GetText(1);
        table.m_tagColumn = results.GetText(2);
        table.m_textColumn = results.GetText(3);
        table.m_pluralityColumn = results.GetText(4);
        table.m_genderColumn = results.GetText(5);
        tables.push_back(table);
    }
    results.Reset();
    return true;
}

static std::string DatabasePath(const std::string& folder, const std::string& name)
{
    return folder + "/Localization-" + name + ".db";
}

static void Save(Database::Connection& database, const std::string& path)
{
    Database::BinaryIO file(path.c_str());
    file.Save(database);
}

// That there is no file is fine too.
static bool Delete(const std::string& path)
{
    return DeleteFileW(Wide(path.c_str()).c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
}

static bool Generate(const std::string& schemaPath, const std::vector<std::string>& paths,
    bool registerLanguages, const std::string& output, LogFunction log)
{
    std::vector<std::string> files = paths;
    files.push_back(schemaPath);
    if (IsCacheCurrent(output, files, false))
        return true;
    if (!Delete(output)) {
        log(("Could not delete " + output + "! Are you running multiple instances of the game or perhaps have the database "
            "opened in an editor?").c_str(), 0);
        return true;
    }
    Database::Connection database;
    if (!database.Open(":memory:", OPEN_FLAGS))
        return false;
    database.SetLogger(NewLogger(log));
    database.BeginTransaction();
    std::string schema;
    if (ReadGameFile(schemaPath.c_str(), schema))
        database.ExecuteMultiple(schema.c_str(), (int)schema.size());
    {
        Database::XMLSerializer serializer(database);
        Database::ResultsCache cache(database);
        serializer.UseTransactions(false);
        Database::Results insert;
        database.Execute(insert, "Insert into ScannedFiles(Path, DateTime) values(?,?)", -1);
        StoreFileTime(insert, schemaPath);
        for (const std::string& path : paths) {
            if (serializer.Load(Wide(path.c_str()).c_str(), cache))
                StoreFileTime(insert, path);
        }
        database.EndTransaction();
    }
    if (registerLanguages) {
        std::vector<LanguageTable_004b1c30> tables;
        if (!ReadLanguageTables(database, tables) || !RegisterLanguageTables_004b1c30(database, tables))
            return false;
    }
    Save(database, output);
    return true;
}

static bool Merge(const std::string& folder, LogFunction log)
{
    const std::string base = DatabasePath(folder, "BaseGame");
    const std::string merged = DatabasePath(folder, "Merged");
    std::vector<std::string> files = {base};
    for (const Package& package : GetPackages()) {
        if (IsMerged(package))
            files.push_back(DatabasePath(folder, package.name));
    }
    if (IsCacheCurrent(merged, files, false))
        return true;
    Database::Connection database;
    if (!database.Open(":memory:", OPEN_FLAGS))
        return false;
    database.SetLogger(NewLogger(log));
    Database::BinaryIO file(base.c_str());
    if (!file.Load(database))
        return false;
    database.Execute("Delete from ScannedFiles", -1);
    {
        Database::Results insert;
        database.Execute(insert, "Insert into ScannedFiles(Path, DateTime) values(?,?)", -1);
        StoreFileTime(insert, base);
        Database::Results attach;
        if (database.Execute(attach, "ATTACH ? AS ContentPackage", -1)) {
            for (const Package& package : GetPackages()) {
                if (!IsMerged(package))
                    continue;
                const std::string path = DatabasePath(folder, package.name);
                StoreFileTime(insert, path);
                attach.Bind(1, path.c_str(), true);
                if (!attach.Execute())
                    return false;
                database.Execute("INSERT OR REPLACE INTO LocalizedText SELECT * FROM ContentPackage.LocalizedText;", -1);
                attach.Reset();
                database.Execute("DETACH ContentPackage", -1);
            }
        }
        for (const char* change : {"Insert", "Delete", "Update"}) {
            char trigger[256];
            std::snprintf(trigger, sizeof(trigger), "CREATE TRIGGER If Not Exists ModText_%s AFTER %s ON LocalizedText BEGIN "
                "Insert or Ignore into ScannedFiles(Path, DateTime) VALUES('Mods', 0); END",
                change, change[0] == 'I' ? "INSERT" : change[0] == 'D' ? "DELETE" : "UPDATE");
            database.Execute(trigger, -1);
        }
    }
    if (!Delete(merged))
        return false;
    Save(database, merged);
    return true;
}

bool CreateTextDatabases(const std::string& outputFolder, LogFunction log)
{
    if (!Generate("Assets/SQL/Civ5LocalizationDatabaseSchema.sql", ListFolder("Assets\\Gameplay\\XML\\NewText", "*.xml"),
            true, DatabasePath(outputFolder, "BaseGame"), log))
        return false;
    for (Package& package : GetPackages()) {
        std::vector<std::string> paths;
        if (!package.GetFiles("TextData", &paths, FILES_OF_OFFICIAL | FILES_IN_FOLDER, SET_ANY, 0, nullptr))
            continue;
        if (!Generate("Assets/SQL/Civ5DlcLocalizationDatabaseSchema.sql", paths, false,
                DatabasePath(outputFolder, package.name), log))
            return false;
    }
    return Merge(outputFolder, log);
}

}
