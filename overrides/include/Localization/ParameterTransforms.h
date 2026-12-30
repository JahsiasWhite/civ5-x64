// Localization::ParameterTransforms: the "{n: transform ...}" handlers of one locale.
#pragma once
#include "Localization/LocalizationAPI.h"
#include "Localization/ParameterArgument.h"
#include <memory>
#include <string>
#include <vector>

namespace Localization {

class ChoiceSelector;

class ParameterTransforms {
public:
    typedef std::vector<ParameterArgument> Arguments;
    typedef bool (ParameterTransforms::*Handler)(
        const ParameterArgument&, const Arguments&, const std::string&, std::string&) const;

    ParameterTransforms(const char* szLocale);
    // Formatters are made when first used, so a copy starts without any.
    ParameterTransforms(const ParameterTransforms& copy);
    virtual ~ParameterTransforms();

    CVLOCALIZATION_API bool FormatCurrency(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool FormatNumber(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool FormatPercent(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool FormatRoman(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool FormatSpellout(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool FormatOrdinal(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool FormatUppercase(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool FormatLowercase(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool FormatTitlecase(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool FormatTextkey(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strStyle, std::string& strOut) const;
    CVLOCALIZATION_API bool ChoiceFormatGender(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strFormat, std::string& strOut) const;
    CVLOCALIZATION_API bool ChoiceFormatPlurality(const ParameterArgument& kArg, const Arguments& kArgs, const std::string& strFormat, std::string& strOut) const;

    // Null for an unknown transform name.
    static Handler Find(const std::string& strName);

private:
    // Adds the first choice the selector matches.
    bool ChoiceFormat(const ChoiceSelector& kSelector, std::string& strOut) const;

    struct Formatters;  // ICU's
    std::unique_ptr<Formatters> m_spFormatters;
};

}  // namespace Localization
