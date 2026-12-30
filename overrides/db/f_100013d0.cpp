#include "sqlite3.h"

void ConfigureSqlite_100013d0() {
    sqlite3_config(SQLITE_CONFIG_LOOKASIDE, 0, 0);
}
