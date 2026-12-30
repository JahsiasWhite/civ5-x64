#include "Database/Connection.h"
#include "Database/Results.h"
#include "sqlite3_api.h"

int FormatBuf_10001b20(char* dst, const char* fmt, ...);

namespace Database {

bool Results::Step() {
    int rc = sqlite3_step(m_Command.stmt);
    if (rc != 100 && rc != 101 && m_Command.stmt != 0 && m_Command.connection != 0) {
        m_Command.connection->LogError(m_Command.connection->ErrorMessage());
        char szMessage[512];
        FormatBuf_10001b20(szMessage, "While executing - '%s'", sqlite3_sql(m_Command.stmt));
        m_Command.connection->LogMessage(szMessage);
    }
    return rc == 100;
}

}  // namespace Database
