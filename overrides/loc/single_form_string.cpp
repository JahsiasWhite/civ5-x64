// One form of a String: parsing, and composing it with its arguments.
#include "Localization/Language.h"
#include "Localization/SingleFormString.h"
#include "Localization/String.h"
#include "Localization/System.h"
#include <algorithm>
#include <cstring>

namespace Localization {

namespace {

typedef std::vector<ParameterArgument> Arguments;

bool ToInteger(const ParameterArgument& kArgument, int& riValue)
{
    switch (kArgument.m_eType) {
    case ParameterArgument::TYPE_INT: riValue = kArgument.m_value.i; return true;
    case ParameterArgument::TYPE_INT64: riValue = (int)kArgument.m_value.i64; return true;
    case ParameterArgument::TYPE_FLOAT: riValue = (int)kArgument.m_value.f; return true;
    case ParameterArgument::TYPE_DOUBLE: riValue = (int)kArgument.m_value.d; return true;
    default: return false;
    }
}

// Works out the text of one parameter of a form.
class Resolver {
public:
    Resolver(const SingleFormString& kForm, const StringParameter& kParameter, const Arguments& kArguments)
        : m_szText(kForm.m_kBaseString.GetText()), m_iLength((int)kForm.m_kBaseString.GetLength()), m_kForm(kForm),
          m_kParameter(kParameter), m_kArguments(kArguments)
    {
    }

    bool Resolve(SingleFormString& kResult)
    {
        if (!AddInjected())
            return false;
        const int iArgument = m_kParameter.m_iArgument;
        if (iArgument < 1) {
            const StringDictionary& kDictionary = GetStringDictionary();
            return ResolveString(ParameterArgument(kDictionary.LookupLanguage(m_szText + m_kParameter.m_uiTextKeyStart,
                                     (unsigned int)(m_kParameter.m_uiTextKeyEnd - m_kParameter.m_uiTextKeyStart + 1),
                                     kDictionary.GetCurrentLanguageIndex())),
                kResult);
        }
        if ((size_t)iArgument > m_kArguments.size()) {
            LogErrorF("Missing argument %i. (%.*s)", iArgument, m_iLength, m_szText);
            return false;
        }
        const ParameterArgument& kArgument = m_kArguments[iArgument - 1];
        if (kArgument.m_eType == ParameterArgument::TYPE_STRING) {
            // The argument may be a text key.
            size_t uiLength;
            const char* szKey = kArgument.m_spString->GetBaseString(uiLength);
            const StringDictionary& kDictionary = GetStringDictionary();
            String kFound;
            if (kDictionary.TryLookupLanguage(szKey, (unsigned int)uiLength, kDictionary.GetCurrentLanguageIndex(), kFound))
                return ResolveString(ParameterArgument(kFound), kResult);
            return ResolveString(kArgument, kResult);
        }
        if (m_kParameter.m_bLookup) {
            LogErrorF("Expected argument(%i) to be of type 'string' for dictionary lookup. (%.*s)", iArgument, m_iLength, m_szText);
            return false;
        }
        return Format(kArgument, kResult);
    }

private:
    // The arguments passed on: injected parameters first, in place of the original arguments.
    bool AddInjected()
    {
        const std::vector<StringParameter>& injected = m_kParameter.m_injected;
        for (size_t i = 0; i < injected.size(); ++i) {
            if (IsPlain(injected[i])) {
                if ((size_t)injected[i].m_iArgument > m_kArguments.size())
                    return false;  // The original reads past the end here.
                m_passed.push_back(m_kArguments[injected[i].m_iArgument - 1]);
                continue;
            }
            SingleFormString kText;
            if (!Resolver(m_kForm, injected[i], m_kArguments).Resolve(kText)) {
                LogError("Failed to evaluated injected parameter.");
                return false;
            }
            m_passed.push_back(ParameterArgument(String(kText)));
        }
        for (size_t i = injected.size(); i < m_kArguments.size(); ++i)
            m_passed.push_back(m_kArguments[i]);
        return true;
    }

