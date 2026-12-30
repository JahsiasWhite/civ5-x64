// The ports of f_004b3080, f_004b33d0 and f_004b2940 of the decomp, without their check for an up-to-date file.
#include "Engine/GameDatabases.h"
#include "Database/BinaryIO.h"
#include "Database/Results.h"
#include "Database/ResultsCache.h"
#include "Database/XMLSerializer.h"
#include <cstdarg>
#include <cstdio>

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

static bool Save(Database::Connection& database, const std::string& path)
{
    std::remove(path.c_str());
    Database::BinaryIO file(path.c_str());
    return file.Save(database);
}

static bool Generate(const GameFiles& files, const std::string& schemaPath, const std::vector<std::string>& paths,
    bool registerLanguages, const std::string& output, LogFunction log)
{
    Database::Connection database;
    if (!database.Open(":memory:", OPEN_FLAGS))
        return false;
    database.SetLogger(NewLogger(log));
    database.BeginTransaction();
    std::string schema;
    if (files.Read(schemaPath, schema))
        database.ExecuteMultiple(schema.c_str(), (int)schema.size());
    {
        Database::XMLSerializer serializer(database);
        Database::ResultsCache cache(database);
        serializer.UseTransactions(false);
        Database::Results insert;
        database.Execute(insert, "Insert into ScannedFiles(Path, DateTime) values(?,?)", -1);
        StoreFileTime(insert, schemaPath, files.WriteTime(schemaPath));
        for (const std::string& path : paths) {
            if (serializer.Load(files.FullPath(path).c_str(), cache))
                StoreFileTime(insert, path, files.WriteTime(path));
        }
        database.EndTransaction();
    }
    if (registerLanguages) {
        std::vector<LanguageTable_004b1c30> tables;
        if (!ReadLanguageTables(database, tables) || !RegisterLanguageTables_004b1c30(database, tables))
            return false;
    }
    return Save(database, output);
}

static bool Merge(const GameFiles& files, const std::string& folder, LogFunction log)
{
    Database::Connection database;
    if (!database.Open(":memory:", OPEN_FLAGS))
        return false;
    database.SetLogger(NewLogger(log));
    const std::string base = DatabasePath(folder, "BaseGame");
    Database::BinaryIO file(base.c_str());
    if (!file.Load(database))
        return false;
    database.Execute("Delete from ScannedFiles", -1);
    {
        Database::Results insert;
        database.Execute(insert, "Insert into ScannedFiles(Path, DateTime) values(?,?)", -1);
        StoreFileTime(insert, base, GameFiles::WriteTimeOf(base));
        Database::Results attach;
        if (database.Execute(attach, "ATTACH ? AS ContentPackage", -1)) {
            for (const Package& package : files.Packages()) {
                if (!package.active)
                    continue;
                const std::string path = DatabasePath(folder, package.name);
                StoreFileTime(insert, path, GameFiles::WriteTimeOf(path));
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
    return Save(database, DatabasePath(folder, "Merged"));
}

bool CreateTextDatabases(const GameFiles& files, const std::string& outputFolder, LogFunction log)
{
    if (!Generate(files, "Assets/SQL/Civ5LocalizationDatabaseSchema.sql", files.List("Assets\\Gameplay\\XML\\NewText"),
            true, DatabasePath(outputFolder, "BaseGame"), log))
        return false;
    for (const Package& package : files.Packages()) {
        if (!package.active || package.textData.empty())
            continue;
        std::vector<std::string> paths;
        for (const std::string& name : package.textData) {
            const std::vector<std::string> named = package.FilesNamed(name);
            paths.insert(paths.end(), named.begin(), named.end());
        }
        if (!Generate(files, "Assets/SQL/Civ5DlcLocalizationDatabaseSchema.sql", paths, false,
                DatabasePath(outputFolder, package.name), log))
            return false;
    }
    return Merge(files, outputFolder, log);
}

}
