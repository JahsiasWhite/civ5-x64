// The running game: takes the window's messages and moves everything on, once a frame.
#pragma once
#include "Database/Connection.h"
#include "Engine/GameCoreStart.h"
#include "Engine/Interface.h"
#include "Engine/LuaHost.h"
#include "Engine/Mods.h"
#include <memory>
#include <string>

namespace Engine {

class App {
public:
    explicit App(const GameCoreStart& gameCore) : m_gameCore(gameCore) {}
    ~App();

    // Reads the main menu and shows it. The size is the window's, inside its frame.
    // What the game saves goes to the folder "user" beside the databases.
    bool Open(const std::string& game, const std::string& databases, int width, int height, void (*log)(const char* text));
    // Takes a message of the window, with Windows' numbers. True if it is dealt with.
    bool HandleMessage(unsigned int message, int wide, int extra);
    void SetSize(int width, int height);
    // One frame; the time is in milliseconds. False when the game is over.
    bool Update(unsigned int now);

    // Everything that is shown, in order. Valid until the next call.
    const UI::InterfaceFrame& Draw();

    // Gets each texture that is read. Set it before Open.
    std::function<void(unsigned int record, const TextureFile& file)> textureHandler;

    // Gets the file with the mouse's new picture, or nothing if there is none. Set it before Open.
    std::function<void(const std::string& file)> cursorHandler;
    bool stereo = false; // a 3D screen. Nothing looks for one yet. Set it before Open.

    // The player's settings; they are for before Open.
    bool autoSmallInterface = true, smallInterface = false;
    std::string settings; // the folder of the player's settings files, with a slash at the end

    // Gets the name of the modal or popup on top, whenever it changes.
    std::function<void(const std::string& name)> screenHandler;

    // The modal or popup on top, and its file's name. ExitConfirm.xml calls itself MainMenu.
    const UI::Control* GetTopScreen() const;
    std::string GetScreenName() const;
    UI::Manager* GetInterface() { return m_interface.get(); }
    UI::Context* GetFrontEnd() { return m_front; }
    UI::Context* GetGameScreen() { return m_game; } // null in the menus

private:
    enum State { STATE_LOADING = 2, STATE_MENU = 3, STATE_GAME = 9 };
    void ChangeState(State next);
    void UpdateState(float seconds);
    void OpenMenu();
    void CloseGame();
    void LoadGame();
    void CloseScreen(UI::Context*& screen);
    const GameCoreStart& m_gameCore;
    std::unique_ptr<Database::Connection> m_rules;
    std::unique_ptr<Mods> m_mods;
    std::unique_ptr<LuaHost> m_lua;
    std::unique_ptr<UI::Manager> m_interface;
    UI::Context *m_front = nullptr, *m_loading = nullptr, *m_game = nullptr, *m_leader = nullptr;
    State m_state = STATE_MENU, m_next = STATE_MENU;
    int m_step = 0; // of loading
    std::string m_save; // to load at the end of this frame
    std::string m_screen;
    std::vector<std::string> m_cursors;
    UI::DrawQueue m_queue, m_worldQueue;
    UI::InterfaceFrame m_frame;
    unsigned int m_last = 0;
    bool m_started = false, m_finished = false, m_coreStarted = false;
};

}
