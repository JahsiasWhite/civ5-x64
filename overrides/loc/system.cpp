#include "Localization/System.h"
#include "unicode/udata.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace Localization {

// Declared by the decomp's log functions.
class ILogger_100021b0;
extern ILogger_100021b0* g_pLogger_100c5b1c;
ILogger_100021b0* g_pLogger_100c5b1c = 0;

StringDictionary* g_pkStringDictionary_100c5144 = 0;

namespace {

std::vector<Language>& Languages()
{
    static std::vector<Language>* pkLanguages = new std::vector<Language>;
    return *pkLanguages;
}
size_t g_uiCurrentLanguage = 0;

// ICU reads its data from here for as long as it's in use.
std::unique_ptr<char[]> g_spIcuData;

FILE* OpenFile(const wchar_t* wszPath)
{
#ifdef _WIN32
    return _wfopen(wszPath, L"rb");
#else
    std::string strPath;
    for (; *wszPath != 0; ++wszPath) {
        const unsigned int c = *wszPath;
        if (c < 0x80) {
            strPath += (char)c;
        } else if (c < 0x800) {
            strPath += (char)(0xc0 | c >> 6);
            strPath += (char)(0x80 | (c & 0x3f));
        } else if (c < 0x10000) {
            strPath += (char)(0xe0 | c >> 12);
            strPath += (char)(0x80 | (c >> 6 & 0x3f));
            strPath += (char)(0x80 | (c & 0x3f));
        } else {
            strPath += (char)(0xf0 | c >> 18);
            strPath += (char)(0x80 | (c >> 12 & 0x3f));
            strPath += (char)(0x80 | (c >> 6 & 0x3f));
            strPath += (char)(0x80 | (c & 0x3f));
        }
    }
    return fopen(strPath.c_str(), "rb");
#endif
}

bool LoadIcuData(const wchar_t* wszPath)
{
    FILE* pkFile = OpenFile(wszPath);
    if (pkFile == 0)
        return false;
    fseek(pkFile, 0, SEEK_END);
    const long iSize = ftell(pkFile);
    fseek(pkFile, 0, SEEK_SET);
    std::unique_ptr<char[]> spData(iSize > 0 ? new char[iSize] : 0);
    const bool bRead = spData && fread(spData.get(), 1, iSize, pkFile) == (size_t)iSize;
    fclose(pkFile);
    if (!bRead)
        return false;
    g_spIcuData = std::move(spData);
    UErrorCode eStatus = U_ZERO_ERROR;
    udata_setCommonData(g_spIcuData.get(), &eStatus);
    return true;
}

}  // namespace

void LogErrorF(const char* szFormat, ...)
{
    char szMessage[1024];
    va_list args;
    va_start(args, szFormat);
    vsnprintf(szMessage, sizeof(szMessage), szFormat, args);
    va_end(args);
    LogError(szMessage);
}

ILocalizationLogger* GetLogger() { return reinterpret_cast<ILocalizationLogger*>(g_pLogger_100c5b1c); }

bool Initialize(const wchar_t* wszIcuDatFile, Database::Connection& kDatabase, const char* szLanguagesTable,
    const char* szLanguage, bool bDisableFallback)
{
    if (g_spIcuData || wszIcuDatFile == 0 || !LoadIcuData(wszIcuDatFile))
        return false;
    return InitializeDictionary(kDatabase, szLanguagesTable, szLanguage, bDisableFallback);
}

bool InitializeDictionary(Database::Connection& kDatabase, const char* szLanguagesTable, const char* szLanguage, bool bDisableFallback)
{
    if (g_pkStringDictionary_100c5144 != 0) {
        LogWarning("Trying to initialize the string dictionary when it already exists o_0!");
        return false;
    }
    g_pkStringDictionary_100c5144 = new StringDictionary(kDatabase, szLanguagesTable, bDisableFallback);
    if (SetCurrentLanguage(szLanguage))
        return true;
    if (g_pkStringDictionary_100c5144->GetLanguageCount() == 0) {
        LogWarning("No languages in string dictionary.");
        return false;
    }
    LogWarning("Falling back to an existing language.");
    return SetCurrentLanguage(g_pkStringDictionary_100c5144->GetLanguageType(0));
}

bool ShutdownDictionary()
{
    Languages().clear();
    delete g_pkStringDictionary_100c5144;
    g_pkStringDictionary_100c5144 = 0;
    return true;
}

bool Shutdown()
{
    SetLogger(0);
    ShutdownDictionary();
    g_spIcuData.reset();
    return true;
}

bool SetCurrentLanguage(const char* szType)
{
    std::vector<Language>& languages = Languages();
    size_t uiLanguage = 0;
    while (uiLanguage < languages.size() && strcmp(languages[uiLanguage].GetType(), szType) != 0)
        ++uiLanguage;
    StringDictionary& kDictionary = *g_pkStringDictionary_100c5144;
    if (uiLanguage == languages.size()) {
        for (unsigned int i = 0; i < kDictionary.GetLanguageCount(); ++i) {
            if (strcmp(kDictionary.GetLanguageType(i), szType) == 0) {
                // Grow as VC9's vector does: the languages it copies lose their formatters' changed patterns.
                if (languages.size() == languages.capacity())
                    languages.reserve(std::max(languages.size() + 1, languages.size() + languages.size() / 2));
                languages.push_back(Language(szType, CreatePluralityRule(kDictionary.GetLanguage(i).GetPluralityRule())));
                break;
            }
        }
    }
    // The dictionary reads its texts first, so their plural forms go by the previous language's rule.
    if (kDictionary.SetCurrentLanguage(szType)) {
        g_uiCurrentLanguage = uiLanguage;
        return true;
    }
    LogErrorF("Could not set language to %s.  No table exists for it in the dictionary.", szType);
    return false;
}

const Language& GetCurrentLanguage()
{
    // After ShutdownDictionary the index can be too high until a language is set; the original reads freed memory then.
    const std::vector<Language>& languages = Languages();
    return languages[g_uiCurrentLanguage < languages.size() ? g_uiCurrentLanguage : 0];
}
const StringDictionary& GetStringDictionary() { return *g_pkStringDictionary_100c5144; }

}  // namespace Localization
