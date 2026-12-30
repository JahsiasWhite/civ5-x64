// Localization::String: a localized text plus the arguments substituted into it.
// Sizes are size_t, as in the SDK header.
#pragma once
#include "Localization/LocalizationAPI.h"
#include "Localization/ParameterArgument.h"
#include "Localization/SharedString.h"
#include "Localization/SingleFormString.h"
#include <vector>

namespace Localization {

class Language;

class String {
public:
    CVLOCALIZATION_API String();
    CVLOCALIZATION_API String(const char* szText);
    CVLOCALIZATION_API String(const char* szText, unsigned int uiLength);
    CVLOCALIZATION_API String(const String& copy);
    // A string of one form.
    explicit String(const SingleFormString& kForm);
    CVLOCALIZATION_API virtual ~String();
    CVLOCALIZATION_API String& operator=(const String& other);
    CVLOCALIZATION_API String& operator=(const char* szText);

    CVLOCALIZATION_API bool IsEmpty() const;
    CVLOCALIZATION_API const char* toUTF8();
    CVLOCALIZATION_API const char* toUTF8(size_t& ruiLength, int iForm = 1);
    CVLOCALIZATION_API const char* GetBaseString(size_t& ruiLength) const;
    CVLOCALIZATION_API Language* GetLanguage() const;
    CVLOCALIZATION_API bool SetLanguage(Language* pkLanguage);

    CVLOCALIZATION_API size_t GetArgumentCount() const;
    CVLOCALIZATION_API bool PushArgument(const char* szText);
    CVLOCALIZATION_API bool PushArgument(const char* szText, size_t uiLength);
    CVLOCALIZATION_API bool PushArgument(int value);
    CVLOCALIZATION_API bool PushArgument(__int64 value);
    CVLOCALIZATION_API bool PushArgument(float value);
    CVLOCALIZATION_API bool PushArgument(double value);
    CVLOCALIZATION_API bool PushArgument(const String& value);
    bool PushArgument(const ParameterArgument& kArgument);

    // Forms count from 1; 0 means none.
    CVLOCALIZATION_API size_t GetNumForms() const;
    CVLOCALIZATION_API size_t GetFormByPlurality(int iPlurality, int iOccurrence = 0) const;
    CVLOCALIZATION_API size_t GetFormByGender(const char* szGender, size_t uiLength, int iOccurrence = 0) const;
    CVLOCALIZATION_API size_t GetFormByPluralityAndGender(
        int iPlurality, const char* szGender, size_t uiLength, int iOccurrence = 0) const;
    CVLOCALIZATION_API bool HasForm(int iForm) const;
    CVLOCALIZATION_API bool HasFormByPlurality(int iPlurality, int iOccurrence = 0) const;
    CVLOCALIZATION_API bool HasFormByGender(const char* szGender, size_t uiLength, int iOccurrence = 0) const;
    CVLOCALIZATION_API bool HasFormByPluralityAndGender(
        int iPlurality, const char* szGender, size_t uiLength, int iOccurrence = 0) const;

    CVLOCALIZATION_API bool SetGender(const char* szGender, size_t uiLength);
    CVLOCALIZATION_API bool SetGender(size_t uiForm, const char* szGender, size_t uiLength);
    CVLOCALIZATION_API bool SetGender(Gender eGender);
    CVLOCALIZATION_API bool SetGender(size_t uiForm, Gender eGender);
    CVLOCALIZATION_API Gender GetGender(size_t uiForm = 1) const;
    CVLOCALIZATION_API bool SetPlurality(const char* szPlurality, size_t uiLength);
    CVLOCALIZATION_API bool SetPlurality(size_t uiPlurality);
    CVLOCALIZATION_API bool SetPlurality(size_t uiForm, size_t uiPlurality);
    CVLOCALIZATION_API size_t GetPlurality(size_t uiForm = 1) const;

    CVLOCALIZATION_API bool Compose(size_t uiForm = 1);
    CVLOCALIZATION_API bool Parse(size_t uiForm = 1);

    size_t FindForm(int iGender, const std::vector<std::string>& traits) const;
    size_t FindForm(size_t uiPlurality, int iGender, const std::vector<std::string>& traits) const;
    // Null when there is no such form.
    const SingleFormString* FormAt(size_t uiForm) const;

    CVLOCALIZATION_API static String Empty;

private:
    void SplitForms();
    size_t GetMaxPluralForms() const;

    SharedString m_kBaseString;
    SharedString m_kComposedNullTerminated;
    std::vector<ParameterArgument> m_arguments;
    std::vector<SingleFormString> m_forms;
    Language* m_pkLanguage;
};

}  // namespace Localization
