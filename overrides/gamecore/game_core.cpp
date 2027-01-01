// Starting the gameplay DLL, read from the original.
#include "CvGameCoreDLLPCH.h"
#include "CvEnumSerialization.h"
#include "FIGameIniParser.h"
#include "FILogFile.h"
#include "game_core.h"
#include "not_ported.h"
#include "../include/Engine/LuaHost.h"

extern "C" ICvGameContext1* DllGetGameContext();

static GameCoreOwner g_owner;
const GameCoreOwner& GetGameCoreOwner() { return g_owner; }
void SetGameCoreOptions(const GameCoreOwner& owner) { g_owner = owner; }

std::string GuidText(const GUID& guid, bool punctuation)
{
    char text[40];
    sprintf_s(text, sizeof(text), punctuation ? "{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}"
                                              : "%08X%04X%04X%02X%02X%02X%02X%02X%02X%02X%02X",
        static_cast<unsigned int>(guid.Data1), guid.Data2, guid.Data3, guid.Data4[0], guid.Data4[1], guid.Data4[2],
        guid.Data4[3], guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]);
    return text;
}

// f_0047db00
template <class T> static bool ReadHex(const std::string& text, size_t& place, T& value)
{
    while (place < text.size() && strchr("{- ", text[place]))
        ++place;
    if (place >= text.size())
        return false;
    value = 0;
    for (size_t digits = sizeof(T) * 2; digits && place < text.size(); --digits, ++place) {
        const char c = text[place];
        const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0)
            return false;
        value = static_cast<T>((value << 4) + digit);
    }
    return true;
}
bool ParseGuid(const std::string& text, GUID& guid)
{
    size_t place = 0;
    bool good = ReadHex(text, place, guid.Data1) && ReadHex(text, place, guid.Data2) && ReadHex(text, place, guid.Data3);
    for (int i = 0; i < 8 && good; ++i)
        good = ReadHex(text, place, guid.Data4[i]);
    return good;
}

// 00495850
std::string GetVersionText()
{
    return (g_owner.m_sVersion.empty() ? "UNKNOWN_VERSION" : g_owner.m_sVersion) + " FINAL_RELEASE";
}

static int ReadSetting(UserConfig& config, const char* section, const char* key, const char* comment)
{
    int value = 0;
    return config.GetInt(section, key, &value, comment, 0) ? value : 0;
}

// 007afda0. EnableOutOfSyncDebugging also switches on something of the engine's own (00489430), which isn't ported.
static void ApplySettings(ICvGameContext1* context, ICvPreGame1* pregame, UserConfig& config)
{
    pregame->setVersionString(GetVersionText());
    FILogFile* log = LOGFILEMGR.GetLog("net_message_debug.log", 0);
    const char* version = context->GetDLLVersion();
    log->DebugMsg("Civilization 5: App Version: %s, GameCore: %s, version %s", pregame->versionString().c_str(),
        GuidText(context->GetDLLGUID(), true).c_str(), version ? version : "");

    if (ReadSetting(config, "DEBUG", "MessageLog", "Enable message logging")) {
        context->SetLogging(true);
        SetNetMessageLog(true);
    }
    if (const int flags = ReadSetting(config, "DEBUG", "RandLog", 
            "Rand event logging bitfield.  bit 0 = on/off, bit 1 = log callstacks, bit 2 = log pregame calls, bit 3 = log asynchronous RNGs"))
        context->SetRandLogging(flags);
    if (ReadSetting(config, "DEBUG", "AILog", "Enable AI logging"))
        context->SetAILogging(true);
    if (ReadSetting(config, "DEBUG", "AIPerfLog", "Enable AI performance logging"))
        context->SetAIPerfLogging(true);
    if (ReadSetting(config, "DEBUG", "BuilderAILog", "Enable Builder AI logging"))
        context->SetBuilderAILogging(true);
    if (ReadSetting(config, "DEBUG", "TutorialLog", "Enable Tutorial logging"))
        context->SetTutorialLogging(true);
    if (ReadSetting(config, "DEBUG", "TutorialDebug", "Enable Tutorial debug window"))
        context->SetTutorialDebugging(true);
    if (ReadSetting(config, "DEBUG", "PlayerAndCityAILogSplit", "Split AI Logging into separate files for each Player & City"))
        context->SetPlayerAndCityAILogSplit(true);
    if (ReadSetting(config, "DEBUG", "PostTurnAutosaves", 
            "Saves the game after the human player presses 'next turn' but before the game logic advances"))
        context->SetPostTurnAutosaves(true);

    context->SetAllowRClickMovementWhileScrolling(
        ReadSetting(config, "GAME", "AllowRClickMovementWhileScrolling",
        "Allows the player to give right click movement movement orders while the camera is scrolling") != 0);
    context->SetOutOfSyncDebuggingEnabled(ReadSetting(config, "DEBUG", "EnableOutOfSyncDebugging",
        "Enables stack-trace collection on random number generators and FAutoVariables. Slightly slower and uses more memory") != 0);
}

