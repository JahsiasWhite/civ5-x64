// What only the interface's scripts ask of the interface object
#pragma once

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
void PopupProcessed(int type);              // 00672a20
