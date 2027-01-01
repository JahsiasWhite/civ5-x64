// The game's window on Windows, and the loop that runs the game.
#pragma once
#include "Engine/LuaHost.h"
#include <windows.h>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace Engine { class App; }

// What the first screen can show, smallest first
std::vector<Engine::ScreenMode> GetScreenModes();

class Window {
public:
    explicit Window(Engine::App& app) : m_app(app) {}
    ~Window() { RestoreKeySettings(); }
    bool Create(HINSTANCE instance, const char* title, int width, int height, HICON icon, bool visible);
    // Gives the inside of the window its size, puts it in the middle of the screen and shows it.
    void ApplySize();
    // Keeps the mouse inside.
    void SetKeepsMouse(bool keeps);
    void CaptureMouse(bool capture);
    // Shows the picture in the file, or none if it can't be read.
    void SetCursorFile(const std::string& file);
    // Turns Sticky Keys and Mouse Keys off while the game is in front, from now until the window object goes away.
    void HoldKeySettings();
    // Runs the game until it is over, and draws after each step. Drawing that fails ends it.
    int Run(const std::function<bool()>& draw);

    HWND GetHandle() const { return m_window; }
    // Inside the frame
    SIZE GetSize() const;

private:
    static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wide, LPARAM extra);
    static LRESULT CALLBACK Keyboard(int code, WPARAM wide, LPARAM extra);
    bool HandleMessage(HWND window, UINT message, WPARAM wide, LPARAM extra);
    void ClipMouse() const;
    void TurnOffKeySettings();
    void RestoreKeySettings();

    Engine::App& m_app;
    HWND m_window = nullptr;
    HINSTANCE m_instance = nullptr;
    HHOOK m_hook = nullptr;
    int m_width = 0, m_height = 0;
    bool m_keepsMouse = false, m_closed = false;
    bool m_active = false, m_holdsKeySettings = false, m_keySettingsOff = false;
    std::map<std::string, HCURSOR> m_cursors;
    MOUSEKEYS m_mouseKeys = {};   // the player's; no size if they can't be read
    STICKYKEYS m_stickyKeys = {};
};
