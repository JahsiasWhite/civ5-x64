#include "Localization/Language.h"
#include "Localization/String.h"
#include "Localization/System.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace Localization {

ParameterArgument::ParameterArgument(const String& value)
    : m_spString(new String(value)), m_uiCount(1), m_eType(TYPE_STRING)
{
    m_value.i64 = 0;
}

String String::Empty;

String::String() : m_pkLanguage(0) {}
String::String(const char* szText) : m_pkLanguage(0) { *this = szText; }
String::String(const char* szText, unsigned int uiLength) : m_pkLanguage(0)
{
    if (szText != 0 && uiLength != 0) {
        m_kBaseString = SharedString(szText, uiLength);
        SplitForms();
    } else {
        m_kBaseString = SharedString("", 0);
    }
}
String::String(const String& copy) = default;
String::String(const SingleFormString& kForm) : m_kBaseString(kForm.m_kBaseString), m_forms(1, kForm), m_pkLanguage(0) {}
String::~String() {}
String& String::operator=(const String& other) = default;

String& String::operator=(const char* szText)
{
    m_kBaseString = SharedString(szText, szText != 0 ? strlen(szText) : 0);
    SplitForms();
    return *this;
}

void String::SplitForms()
{
    m_forms.clear();
    const size_t uiLength = m_kBaseString.GetLength();
    if (uiLength == 0)
        return;
    const char* szText = m_kBaseString.GetText();
    size_t uiStart = 0;
    for (size_t i = 0; i <= uiLength; ++i) {
        if (i == uiLength || szText[i] == '|') {
            SharedString kPiece(m_kBaseString);
            kPiece.SetOffsetAndLength(m_kBaseString.GetOffset() + uiStart, i - uiStart);
            m_forms.push_back(SingleFormString(kPiece));
            uiStart = i + 1;
        }
    }
}

const char* String::toUTF8()
{
    if (m_kComposedNullTerminated.GetLength() == 0) {
        size_t uiLength = 0;
        const char* szText = toUTF8(uiLength, 1);
        m_kComposedNullTerminated = SharedString(szText, uiLength);
    }
    return m_kComposedNullTerminated.GetText();
}

const char* String::toUTF8(size_t& ruiLength, int iForm)
{
    if (Compose(iForm))
        return m_forms[iForm - 1].m_kComposedString.GetString(ruiLength);
    ruiLength = 0;
    return "";
}

const char* String::GetBaseString(size_t& ruiLength) const { return m_kBaseString.GetString(ruiLength); }

size_t String::GetArgumentCount() const { return m_arguments.size(); }
bool String::PushArgument(const char* szText) { return PushArgument(ParameterArgument(String(szText))); }
bool String::PushArgument(const char* szText, size_t uiLength)
{
    return PushArgument(ParameterArgument(String(szText, (unsigned int)uiLength)));
}
bool String::PushArgument(const String& value) { return PushArgument(ParameterArgument(value)); }
bool String::PushArgument(const ParameterArgument& kArgument)
{
    m_arguments.push_back(kArgument);
    return true;
}

size_t String::GetNumForms() const { return m_forms.size(); }

const SingleFormString* String::FormAt(size_t uiForm) const
{
    return uiForm - 1 < m_forms.size() ? &m_forms[uiForm - 1] : 0;
}

size_t String::GetFormByPlurality(int iPlurality, int iOccurrence) const
{
    for (size_t i = 0; i < m_forms.size(); ++i) {
        if (m_forms[i].m_uiPlurality == (unsigned int)iPlurality && iOccurrence-- == 0)
            return i + 1;
    }
    return 0;
}

size_t String::FindForm(int iGender, const std::vector<std::string>& traits) const
{
    for (size_t i = 0; i < m_forms.size(); ++i) {
        if ((iGender == GENDER_ANY || m_forms[i].m_iGender == iGender) && m_forms[i].HasTraits(traits))
            return i + 1;
    }
    return 0;
}

size_t String::FindForm(size_t uiPlurality, int iGender, const std::vector<std::string>& traits) const
{
    for (size_t i = 0; i < m_forms.size(); ++i) {
        if (m_forms[i].m_uiPlurality == uiPlurality && (iGender == GENDER_ANY || m_forms[i].m_iGender == iGender)
            && m_forms[i].HasTraits(traits))
            return i + 1;
    }
    return 0;
}

// The original ignores iOccurrence here.
size_t String::GetFormByGender(const char* szGender, size_t uiLength, int) const
{
    int iGender = GENDER_ANY;
    std::vector<std::string> traits;
    return ParseGender(szGender, uiLength, iGender, traits) ? FindForm(iGender, traits) : 0;
}

size_t String::GetFormByPluralityAndGender(int iPlurality, const char* szGender, size_t uiLength, int) const
{
    int iGender = GENDER_ANY;
    std::vector<std::string> traits;
    return ParseGender(szGender, uiLength, iGender, traits) ? FindForm((unsigned int)iPlurality, iGender, traits) : 0;
}

bool String::HasForm(int iForm) const { return (size_t)iForm - 1 < m_forms.size(); }
bool String::HasFormByPlurality(int iPlurality, int iOccurrence) const
{
    return GetFormByPlurality(iPlurality, iOccurrence) != 0;
}
bool String::HasFormByGender(const char* szGender, size_t uiLength, int iOccurrence) const
{
    return GetFormByGender(szGender, uiLength, iOccurrence) != 0;
}
bool String::HasFormByPluralityAndGender(int iPlurality, const char* szGender, size_t uiLength, int iOccurrence) const
{
    return GetFormByPluralityAndGender(iPlurality, szGender, uiLength, iOccurrence) != 0;
}

