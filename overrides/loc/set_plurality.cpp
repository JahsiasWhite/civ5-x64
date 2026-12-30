// String::SetPlurality [10009670, 10009880, 10009900]
#include <stdlib.h>
#include <string.h>
#include "Localization/LanguageImpl.h"
#include "Localization/String.h"

namespace Localization {

CVLOCALIZATION_API void LogError(const char* szMessage);

bool String::SetPlurality(const char* szPlurality, unsigned int uiLen) {
    const Language* lang = m_pkLanguage;
    if (!lang) {
        lang = &GetCurrentLanguage();
    }
    IPluralityRule* rule = lang->GetPluralityRule();
    if (rule) {
        unsigned int uiMaxPlurality = rule->GetCount();
    unsigned int nForms = 1;
    for (unsigned int i = 0; i < uiLen; ++i) {
        if (szPlurality[i] == '|') {
            ++nForms;
        }
    }

    if (nForms == 1 && uiLen < 8) {
        char szBuf[8] = "";
        strncpy_s(szBuf, 8, szPlurality, uiLen);
        unsigned int uiVal = atoi(szBuf);
        if (uiVal == 0) {
            LogError("Plurality Starts at 1.");
            return false;
        }
        if (uiVal <= uiMaxPlurality) {
            for (std::vector<Form>::iterator it = m_forms.begin(); it != m_forms.end(); ++it) {
                it->m_uiPlurality = uiVal;
                it->m_b55 = false;
                it->m_b54 = false;
            }
            return true;
        }
    }

    if (nForms != m_forms.size()) {
        return false;
    }

    char szBuf[8] = { 0 };
    unsigned int uiStart = 0;
    unsigned int uiFormIdx = 0;
    for (unsigned int i = 0; i < uiLen; ++i) {
        if (szPlurality[i] == '|') {
            unsigned int segLen = i - uiStart;
            if (segLen >= 8) {
                return false;
            }
            memset(szBuf, 0, sizeof(szBuf));
            strncpy_s(szBuf, 8, szPlurality + uiStart, segLen);
            unsigned int uiVal = atoi(szBuf);
            if (uiVal == 0) {
                LogError("Plurality Starts at 1.");
                return false;
            }
            if (uiVal > uiMaxPlurality) {
                return false;
            }
            Form& form = m_forms[uiFormIdx];
            form.m_uiPlurality = uiVal;
            form.m_b55 = false;
            form.m_b54 = false;
            uiStart = i + 1;
            ++uiFormIdx;
        }
    }

    unsigned int segLen = uiLen - uiStart;
    if (segLen >= 8) {
        return false;
    }
    memset(szBuf, 0, sizeof(szBuf));
    strncpy_s(szBuf, 8, szPlurality + uiStart, segLen);
    unsigned int uiVal = atoi(szBuf);
    if (uiVal == 0) {
        LogError("Plurality Starts at 1.");
        return false;
    }
    if (uiVal > uiMaxPlurality) {
        return false;
    }
    Form& form = m_forms[uiFormIdx];
    form.m_uiPlurality = uiVal;
    form.m_b55 = false;
    form.m_b54 = false;
    return true;
    }
    return false;
}

bool String::SetPlurality(unsigned int uiPlurality) {
    const Language* lang = m_pkLanguage;
    if (!lang) {
        lang = &GetCurrentLanguage();
    }
    IPluralityRule* rule = lang->GetPluralityRule();
    if (rule) {
        if (uiPlurality == 0) {
            LogError("Plurality Starts at 1.");
        } else if (uiPlurality < rule->GetCount()) {
            for (std::vector<Form>::iterator it = m_forms.begin(); it != m_forms.end(); ++it) {
                it->m_uiPlurality = uiPlurality;
                it->m_b55 = false;
                it->m_b54 = false;
            }
            return true;
        }
    }
    return false;
}

bool String::SetPlurality(unsigned int uiForm, unsigned int uiPlurality) {
    if (uiForm - 1 < (unsigned int)m_forms.size()) {
        const Language* lang = m_pkLanguage;
        if (!lang) {
            lang = &GetCurrentLanguage();
        }
        IPluralityRule* rule = lang->GetPluralityRule();
        if (rule) {
            if (uiPlurality == 0) {
                LogError("Plurality Starts at 1.");
            } else if (uiPlurality < rule->GetCount()) {
                Form& form = m_forms[uiForm - 1];
                form.m_uiPlurality = uiPlurality;
                form.m_b55 = false;
                form.m_b54 = false;
                return true;
            }
        }
    }
    return false;
}

}  // namespace Localization
