// The library's variables, and the size_t versions the SDK's header asks for.
#include "Localization/StringDictionaryImpl.h"

struct StringHash_100054b0 {
    size_t operator()(const std::string& key) const;
};

namespace Localization {

class ILogger_100021b0;
extern ILogger_100021b0* g_pLogger_100c5b1c;
extern StringDictionary* g_pkStringDictionary_100c5144;
extern int g_CurrentLangIdx_10009880;
extern char* g_pcICUData_100c5140;
extern bool g_IsIdentifierChar_100c3180[256];

ILogger_100021b0* g_pLogger_100c5b1c = 0;
StringDictionary* g_pkStringDictionary_100c5144 = 0;
int g_CurrentLangIdx_10009880 = 0;
char* g_pcICUData_100c5140 = 0;
String String::Empty;

#define ROW16(b) b, b, b, b, b, b, b, b, b, b, b, b, b, b, b, b
bool g_IsIdentifierChar_100c3180[256] = {
    ROW16(false), ROW16(false), ROW16(false),
    true, true, true, true, true, true, true, true, true, true, false, false, false, false, false, false,  // 0-9
    false, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true,       // A-O
    true, true, true, true, true, true, true, true, true, true, true, false, false, false, false, true,    // P-Z _
    false, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true,       // a-o
    true, true, true, true, true, true, true, true, true, true, true,                                      // p-z
};

// 1000eca0
const StringDictionary& GetStringDictionary() { return *g_pkStringDictionary_100c5144; }

size_t StringDictionary::KeyCompare::operator()(const std::string& key) const { return StringHash_100054b0()(key); }

const char* String::toUTF8(size_t& ruiLength, int iFlags)
{
    unsigned int uiLength = 0;
    const char* szText = toUTF8(uiLength, iFlags);
    ruiLength = uiLength;
    return szText;
}

bool String::PushArgument(const char* text, size_t length)
{
    return PushArgument(text, (unsigned int)length);
}

}  // namespace Localization
