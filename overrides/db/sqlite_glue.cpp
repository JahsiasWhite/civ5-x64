// The DLL reaches into its own SQLite build for these; stock SQLite has public equivalents.
#include "sqlite3.h"

extern "C" {
bool g_bSqliteReady_1061b6c0 = false;  // sqlite3_initialize() is safe to repeat
int g_alloc_100789b8 = 0;
}

void Free_1000ecc0(void* p) {
    sqlite3_free(p);
}

const char* DupStr_10025040(void*, const char* s) {
    return sqlite3_mprintf("%s", s);
}
