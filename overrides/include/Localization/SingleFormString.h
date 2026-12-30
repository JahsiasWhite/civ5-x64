// One "|"-separated form of a String: its text, plurality, gender and noun traits.
#pragma once
#include "Localization/ParameterArgument.h"
#include "Localization/SharedString.h"
#include <string>
#include <vector>

namespace Localization {

enum Gender {
    GENDER_NONE = 0,
    GENDER_NEUTER = 0,
    GENDER_MASCULINE,
    GENDER_FEMININE,
};
// Matches every gender in a form specifier.
const int GENDER_ANY = -1;

struct StringParameter;

// What picks a form: "'text'", "12" or "{parameter}".
struct FormSpecifier {
    std::shared_ptr<ParameterArgument> m_spLiteral;
    std::shared_ptr<StringParameter> m_spParameter;
};

// One "{...}" in a form. Positions count from the start of the form; ends are inclusive.
struct StringParameter {
    int m_iArgument = 0;  // from 1; 0 for a text key
    size_t m_uiTextKeyStart = 0;
    size_t m_uiTextKeyEnd = 0;
    size_t m_uiStart = 0;
    size_t m_uiEnd = 0;
    size_t m_uiTransformStart = 0;
    size_t m_uiTransformEnd = 0;  // 0: no transform
    bool m_bLookup = false;       // "@": only text keys are allowed
    FormSpecifier m_kForm;        // [n]
    FormSpecifier m_kGender;      // ^
    FormSpecifier m_kPlurality;   // *
    std::vector<StringParameter> m_injected;  // <<
};

class SingleFormString {
public:
    SingleFormString();
    SingleFormString(const SharedString& kBaseString);
    virtual ~SingleFormString();

    bool HasTrait(const std::string& strTrait) const;
    bool HasTraits(const std::vector<std::string>& traits) const;
    bool Parse();
    bool Compose(const std::vector<ParameterArgument>& arguments);
    void Changed() { m_bParsed = m_bComposed = false; }

    SharedString m_kBaseString;
    SharedString m_kComposedString;
    size_t m_uiPlurality;
    int m_iGender;
    std::vector<std::string> m_traits;
    std::vector<StringParameter> m_parameters;
    bool m_bComposed;
    bool m_bParsed;
};

// Reads "masculine", "feminine", "neuter" or "*", then ":" and noun traits.
bool ParseGender(const char* szText, size_t uiLength, int& riGender, std::vector<std::string>& traits);
// Finds the parameters in a form's text.
bool ParseParameters(const char* szText, size_t uiLength, std::vector<StringParameter>& parameters);

}  // namespace Localization
