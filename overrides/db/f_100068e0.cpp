// Wide characters are 4 bytes on the web; SQLite wants 2.
#include "Database/Results.h"
#include "sqlite3.h"
#include <string>

namespace Database {

bool Results::Bind(int iColumn, const wchar_t* wszValue, bool bStatic)
{
    if (sizeof(wchar_t) == 2)
        return sqlite3_bind_text16(m_Command.stmt, iColumn, wszValue, -1, bStatic ? SQLITE_TRANSIENT : SQLITE_STATIC) == SQLITE_OK;
    std::u16string text;
    for (; *wszValue; ++wszValue) {
        const unsigned int c = (unsigned int)*wszValue;
        if (c >= 0x10000)
            text += (char16_t)(0xd7c0 + (c >> 10));
        text += (char16_t)(c < 0x10000 ? c : 0xdc00 + (c & 0x3ff));
    }
    return sqlite3_bind_text16(m_Command.stmt, iColumn, text.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK;
}

}
