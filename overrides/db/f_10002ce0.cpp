#include "Database/Connection.h"
#include "Database/Results.h"
#include "sqlite3_api.h"

void FinalizeCommand_10002ce0(Database::Command* pCmd) {
    if (pCmd->stmt != 0) {
        if (sqlite3_finalize(pCmd->stmt) != 0) {
            pCmd->connection->LogError(pCmd->connection->ErrorMessage());
        }
        pCmd->stmt = 0;
    }
}

// Some decomp files call it through their own name for the same struct.
struct Command_10002ce0;
void FinalizeCommand_10002ce0(Command_10002ce0* pCmd) {
    FinalizeCommand_10002ce0(reinterpret_cast<Database::Command*>(pCmd));
}
