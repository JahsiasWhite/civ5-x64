// The game on Windows. It also prints which screen is open, as text isn't drawn yet.
// usage: civ5 [<game folder> <databases folder>] [-Nexus]
#include "renderer.h"
#include "window.h"
#include "Engine/App.h"
#include <cstdio>
#include <cstring>
#include <shlobj.h>

static void Print(const char* text)
{
    std::printf("%s\n", text);
    std::fflush(stdout);
}

static int Fail(const char* text)
{
    Print(text);
    return 1;
}

// A setting of the player's, as in 004b50d0 and 004b61a0; nothing is written.
static std::wstring GetSettingsFolder()
{
    wchar_t path[MAX_PATH];
    if (!SHGetSpecialFolderPathW(nullptr, path, CSIDL_PERSONAL, FALSE))
        return L"";
    return std::wstring(path) + L"\\My Games\\Sid Meier's Civilization 5\\";
}
static int ReadSetting(const wchar_t* file, const wchar_t* section, const wchar_t* key, int fallback)
{
    const std::wstring folder = GetSettingsFolder();
    return folder.empty() ? fallback : (int)GetPrivateProfileIntW(section, key, fallback, (folder + file).c_str());
}

int main(int argc, char** argv)
{
    // f_004a1050: only one runs at a time, and the original counts.
    if (std::strcmp(argv[argc - 1], "-Nexus") == 0) {
        --argc;
    } else {
        CreateMutexA(nullptr, FALSE, "Local\\Civ5App");
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            Print("The game is already running.");
            return 0;
        }
        ShowCursor(FALSE);
    }
    if (argc != 1 && argc != 3)
        return Fail("usage: civ5 [<game folder> <databases folder>] [-Nexus]");
    const std::string game = argc == 3 ? argv[1] : CIV5_GAME, databases = argc == 3 ? argv[2] : CIV5_DATABASES;
    if (GetFileAttributesA((databases + "/Localization-Merged.db").c_str()) == INVALID_FILE_ATTRIBUTES)
        return Fail("The databases aren't there. Run build_databases or ctest first.");

    // f_00492960
    const wchar_t* const graphics = L"GraphicsSettingsDX11.ini";
    const int width = ReadSetting(graphics, L"UserSettings", L"WindowResX", GetSystemMetrics(SM_CXSCREEN));
    const int height = ReadSetting(graphics, L"UserSettings", L"WindowResY", GetSystemMetrics(SM_CYSCREEN));
    const HMODULE original = LoadLibraryExA((game + "/CivilizationV_DX11.exe").c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    const HICON icon = original ? (HICON)LoadImageA(original, MAKEINTRESOURCEA(0x66), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE) : nullptr;

    Engine::App app(g_gameCoreStart);
    Window window(app);
    if (!window.Create(GetModuleHandleA(nullptr), "Sid Meier's Civilization V (DX11)", width, height, icon, true))
        return Fail("FAILED: make the window");
    window.HoldKeySettings();
    window.ApplySize();
    const SIZE size = window.GetSize();
    app.autoSmallInterface = ReadSetting(L"UserSettings.ini", L"InterfaceSettings", L"AutoUIAssets", 1) != 0;
    app.smallInterface = ReadSetting(L"UserSettings.ini", L"InterfaceSettings", L"SmallUIAssets", 0) != 0;
    Engine::GetScreenState().desktopWidth = GetSystemMetrics(SM_CXSCREEN);
    Engine::GetScreenState().desktopHeight = GetSystemMetrics(SM_CYSCREEN);
    Engine::GetScreenState().modes = GetScreenModes();
    char settings[3 * MAX_PATH];
    WideCharToMultiByte(CP_UTF8, 0, GetSettingsFolder().c_str(), -1, settings, sizeof(settings), nullptr, nullptr);
    app.settings = settings;
    // f_00493630
    Renderer renderer;
    if (!renderer.Open(window.GetHandle(), size.cx, size.cy, ReadSetting(graphics, L"UserSettings", L"MSAASamples", 0),
            ReadSetting(graphics, L"UserSettings", L"WaitForVSync", 0) != 0, original, Print))
        return Fail("FAILED: start DirectX 11");
    Engine::GetScreenState().card = renderer.GetCard(original);
    app.textureHandler = [&renderer](unsigned int record, const Engine::TextureFile& file) { renderer.AddTexture(record, file); };
    app.cursorHandler = [&window](const std::string& file) { window.SetCursorFile(file); };
    if (!app.Open(game, databases, size.cx, size.cy, Print))
        return Fail("FAILED: open the main menu");
    ShowCursor(TRUE); // 004d3cc0
    app.GetInterface()->captureHandler = [&window](bool capture) { window.CaptureMouse(capture); };
    Engine::GetScreenState().bindMouse = [&window](bool on) { window.SetKeepsMouse(on); };
    Engine::GetScreenState().postKey = [&window](int key) { PostMessageA(window.GetHandle(), WM_KEYDOWN, key, 0); };
    window.SetKeepsMouse(ReadSetting(L"UserSettings.ini", L"GameSettings", L"BindMouse", 0) == 2);
    app.screenHandler = [](const std::string& name) { Print(("Screen: " + name).c_str()); };
    return window.Run([&] {
        renderer.Draw(app.Draw());
        if (renderer.Present())
            return true;
        Print("The graphics hardware stopped working.");
        return false;
    });
}