bool String::SetGender(const char* szGender, size_t uiLength)
{
    if (uiLength == 0 || memchr(szGender, '|', uiLength) == 0) {
        for (size_t i = 1; i <= m_forms.size(); ++i) {
            if (!SetGender(i, szGender, uiLength))
                return false;
        }
        return true;
    }
    if ((size_t)std::count(szGender, szGender + uiLength, '|') + 1 != m_forms.size())
        return false;
    size_t uiStart = 0;
    size_t uiForm = 1;
    for (size_t i = 0; i <= uiLength; ++i) {
        if (i == uiLength || szGender[i] == '|') {
            if (!SetGender(uiForm++, szGender + uiStart, i - uiStart))
                return false;
            uiStart = i + 1;
        }
    }
    return true;
}

bool String::SetGender(size_t uiForm, const char* szGender, size_t uiLength)
{
    if (uiForm - 1 >= m_forms.size())
        return false;
    // A gender that can't be read counts as neuter.
    int iGender = GENDER_NEUTER;
    std::vector<std::string> traits;
    ParseGender(szGender, uiLength, iGender, traits);
    SingleFormString& kForm = m_forms[uiForm - 1];
    if (iGender != GENDER_ANY) {
        kForm.m_iGender = iGender;
        kForm.Changed();
    }
    for (size_t i = 0; i < traits.size(); ++i) {
        if (!kForm.HasTrait(traits[i]))
            kForm.m_traits.push_back(traits[i]);
    }
    return true;
}

bool String::SetGender(Gender eGender)
{
    for (size_t i = 0; i < m_forms.size(); ++i) {
        m_forms[i].m_iGender = eGender;
        m_forms[i].Changed();
    }
    return true;
}

// Returns false even when it works, as the original does.
bool String::SetGender(size_t uiForm, Gender eGender)
{
    if (uiForm - 1 < m_forms.size() && (int)eGender != GENDER_ANY) {
        m_forms[uiForm - 1].m_iGender = eGender;
        m_forms[uiForm - 1].Changed();
    }
    return false;
}

Gender String::GetGender(size_t uiForm) const
{
    return uiForm - 1 < m_forms.size() ? (Gender)m_forms[uiForm - 1].m_iGender : GENDER_NEUTER;
}

size_t String::GetMaxPluralForms() const
{
    const Language& kLanguage = m_pkLanguage != 0 ? *m_pkLanguage : GetCurrentLanguage();
    IPluralityRule* pkRule = kLanguage.GetPluralityRule();
    return pkRule != 0 ? pkRule->GetMaxPluralForms() : 0;
}

bool String::SetPlurality(const char* szPlurality, size_t uiLength)
{
    const size_t uiMax = GetMaxPluralForms();
    if (uiMax == 0)
        return false;
    std::vector<std::string> pieces(1);
    for (size_t i = 0; i < uiLength; ++i) {
        if (szPlurality[i] == '|')
            pieces.push_back(std::string());
        else
            pieces.back() += szPlurality[i];
    }

    if (pieces.size() == 1 && uiLength < 8) {
        const unsigned int uiPlurality = atoi(pieces[0].c_str());
        if (uiPlurality == 0) {
            LogError("Plurality Starts at 1.");
            return false;
        }
        if (uiPlurality <= uiMax) {
            for (size_t i = 0; i < m_forms.size(); ++i) {
                m_forms[i].m_uiPlurality = uiPlurality;
                m_forms[i].Changed();
            }
            return true;
        }
    }
    if (pieces.size() != m_forms.size())
        return false;
    for (size_t i = 0; i < pieces.size(); ++i) {
        if (pieces[i].size() >= 8)
            return false;
        const unsigned int uiPlurality = atoi(pieces[i].c_str());
        if (uiPlurality == 0) {
            LogError("Plurality Starts at 1.");
            return false;
        }
        if (uiPlurality > uiMax)
            return false;
        m_forms[i].m_uiPlurality = uiPlurality;
        m_forms[i].Changed();
    }
    return true;
}

// The number versions refuse the highest plural form, as the original does.
bool String::SetPlurality(size_t uiPlurality)
{
    const size_t uiMax = GetMaxPluralForms();
    if (uiMax == 0)
        return false;
    if (uiPlurality == 0) {
        LogError("Plurality Starts at 1.");
        return false;
    }
    if (uiPlurality >= uiMax)
        return false;
    for (size_t i = 0; i < m_forms.size(); ++i) {
        m_forms[i].m_uiPlurality = uiPlurality;
        m_forms[i].Changed();
    }
    return true;
}

bool String::SetPlurality(size_t uiForm, size_t uiPlurality)
{
    if (uiForm - 1 >= m_forms.size())
        return false;
    const size_t uiMax = GetMaxPluralForms();
    if (uiMax == 0)
        return false;
    if (uiPlurality == 0) {
        LogError("Plurality Starts at 1.");
        return false;
    }
    if (uiPlurality >= uiMax)
        return false;
    m_forms[uiForm - 1].m_uiPlurality = uiPlurality;
    m_forms[uiForm - 1].Changed();
    return true;
}

size_t String::GetPlurality(size_t uiForm) const
{
    return uiForm - 1 < m_forms.size() ? m_forms[uiForm - 1].m_uiPlurality : 0;
}

bool String::Compose(size_t uiForm)
{
    return uiForm - 1 < m_forms.size() && m_forms[uiForm - 1].Compose(m_arguments);
}

bool String::Parse(size_t uiForm) { return uiForm - 1 < m_forms.size() && m_forms[uiForm - 1].Parse(); }

}  // namespace Localization
