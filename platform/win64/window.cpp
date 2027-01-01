#include "window.h"
#include <dxgi.h>
#include <algorithm>
#include <tuple>
#include "Engine/App.h"

static Window* s_window;

// f_0046a1c0, in a frame
bool Window::Create(HINSTANCE instance, const char* title, int width, int height, HICON icon, bool visible)
{
    s_window = this;
    m_instance = instance;
    m_width = width;
    m_height = height;
    WNDCLASSEXW kind = {};
    kind.cbSize = sizeof(kind);
    kind.style = CS_DBLCLKS | CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    kind.lpfnWndProc = Procedure;
    kind.hInstance = instance;
    kind.hIcon = icon;
    kind.hCursor = LoadCursorA(nullptr, (LPCSTR)IDC_ARROW);
    kind.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    kind.lpszClassName = L"WinClass_FXS";
    kind.hIconSm = icon;
    if (!RegisterClassExW(&kind))
        return false;
    const DWORD style = WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN | (visible ? WS_VISIBLE : 0);
    m_window = CreateWindowExA(WS_EX_APPWINDOW, "WinClass_FXS", title, style, (GetSystemMetrics(SM_CXSCREEN) - width) / 2,
        (GetSystemMetrics(SM_CYSCREEN) - height) / 2, width, height, nullptr, nullptr, instance, nullptr);
    return m_window != nullptr;
}

SIZE Window::GetSize() const
{
    RECT inside = {};
    GetClientRect(m_window, &inside);
    return SIZE{inside.right - inside.left, inside.bottom - inside.top};
}

