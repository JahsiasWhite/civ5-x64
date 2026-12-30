// The decomp keeps statement pointers in an int, which cuts them short on x64.
#include "Database/Connection.h"
#include "sqlite3.h"

namespace Database {

void Connection::ClearCountCache()
{
    for (auto& entry : m_map1)
        CheckResult(sqlite3_finalize(entry.second));
    m_map1.clear();
    m_map2.clear();
}

}
