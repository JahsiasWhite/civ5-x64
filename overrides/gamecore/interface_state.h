// What only the interface's scripts ask of the interface object
#pragma once
#include <map>
#include <string>

// Values that the original only keeps for scripts; a new game forgets them.
struct ScreenValues {
    int modeItem1 = -1, modeItem2 = -1; // +1cc, +1d0
    int repeatPlayer = -1;              // +248
    bool viewingCity = false;           // +220: the city's screen only shows
    bool leaderScreenUp = false;        // +27c
    IDInfo placeUnit;                   // +9c
};
extern ScreenValues g_screenValues;

bool CanSelectionListWork();                // 00669200
void SetInterfaceModeValue(int value);      // 00665230
const char* GetTempString();                // 00665e30
bool SelectCityAtPlot(ICvPlot1* plot);      // 00666c80
void SendPathfinderUpdate();                // 0066b0f0
void EqualizeDeal(bool keepMine, bool keepTheirs); // 00667f10
void PopupProcessed(int type);              // f_00672a20
bool IsNoSelectionListCycle();              // 00664e90
bool IsPopupTypeOpen(int type);             // f_0066a810; -1 asks for any
int RegisterPopupType(const char* name, bool alwaysShown); // 006703c0: its type, or -1 without a name
const std::map<unsigned int, std::string>& GetPopupNames(); // by type; a new game forgets the scripts' own
void SendDealFinalized(PlayerTypes from, PlayerTypes to, bool accepted); // f_00668160
