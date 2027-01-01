// Checks the reading and writing of config.ini. Takes a folder to write to, and optionally a real file to load and save again.
#include "CvGameCoreDLLPCH.h"
#include "FIFile.h"
#include "FILogFile.h"
#include "FTempHeap.h"
#include "engine_settings.h"
#include <cstdio>

static bool g_passed = true;
static void Check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        g_passed = false;
    }
}

static std::wstring g_path;

static void WriteText(const std::string& text)
{
    FIFile* file = FFILESYSTEM.Create(g_path.c_str(), FIFile::modeWrite);
    file->Write(text.data(), static_cast<uint>(text.size()));
    delete file;
}
static std::string ReadText(const wchar_t* name)
{
    byte* data = nullptr;
    size_t size = 0;
    std::string text;
    if (FFILESYSTEM.ReadAll(name, &data, &size) == FILE_OK && data)
        text.assign(reinterpret_cast<char*>(data), size);
    delete[] data;
    return text;
}
static int GetInt(UserConfig& config, const char* section, const char* key)
{
    int value = 0;
    config.GetInt(section, key, &value, nullptr, -1);
    return value;
}

static void CheckReading()
{
    WriteText("ignored = 1\n; top\r\n[ONE]\r\n\r\n  ; about size  \r\n  Size  =  12 MB\r\nsize = 5\r\n= 3\r\nnothing\r\n"
              "Speed=1.75\r\nName = a = b ; c\r\nOn = 2\r\n[[TWO]]\r\nSize = -3\nLast = 9");
    UserConfig config;
    Check(config.Open(g_path.c_str()), "opens a file");
    Check(GetInt(config, "one", "SIZE") == 12, "names match in any case, and the first one counts");
    Check(GetInt(config, "TWO", "Size") == -3 && GetInt(config, "TWO", "Last") == 9, "a second section");
    float speed = 0;
    Check(config.GetFloat("ONE", "Speed", &speed, nullptr, 0) && speed == 1.75f, "GetFloat");
    std::string name;
    Check(config.GetString("ONE", "Name", &name, nullptr, "") && name == "a = b ; c", "GetString");
    bool on = false;
    Check(config.GetBool("ONE", "On", &on, nullptr, false) && on, "GetBool");
    Check(!config.GetBool("ONE", "Off", &on, nullptr, false) && !on, "GetBool without a setting");

    Check(config.Save() && ReadText(g_path.c_str()) ==
        "; top\r\n\r\n[ONE]\r\n\r\n; about size\r\nSize = 12 MB\r\n\r\nsize = 5\r\n\r\nSpeed = 1.75\r\n\r\nName = a = b ; c\r\n\r\n"
        "On = 2\r\n\r\nOff = 0\r\n\r\n[TWO]\r\n\r\nSize = -3\r\n\r\nLast = 9\r\n\r\n", "saves as the original does");
}

static void CheckNewFile()
{
    FFILESYSTEM.Delete(g_path.c_str());
    UserConfig config;
    Check(!config.Open(g_path.c_str()), "a missing file");
    int number = 0;
    Check(!config.GetInt("A", "Number", &number, "a comment", 7) && number == 7, "a missing setting gets its default");
    Check(!FFILESYSTEM.Exist(g_path.c_str()), "nothing is saved without being asked");
    config.SetAutoSave(true);
    float decimal = 0;
    config.GetFloat("A", "Decimal", &decimal, nullptr, 0.5f);
    Check(ReadText(g_path.c_str()) == "[A]\r\n\r\n; a comment\r\nNumber = 7\r\n\r\nDecimal = 0.500000\r\n\r\n", "defaults are saved");
}

static void CheckEncodings()
{
    std::string wide = "\xff\xfe";
    for (char c : std::string("[A]\r\nX = 4\r\n")) {
        wide += c;
        wide += '\0';
    }
    WriteText(wide);
    UserConfig config;
    config.Open(g_path.c_str());
    Check(GetInt(config, "A", "X") == 4, "a UTF-16 file");

    std::string line = "Hidden = 31 ~";
    uint seed = static_cast<uint>(line.size()) + 1234;
    for (char& c : line) {
        seed = (seed * 214013 + 2531011) % 0xffffcfefu;
        const int moved = c + static_cast<int>(static_cast<unsigned long long>(seed) * 95 / 0xffffcfefu);
        c = static_cast<char>(moved > '~' ? moved - 95 : moved);
    }
    WriteText("[A]\r\n" + line + "\x7f\r\n");
    config.Open(g_path.c_str());
    std::string hidden;
    Check(config.GetString("A", "Hidden", &hidden, nullptr, "") && hidden == "31 ~", "a scrambled line");
}

