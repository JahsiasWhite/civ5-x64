// Despite its name, it's the count of the last statement: the DLL reads the field that sqlite3_changes does, not
// sqlite3_total_changes'.
#define CVGAMEDATABASE_API __declspec(dllexport)
#include "Database/Connection.h"
#include "sqlite3_api.h"

extern "C" int sqlite3_changes(sqlite3*);

namespace Database {

int Connection::TotalChanges() const
{
    return m_pDb ? sqlite3_changes(m_pDb) : 0;
}

}  // namespace Database
