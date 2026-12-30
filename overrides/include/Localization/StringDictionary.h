// StringDictionary, public and inner versions in one: it looks texts up in the LocalizedText
// tables of a database and keeps the current language's texts in memory. The public header
// only shows what other modules use. Define CVLOCALIZATION_API first.
#pragma once
#include <windows.h>
#undef GetForm
#include <hash_map>
#include <memory>
#include <string>
#include <vector>
#include "Localization/Language.h"
#include "Localization/String.h"
#include "Database/Connection.h"
#include "Database/Results.h"

namespace Localization {

class PluralityRule;

// src: EXE
class StringDictionary {
public:
    // src: EXE
    class Language {
    public:
        // src: GUESS (confidence: low)
        Language(const char* szType, const char* szDisplayName, int ePluralityRule)
            : m_strType(szType), m_strDisplayName(szDisplayName), m_ePluralityRule(ePluralityRule) {}

        // src: EXE [0x1000b790]
        CVLOCALIZATION_API const char* GetType() const;
        // src: EXE [0x1000b7a0]
        CVLOCALIZATION_API const char* GetDisplayName() const;
        // src: EXE [0x1000b7b0]
        CVLOCALIZATION_API PluralityRule* GetPluralityRule() const;

        std::string m_strType;        // +0x00
        std::string m_strDisplayName; // +0x1c
        int m_ePluralityRule;         // +0x38
    };

    // src: GUESS (confidence: medium) [0x1000ac20]
    StringDictionary(Database::Connection& kDatabase, const char* szLanguageTable, bool bLocalizedText);
    // src: GUESS (confidence: medium) [0x1000ac90]
    ~StringDictionary();

    // src: EXE [0x1000ad30]
    CVLOCALIZATION_API String Lookup(const char* szKey) const;
    // src: EXE [0x1000adb0]
    CVLOCALIZATION_API String Lookup(const char* szKey, unsigned int uiKeyLength) const;
    // src: EXE [0x1000add0]
    CVLOCALIZATION_API bool TryLookup(const char* szKey, unsigned int uiKeyLength, String& kResult) const;
    // src: EXE [0x1000b040]
    CVLOCALIZATION_API bool HasKey(const char* szKey, unsigned int uiKeyLength) const;
    // src: EXE [0x1000b060]
    CVLOCALIZATION_API bool HasKey(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage) const;
    // src: EXE [0x1000b110]
    CVLOCALIZATION_API unsigned int GetCurrentLanguageIndex() const;
    // src: EXE [0x1000b260]
    CVLOCALIZATION_API const char* GetLanguageType(unsigned int uiIndex) const;
    // src: EXE [0x1000b290]
    CVLOCALIZATION_API const char* GetLanguageDisplayName(unsigned int uiIndex) const;
    // src: EXE [0x1000adf0]
    CVLOCALIZATION_API String LookupLanguage(const char* szKey, unsigned int uiLanguage) const;
    // src: EXE [0x1000ae70]
    CVLOCALIZATION_API String LookupLanguage(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage) const;
    // src: EXE [0x1000af80]
    CVLOCALIZATION_API bool TryLookupLanguage(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage, String& kResult) const;
    // src: EXE [0x1000b120]
    CVLOCALIZATION_API bool SetCurrentLanguage(unsigned int uiLanguage);
    // src: EXE [0x1000b1a0]
    CVLOCALIZATION_API bool SetCurrentLanguage(const char* szLanguage);
    // src: EXE [0x1000b2e0]
    CVLOCALIZATION_API void NotifyDatabaseUpdated() const;

    // src: EXE [0x1000b240]
    CVLOCALIZATION_API unsigned int GetLanguageCount() const;
    // src: EXE [0x1000b2c0]
    CVLOCALIZATION_API const Language& GetLanguage(unsigned int uiIndex) const;

private:
    // The decomp's StringCompare_100054b0, which some of its files define themselves.
    struct KeyCompare {
        enum { bucket_size = 4, min_buckets = 8 };
        size_t operator()(const std::string& key) const;
        bool operator()(const std::string& a, const std::string& b) const { return a != b; }
    };
    typedef stdext::hash_map<std::string, String, KeyCompare> Cache;

    // Reads the language list and prepares the text query.
    // src: GUESS (confidence: medium) [0x1000b320]
    void Load(Database::Connection& kDatabase, const char* szLanguageTable, bool bLocalizedText);
    // Reads every text of the current language into m_cache.
    // src: GUESS (confidence: medium) [0x1000b520]
    void FillCache() const;
    // src: GUESS (confidence: medium) [0x1000b5d0]
    String Query(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage) const;
    // src: GUESS (confidence: medium) [0x1000b650]
    bool TryQuery(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage, String& kResult) const;

    // src: GUESS (confidence: medium)
    mutable Cache m_cache;                 // +0x00
    // src: GUESS (confidence: medium)
    std::vector<Language> m_languages;     // +0x2c
    // src: GUESS (confidence: high)
    unsigned int m_uiCurrentLanguageIndex; // +0x3c
    // src: GUESS (confidence: medium)
    mutable CRITICAL_SECTION m_cs;         // +0x40
    // src: GUESS (confidence: medium)
    mutable Database::Results m_textQuery; // +0x58
    // src: GUESS (confidence: medium)
    mutable Database::Results m_tagQuery;  // +0x98
    // src: GUESS (confidence: medium)
    bool m_bUseCache;                      // +0xd8
};

// The DLL's one dictionary.
// src: EXE
CVLOCALIZATION_API const StringDictionary& GetStringDictionary();

// src: EXE [0x1000ecb0]
CVLOCALIZATION_API String Lookup(const char* szKey);

}  // namespace Localization

