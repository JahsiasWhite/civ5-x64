// The game in the browser. game_worker.js calls these.
#include "renderer.h"
#include "Engine/App.h"
#include <cstdio>

__attribute__((import_module("page"), import_name("captureMouse"))) void CaptureMouse(bool capture);
__attribute__((import_module("page"), import_name("setCursor"))) void SetCursorFile(const char* file, int length);

static Engine::App s_app(g_gameCoreStart);
static Renderer s_renderer;

static void Print(const char* text)
{
    std::printf("%s\n", text);
    std::fflush(stdout);
}

extern "C" {

// The game and its databases are where game_worker.js puts them.
__attribute__((export_name("openGame"))) bool OpenGame(int width, int height, int screenWidth, int screenHeight, bool draws)
{
    Engine::ScreenState& state = Engine::GetScreenState();
    state.desktopWidth = screenWidth;
    state.desktopHeight = screenHeight;
    state.modes = {{screenWidth, screenHeight, 60, 0, 0, 0}}; // browsers tell no others, nor how often it is drawn
    s_app.cursorHandler = [](const std::string& file) { SetCursorFile(file.data(), (int)file.size()); };
    if (draws) {
        if (!s_renderer.Open("C:/Civ5", Print))
            return false;
        s_app.textureHandler = [](unsigned int record, const Engine::TextureFile& file) { s_renderer.AddTexture(record, file); };
    }
    if (!s_app.Open("C:/Civ5", "C:/databases", width, height, Print))
        return false;
    s_app.GetInterface()->captureHandler = CaptureMouse;
    s_app.screenHandler = [](const std::string& name) { Print(("Screen: " + name).c_str()); };
    return true;
}

__attribute__((export_name("resize"))) void Resize(int width, int height) { s_app.SetSize(width, height); }

// With Windows' numbers
__attribute__((export_name("handleMessage"))) void HandleMessage(unsigned int message, int wide, int extra) { s_app.HandleMessage(message, wide, extra); }

// False when the game is over
__attribute__((export_name("update"))) bool Update(unsigned int now) { return s_app.Update(now); }

__attribute__((export_name("draw"))) void Draw() { s_renderer.Draw(s_app.Draw()); }

}