// config.ini, as the DLL reads it
class ConfigParser : public FIGameIniParser {
public:
    explicit ConfigParser(UserConfig& config) : m_kConfig(config) {}

    bool GetKeyValue(LPCTSTR section, LPCTSTR key, FString* value, LPCTSTR comment, const char* fallback) override
    {
        std::string text;
        const bool found = m_kConfig.GetString(section, key, &text, comment, fallback);
        *value = text.c_str();
        return found;
    }
    bool GetKeyValue(LPCTSTR section, LPCTSTR key, int* value, LPCTSTR comment, int fallback) override
    {
        return m_kConfig.GetInt(section, key, value, comment, fallback);
    }
    bool GetKeyValue(LPCTSTR section, LPCTSTR key, uint* value, LPCTSTR comment, uint fallback) override
    {
        return m_kConfig.GetUInt(section, key, value, comment, fallback);
    }
    bool GetKeyValue(LPCTSTR section, LPCTSTR key, float* value, LPCTSTR comment, float fallback) override
    {
        return m_kConfig.GetFloat(section, key, value, comment, fallback);
    }
    bool Write() override { return m_kConfig.Save(); }
    bool WriteIfDirty() override { NotPorted("WriteIfDirty"); }
    void EnableAutoWriting(bool on) override { m_kConfig.SetAutoSave(on); }
    bool IsDirty() const override { NotPorted("IsDirty"); }
    bool WarnCorrupted() const override { NotPorted("WarnCorrupted"); }
    void ClearCorruptedWarning() override { NotPorted("ClearCorruptedWarning"); }
    FileErr GetLastFileErr() override { NotPorted("GetLastFileErr"); }
    bool IsInitialized() override { NotPorted("IsInitialized"); }

private:
    UserConfig& m_kConfig;
};

static int RegisterGameData(lua_State* L)
{
    ICvScriptSystemUtility1* scripts = DllGetGameContext()->GetScriptSystemUtility();
    scripts->RegisterScriptLibraries(L);
    return 0;
}

// The DLL is built in, so finding it is left out.
ICvGameContext1* StartGameCore(const GameCoreOwner& owner, UserConfig& config)
{
    g_owner = owner;
    ICvGameContext1* context = DllGetGameContext();
    if (!context)
        return nullptr;

    ICvEngineUtility4* utility = CreateEngineUtility();
    context->SetDLLIFace(utility);
    context->SetGameDatabase(owner.m_pGameDatabase);
    int threading = 1;
    config.GetInt("CONFIG", "EnableGameCoreThreading", &threading, "Enables the game core to run in a separate thread", 1);
    int jobs = 0;
    config.GetInt("CONFIG", "GameCoreThreadingUsesJobManager", &jobs,
        "Set the game core thread to use the Job Manager, or its own dedicated thread", 0);
    SetGameCoreThreading(threading != 0, jobs != 0);

    context->Init();
    ICvPreGame1* pregame = context->GetPreGame();
    ApplySettings(context, pregame, config);
    if (ICvGameContext2* context2 = context->QueryInterface<ICvGameContext2>())
        context2->SetEngineUserInterface(CreateEngineInterface());
    if (owner.m_pLua)
        owner.m_pLua->SetGameCore(RegisterGameData);

    pregame->resetSlots();
    pregame->resetGame();
    pregame->resetPlayers();
    ConfigParser options(config);
    pregame->loadFromIni(options); // the random seeds too
    delete pregame;
    return context;
}
