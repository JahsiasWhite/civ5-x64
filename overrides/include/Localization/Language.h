// Language in full. The decomp has a public and an inner version, which only agree on 32 bits.
#pragma once
#include "Localization/ParameterTransforms.h"

namespace Localization {

// One language: its name, sorting rules, plural rule and number formats.
// src: EXE
class Language {
public:
    // src: GUESS (confidence: medium) [0x10001d00]
    Language(const char* szType, IPluralityRule* pkPluralityRule);
    // src: GUESS (confidence: medium) [0x10001ea0]
    Language(const Language& kOther);
    // src: GUESS (confidence: medium) [0x10001e20]
    virtual ~Language();
    // src: EXE [0x10001ff0]
    CVLOCALIZATION_API void SetPluralityRule(IPluralityRule* pkPluralityRule);
    // src: EXE
    CVLOCALIZATION_API const char* GetType() const;
    CVLOCALIZATION_API IPluralityRule* GetPluralityRule() const;
    CVLOCALIZATION_API const ParameterTransforms& GetParameterTransforms() const;
    // src: EXE [0x10001fc0]
    CVLOCALIZATION_API unsigned int GetPluralForm(int iNumber) const;
    // src: EXE
    CVLOCALIZATION_API bool Compare(const char* szStr1, unsigned int uiLen1, const char* szStr2, unsigned int uiLen2, int& riResult) const;

private:
    char m_szType[0x20];                                    // +0x04
    icu_44::Collator* m_pkCollator;                         // +0x24
    std::tr1::shared_ptr<IPluralityRule> m_spPluralityRule; // +0x28
    ParameterTransforms m_kTransforms;                      // +0x30
};

// src: EXE
CVLOCALIZATION_API const Language& GetCurrentLanguage();

}  // namespace Localization
