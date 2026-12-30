// Names some decomp files use for functions defined elsewhere under another one.
#include "Database/Connection.h"
#include "Database/Results.h"
#include <cstdarg>
#include <cstdio>

class ResultsExt_10007bd0 {
public:
    bool SetCommand(const Database::Command& cmd);
};
bool ResultsExt_10007bd0::SetCommand(const Database::Command& cmd)
{
    return reinterpret_cast<Database::Results*>(this)->SetCommand(cmd);
}

int Sprintf512_10001b20(char* text, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(text, 512, format, args);
    va_end(args);
    return length;
}

int Sprintf1024_10001b40(char* text, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(text, 1024, format, args);
    va_end(args);
    return length;
}
