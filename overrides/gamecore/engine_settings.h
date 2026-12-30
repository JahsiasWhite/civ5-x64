// The parts of the engine's start that use config.ini, in the order it runs them.
#pragma once
#include <string>
#include "engine_config.h"

extern unsigned int g_uiMinTempHeap;
extern unsigned int g_uiMaxTempHeap;

// The player's own folder, with a backslash at the end; empty if there is none.
std::wstring GetUserFolder(bool create);
void MakeFolders(const std::wstring& file);
std::wstring WindowsPath(const wchar_t* path);
std::wstring Wide(const char* text);
std::string Narrow(const wchar_t* text);
void SetLogFolder(const std::wstring& folder);

void OpenConfig(UserConfig& config);
void ReadHeapSizes(UserConfig& config);
bool ReadLooseFilesFirst(UserConfig& config);
void OpenLog();
void ReadLogging(UserConfig& config);
