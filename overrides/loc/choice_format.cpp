// The "key?text; key?text; other?text;" conditional transforms.
#include "Localization/Language.h"
#include "Localization/ChoiceSelector.h"
#include "Localization/String.h"
#include "Localization/System.h"
#include <cstdio>
#include <cstring>

namespace Localization {

namespace {

class PluralityChoiceSelector : public ChoiceSelector {
public:
    PluralityChoiceSelector(const char* szText, unsigned int uiLength, const ParameterArgument& kArg,
        const std::vector<ParameterArgument>& kArgs)
        : ChoiceSelector(szText, uiLength, kArg, kArgs)
    {
        unsigned int uiPlurality = 0;
        const Language& kLanguage = GetCurrentLanguage();
        switch (kArg.m_eType) {
        case ParameterArgument::TYPE_INT: uiPlurality = kLanguage.GetPluralForm(kArg.m_value.i); break;
        case ParameterArgument::TYPE_INT64: uiPlurality = kLanguage.GetPluralForm((int)kArg.m_value.i64); break;
        case ParameterArgument::TYPE_FLOAT: uiPlurality = kLanguage.GetPluralForm((int)kArg.m_value.f); break;
        case ParameterArgument::TYPE_DOUBLE: uiPlurality = kLanguage.GetPluralForm((int)kArg.m_value.d); break;
        case ParameterArgument::TYPE_STRING: uiPlurality = (unsigned int)kArg.m_spString->GetPlurality(1); break;
        }
        snprintf(m_szPlurality, sizeof(m_szPlurality), "%d", uiPlurality);
    }
    bool Matches(const char* szKey, unsigned int uiLength) const override
    {
        return strncmp(m_szPlurality, szKey, uiLength) == 0;
    }

private:
    char m_szPlurality[32];
};

// The next ";" outside braces, or the text's length.
size_t FindEnd(const char* szText, size_t uiFrom, size_t uiLength)
{
    int iDepth = 0;
    for (; uiFrom < uiLength; ++uiFrom) {
        if (szText[uiFrom] == ';' && iDepth == 0)
            break;
        if (szText[uiFrom] == '{')
            ++iDepth;
        else if (szText[uiFrom] == '}')
            --iDepth;
    }
    return uiFrom;
}

}  // namespace

bool GenderChoiceSelector::Matches(const char* szKey, unsigned int uiLength) const
{
    return m_pkArg->m_spString->GetFormByGender(szKey, uiLength, 0) == 1;
}

bool ParameterTransforms::ChoiceFormat(const ChoiceSelector& kSelector, std::string& strOut) const
{
    const char* szText = kSelector.m_szText;
    const size_t uiLength = kSelector.m_uiLength;
    if (uiLength == 0) {
        LogError("conditional transform requires arguments.");
        return false;
    }
    size_t uiKey = 0;
    size_t i = 0;
    while (i < uiLength) {
        if (szText[i] != '?') {
            ++i;
            continue;
        }
        const char* szKey = szText + uiKey;
        const size_t uiKeyLength = i - uiKey;
        const bool bMatches = kSelector.Matches(szKey, (unsigned int)uiKeyLength) || strncmp("other", szKey, uiKeyLength) == 0;
        const size_t uiEnd = FindEnd(szText, i, uiLength);
        if (uiEnd == uiLength) {
            LogError("conditional transform: End of string while searching for ';'.");
            return false;
        }
        if (bMatches) {
            String kText(szText + i + 1, (unsigned int)(uiEnd - i - 1));
            for (size_t j = 0; j < kSelector.m_pkArgs->size(); ++j)
                kText.PushArgument((*kSelector.m_pkArgs)[j]);
            size_t uiTextLength = 0;
            const char* szComposed = kText.toUTF8(uiTextLength, 1);
            strOut.append(szComposed, uiTextLength);
            return true;
        }
        i = uiEnd + 1;
        while (i < uiLength && (szText[i] == ' ' || szText[i] == '\t'))
            ++i;
        uiKey = i;
    }
    return true;
}

bool ParameterTransforms::ChoiceFormatPlurality(const ParameterArgument& kArg, const Arguments& kArgs,
    const std::string& strFormat, std::string& strOut) const
{
    return ChoiceFormat(PluralityChoiceSelector(strFormat.c_str(), (unsigned int)strFormat.size(), kArg, kArgs), strOut);
}

}  // namespace Localization
