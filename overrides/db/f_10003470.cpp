#include "Database/Connection.h"
#include <chrono>
#include <cstdio>
#include <thread>

// SQLite busy handler: waits 2 ms and retries, for up to 30 attempts.
int BusyHandler_10003470(void* pArg, int iAttempts) {
    char szMessage[128];
    std::snprintf(szMessage, sizeof(szMessage),
        "Database is busy. Sleeping for 2 ms... (%i) attempt(s).", iAttempts);
    static_cast<Database::Connection*>(pArg)->LogWarning(szMessage);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    return iAttempts < 30;
}
