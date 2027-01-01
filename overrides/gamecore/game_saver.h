// Saved games (.Civ5Save) as the engine writes and reads them.
#pragma once
#include <string>

namespace Saves {
// 0079ad20
void Save(const std::wstring& path);
// 00799bd0. If the save has a running game, it is ready for EnterGameView.
void Load(const std::wstring& path);

// The save menu: to the player's folder, under this name
void SaveNamed(const std::wstring& name);
// Copies the newest automatic save there. Nothing is replaced.
void CopyLastAutoSave(const std::wstring& name);
// For a program with the interface. False for what isn't ported: a network game, or one that needs other packages or mods switched on.
bool CanLoad(const std::wstring& path);
// Leaves the running game for a saved one. False if there is no game in the file.
bool LoadOver(const std::wstring& path);

// From the DLL
void QuickSave();
void QuickLoad();
void AutoSave(bool initial, bool post);
// 006d1570: how the game went, for the hall of fame's replays
bool SaveReplay();
void OpenSaveMenu();
void OpenLoadMenu();
}