    static bool IsPlain(const StringParameter& kParameter)
    {
        return kParameter.m_iArgument >= 1 && !kParameter.m_bLookup && kParameter.m_uiTransformEnd == 0
            && kParameter.m_injected.empty() && !IsSet(kParameter.m_kForm) && !IsSet(kParameter.m_kGender)
            && !IsSet(kParameter.m_kPlurality);
    }
    static bool IsSet(const FormSpecifier& kSpecifier) { return kSpecifier.m_spLiteral || kSpecifier.m_spParameter; }

    // Picks the form of a string argument, then formats it.
    bool ResolveString(const ParameterArgument& kArgument, SingleFormString& kResult)
    {
        const String& kString = *kArgument.m_spString;
        int iForm = 0;
        const int iExplicit = GetExplicitForm(iForm);
        if (iExplicit < 0)
            return false;
        if (iExplicit == 0) {
            unsigned int uiPlurality = 0;
            int iGender = 0;
            std::vector<std::string> traits;
            const Language* pkLanguage = kString.GetLanguage();
            const int iByPlurality = GetPlurality(pkLanguage != 0 ? *pkLanguage : GetCurrentLanguage(), uiPlurality);
            const int iByGender = GetGender(iGender, traits);
            if (iByPlurality < 0 || iByGender < 0)
                return false;
            const char* szError = 0;
            if (iByPlurality > 0 && iByGender > 0) {
                iForm = (int)kString.FindForm(uiPlurality, iGender, traits);
                szError = "Could not deduce form based on gender and plurality.";
            } else if (iByPlurality > 0) {
                iForm = (int)kString.GetFormByPlurality((int)uiPlurality, 0);
                szError = "Could not deduce form based on plurality.";
            } else if (iByGender > 0) {
                iForm = (int)kString.FindForm(iGender, traits);
                if (iForm == 0)
                    iForm = (int)kString.FindForm(iGender, std::vector<std::string>());
                szError = "Could not deduce form based on gender.";
            }
            if (szError != 0 && iForm == 0) {
                LogError(szError);
                return false;
            }
        }
        if (iForm == 0 || kString.GetNumForms() == 1)
            return Format(kArgument, kResult);
        ParameterArgument kPicked(kString);
        kPicked.m_uiCount = iForm;
        return Format(kPicked, kResult);
    }

    // The specifiers return -1 for an error, 0 if there is none, or 1.
    int GetExplicitForm(int& riForm)
    {
        if (const ParameterArgument* pkLiteral = m_kParameter.m_kForm.m_spLiteral.get()) {
            if (pkLiteral->m_eType != ParameterArgument::TYPE_INT) {
                LogError("Form Specifier must evaluate to an integer value.");
                return -1;
            }
            riForm = pkLiteral->m_value.i;
            return 1;
        }
        const StringParameter* pkParameter = m_kParameter.m_kForm.m_spParameter.get();
        if (pkParameter == 0)
            return 0;
        if (pkParameter->m_iArgument < 1) {
            LogError("Lookup parameters are not supported as explicit form specifiers.");
            return -1;
        }
        if ((size_t)pkParameter->m_iArgument > m_kArguments.size()) {
            LogError("Explicit Form Parameter specifies argument index that doesn't exist.");
            return -1;
        }
        const ParameterArgument& kArgument = m_kArguments[pkParameter->m_iArgument - 1];
        if (kArgument.m_eType != ParameterArgument::TYPE_INT) {
            LogError("Form specifier must evaluate to an integer value.");
            return -1;
        }
        riForm = kArgument.m_value.i;
        return 1;
    }

