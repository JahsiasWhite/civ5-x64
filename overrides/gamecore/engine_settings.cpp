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

// f_004949a0. What it chooses isn't kept, as the player's files are only read.
void ReadLanguages(UserConfig& config, const std::string& steam, std::string* text, std::string* spoken)
{
    static const struct { const char *steam, *type; } languages[] = {
        {"english", "en_US"}, {"french", "fr_FR"}, {"german", "de_DE"}, {"spanish", "es_ES"}, {"italian", "it_IT"},
        {"russian", "ru_RU"}, {"japanese", "ja_JP"}, {"polish", "pl_PL"}, {"koreana", "ko_KR"}, {"tchinese", "zh_Hant_HK"},
    };
    std::string last;
    config.GetString("User Settings", "SteamLanguage", &last, "The currently selected steam language", "english");
    if (steam != last && _stricmp(last.c_str(), "useconfig") != 0) {
        *text = "en_US";
        for (const auto& language : languages) {
            if (steam == language.steam)
                *text = language.type;
        }
        const bool silent = *text == "ja_JP" || *text == "ko_KR" || *text == "zh_Hant_HK";
        *spoken = silent ? "en_US" : *text;
        return;
    }
    config.GetString("User Settings", "Language", text, "The currently selected language.", "en_US");
    config.GetString("User Settings", "AudioLanguage", spoken, "The currently selected spoken language.", "en_US");
}

// f_00493590
bool ReadNoFallbackLanguage(UserConfig& config)
{
    bool on = false;
    config.GetBool("User Settings", "DisableFallbackLanguageSupport", &on,
        "Set to 1 to disable Fall-back Language Support in the Localization System.", false);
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
