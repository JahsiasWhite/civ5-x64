#include "Localization/Language.h"
#include "Localization/ParameterTransforms.h"
#include "Localization/String.h"
#include "Localization/System.h"
#include "unicode/bytestream.h"
#include "unicode/decimfmt.h"
#include "unicode/locid.h"
#include "unicode/numfmt.h"
#include "unicode/rbnf.h"
#include "unicode/unistr.h"
#include <cstdio>
#include <cstring>

using icu_44::NumberFormat;
using icu_44::RuleBasedNumberFormat;
using icu_44::UnicodeString;

namespace Localization {

struct ParameterTransforms::Formatters {
    Formatters(const icu_44::Locale& kLocale) : m_kLocale(kLocale) {}

    icu_44::Locale m_kLocale;
    std::unique_ptr<NumberFormat> m_spCurrency;
    std::unique_ptr<NumberFormat> m_spPercent;
    std::unique_ptr<NumberFormat> m_spNumber;
    UnicodeString m_strNumberPattern;
    std::unique_ptr<RuleBasedNumberFormat> m_spSpellout;
    std::unique_ptr<RuleBasedNumberFormat> m_spOrdinal;
    std::unique_ptr<RuleBasedNumberFormat> m_spRoman;
};

namespace {

typedef std::vector<ParameterArgument> Arguments;

// Makes a formatter the first time it's needed.
template <class Format, class Create>
bool Prepare(std::unique_ptr<Format>& spFormat, const icu_44::Locale& kLocale, const char* szName, Create create)
{
    if (spFormat)
        return true;
    UErrorCode eStatus = U_ZERO_ERROR;
    spFormat.reset(create(kLocale, eStatus));
    if (U_FAILURE(eStatus))
        LogErrorF("Failed to create %s formatter for %s", szName, kLocale.getName());
    LogStatus(eStatus);
    return U_SUCCESS(eStatus);
}

// Calls format with the number, whatever its type.
template <class Format> bool WithNumber(const ParameterArgument& kArg, const char* szError, Format format)
{
    switch (kArg.m_eType) {
    case ParameterArgument::TYPE_INT: format((int32_t)kArg.m_value.i); break;
    case ParameterArgument::TYPE_INT64: format((int64_t)kArg.m_value.i64); break;
    case ParameterArgument::TYPE_FLOAT: format((double)kArg.m_value.f); break;
    case ParameterArgument::TYPE_DOUBLE: format(kArg.m_value.d); break;
    case ParameterArgument::TYPE_STRING: LogError(szError); return false;
    }
    return true;
}

bool FormatWith(const NumberFormat& kFormat, const ParameterArgument& kArg, const char* szError, std::string& strOut)
{
    UnicodeString strText;
    if (!WithNumber(kArg, szError, [&](auto number) { kFormat.format(number, strText); }))
        return false;
    strText.toUTF8String(strOut);
    return true;
}

bool GetText(const ParameterArgument& kArg, const char* szError, UnicodeString& strText)
{
    if (kArg.m_eType != ParameterArgument::TYPE_STRING) {
        LogError(szError);
        return false;
    }
    size_t uiLength = 0;
    const char* szText = kArg.m_spString->toUTF8(uiLength, 1);
    strText = UnicodeString::fromUTF8(icu_44::StringPiece(szText, (int32_t)uiLength));
    return true;
}

}  // namespace

ParameterTransforms::ParameterTransforms(const char* szLocale) : m_spFormatters(new Formatters(icu_44::Locale(szLocale))) {}
ParameterTransforms::ParameterTransforms(const ParameterTransforms& copy)
    : m_spFormatters(new Formatters(copy.m_spFormatters->m_kLocale))
{
}
ParameterTransforms::~ParameterTransforms() {}

bool ParameterTransforms::FormatCurrency(const ParameterArgument& kArg, const Arguments&, const std::string&, std::string& strOut) const
{
    Formatters& kFormats = *m_spFormatters;
    return Prepare(kFormats.m_spCurrency, kFormats.m_kLocale, "currency",
               [](const icu_44::Locale& kLocale, UErrorCode& reStatus) { return NumberFormat::createCurrencyInstance(kLocale, reStatus); })
        && kFormats.m_spCurrency
        && FormatWith(*kFormats.m_spCurrency, kArg, "FormatCurrency: Unsupported, must be number argument", strOut);
}

bool ParameterTransforms::FormatPercent(const ParameterArgument& kArg, const Arguments&, const std::string&, std::string& strOut) const
{
    Formatters& kFormats = *m_spFormatters;
    return Prepare(kFormats.m_spPercent, kFormats.m_kLocale, "percent",
               [](const icu_44::Locale& kLocale, UErrorCode& reStatus) { return NumberFormat::createPercentInstance(kLocale, reStatus); })
        && kFormats.m_spPercent
        && FormatWith(*kFormats.m_spPercent, kArg, "FormatPercent: Unsupported, must be numer argument", strOut);
}

// strStyle is a pattern such as #.##, or has one in double quotes.
bool ParameterTransforms::FormatNumber(const ParameterArgument& kArg, const Arguments&, const std::string& strStyle, std::string& strOut) const
{
    Formatters& kFormats = *m_spFormatters;
    if (!kFormats.m_spNumber) {
        const bool bReady = Prepare(kFormats.m_spNumber, kFormats.m_kLocale, "number",
            [](const icu_44::Locale& kLocale, UErrorCode& reStatus) { return NumberFormat::createInstance(kLocale, reStatus); });
        if (kFormats.m_spNumber)
            static_cast<icu_44::DecimalFormat&>(*kFormats.m_spNumber).toPattern(kFormats.m_strNumberPattern);
        if (!bReady)
            return false;
    }
    if (!kFormats.m_spNumber)
        return false;
    icu_44::DecimalFormat& kFormat = static_cast<icu_44::DecimalFormat&>(*kFormats.m_spNumber);
    if (!strStyle.empty()) {
        UErrorCode eStatus = U_ZERO_ERROR;
        const size_t uiQuote = strStyle.find('"');
        if (uiQuote == std::string::npos) {
            kFormat.applyPattern(UnicodeString(strStyle.c_str()), eStatus);
        } else {
            // The count is one too few only for a quote at the start, where it's the pattern's length.
            const std::string strPattern = strStyle.substr(uiQuote + 1, strStyle.rfind('"') - 1);
            if (!strPattern.empty())
                kFormat.applyPattern(UnicodeString(strPattern.c_str()), eStatus);
        }
        if (U_FAILURE(eStatus))
            return false;
    }
    if (!FormatWith(kFormat, kArg, "FormatNumber: Unsupported, must be numeric argument", strOut))
        return false;
    if (!strStyle.empty()) {
        UErrorCode eStatus = U_ZERO_ERROR;
        kFormat.applyPattern(kFormats.m_strNumberPattern, eStatus);
    }
    return true;
}

bool ParameterTransforms::FormatRoman(const ParameterArgument& kArg, const Arguments&, const std::string&, std::string& strOut) const
{
    Formatters& kFormats = *m_spFormatters;
    if (!Prepare(kFormats.m_spRoman, kFormats.m_kLocale, "roman numeral", [](const icu_44::Locale& kLocale, UErrorCode& reStatus) {
            return new RuleBasedNumberFormat(icu_44::URBNF_NUMBERING_SYSTEM, kLocale, reStatus);
        }))
        return false;
    UnicodeString strText;
    const bool bNumber = WithNumber(kArg, "FormatRoman: Unsupported, must be numer argument", [&](auto number) {
        icu_44::FieldPosition kPosition;
        UErrorCode eStatus = U_ZERO_ERROR;
        kFormats.m_spRoman->format(number, UnicodeString("%roman-upper"), strText, kPosition, eStatus);
    });
    if (bNumber)
        strText.toUTF8String(strOut);
    return bNumber;
}

bool ParameterTransforms::FormatSpellout(const ParameterArgument& kArg, const Arguments&, const std::string&, std::string& strOut) const
{
    Formatters& kFormats = *m_spFormatters;
    return Prepare(kFormats.m_spSpellout, kFormats.m_kLocale, "spellout",
               [](const icu_44::Locale& kLocale, UErrorCode& reStatus) { return new RuleBasedNumberFormat(icu_44::URBNF_SPELLOUT, kLocale, reStatus); })
        && FormatWith(*kFormats.m_spSpellout, kArg, "FormatSpellout: Unsupported, must be number argument", strOut);
}

bool ParameterTransforms::FormatOrdinal(const ParameterArgument& kArg, const Arguments&, const std::string&, std::string& strOut) const
{
    Formatters& kFormats = *m_spFormatters;
    return Prepare(kFormats.m_spOrdinal, kFormats.m_kLocale, "ordinal",
               [](const icu_44::Locale& kLocale, UErrorCode& reStatus) { return new RuleBasedNumberFormat(icu_44::URBNF_ORDINAL, kLocale, reStatus); })
        && FormatWith(*kFormats.m_spOrdinal, kArg, "FormatOrdinal: Unsupported, must be number argument", strOut);
}

bool ParameterTransforms::FormatUppercase(const ParameterArgument& kArg, const Arguments&, const std::string&, std::string& strOut) const
{
    UnicodeString strText;
    if (!GetText(kArg, "FormatUppercase: Unsupported argument, must be string.", strText))
        return false;
    strText.toUpper(m_spFormatters->m_kLocale).toUTF8String(strOut);
    return true;
}

bool ParameterTransforms::FormatLowercase(const ParameterArgument& kArg, const Arguments&, const std::string&, std::string& strOut) const
{
    UnicodeString strText;
    if (!GetText(kArg, "FormatLowercase: Unsupported argument, must be string.", strText))
        return false;
    strText.toLower(m_spFormatters->m_kLocale).toUTF8String(strOut);
    return true;
}

bool ParameterTransforms::FormatTitlecase(const ParameterArgument& kArg, const Arguments&, const std::string&, std::string& strOut) const
{
    UnicodeString strText;
    if (!GetText(kArg, "FormatTitlecase: Unsupported argument, must be string.", strText))
        return false;
    strText.toTitle(0, m_spFormatters->m_kLocale).toUTF8String(strOut);
    return true;
}

bool ParameterTransforms::FormatTextkey(const ParameterArgument& kArg, const Arguments&, const std::string&, std::string& strOut) const
{
    if (kArg.m_eType != ParameterArgument::TYPE_STRING) {
        LogError("FormatTextkey: Unsupported argument, must be string.");
        return false;
    }
    size_t uiKeyLength = 0;
    const char* szKey = kArg.m_spString->toUTF8(uiKeyLength, 1);
    String kFound = GetStringDictionary().LookupLanguage(
        szKey, (unsigned int)uiKeyLength, GetStringDictionary().GetCurrentLanguageIndex());
    size_t uiLength = 0;
    const char* szText = kFound.toUTF8(uiLength, 1);
    if (uiLength != 0)
        strOut.assign(szText, uiLength);
    else
        strOut.assign(szKey, uiKeyLength);
    return true;
}

ParameterTransforms::Handler ParameterTransforms::Find(const std::string& strName)
{
    static const struct {
        const char* m_szName;
        Handler m_handler;
    } kHandlers[] = {
        {"currency", &ParameterTransforms::FormatCurrency},
        {"number", &ParameterTransforms::FormatNumber},
        {"percent", &ParameterTransforms::FormatPercent},
        {"roman", &ParameterTransforms::FormatRoman},
        {"spellout", &ParameterTransforms::FormatSpellout},
        {"ordinal", &ParameterTransforms::FormatOrdinal},
        {"upper", &ParameterTransforms::FormatUppercase},
        {"lower", &ParameterTransforms::FormatLowercase},
        {"title", &ParameterTransforms::FormatTitlecase},
        {"textkey", &ParameterTransforms::FormatTextkey},
        {"gender", &ParameterTransforms::ChoiceFormatGender},
        {"plural", &ParameterTransforms::ChoiceFormatPlurality},
    };
    for (const auto& kHandler : kHandlers) {
        if (strName == kHandler.m_szName)
            return kHandler.m_handler;
    }
    return 0;
}

}  // namespace Localization