    int GetPlurality(const Language& kLanguage, unsigned int& ruiPlurality)
    {
        int iNumber = 0;
        if (const ParameterArgument* pkLiteral = m_kParameter.m_kPlurality.m_spLiteral.get()) {
            if (!ToInteger(*pkLiteral, iNumber)) {
                LogError("Form Specifier must evaluate to an integer value.");
                return -1;
            }
            ruiPlurality = kLanguage.GetPluralForm(iNumber);
            return 1;
        }
        const StringParameter* pkParameter = m_kParameter.m_kPlurality.m_spParameter.get();
        if (pkParameter == 0)
            return 0;
        if (pkParameter->m_iArgument < 1) {
            LogError("Lookup parameters are not supported as plurality form specifiers.");
            return -1;
        }
        if ((size_t)pkParameter->m_iArgument > m_kArguments.size()) {
            LogError("Plurality form parameter specifies argument index that doesn't exist.");
            return -1;
        }
        if (ToInteger(m_kArguments[pkParameter->m_iArgument - 1], iNumber)) {
            ruiPlurality = kLanguage.GetPluralForm(iNumber);
            return 1;
        }
        SingleFormString kText;
        if (!Resolver(m_kForm, *pkParameter, m_kArguments).Resolve(kText)) {
            LogError("Failed to evaluate plurality specifier parameter");
            return -1;
        }
        ruiPlurality = (unsigned int)kText.m_uiPlurality;
        return 1;
    }

    int GetGender(int& riGender, std::vector<std::string>& traits)
    {
        if (const ParameterArgument* pkLiteral = m_kParameter.m_kGender.m_spLiteral.get()) {
            if (pkLiteral->m_eType != ParameterArgument::TYPE_STRING) {
                LogError("Form Specifier must evaluate to an string value.");
                return -1;
            }
            size_t uiLength = 0;
            const char* szGender = pkLiteral->m_spString->toUTF8(uiLength, 1);
            if (!ParseGender(szGender, uiLength, riGender, traits)) {
                LogError("Failed to parse gender and traits.");
                return -1;
            }
            return 1;
        }
        const StringParameter* pkParameter = m_kParameter.m_kGender.m_spParameter.get();
        if (pkParameter == 0)
            return 0;
        SingleFormString kText;
        if (!Resolver(m_kForm, *pkParameter, m_kArguments).Resolve(kText)) {
            LogError("Failed to evaluate gender specifier parameter");
            return -1;
        }
        riGender = kText.m_iGender;
        traits = kText.m_traits;
        return 1;
    }

    bool Format(const ParameterArgument& kArgument, SingleFormString& kResult)
    {
        if (m_kParameter.m_uiTransformEnd == 0)
            return FormatPlain(kArgument, kResult);

        const size_t uiStart = m_kParameter.m_uiTransformStart;
        const std::string strTransform(m_szText + uiStart, m_kParameter.m_uiTransformEnd - uiStart + 1);
        std::string strStyle;
        size_t uiStyle = m_kParameter.m_uiTransformEnd + 1;
        if (uiStyle < m_kParameter.m_uiEnd) {
            while (uiStyle < m_kParameter.m_uiEnd && (m_szText[uiStyle] == ' ' || m_szText[uiStyle] == '\t'))
                ++uiStyle;
            strStyle.assign(m_szText + uiStyle, m_kParameter.m_uiEnd - uiStyle);
            strStyle.erase(strStyle.find_last_not_of(" \n\t") + 1);
        }
        const ParameterTransforms::Handler handler = ParameterTransforms::Find(strTransform);
        if (handler == 0) {
            LogErrorF("Cannot find style. (%.*s) (%s)", m_iLength, m_szText, strTransform.c_str());
            return false;
        }
        std::string strText;
        if (!(GetCurrentLanguage().GetParameterTransforms().*handler)(kArgument, m_passed, strStyle, strText)) {
            LogErrorF("Failed to transform argument. %.*s", m_iLength, m_szText);
            return false;
        }
        kResult = SingleFormString(SharedString(strText.data(), strText.size()));
        return true;
    }

