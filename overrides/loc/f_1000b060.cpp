#include "Localization/StringDictionary.h"

namespace Localization {

bool StringDictionary::HasKey(const char* szKey, unsigned int uiLen, unsigned int uiLang) const {
    if (!szKey) return false;
    EnterCriticalSection(&m_cs);
    bool bFound = false;
    if (uiLang < (unsigned int)m_languages.size()) {
        m_textQuery.Bind(1, m_languages[uiLang].m_strType.c_str(), -1, false);
        m_textQuery.Bind(2, szKey, uiLen, false);
        if (m_textQuery.Step()) {
            bFound = true;
        }
        m_textQuery.Reset();
    }
    LeaveCriticalSection(&m_cs);
    return bFound;
}

}  // namespace Localization
