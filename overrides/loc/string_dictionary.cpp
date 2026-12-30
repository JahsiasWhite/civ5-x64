#include "Localization/StringDictionary.h"
#include "Localization/System.h"
#include <cstring>

namespace Localization {

namespace {

class Lock {
public:
    explicit Lock(CRITICAL_SECTION& kSection) : m_kSection(kSection) { EnterCriticalSection(&m_kSection); }
    ~Lock() { LeaveCriticalSection(&m_kSection); }

private:
    CRITICAL_SECTION& m_kSection;
};

const char* const kFallbackLookup =
    "select Text, Plurality, Gender from LocalizedText where rowid = (select rowid from (select rowid, Language from "
    "LocalizedText where Tag = ?2) as T1 left join (select Language, Priority from LanguagePriorities where LanguageSet "
    "= ?1 ) as Priorities on T1.Language = Priorities.Language order by Priority DESC LIMIT 1)";
const char* const kExactLookup =
    "SELECT Text, Plurality, Gender from LocalizedText where Language = ? and Tag = ? LIMIT 1";

}  // namespace

StringDictionary::StringDictionary(Database::Connection& kDatabase, const char* szLanguagesTable, bool bDisableFallback)
    : m_uiCurrentLanguageIndex(0), m_kLookup("Text, Plurality, Gender"), m_kAllTags("Tag")
{
    InitializeCriticalSection(&m_cs);
    Lock kLock(m_cs);
    LoadLanguages(kDatabase, szLanguagesTable);
    if (m_languages.empty())
        return;
    if (!kDatabase.Execute(m_kLookup, bDisableFallback ? kExactLookup : kFallbackLookup, -1))
        LogError("Failed to generate Localized Text Lookup query.");
    kDatabase.Execute(m_kAllTags, "SELECT DISTINCT Tag from LocalizedText", -1);
}

StringDictionary::~StringDictionary() { DeleteCriticalSection(&m_cs); }

void StringDictionary::LoadLanguages(Database::Connection& kDatabase, const char* szTable)
{
    if (kDatabase.Count(szTable, true) <= 0) {
        LogErrorF("Languages table not found or is empty. %s", kDatabase.ErrorMessage());
        return;
    }
    Database::Results kResults;
    if (!kDatabase.SelectAll(kResults, szTable)) {
        LogErrorF("Failed to enumerate languages table (%s). %s", szTable, kDatabase.ErrorMessage());
        return;
    }
    while (kResults.Step()) {
        Language kLanguage;
        kLanguage.m_strType = kResults.GetText("Type");
        kLanguage.m_strDisplayName = kResults.GetText("Name");
        kLanguage.m_ePluralityRule = kResults.GetInt("PluralRule");
        m_languages.push_back(kLanguage);
    }
}

bool StringDictionary::LookupInDatabase(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage, String& kResult) const
{
    if (szKey == 0 || uiLanguage >= m_languages.size())
        return false;
    m_kLookup.Bind(1, m_languages[uiLanguage].m_strType.c_str(), -1, false);
    m_kLookup.Bind(2, szKey, (int)uiKeyLength, false);
    const bool bFound = m_kLookup.Step();
    if (bFound) {
        kResult = String(m_kLookup.GetText(0));
        if (const char* szPlurality = m_kLookup.GetText(1))
            kResult.SetPlurality(szPlurality, strlen(szPlurality));
        if (const char* szGender = m_kLookup.GetText(2))
            kResult.SetGender(szGender, strlen(szGender));
    }
    m_kLookup.Reset();
    return bFound;
}

void StringDictionary::FillCache() const
{
    m_cache.clear();
    while (m_kAllTags.Step()) {
        const std::string strTag = m_kAllTags.GetText(0);
        String kText;
        if (!LookupInDatabase(strTag.c_str(), (unsigned int)strTag.size(), m_uiCurrentLanguageIndex, kText))
            kText = String(strTag.c_str());
        m_cache[strTag] = kText;
    }
    m_kAllTags.Reset();
}

String StringDictionary::Lookup(const char* szKey) const
{
    return szKey != 0 ? LookupLanguage(szKey, (unsigned int)strlen(szKey), m_uiCurrentLanguageIndex) : String();
}

String StringDictionary::LookupLanguage(const char* szKey, unsigned int uiLanguage) const
{
    return szKey != 0 ? LookupLanguage(szKey, (unsigned int)strlen(szKey), uiLanguage) : String();
}

String StringDictionary::LookupLanguage(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage) const
{
    if (szKey == 0 || uiKeyLength == 0)
        return String();
    String kResult;
    return TryLookupLanguage(szKey, uiKeyLength, uiLanguage, kResult) ? kResult : String(szKey, uiKeyLength);
}

bool StringDictionary::TryLookupLanguage(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage, String& kResult) const
{
    if (szKey == 0)
        return false;
    Lock kLock(m_cs);
    if (uiLanguage != m_uiCurrentLanguageIndex || m_cache.empty())
        return LookupInDatabase(szKey, uiKeyLength, uiLanguage, kResult);
    const auto it = m_cache.find(std::string(szKey, uiKeyLength));
    if (it == m_cache.end())
        return false;
    kResult = it->second;
    return true;
}

bool StringDictionary::HasKey(const char* szKey, unsigned int uiKeyLength, unsigned int uiLanguage) const
{
    if (szKey == 0)
        return false;
    Lock kLock(m_cs);
    if (uiLanguage >= m_languages.size())
        return false;
    m_kLookup.Bind(1, m_languages[uiLanguage].m_strType.c_str(), -1, false);
    m_kLookup.Bind(2, szKey, (int)uiKeyLength, false);
    const bool bFound = m_kLookup.Step();
    m_kLookup.Reset();
    return bFound;
}

bool StringDictionary::SetCurrentLanguage(unsigned int uiIndex)
{
    if (uiIndex >= m_languages.size())
        return false;
    m_uiCurrentLanguageIndex = uiIndex;
    FillCache();
    return true;
}

bool StringDictionary::SetCurrentLanguage(const char* szType)
{
    for (size_t i = 0; i < m_languages.size(); ++i) {
        if (m_languages[i].m_strType == szType)
            return SetCurrentLanguage((unsigned int)i);
    }
    return false;
}

int StringDictionary::Language::GetPluralityRule() const { return m_ePluralityRule; }
size_t StringDictionary::GetLanguageCount() const { return m_languages.size(); }
void StringDictionary::NotifyDatabaseUpdated() const { FillCache(); }

}  // namespace Localization