// The part of 00681580 for a window in a frame
void Window::ApplySize()
{
    const int fullWidth = GetSystemMetrics(SM_CXSCREEN), fullHeight = GetSystemMetrics(SM_CYSCREEN);
    if (m_width > fullWidth || m_height > fullHeight) {
        m_width = fullWidth;
        m_height = fullHeight;
    }
    int width = m_width, height = m_height;
    // In a higher one, the frame is part of the size.
    if (height <= 768) {
        RECT outside = {0, 0, width, height};
        AdjustWindowRect(&outside, WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, FALSE);
        width = outside.right - outside.left;
        height = outside.bottom - outside.top;
    }
    SetWindowPos(m_window, HWND_NOTOPMOST, 0, 0, width, height, 0);
    SetWindowPos(m_window, nullptr, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    RECT desktop;
    GetClientRect(GetDesktopWindow(), &desktop);
    SetWindowPos(m_window, HWND_NOTOPMOST, (desktop.right - width) / 2, (desktop.bottom - height) / 2, width, height, SWP_SHOWWINDOW);
    SetActiveWindow(m_window);
}

// f_00492d20
void Window::ClipMouse() const
{
    WINDOWINFO info;
    info.cbSize = sizeof(info);
    GetWindowInfo(m_window, &info);
    ClipCursor(&info.rcClient);
}

// f_00494d50
void Window::SetKeepsMouse(bool keeps)
{
    if (m_keepsMouse == keeps)
        return;
    m_keepsMouse = keeps;
    if (keeps)
        ClipMouse();
    else
        ClipCursor(nullptr);
}

void Window::CaptureMouse(bool capture)
{
    if (capture)
        SetCapture(m_window);
    else
        ReleaseCapture();
}

// f_0067cca0, f_00686250. The original reads them all at its start.
void Window::SetCursorFile(const std::string& file)
{
    const auto added = m_cursors.emplace(file, nullptr);
    if (added.second && !file.empty())
        added.first->second = LoadCursorFromFileA(file.c_str());
    const HCURSOR cursor = added.first->second;
    SetClassLongPtrW(m_window, GCLP_HCURSOR, (LONG_PTR)cursor);
    DefWindowProcW(m_window, WM_SETCURSOR, (WPARAM)m_window, MAKELPARAM(WM_MOUSEMOVE, HTCLIENT));
    SetCursor(cursor);
}

void Window::HoldKeySettings()
{
    m_holdsKeySettings = true;
    TurnOffKeySettings();
}

// f_00465d30. The original also reads them when they are already off, and so forgets the player's.
void Window::TurnOffKeySettings()
{
    if (!m_holdsKeySettings || m_keySettingsOff)
        return;
    m_keySettingsOff = true;
    m_mouseKeys = {sizeof(m_mouseKeys)};
    MOUSEKEYS mouseKeys = {sizeof(mouseKeys)};
    if (SystemParametersInfoA(SPI_GETMOUSEKEYS, sizeof(m_mouseKeys), &m_mouseKeys, 0))
        SystemParametersInfoA(SPI_SETMOUSEKEYS, sizeof(mouseKeys), &mouseKeys, SPIF_SENDCHANGE);
    else
        m_mouseKeys.cbSize = 0;
    m_stickyKeys = {sizeof(m_stickyKeys)};
    STICKYKEYS stickyKeys = {sizeof(stickyKeys)};
    if (SystemParametersInfoA(SPI_GETSTICKYKEYS, sizeof(m_stickyKeys), &m_stickyKeys, 0))
        SystemParametersInfoA(SPI_SETSTICKYKEYS, sizeof(stickyKeys), &stickyKeys, SPIF_SENDCHANGE);
    else
        m_stickyKeys.cbSize = 0;
}

// f_00465de0
void Window::RestoreKeySettings()
{
    if (!m_keySettingsOff)
        return;
    m_keySettingsOff = false;
    if (m_mouseKeys.cbSize)
        SystemParametersInfoA(SPI_SETMOUSEKEYS, sizeof(m_mouseKeys), &m_mouseKeys, SPIF_SENDCHANGE);
    if (m_stickyKeys.cbSize)
        SystemParametersInfoA(SPI_SETSTICKYKEYS, sizeof(m_stickyKeys), &m_stickyKeys, SPIF_SENDCHANGE);
}

// 0046a4d0: keeps Alt+Enter from Windows
LRESULT CALLBACK Window::Keyboard(int code, WPARAM wide, LPARAM extra)
{
    if (code >= 0 && wide == WM_SYSKEYDOWN && ((const KBDLLHOOKSTRUCT*)extra)->vkCode == VK_RETURN)
        return 1;
    return CallNextHookEx(nullptr, code, wide, extra);
}

// f_0046a480
LRESULT CALLBACK Window::Procedure(HWND window, UINT message, WPARAM wide, LPARAM extra)
{
    if (s_window->HandleMessage(window, message, wide, extra) || message == WM_DISPLAYCHANGE)
        return 0;
    return DefWindowProcW(window, message, wide, extra);
}

// f_0046a480 and the window's part of f_0049c160
bool Window::HandleMessage(HWND window, UINT message, WPARAM wide, LPARAM extra)
{
    switch (message) {
    case WM_ACTIVATE:
        // The original adds another hook each time without taking the last one away.
        if (m_hook)
            UnhookWindowsHookEx(m_hook);
        m_hook = LOWORD(wide) != WA_INACTIVE ? SetWindowsHookExA(WH_KEYBOARD_LL, Keyboard, m_instance, 0) : nullptr;
        if (const bool active = LOWORD(wide) != WA_INACTIVE && HIWORD(wide) == 0; active != m_active) { // HIWORD: it is minimized
            m_active = active;
            if (active)
                TurnOffKeySettings();
            else
                RestoreKeySettings();
        }
        return true;
    case WM_DESTROY:
    case WM_CREATE:
        return true;
    case WM_IME_SETCONTEXT:
        DefWindowProcW(window, message, wide, 0);
        return true;
    case WM_ACTIVATEAPP:
        if (LOWORD(wide) == WA_INACTIVE)
            ClipCursor(nullptr);
        break;
    case WM_MOUSEMOVE:
        if (m_keepsMouse && GetActiveWindow() == window)
            ClipMouse();
        break;
    }
    return m_app.HandleMessage(message, (int)wide, (int)extra);
}

// f_00469f70. The original also serves dialogs and shortcuts, but never makes any.
int Window::Run(const std::function<bool()>& draw)
{
    MSG message;
    do {
        message.message = WM_USER;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                break;
            MSG next;
            if (message.message == WM_MOUSEMOVE && PeekMessageW(&next, nullptr, 0, 0, PM_NOREMOVE) && next.message == WM_MOUSEMOVE)
                continue;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (m_closed)
            continue;
        if (!m_app.Update(GetTickCount()) || !draw()) {
            m_closed = true;
            DestroyWindow(m_window);
            PostQuitMessage(0);
        }
    } while (message.message != WM_QUIT);
    if (m_hook)
        UnhookWindowsHookEx(m_hook);
    m_hook = nullptr;
    return (int)message.wParam;
}

// 00824240, 004b38f0, 004b3930, 004b39d0. Only the first adapter's first output counts there.
std::vector<Engine::ScreenMode> GetScreenModes()
{
    std::vector<Engine::ScreenMode> found, modes;
    IDXGIFactory* factory = nullptr;
    IDXGIAdapter* adapter = nullptr;
    IDXGIOutput* output = nullptr;
    if (SUCCEEDED(CreateDXGIFactory(__uuidof(IDXGIFactory), reinterpret_cast<void**>(&factory))) && SUCCEEDED(factory->EnumAdapters(0, &adapter))
        && SUCCEEDED(adapter->EnumOutputs(0, &output))) {
        UINT count = 0;
        output->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, 0, &count, nullptr);
        std::vector<DXGI_MODE_DESC> list(count);
        if (count && SUCCEEDED(output->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, 0, &count, list.data()))) {
            for (const DXGI_MODE_DESC& mode : list) {
                const int scaling = mode.Scaling == DXGI_MODE_SCALING_STRETCHED ? 1 : mode.Scaling == DXGI_MODE_SCALING_CENTERED ? 2 : 0;
                found.push_back({(int)mode.Width, (int)mode.Height, (int)(mode.RefreshRate.Numerator / mode.RefreshRate.Denominator), scaling, 0, 0});
            }
        }
    }
    for (IUnknown* const used : {static_cast<IUnknown*>(output), static_cast<IUnknown*>(adapter), static_cast<IUnknown*>(factory)}) {
        if (used)
            used->Release();
    }
    std::stable_sort(found.begin(), found.end(), [](const Engine::ScreenMode& a, const Engine::ScreenMode& b) {
        return std::tie(a.height, a.width, a.refresh) < std::tie(b.height, b.width, b.refresh);
    });
    for (const Engine::ScreenMode& mode : found) {
        if (mode.width < 1024 || mode.height < 768)
            continue;
        const auto same = std::find_if(modes.begin(), modes.end(), [&](const Engine::ScreenMode& other) {
            return other.width == mode.width && other.height == mode.height && other.refresh == mode.refresh;
        });
        if (same == modes.end())
            modes.push_back(mode);
        else if (mode.scaling == 1 || (mode.scaling == 0 && same->scaling == 2))
            *same = mode;
    }
    return modes;
}
