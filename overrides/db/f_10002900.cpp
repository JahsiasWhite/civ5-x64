#include "Database/Connection.h"

namespace Database {

bool Connection::CheckResult(int iCode) const {
    if (iCode == 0) {
        return true;
    }
    LogError(ErrorMessage());
    return false;
}

}  // namespace Database
