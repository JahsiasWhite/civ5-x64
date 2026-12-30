#include "Database/Connection.h"
#include "sqlite3.h"

int BusyHandler_10003470(void* pArg, int iAttempts);

namespace Database {

bool Connection::Open(const char* szFileName, int iFlags) {
    if (szFileName == 0) {
        szFileName = ":memory:";
    }
    if (sqlite3_open_v2(szFileName, &m_pDb, iFlags, 0) != 0) {
        LogError(ErrorMessage());
        return false;
    }
    sqlite3_busy_handler(m_pDb, &BusyHandler_10003470, this);
    return true;
}

}  // namespace Database
