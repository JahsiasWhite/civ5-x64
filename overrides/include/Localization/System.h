// The localization library's setup, language and log functions.
#pragma once
#include "Localization/Language.h"
#include "Localization/StringDictionary.h"

namespace Localization {

class ILocalizationLogger;

CVLOCALIZATION_API bool Initialize(const wchar_t* wszIcuDatFile, Database::Connection& kDatabase, const char* szLanguagesTable, const char* szLanguage, bool bDisableFallback);
CVLOCALIZATION_API bool Shutdown();
CVLOCALIZATION_API bool InitializeDictionary(Database::Connection& kDatabase, const char* szLanguagesTable, const char* szLanguage, bool bDisableFallback);
CVLOCALIZATION_API bool ShutdownDictionary();
CVLOCALIZATION_API bool SetCurrentLanguage(const char* szType);

CVLOCALIZATION_API void SetLogger(ILocalizationLogger* pkLogger);
CVLOCALIZATION_API ILocalizationLogger* GetLogger();
CVLOCALIZATION_API void LogMessage(const char* szMessage);
CVLOCALIZATION_API void LogWarning(const char* szMessage);
CVLOCALIZATION_API void LogError(const char* szMessage);
// LogError with printf's formatting.
void LogErrorF(const char* szFormat, ...);
// Logs what an ICU status code means.
void LogStatus(int iStatus);

}  // namespace Localization
