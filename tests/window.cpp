// Opens the main menu and clicks its screens open. On x64 the messages go through a real window that isn't shown.
// usage: window <game folder> <databases folder>
#include "Engine/App.h"
#include <cstdio>
#include <cstring>
#ifdef _WIN32
#include "../platform/win64/window.h"
#endif

static std::vector<std::string> s_log;
static void Log(const char* text) { s_log.push_back(text); }

static int Fail(const std::string& what)
{
    std::printf("FAILED: %s\n", what.c_str());
    for (const std::string& line : s_log)
        std::printf("  %s\n", line.c_str());
    return 1;
}

int main(int argc, char** argv)
{
    if (argc != 3)
        return Fail("usage: window <game folder> <databases folder>");
    Engine::App app(g_gameCoreStart);
    int width = 1024, height = 768;
#ifdef _WIN32
    Window window(app);
    if (!window.Create(GetModuleHandleA(nullptr), "window test", width, height, nullptr, false))
        return Fail("make the window");
    width = window.GetSize().cx;
    height = window.GetSize().cy;
    const auto send = [&](unsigned int message, int wide, int extra) { PostMessageW(window.GetHandle(), message, wide, extra); };
#else
    const auto send = [&](unsigned int message, int wide, int extra) { app.HandleMessage(message, wide, extra); };
#endif
    Engine::GetScreenState().modes = {{1024, 768, 60, 0, 0, 0}, {1920, 1080, 60, 0, 0, 0}};
    if (!app.Open(argv[1], argv[2], width, height, Log))
        return Fail("open the main menu");

    unsigned int time = 0;
    bool running = true;
    const auto step = [&] {
#ifdef _WIN32
        for (MSG message; PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE);) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
#endif
        for (int i = 0; i < 3 && running; ++i)
            running = app.Update(time += 20);
    };
    const auto getName = [&] { return app.GetScreenName(); };
    // Clicks the middle of a control in the screen that is shown.
    const auto click = [&](const char* name) {
        const Engine::UI::Context* const screen = dynamic_cast<const Engine::UI::Context*>(app.GetTopScreen());
        const Engine::UI::Control* const button = screen ? screen->LookUpControl(name) : nullptr;
        if (!button)
            return false;
        float x = button->size.x / 2, y = button->size.y / 2;
        for (const Engine::UI::Control* control = button; control; control = control->parent) {
            x += control->position.x;
            y += control->position.y;
            // Stacks place what is in them as they go.
            const Engine::UI::Stack* const stack = dynamic_cast<const Engine::UI::Stack*>(control->parent);
            if (!stack)
                continue;
            Engine::UI::Vec2 next;
            for (const Engine::UI::Control* child : stack->children) {
                const Engine::UI::Vec2 at = stack->PlaceChild(*child, next);
                if (child == control) {
                    x += at.x + stack->start.x - stack->position.x;
                    y += at.y + stack->start.y - stack->position.y;
                    break;
                }
            }
        }
        const int place = (int)y << 16 | (int)x;
        send(0x200, 0, place);
        send(0x201, 1, place);
        send(0x202, 0, place);
        step();
        return true;
    };

    const auto type = [&](const char* text) {
        for (; *text; ++text)
            send(0x102, *text, 0);
        step();
    };

    step();
    static const struct { const char *button, *screen; } steps[] = {
        {"", "LegalScreen"}, {"ContinueButton", "MainMenu"},
        {"SinglePlayerButton", "SinglePlayer"}, {"GameSetupButton", "GameSetupScreen"}, {"AdvancedButton", "AdvancedSetup"},
        {"BackButton", "GameSetupScreen"}, {"BackButton", "SinglePlayer"}, {"LoadGameButton", "LoadMenu"},
        {"BackButton", "SinglePlayer"}, {"ScenariosButton", "ScenariosMenu"}, {"BackButton", "SinglePlayer"}, {"BackButton", "MainMenu"},
        {"MultiplayerButton", "MultiplayerSelect"}, {"HotSeatButton", "MPGameSetupScreen"}, {"BackButton", "MultiplayerSelect"},
        {"BackButton", "MainMenu"}, {"ModsButton", "EULA"}, {"AcceptButton", "ModsBrowser"}, {"BackButton", "MainMenu"},
        {"OptionsButton", "OptionsMenu"}, {"CancelButton", "MainMenu"},
        {"OtherButton", "OtherMenu"}, {"CreditsButton", "Credits"}, {"BackButton", "OtherMenu"}, {"ViewReplaysButton", "LoadReplayMenu"}, {"BackButton", "OtherMenu"},
        {"CivilopediaButton", "CivilopediaScreen"}, {"SearchEditBox", "CivilopediaScreen"},
    };
    for (const auto& next : steps) {
        if (*next.button && !click(next.button))
            return Fail(std::string("no ") + next.button + " in " + getName());
        if (getName() != next.screen)
            return Fail(std::string("click ") + next.button + ": the screen is " + getName());
    }

    // What is typed goes to the box, and Return ends it.
    const Engine::UI::EditBox* const box = app.GetInterface()->GetFocus();
    if (!box)
        return Fail("give the search box the focus");
    type("Scoot\b\but");
    if (box->text.text != "Scout")
        return Fail("type: the box has " + box->text.text);
    type("\r");
    if (app.GetInterface()->GetFocus())
        return Fail("end typing");

    if (!click("CloseButton") || !click("BackButton") || getName() != "MainMenu")
        return Fail("go back to the main menu");
    send(0x10, 0, 0); // the window's close button
    step();
    if (getName() != "ExitConfirm" || !click("No") || !running || getName() != "MainMenu")
        return Fail("ask before the game closes: the screen is " + getName());
    if (!click("ExitButton") || !running || !click("Yes") || running)
        return Fail("end the game");
    for (const std::string& line : s_log) {
        if (line.find("Runtime Error") != std::string::npos || line.find("could not be called") != std::string::npos)
            return Fail("run the scripts without errors");
    }
    std::printf("Window test: passed\n");
    return 0;
}
