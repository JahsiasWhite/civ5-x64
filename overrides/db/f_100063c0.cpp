// Defined on a stand-in class in the decomp, which keeps the SQLite handle in an int.
#include "Database/BinaryIO.h"
#include "Database/Connection.h"

class DatabaseFile_100062e0 {
public:
    bool LoadOrSave(const char* path, Database::Connection* connection, bool save);
};

namespace Database {

bool BinaryIO::Load(Connection& connection)
{
    return reinterpret_cast<DatabaseFile_100062e0*>(this)->LoadOrSave(m_szFilename, &connection, false);
}

}
