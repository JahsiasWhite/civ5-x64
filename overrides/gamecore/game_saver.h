// Saved games (.Civ5Save) as the engine writes and reads them.
#pragma once
#include <string>

namespace Saves {
// 0079ad20
void Save(const std::wstring& path);
// 00799bd0. If the save has a running game, it is ready for EnterGameView.
void Load(const std::wstring& path);

// From the DLL
void QuickSave();
void QuickLoad();
void AutoSave(bool initial, bool post);
void OpenSaveMenu();
void OpenLoadMenu();
}
