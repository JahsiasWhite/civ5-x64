// The decomp has sqlite3_reset and sqlite3_clear_bindings the wrong way round.
#include "Database/Results.h"
#include "sqlite3.h"

namespace Database {

bool Results::TryReset()
{
    if (!m_Command.stmt)
        return false;
    sqlite3_reset(m_Command.stmt);
    return sqlite3_clear_bindings(m_Command.stmt) == SQLITE_OK;
}

}