static void ReadSizes(const char* smallest, const char* largest)
{
    WriteText(std::string("[CONFIG]\r\nMinimum Temp Heap Size = ") + smallest + "\r\nMaximum Temp Heap Size = " + largest + "\r\n");
    UserConfig config;
    config.Open(g_path.c_str());
    ReadHeapSizes(config);
}

static void CheckSettings()
{
    const uint mb = 1 << 20;
    Check(g_uiMinTempHeap == 32 * mb && g_uiMaxTempHeap == 68 * mb, "the heap's default sizes");
    ReadSizes("513", "9999");
    Check(g_uiMinTempHeap == 32 * mb && g_uiMaxTempHeap == 68 * mb, "sizes over 512 MB don't count");
    ReadSizes("50", "40");
    Check(g_uiMinTempHeap == 50 * mb && g_uiMaxTempHeap == 50 * mb, "the largest is at least the smallest");
    ReadSizes("1", "2");
    Check(GetTempHeap()->GetCapacity() == 2 * mb, "the heap has the size from the file");

    Check(LOGFILEMGR.IsLoggingEnabled(), "logging is on at the start");
    for (const char* on : {"0", "1", "0"}) {
        WriteText(std::string("[DEBUG]\r\nLoggingEnabled = ") + on + "\r\n");
        UserConfig config;
        config.Open(g_path.c_str());
        ReadLogging(config);
        Check(LOGFILEMGR.IsLoggingEnabled() == (*on == '1'), "logging follows the file");
    }

#ifdef _WIN32
    const std::wstring folder = GetUserFolder(false), end = L"\\My Games\\Sid Meier's Civilization 5\\";
    Check(folder.size() > end.size() && folder.compare(folder.size() - end.size(), end.size(), end) == 0, "the player's folder");
#endif
}

static void CheckLanguage(const char* settings, const char* steam, const char* text, const char* spoken)
{
    WriteText(std::string("[User Settings]\r\n") + settings);
    UserConfig config;
    config.Open(g_path.c_str());
    std::string foundText, foundSpoken;
    ReadLanguages(config, steam, &foundText, &foundSpoken);
    if (foundText != text || foundSpoken != spoken)
        std::printf("%s: %s, %s\n", steam, foundText.c_str(), foundSpoken.c_str());
    Check(foundText == text && foundSpoken == spoken, "the languages");
}
static void CheckLanguages()
{
    CheckLanguage("", "english", "en_US", "en_US");
    CheckLanguage("Language = de_DE\r\nAudioLanguage = fr_FR\r\n", "english", "de_DE", "fr_FR");
    CheckLanguage("SteamLanguage = german\r\nLanguage = de_DE\r\nAudioLanguage = de_DE\r\n", "english", "en_US", "en_US");
    CheckLanguage("SteamLanguage = UseConfig\r\nLanguage = it_IT\r\n", "german", "it_IT", "en_US");
    CheckLanguage("", "german", "de_DE", "de_DE");
    CheckLanguage("", "japanese", "ja_JP", "en_US");
    CheckLanguage("", "tchinese", "zh_Hant_HK", "en_US");
    CheckLanguage("Language = de_DE\r\n", "thai", "en_US", "en_US");
    for (const char* on : {"0", "1"}) {
        WriteText(std::string("[User Settings]\r\nDisableFallbackLanguageSupport = ") + on + "\r\n");
        UserConfig config;
        config.Open(g_path.c_str());
        Check(ReadNoFallbackLanguage(config) == (*on == '1'), "whether English is the second choice");
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
        return 2;
    const std::string folder = argv[1];
    g_path = std::wstring(folder.begin(), folder.end()) + L"/config.ini";
    CheckReading();
    CheckNewFile();
    CheckEncodings();
    CheckSettings();
    CheckLanguages();
    if (argc > 2) {
        const std::string real = argv[2];
        const std::string text = ReadText(std::wstring(real.begin(), real.end()).c_str());
        WriteText(text);
        UserConfig config;
        Check(config.Open(g_path.c_str()) && config.Save() && !text.empty() && ReadText(g_path.c_str()) == text, "a real file stays the same");
    }
    FFILESYSTEM.Delete(g_path.c_str());
    if (g_passed)
        std::printf("All checks passed\n");
    return g_passed ? 0 : 1;
}
