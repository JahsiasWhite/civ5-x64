#include "Localization/Language.h"
#include "unicode/coll.h"
#include "unicode/locid.h"
#include "unicode/stringpiece.h"
#include <cstring>

namespace Localization {

Language::Language(const char* szType, IPluralityRule* pkPluralityRule)
    : m_szType(), m_spPluralityRule(static_cast<IPluralityRule*>(0)), m_kTransforms(szType)
{
    strncpy(m_szType, szType, sizeof(m_szType) - 1);
    SetPluralityRule(pkPluralityRule);
    UErrorCode eStatus = U_ZERO_ERROR;
    m_pkCollator = icu_44::Collator::createInstance(icu_44::Locale(m_szType), eStatus);
}

Language::Language(const Language& copy)
    : m_szType(), m_spPluralityRule(copy.m_spPluralityRule), m_kTransforms(copy.m_kTransforms)
{
    memcpy(m_szType, copy.m_szType, sizeof(m_szType));
    UErrorCode eStatus = U_ZERO_ERROR;
    m_pkCollator = icu_44::Collator::createInstance(icu_44::Locale(m_szType), eStatus);
}

Language::~Language() { delete m_pkCollator; }

const char* Language::GetType() const { return m_szType; }

unsigned int Language::GetPluralForm(int iNumber) const
{
    return m_spPluralityRule ? m_spPluralityRule->GetPluralForm(iNumber) : 0;
}

IPluralityRule* Language::GetPluralityRule() const { return m_spPluralityRule.get(); }

void Language::SetPluralityRule(IPluralityRule* pkPluralityRule)
{
    // The interface has no virtual destructor, and the rules hold nothing to free.
    m_spPluralityRule.reset(pkPluralityRule, [](IPluralityRule* pkRule) { ::operator delete(pkRule); });
}

bool Language::Compare(const char* szStr1, size_t uiLen1, const char* szStr2, size_t uiLen2, int& riResult) const
{
    if (m_pkCollator == 0)
        return false;
    UErrorCode eStatus = U_ZERO_ERROR;
    const int iResult = m_pkCollator->compareUTF8(
        icu_44::StringPiece(szStr1, (int32_t)uiLen1), icu_44::StringPiece(szStr2, (int32_t)uiLen2), eStatus);
    if (U_FAILURE(eStatus))
        return false;
    riResult = iResult;
    return true;
}

const ParameterTransforms& Language::GetParameterTransforms() const { return m_kTransforms; }

}  // namespace Localization
