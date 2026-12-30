#include "Database/Connection.h"
#include "Database/Results.h"
#include "sqlite3_api.h"

int FormatBuf_10001b20(char* dst, const char* fmt, ...);

bool PrepareCommand_10002c20(Database::Command* pCmd, const char* szSQL, int iLength) {
    const Database::Connection* pConnection = pCmd->connection;
    if (pConnection == 0 || pCmd->stmt != 0) {
        return false;
    }
    int rc = sqlite3_prepare_v2(pConnection->m_pDb, szSQL, iLength, &pCmd->stmt, 0);
    if (pConnection->CheckResult(rc) && pCmd->stmt != 0) {
        return true;
    }
    char szMessage[512];
    FormatBuf_10001b20(szMessage, "In Query - %s", szSQL);
    pConnection->LogMessage(szMessage);
    return false;
}
