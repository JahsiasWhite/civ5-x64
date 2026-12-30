// Reads the "{...}" parameters of a form, and gender specifiers.
#include "Localization/SingleFormString.h"
#include "Localization/String.h"
#include "Localization/System.h"
#include <cstdlib>
#include <cstring>
#ifndef _WIN32
#include <strings.h>
#define _strnicmp strncasecmp
#endif

namespace Localization {

namespace {

enum Result { RESULT_ERROR = -1, RESULT_NONE = 0, RESULT_OK = 1 };

bool IsDigit(char c) { return c >= '0' && c <= '9'; }
bool IsIdentifier(char c) { return IsDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\n'; }

enum NumberKind { NUMBER_NONE, NUMBER_NULL, NUMBER_TEXT, NUMBER_INTEGER, NUMBER_DECIMAL };

NumberKind GetNumberKind(const char* szText, size_t uiLength)
{
    if (uiLength == 0 || strncmp(szText, "NULL", 4) == 0)
        return NUMBER_NULL;
    bool bPoint = false;
    for (size_t i = 0; i < uiLength; ++i) {
        if (IsDigit(szText[i]))
            continue;
        if (szText[i] != '.' || bPoint)
            return NUMBER_TEXT;
        bPoint = true;
    }
    return bPoint ? NUMBER_DECIMAL : NUMBER_INTEGER;
}

// m_uiPos may reach m_uiLength: the text's buffer goes on past the form.
class Parser {
public:
    Parser(const char* szText, size_t uiLength) : m_szText(szText), m_uiLength(uiLength), m_uiPos(0) {}

    bool ParseAll(std::vector<StringParameter>& parameters)
    {
        while (m_uiPos < m_uiLength) {
            if (Current() != '{') {
                ++m_uiPos;
                continue;
            }
            StringParameter kParameter;
            if (ParseParameter(kParameter) == RESULT_ERROR)
                return false;
            parameters.push_back(kParameter);
        }
        return true;
    }

private:
    char Current() const { return m_szText[m_uiPos]; }

    bool Error(const char* szFormat)
    {
        LogErrorF(szFormat, (int)m_uiLength, m_szText);
        return false;
    }
    bool EndOfString() { return Error("End of string met while parsing. %.*s"); }

    bool Next()
    {
        if (m_uiPos + 1 > m_uiLength)
            return EndOfString();
        ++m_uiPos;
        return true;
    }

    bool SkipSpace()
    {
        while (m_uiPos + 1 < m_uiLength && IsSpace(Current()))
            ++m_uiPos;
        return true;
    }

    bool NextSkipSpace()
    {
        if (m_uiPos + 1 >= m_uiLength)
            return EndOfString();
        ++m_uiPos;
        return SkipSpace();
    }

    // Both leave the position on the last character they read.
    Result ParseIdentifier(size_t& ruiStart, size_t& ruiEnd)
    {
        if (!IsIdentifier(Current()))
            return RESULT_NONE;
        ruiStart = m_uiPos;
        while (m_uiPos + 1 < m_uiLength && IsIdentifier(m_szText[m_uiPos + 1]))
            ++m_uiPos;
        if (m_uiPos < m_uiLength)
            ruiEnd = m_uiPos;
        return RESULT_OK;
    }
    template <class Accept> std::string ReadWhile(Accept accept)
    {
        const size_t uiStart = m_uiPos;
        while (m_uiPos + 1 < m_uiLength && accept(m_szText[m_uiPos + 1]))
            ++m_uiPos;
        return std::string(m_szText + uiStart, m_uiPos + 1 - uiStart);
    }

    Result ParseIndex(int& riIndex)
    {
        const std::string strNumber = ReadWhile(IsDigit);
        if (GetNumberKind(strNumber.c_str(), strNumber.size()) != NUMBER_INTEGER) {
            LogError("Expected integer greater than 0.");
            return RESULT_ERROR;
        }
        if (strNumber.size() >= 15) {
            LogError("Numbers should be under 16 digits long.");
            return RESULT_ERROR;
        }
        riIndex = atoi(strNumber.c_str());
        return RESULT_OK;
    }

    Result ParseNumber(std::shared_ptr<ParameterArgument>& spLiteral)
    {
        const std::string strNumber = ReadWhile([](char c) { return IsDigit(c) || c == '.' || c == '-'; });
        const NumberKind eKind = GetNumberKind(strNumber.c_str(), strNumber.size());
        if (eKind != NUMBER_INTEGER && eKind != NUMBER_DECIMAL) {
            LogError("Expected number.");
            return RESULT_ERROR;
        }
        if (strNumber.size() >= 15) {
            LogError("Numbers should be under 16 digits long.");
            return RESULT_ERROR;
        }
        spLiteral.reset(eKind == NUMBER_DECIMAL ? new ParameterArgument((float)atof(strNumber.c_str()))
                                                : new ParameterArgument(atoi(strNumber.c_str())));
        return RESULT_OK;
    }

    Result ParseText(std::shared_ptr<ParameterArgument>& spLiteral)
    {
        if (!Next())
            return RESULT_ERROR;
        const size_t uiStart = m_uiPos;
        while (Current() != '\'') {
            if (!Next())
                return RESULT_ERROR;
        }
        spLiteral.reset(new ParameterArgument(String(m_szText + uiStart, (unsigned int)(m_uiPos - uiStart))));
        return RESULT_OK;
    }

    // From the character before the specifier's value to the value's last character.
    Result ParseSpecifier(FormSpecifier& kSpecifier, const char* szExpected)
    {
        if (!NextSkipSpace())
            return RESULT_ERROR;
        if (Current() == '{') {
            kSpecifier.m_spParameter.reset(new StringParameter);
            return ParseParameter(*kSpecifier.m_spParameter);
        }
        if (Current() == '\'')
            return ParseText(kSpecifier.m_spLiteral);
        if (IsDigit(Current()))
            return ParseNumber(kSpecifier.m_spLiteral);
        LogError(szExpected);
        return RESULT_ERROR;
    }

    Result ParseGenderSpecifier(StringParameter& kParameter)
    {
        if (Current() != '^')
            return RESULT_NONE;
        return ParseSpecifier(
            kParameter.m_kGender, "Expected number, literal, or parameter for gender form specifier.");
    }

    Result ParsePluralitySpecifier(StringParameter& kParameter)
    {
        if (Current() != '*')
            return RESULT_NONE;
        return ParseSpecifier(
            kParameter.m_kPlurality, "Expected number, literal, or parameter for plural form specifier.");
    }

    // "^" and "*", either first.
    Result ParseGenderAndPlurality(StringParameter& kParameter)
    {
        typedef Result (Parser::*Parse)(StringParameter&);
        Parse second = &Parser::ParsePluralitySpecifier;
        Result eResult = ParseGenderSpecifier(kParameter);
        if (eResult == RESULT_NONE) {
            second = &Parser::ParseGenderSpecifier;
            eResult = ParsePluralitySpecifier(kParameter);
        }
        if (eResult != RESULT_OK)
            return eResult;
        if (!NextSkipSpace())
            return RESULT_ERROR;
        eResult = (this->*second)(kParameter);
        if (eResult == RESULT_ERROR || (eResult == RESULT_OK && !Next()))
            return RESULT_ERROR;
        return RESULT_OK;
    }

    Result ParseForm(StringParameter& kParameter)
    {
        if (ParseSpecifier(kParameter.m_kForm, "Expected number, literal, or parameter for form specifier.") == RESULT_ERROR
            || !NextSkipSpace())
            return RESULT_ERROR;
        if (Current() != ']') {
            // The original passes these the wrong way round, which can crash.
            Error("Expected ']'. %.*s");
            return RESULT_ERROR;
        }
        return Next() ? RESULT_OK : RESULT_ERROR;
    }

    Result ParseInjected(StringParameter& kParameter)
    {
        while (Current() == '<') {
            if (!Next())
                return RESULT_ERROR;
            if (Current() != '<') {
                Error("Expected '<<' got '<'. %.*s");
                return RESULT_ERROR;
            }
            if (!NextSkipSpace())
                return RESULT_ERROR;
            StringParameter kInjected;
            if (Current() == '{') {
                if (ParseParameter(kInjected) != RESULT_OK) {
                    Error("Failed to parse injected parameter. %.*s");
                    return RESULT_ERROR;
                }
            } else {
                Error(Current() == '\'' ? "Injected literals are not supported in this release. %.*s"
                        : IsDigit(Current()) ? "Injected numbers are not supported in this release. %.*s"
                                             : "Expected <Parameter>, literal, or number. %.*s");
                return RESULT_ERROR;
            }
            kParameter.m_injected.push_back(kInjected);
            if (m_uiPos == m_uiLength)
                return RESULT_OK;
            if (!NextSkipSpace())
                return RESULT_ERROR;
        }
        return RESULT_OK;
    }

    // Up to the parameter's closing brace.
    Result ParseTransform(StringParameter& kParameter)
    {
        if (Current() != ':')
            return RESULT_NONE;
        if (!NextSkipSpace())
            return RESULT_ERROR;
        if (ParseIdentifier(kParameter.m_uiTransformStart, kParameter.m_uiTransformEnd) != RESULT_OK) {
            Error("Expected transform. %.*s");
            return RESULT_ERROR;
        }
        for (int iDepth = 1; iDepth > 0;) {
            if (!Next())
                return RESULT_ERROR;
            if (Current() == '{')
                ++iDepth;
            if (Current() == '}')
                --iDepth;
        }
        return RESULT_OK;
    }

    Result ParseParameter(StringParameter& kParameter)
    {
        kParameter.m_uiStart = m_uiPos;
        if (!NextSkipSpace())
            return RESULT_ERROR;
        if (Current() == '@') {
            kParameter.m_bLookup = true;
            if (!Next())
                return RESULT_ERROR;
        }
        if (Current() >= '1' && Current() <= '9') {
            if (ParseIndex(kParameter.m_iArgument) != RESULT_OK || !NextSkipSpace())
                return RESULT_ERROR;
            // "{1_Name}": the name is only a comment.
            size_t uiStart = 0;
            size_t uiEnd = 0;
            ParseIdentifier(uiStart, uiEnd);
            if (uiEnd != 0 && !Next())
                return RESULT_ERROR;
        } else {
            if (Current() == '0') {
                Error("Parameters start with index 1 and not 0. %.*s");
                return RESULT_ERROR;
            }
            if (ParseIdentifier(kParameter.m_uiTextKeyStart, kParameter.m_uiTextKeyEnd) != RESULT_OK) {
                Error("Parameter must start with index or identifier. %.*s");
                return RESULT_ERROR;
            }
            if (!Next())
                return RESULT_ERROR;
        }
        SkipSpace();
        if ((Current() == '[' ? ParseForm(kParameter) : ParseGenderAndPlurality(kParameter)) == RESULT_ERROR)
            return RESULT_ERROR;
        SkipSpace();
        if (ParseInjected(kParameter) == RESULT_ERROR)
            return RESULT_ERROR;
        SkipSpace();
        if (Current() != ':' && Current() != '}') {
            Error("Expected ':' or '}'. %.*s");
            return RESULT_ERROR;
        }
        if (ParseTransform(kParameter) == RESULT_ERROR)
            return RESULT_ERROR;
        kParameter.m_uiEnd = m_uiPos;
        return RESULT_OK;
    }

    const char* m_szText;
    size_t m_uiLength;
    size_t m_uiPos;
};

}  // namespace

bool ParseParameters(const char* szText, size_t uiLength, std::vector<StringParameter>& parameters)
{
    return Parser(szText, uiLength).ParseAll(parameters);
}

bool ParseGender(const char* szText, size_t uiLength, int& riGender, std::vector<std::string>& traits)
{
    if (uiLength != 0 && memchr(szText, '|', uiLength) != 0)
        return false;
    size_t uiGender = 0;
    while (uiGender < uiLength && szText[uiGender] != ':')
        ++uiGender;
    if (uiGender == 1 && szText[0] == '*')
        riGender = GENDER_ANY;
    else if (_strnicmp(szText, "masculine", uiGender) == 0)
        riGender = GENDER_MASCULINE;
    else if (_strnicmp(szText, "feminine", uiGender) == 0)
        riGender = GENDER_FEMININE;
    else if (_strnicmp(szText, "neuter", uiGender) == 0)
        riGender = GENDER_NEUTER;
    else
        return false;

    traits.clear();
    const size_t uiStart = uiGender + 1;
    if (uiStart < uiLength && szText[uiStart] != '*') {
        // Each trait starts at the first one's start, as in the original: "a,b" gives "a" and "a,b".
        for (size_t i = uiStart; i <= uiLength; ++i) {
            if (i == uiLength || szText[i] == ',')
                traits.push_back(std::string(szText + uiStart, i - uiStart));
        }
    }
    return true;
}

}  // namespace Localization
