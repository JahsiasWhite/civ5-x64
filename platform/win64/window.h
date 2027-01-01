// The game's window on Windows, and the loop that runs the game.
#pragma once
#include "Engine/LuaHost.h"
#include <windows.h>
#include <functional>
#include <vector>

namespace Engine { class App; }

// What the first screen can show, smallest first
std::vector<Engine::ScreenMode> GetScreenModes();

class Window {
public:
    explicit Window(Engine::App& app) : m_app(app) {}
    bool Create(HINSTANCE instance, const char* title, int width, int height, HICON icon, bool visible);
    // Gives the inside of the window its size, puts it in the middle of the screen and shows it.
    void ApplySize();
    // Keeps the mouse inside.
    void SetKeepsMouse(bool keeps);
    void CaptureMouse(bool capture);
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

    Engine::App& m_app;
    HWND m_window = nullptr;
    HINSTANCE m_instance = nullptr;
    HHOOK m_hook = nullptr;
    int m_width = 0, m_height = 0;
    bool m_keepsMouse = false, m_closed = false;
};
