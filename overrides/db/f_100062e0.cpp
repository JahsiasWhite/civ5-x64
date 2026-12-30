// The decomp keeps the SQLite handle in an int.
#include "Database/Connection.h"
#include "sqlite3.h"

// Its own copy of the handle: Connection starts with it.
static sqlite3* Handle(const Database::Connection* connection)
{
    return *reinterpret_cast<sqlite3* const*>(connection);
}

class DatabaseFile_100062e0 {
public:
    bool LoadOrSave(const char* path, Database::Connection* connection, bool save);
};

// Copies the whole database into the file, or out of it.
bool DatabaseFile_100062e0::LoadOrSave(const char* path, Database::Connection* connection, bool save)
{
    sqlite3* const memory = Handle(connection);
    sqlite3* file;
    int status = sqlite3_open(path, &file);
    if (status == SQLITE_OK) {
        sqlite3* const to = save ? file : memory;
        sqlite3_backup* backup = sqlite3_backup_init(to, "main", save ? memory : file, "main");
        if (backup) {
            sqlite3_backup_step(backup, -1);
            sqlite3_backup_finish(backup);
        }
        status = sqlite3_errcode(to);
    }
    sqlite3_close(file);
    if (status != SQLITE_OK)
        connection->LogError(save ? "Failed to Save database." : "Failed to Load database.");
    return status == SQLITE_OK;
}