    bool FormatPlain(const ParameterArgument& kArgument, SingleFormString& kResult)
    {
        if (kArgument.m_eType != ParameterArgument::TYPE_STRING) {
            std::string strText;
            GetCurrentLanguage().GetParameterTransforms().FormatNumber(kArgument, m_passed, "", strText);
            kResult = SingleFormString(SharedString(strText.data(), strText.size()));
            return true;
        }
        String kString(*kArgument.m_spString);
        for (size_t i = 0; i < m_passed.size(); ++i)
            kString.PushArgument(m_passed[i]);
        const int iForm = kArgument.m_uiCount != 0 ? kArgument.m_uiCount : 1;
        size_t uiLength = 0;
        const char* szText = kString.toUTF8(uiLength, iForm);
        kResult = SingleFormString(SharedString(szText, uiLength));
        if (const SingleFormString* pkForm = kArgument.m_spString->FormAt(iForm)) {
            kResult.m_uiPlurality = pkForm->m_uiPlurality;
            kResult.m_iGender = pkForm->m_iGender;
            kResult.m_traits = pkForm->m_traits;
        }
        return true;
    }

    const char* m_szText;
    int m_iLength;
    const SingleFormString& m_kForm;
    const StringParameter& m_kParameter;
    const Arguments& m_kArguments;
    Arguments m_passed;
};

}  // namespace

SingleFormString::SingleFormString()
    : m_uiPlurality(1), m_iGender(GENDER_MASCULINE), m_bComposed(false), m_bParsed(false)
{
}
SingleFormString::SingleFormString(const SharedString& kBaseString) : SingleFormString() { m_kBaseString = kBaseString; }
SingleFormString::~SingleFormString() {}

bool SingleFormString::HasTrait(const std::string& strTrait) const
{
    return std::find(m_traits.begin(), m_traits.end(), strTrait) != m_traits.end();
}

bool SingleFormString::HasTraits(const std::vector<std::string>& traits) const
{
    return std::all_of(traits.begin(), traits.end(), [this](const std::string& strTrait) { return HasTrait(strTrait); });
}

bool SingleFormString::Parse()
{
    if (!m_bParsed) {
        const char* szText = m_kBaseString.GetText();
        size_t uiLength = m_kBaseString.GetLength();
        if (const void* pkEnd = uiLength != 0 ? memchr(szText, 0, uiLength) : 0)
            uiLength = (const char*)pkEnd - szText + 1;
        m_parameters.clear();
        m_bParsed = ParseParameters(szText, uiLength, m_parameters);
    }
    return m_bParsed;
}

bool SingleFormString::Compose(const Arguments& arguments)
{
    if (!Parse())
        return false;
    if (m_parameters.empty()) {
        m_kComposedString = m_kBaseString;
        return true;
    }
    m_kComposedString = SharedString();
    const char* szText = m_kBaseString.GetText();
    std::string strText;
    size_t uiDone = 0;
    for (size_t i = 0; i < m_parameters.size(); ++i) {
        strText.append(szText + uiDone, m_parameters[i].m_uiStart - uiDone);
        SingleFormString kValue;
        if (!Resolver(*this, m_parameters[i], arguments).Resolve(kValue)) {
            LogErrorF("Failed to evaluate parameter %i. %.*s", (int)i + 1, (int)m_kBaseString.GetLength(), szText);
            return false;
        }
        strText.append(kValue.m_kBaseString.GetText(), kValue.m_kBaseString.GetLength());
        uiDone = m_parameters[i].m_uiEnd + 1;
    }
    if (uiDone < m_kBaseString.GetLength())
        strText.append(szText + uiDone, m_kBaseString.GetLength() - uiDone);
    m_kComposedString = SharedString(strText.data(), strText.size());
    m_bComposed = true;
    return true;
}

}  // namespace Localization
