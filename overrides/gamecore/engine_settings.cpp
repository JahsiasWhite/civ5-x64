// What the engine takes from config.ini. Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "FILogFile.h"
#include "engine_settings.h"

// shlobj.h doesn't compile after the SDK's own windows.h settings.
#ifdef _WIN32
extern "C" __declspec(dllimport) BOOL WINAPI SHGetSpecialFolderPathW(HWND, LPWSTR, int, BOOL);
#else
static BOOL SHGetSpecialFolderPathW(HWND, LPWSTR, int, BOOL) { return FALSE; } // there is no Documents folder
#endif

// 00466480. The name is set in 0049ce50.
std::wstring GetUserFolder(bool create)
{
    wchar_t documents[MAX_PATH] = L"";
    if (!SHGetSpecialFolderPathW(nullptr, documents, 5 /* CSIDL_PERSONAL */, TRUE))
        return std::wstring();
    std::wstring folder(documents);
    if (!folder.empty() && folder.back() != L'\\')
        folder += L'\\';
    folder += L"My Games\\Sid Meier's Civilization 5\\";
    if (create)
        MakeFolders(folder);
    return folder;
}

// The start of 00496670
void OpenConfig(UserConfig& config) { config.Open((GetUserFolder(true) + L"config.ini").c_str()); }

// The end of 00496670
void ReadHeapSizes(UserConfig& config)
{
    unsigned int size;
    if (config.GetUInt("CONFIG", "Minimum Temp Heap Size", &size, "Mimimum size of the temporary heap, in megabytes", 32) && size <= 512)
        g_uiMinTempHeap = size << 20;
    if (config.GetUInt("CONFIG", "Maximum Temp Heap Size", &size, "Maximum size of the temporary heap, in megabytes", 68) && size <= 512)
        g_uiMaxTempHeap = size << 20;
    if (g_uiMaxTempHeap < g_uiMinTempHeap)
        g_uiMaxTempHeap = g_uiMinTempHeap;
}

// Part of 00496670
bool ReadLooseFilesFirst(UserConfig& config)
{
    bool on = false;
    config.GetBool("Debugging", "LooseFilesOverridePAK", &on, "Set to 1 to have loose files override PAK files if the loose file is newer", false);
    return on;
}

// Part of 00496670
bool ReadValidateDatabase(UserConfig& config)
{
    bool on = false;
    config.GetBool("Debugging", "ValidateGameDatabase", &on, "Validates the game database whenever it is changed.", false);
    return on;
}

// 004964f0, with the folder from 004776e0. The engine only does this if logging is on.
void OpenLog()
{
    if (!LOGFILEMGR.IsLoggingEnabled())
        return;
    SetLogFolder(GetUserFolder(true) + L"Logs\\");
    LOGFILEMGR.GetLog("APP.log", 4);
}

// Part of 00495330
void ReadLogging(UserConfig& config)
{
    int on = 0;
    if (config.GetInt("DEBUG", "LoggingEnabled", &on, "Enable the logging system", 0)) {
        if (on)
            LOGFILEMGR.EnableLogging();
        else
            LOGFILEMGR.DisableLogging();
    }
}
