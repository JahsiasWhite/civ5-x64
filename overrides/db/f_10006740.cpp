// The decomp has sqlite3_reset and sqlite3_clear_bindings the wrong way round.
#include "Database/Results.h"
#include "sqlite3.h"

namespace Database {

bool Results::Reset()
{
    return m_Command.stmt && sqlite3_reset(m_Command.stmt) == SQLITE_OK
        && sqlite3_clear_bindings(m_Command.stmt) == SQLITE_OK;
}

}
