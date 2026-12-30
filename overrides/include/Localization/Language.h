// Localization::Language: one language's type name, plural rule, sorting and transforms.
#pragma once
#include "Localization/LocalizationAPI.h"
#include "Localization/ParameterTransforms.h"
#include <cstddef>
#include <memory>

namespace icu_44 { class Collator; }

namespace Localization {

class IPluralityRule {
public:
    virtual unsigned int GetMaxPluralForms() const = 0;
    virtual unsigned int GetPluralForm(int iNumber) const = 0;
};

// Null for a number that isn't a rule.
IPluralityRule* CreatePluralityRule(int iRule);

class Language {
public:
    Language(const char* szType, IPluralityRule* pkPluralityRule);
    Language(const Language& copy);
    Language& operator=(const Language&) = delete;
    virtual ~Language();

    CVLOCALIZATION_API const char* GetType() const;
    CVLOCALIZATION_API unsigned int GetPluralForm(int iNumber) const;
    CVLOCALIZATION_API IPluralityRule* GetPluralityRule() const;
    CVLOCALIZATION_API void SetPluralityRule(IPluralityRule* pkPluralityRule);
    CVLOCALIZATION_API bool Compare(const char* szStr1, size_t uiLen1, const char* szStr2, size_t uiLen2, int& riResult) const;
    CVLOCALIZATION_API const ParameterTransforms& GetParameterTransforms() const;

private:
    char m_szType[32];
    icu_44::Collator* m_pkCollator;
    std::shared_ptr<IPluralityRule> m_spPluralityRule;
    ParameterTransforms m_kTransforms;
};

CVLOCALIZATION_API const Language& GetCurrentLanguage();

}  // namespace Localization
