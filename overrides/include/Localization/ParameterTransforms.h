// ParameterTransforms in full. The decomp has a public and an inner version, which only agree on 32 bits.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "Localization/IcuTypes.h"
#include "Localization/LocalizationAPI.h"
#include "Localization/ParameterArgument.h"

namespace Localization {

class ChoiceSelector;

// The "{n: transform ...}" handlers of one language. Formatters are made on first use.
// src: EXE
class ParameterTransforms {
public:
    // src: GUESS (confidence: medium) [0x10005600]
    ParameterTransforms(const char* szLanguage);
    // src: GUESS (confidence: medium) [0x100056a0]
    virtual ~ParameterTransforms();

    // src: EXE [0x100056f0]
    CVLOCALIZATION_API bool FormatCurrency(const ParameterArgument& kArg, const std::vector<ParameterArgument>& kArgs, const std::string& strFormat, std::string& strOut) const;
    // src: EXE [0x10005810]
    CVLOCALIZATION_API bool FormatPercent(const ParameterArgument& kArg, const std::vector<ParameterArgument>& kArgs, const std::string& strFormat, std::string& strOut) const;
    // src: EXE [0x10005930]
    CVLOCALIZATION_API bool FormatNumber(const ParameterArgument& kArg, const std::vector<ParameterArgument>& kArgs, const std::string& strFormat, std::string& strOut) const;
    // src: EXE [0x10005bd0]
    CVLOCALIZATION_API bool FormatRoman(const ParameterArgument& kArg, const std::vector<ParameterArgument>& kArgs, const std::string& strFormat, std::string& strOut) const;
    // src: EXE [0x10005dd0]
    CVLOCALIZATION_API bool FormatSpellout(const ParameterArgument& kArg, const std::vector<ParameterArgument>& kArgs, const std::string& strFormat, std::string& strOut) const;
    // src: EXE [0x10005f10]
    CVLOCALIZATION_API bool FormatOrdinal(const ParameterArgument& kArg, const std::vector<ParameterArgument>& kArgs, const std::string& strFormat, std::string& strOut) const;
    // src: EXE [0x10006050]
    CVLOCALIZATION_API bool FormatUppercase(const ParameterArgument& kArg, const std::vector<ParameterArgument>& kArgs, const std::string& strFormat, std::string& strOut) const;
    // src: EXE [0x10006110]
    CVLOCALIZATION_API bool FormatLowercase(const ParameterArgument& kArg, const std::vector<ParameterArgument>& kArgs, const std::string& strFormat, std::string& strOut) const;
    // src: EXE [0x100061d0]
    CVLOCALIZATION_API bool FormatTitlecase(const ParameterArgument& kArg, const std::vector<ParameterArgument>& kArgs, const std::string& strFormat, std::string& strOut) const;

    // src: EXE [0x10006290]
    CVLOCALIZATION_API bool FormatTextkey(const ParameterArgument& kArg,
        const std::vector<ParameterArgument>& kArgs, const std::string& strFormat,
        std::string& strOut) const;
    // src: EXE [0x100063c0]
    CVLOCALIZATION_API bool ChoiceFormatPlurality(const ParameterArgument& kArg,
        const std::vector<ParameterArgument>& kArgs, const std::string& strFormat,
        std::string& strOut) const;
    // src: EXE [0x10006340]
    CVLOCALIZATION_API bool ChoiceFormatGender(const ParameterArgument& kArg,
        const std::vector<ParameterArgument>& kArgs, const std::string& strFormat,
        std::string& strOut) const;


private:
    // Appends the value of the first choice whose key the selector matches ("other"
    // matches always).
    // src: GUESS (confidence: medium) [0x10001040]
    bool ChoiceFormat(const ChoiceSelector& kSelector, std::string& strOut) const;

    // src: GUESS (confidence: medium) [0x10006410]
    bool CreateCurrencyFormatter_10006410() const;
    // src: GUESS (confidence: medium) [0x100064a0]
    bool CreatePercentFormatter_100064a0() const;
    // src: GUESS (confidence: medium) [0x10006530]
    bool CreateNumberFormatter_10006530() const;
    // src: GUESS (confidence: medium) [0x100065d0]
    bool CreateSpelloutFormatter_100065d0() const;
    // src: GUESS (confidence: medium) [0x10006690]
    bool CreateOrdinalFormatter_10006690() const;
    // src: GUESS (confidence: medium) [0x10006750]
    bool CreateRomanFormatter_10006750() const;
    // src: GUESS (confidence: medium) [0x10006810]
    void ReleaseFormatters();

    icu_44::Locale m_kLocale;                                 // +0x004
    mutable icu_44::NumberFormat* m_pkCurrencyFormat;          // +0x16c
    mutable icu_44::NumberFormat* m_pkPercentFormat;           // +0x170
    mutable icu_44::DecimalFormat* m_pkNumberFormat;           // +0x174
    // The number formatter's own pattern, put back after a parameter used another one.
    mutable icu_44::UnicodeString m_strPattern;                // +0x178
    mutable icu_44::RuleBasedNumberFormat* m_pkSpelloutFormat; // +0x19c
    mutable icu_44::RuleBasedNumberFormat* m_pkOrdinalFormat;  // +0x1a0
    mutable icu_44::RuleBasedNumberFormat* m_pkRomanFormat;    // +0x1a4
};

}  // namespace Localization
