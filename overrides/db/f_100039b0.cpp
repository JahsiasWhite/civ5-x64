#include "Database/Connection.h"
#include "Database/Results.h"

namespace Database {

bool Connection::Execute(Results& kResults, const char* szSQL, int iLength) const {
    Command cmd = { this, 0 };
    if (PrepareCommand_10002c20(&cmd, szSQL, iLength)) {
        return kResults.SetCommand(cmd);
    }
    return false;
}

}  // namespace Database
