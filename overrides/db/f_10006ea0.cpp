// The decomp defines this on a stand-in class.
#include "Database/Connection.h"
#include "Database/Results.h"
#include "sqlite3.h"

namespace Database {

bool Results::Execute()
{
    if (!m_Command.connection || !m_Command.stmt)
        return false;
    const int status = sqlite3_step(m_Command.stmt);
    if (status != SQLITE_DONE) {
        if (status == SQLITE_ROW)
            m_Command.connection->LogWarning("A row was returned during an Execute command.");
        else
            m_Command.connection->LogError(m_Command.connection->ErrorMessage());
        char text[512];
        sqlite3_snprintf(sizeof(text), text, "While executing - '%s'", sqlite3_sql(m_Command.stmt));
        m_Command.connection->LogMessage(text);
    }
    return status == SQLITE_DONE;
}

}
