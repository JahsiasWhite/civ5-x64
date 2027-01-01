// The parts of the engine's start that use config.ini, in the order it runs them.
#pragma once
#include <string>
#include "engine_catalog.h"
#include "engine_config.h"

extern unsigned int g_uiMinTempHeap;
extern unsigned int g_uiMaxTempHeap;

// The player's own folder, with a backslash at the end; empty if there is none.
std::wstring GetUserFolder(bool create);
void MakeFolders(const std::wstring& file);
void SetLogFolder(const std::wstring& folder);

void OpenConfig(UserConfig& config);
void ReadHeapSizes(UserConfig& config);
bool ReadLooseFilesFirst(UserConfig& config);
bool ReadValidateDatabase(UserConfig& config);
// Steam's language is its own name for it, such as "german".
void ReadLanguages(UserConfig& config, const std::string& steam, std::string* text, std::string* spoken);
bool ReadNoFallbackLanguage(UserConfig& config);
void OpenLog();
void ReadLogging(UserConfig& config);
