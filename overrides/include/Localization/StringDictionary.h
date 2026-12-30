// Localization::StringDictionary: the languages of a text database, and lookups in it.
#pragma once
#include "Database/Connection.h"
#include "Database/Results.h"
#include "Localization/LocalizationAPI.h"
#include "Localization/String.h"
#include <windows.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace Localization {

class StringDictionary {
public:
    class Language {
    public:
        CVLOCALIZATION_API const char* GetType() const;
        CVLOCALIZATION_API const char* GetDisplayName() const;
        CVLOCALIZATION_API int GetPluralityRule() const;

        std::string m_strType;
        std::string m_strDisplayName;
        int m_ePluralityRule;
    };

    StringDictionary(Database::Connection& kDatabase, const char* szLanguagesTable, bool bDisableFallback);
    ~StringDictionary();
    StringDictionary(const StringDictionary&) = delete;
    StringDictionary& operator=(const StringDictionary&) = delete;

    CVLOCALIZATION_API String Lookup(const char* szKey) const;
    CVLOCALIZATION_API String Lookup(const char* szKey, unsigned int uiKeyLength) const;
    CVLOCALIZATION_API bool TryLookup(const char* szKey, unsigned int uiKeyLength, String& kResult) const;
    CVLOCALIZATION_API String LookupLanguage(const char* szKey, unsigned int uiLanguage) const;
    CVLOCALIZATION_API String LookupLanguage(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage) const;
    CVLOCALIZATION_API bool TryLookupLanguage(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage, String& kResult) const;
    CVLOCALIZATION_API bool HasKey(const char* szKey, unsigned int uiKeyLength) const;
    CVLOCALIZATION_API bool HasKey(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage) const;

    CVLOCALIZATION_API unsigned int GetCurrentLanguageIndex() const;
    CVLOCALIZATION_API bool SetCurrentLanguage(unsigned int uiIndex);
    CVLOCALIZATION_API bool SetCurrentLanguage(const char* szType);
    CVLOCALIZATION_API size_t GetLanguageCount() const;
    CVLOCALIZATION_API const char* GetLanguageType(unsigned int uiIndex) const;
    CVLOCALIZATION_API const char* GetLanguageDisplayName(unsigned int uiIndex) const;
    CVLOCALIZATION_API const Language& GetLanguage(unsigned int uiIndex) const;
    // Call after the text database changes.
    CVLOCALIZATION_API void NotifyDatabaseUpdated() const;

private:
    void LoadLanguages(Database::Connection& kDatabase, const char* szTable);
    bool LookupInDatabase(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage, String& kResult) const;
    void FillCache() const;

    // Every text of the current language.
    mutable std::unordered_map<std::string, String> m_cache;
    std::vector<Language> m_languages;
    unsigned int m_uiCurrentLanguageIndex;
    mutable CRITICAL_SECTION m_cs;
    mutable Database::Results m_kLookup;
    mutable Database::Results m_kAllTags;
};

CVLOCALIZATION_API const StringDictionary& GetStringDictionary();
CVLOCALIZATION_API String Lookup(const char* szKey);

extern StringDictionary* g_pkStringDictionary_100c5144;

}  // namespace Localization
