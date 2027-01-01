#include "interface_events.h"
#include "Engine/App.h"
#include "Engine/Packages.h"
#include "Database/BinaryIO.h"
#include "Database/Results.h"
#include "sqlite3.h"
#include <algorithm>
#include <windows.h>
#include <unistd.h>

namespace Localization {
bool Initialize(const wchar_t* icuData, Database::Connection& database, const char* languageTable, const char* language, bool localizedText);
bool ShutdownDictionary();
}

namespace Engine {

enum Message : unsigned int {
    CLOSE = 0x10, END_SESSION = 0x16, KEY_DOWN_MESSAGE = 0x100, KEY_UP = 0x101, SYSTEM_KEY_DOWN = 0x104, START_COMPOSITION = 0x10d,
};
enum { KEY_PRINT_SCREEN = 0x2c, KEY_F4 = 0x73 };

static void (*s_log)(const char* text);
static void LogError(const char* text, int level)
{
    if (level >= 2)
        s_log(text);
}

// Part of f_00496590
static std::vector<std::string> ReadCursors(const Database::Connection& rules)
{
    std::vector<std::string> files = {"Assets/UI/Cursors/Pointer.ani", "Assets/UI/Cursors/Dinosaur.ani"};
    Database::Results row(0);
    if (rules.Execute(row, "SELECT CursorPath from Cursors", -1)) {
        for (size_t i = 0; i < UI::Manager::CURSORS && row.Step(); ++i) {
            files.resize(std::max(files.size(), i + 1));
            const char* const file = row.GetText(0);
            files[i] = file ? file : "";
        }
    }
    return files;
}

// Parts of f_0049e690, f_00492b60 and 004d3cc0 (in f_004cecc0). The rules are the saved ones with all packages, where the original makes them again.
bool App::Open(const std::string& game, const std::string& databases, int width, int height, void (*log)(const char* text))
{
    s_log = log;
    const std::string user = databases + "/user/";
    m_rules.reset(new Database::Connection(":memory:", 0x8006));
    if (chdir(game.c_str()) != 0 || !Database::BinaryIO((databases + "/Civ5DebugDatabase.db").c_str()).Load(*m_rules)) {
        log("The rules can't be read.");
        return false;
    }
    m_rules->SetLogger(NewLogger(LogError));
    OpenGameFiles(false, false);
    OpenPackages(true);

    for (const char* folder : {"", "cache", "MODS", "ModUserData"})
        CreateDirectoryW(Wide((user + folder).c_str()).c_str(), nullptr);
    m_mods.reset(new Mods);
    m_mods->database.rules = m_rules.get();
    m_mods->switchedOff = {"CBE91AF606834326BC7758BB489E509F"}; // the tablet interface
    m_mods->userMaps = user + "Maps";
    SetActivePackages(m_mods->GetUsualPackages());
    m_mods->AssumeUsual();
    const LanguageChoice language = m_gameCore.readLanguages(settings);
    GetScreenState().spokenLanguage = language.spoken;
    const std::string icu = game + "/Locale/icudt44l.dat";
    {
        // This also loads ICU's data. The texts that are used are attached to the rules.
        Database::Connection texts((databases + "/Localization-Merged.db").c_str(), SQLITE_OPEN_READONLY);
        const bool started = Localization::Initialize(Wide(icu.c_str()).c_str(), texts, "Languages", language.text.c_str(), language.noFallback);
        Localization::ShutdownDictionary();
        if (!started) {
            log("The texts can't be read.");
            return false;
        }
    }
    if (!AttachTexts(*m_rules, databases, language.text.c_str(), language.noFallback, LogError)) {
        log("The texts can't be added to the rules.");
        return false;
    }
    if (!m_mods->Start(Wide((user + "cache").c_str()), Wide((user + "MODS").c_str()), Wide((user + "ModUserData").c_str()), LogError)) {
        log("The mods can't be read.");
        return false;
    }

    ScreenState& state = GetScreenState();
    state.legalShown = state.exit = false;
    state.height = height;
    m_lua.reset(new LuaHost(*m_rules, log));
    m_lua->SetMods(m_mods.get());
    m_coreStarted = m_gameCore.start({m_rules.get(), &m_mods->database.connection, m_lua.get(), user, settings});
    if (!m_coreStarted) {
        log("The gameplay DLL didn't start.");
        return false;
    }

    m_interface.reset(new UI::Manager(width, height, m_rules.get(), log));
    m_interface->scripts = m_lua.get();
    m_interface->textureHandler = textureHandler;
    m_interface->watchesFiles = state.debugPanel;
    m_cursors = ReadCursors(*m_rules);
    m_interface->stereo = stereo;
    for (size_t i = 0; stereo && i < m_cursors.size(); ++i)
        m_interface->LoadStereoCursor((int)i, m_cursors[i].c_str());
    m_interface->cursorHandler = [this](int type) {
        if (cursorHandler)
            cursorHandler(type < (int)m_cursors.size() ? m_cursors[type] : "");
    };
    m_interface->smallInterface = smallInterface;
    m_interface->autoSmallInterface = autoSmallInterface;
    m_interface->SetScreenSize(width, height);
    m_interface->ReadExtendedFont(*m_rules);
    m_interface->mouseHandler = [this] { // 0x200 is a move of the mouse
        m_interface->HandleMessage(0x200, (int)m_interface->mouseButtons, (int)m_interface->mouse.y << 16 | ((int)m_interface->mouse.x & 0xffff));
    };
    OnEvent("SerialEventStartGame", [this] {
        m_interface->PopAllInterrupts();
        m_gameCore.startGame();
    });
    OnEvent("LoadScreenClose", [this] { // f_004c8950
        if (!m_game)
            return;
        m_interface->RemoveScreen(m_loading);
        m_game->SetHidden(false);
    });
    OnEvent("ExitToMainMenu", [this] { // f_00666b80
        if (m_state == STATE_GAME)
            m_next = STATE_MENU;
    });
    OnEvent("SerialEventGameMessagePopupProcessed", [this](const std::vector<EventValue>& values) {
        if (m_state != STATE_MENU)
            m_gameCore.popupProcessed(values[0].number);
    });
    OnEvent("PlayerChoseToLoadGame", [this](const std::vector<EventValue>& values) { m_save = values[0].text; });
    state.sendEvent = SendEvent;
    state.queuePopup = [](const char* path, unsigned int priority) {
        if (UI::Control* const control = UI::Manager::Get().LookUpControl(path))
            UI::Manager::Get().QueuePopup(control, priority);
    };
    OpenMenu();
    state.legalShown = true;
    return m_front->LookUpControl("MainMenu") != nullptr;
}

App::~App()
{
    if (m_state != STATE_MENU && m_interface)
        m_gameCore.leaveGame();
    cursorHandler = nullptr; // what it uses may be gone
    if (m_loading && m_interface)
        CloseScreen(m_loading);
    GetScreenState().sendEvent = nullptr;
    GetScreenState().queuePopup = nullptr;
    m_interface.reset();
    ForgetEvents();
    m_lua.reset();
    if (m_coreStarted) {
        m_gameCore.stop();
        // The gameplay DLL's static objects use the rules until the program ends.
        m_rules.release();
    }
}

// f_004cecc0
void App::OpenMenu()
{
    m_front = new UI::Context;
    m_front->SetFile("Assets/UI/FrontEnd/FrontEnd");
    m_interface->AddScreen(m_front);
    m_interface->SetCursor(0);
}

void App::CloseScreen(UI::Context*& screen)
{
    m_interface->RemoveScreen(screen);
    delete screen;
    screen = nullptr;
}

// f_004cecc0, f_004c9240
void App::CloseGame()
{
    m_game->SetHidden(true);
    CloseScreen(m_loading);
    m_interface->PopAllInterrupts();
    CloseScreen(m_leader); // f_004bb170
    CloseScreen(m_game);
}

// 0066afb0 in f_0066adf0
void App::LoadGame()
{
    std::string path;
    path.swap(m_save);
    if (m_state == STATE_LOADING || !m_gameCore.canLoad(path)) {
        s_log(("The game wasn't loaded: " + path).c_str());
        m_interface->SetCursor(0);
        return;
    }
    if (m_state == STATE_GAME)
        CloseGame();
    if (m_gameCore.loadGame(path))
        m_next = STATE_LOADING;
    else if (m_state == STATE_GAME)
        m_next = STATE_MENU;
}

void App::ChangeState(State next)
{
    if (m_state == STATE_MENU) { // f_004b9b00
        m_interface->PopAllInterrupts();
        CloseScreen(m_front);
    } else if (m_state == STATE_LOADING) { // f_004d2100
        m_interface->PopAllInterrupts();
        m_gameCore.selectFirst();
    } else {
        if (m_game)
            CloseGame();
        if (next == STATE_MENU)
            m_gameCore.leaveGame();
    }
    m_state = next;
    GetScreenState().gameState = next;
    if (next == STATE_MENU) {
        OpenMenu();
    } else if (next == STATE_LOADING) { // f_004d2870
        m_step = 0;
        m_loading = new UI::Context;
        m_loading->SetFile("Assets/UI/FrontEnd/LoadScreen");
        m_interface->AddScreen(m_loading);
    }
}

// The steps of loading are those of 004d2a60, without the map's graphics. Each has a frame, so that the screen is drawn first.
void App::UpdateState(float seconds)
{
    if (m_state == STATE_MENU) {
        if (m_gameCore.runMessages())
            m_next = STATE_LOADING;
    } else if (m_state == STATE_GAME) {
        m_gameCore.updateGame(seconds);
    } else if (m_step == 0) {
        m_step = 1;
    } else if (m_step == 1) {
        m_step = 2;
        m_game = new UI::Context; // f_004cfb50
        m_game->SetFile("Assets/UI/InGame/InGame");
        m_interface->AddScreen(m_game);
        m_game->SetHidden(true);
        m_leader = new UI::Context; // f_004bb200; its script shows it when a leader talks
        m_leader->SetFile("Assets/UI/InGame/LeaderHead/LeaderHeadRoot");
        m_interface->AddScreen(m_leader);
        m_leader->SetHidden(true);
        m_gameCore.enterGame();
    } else if (m_gameCore.finishLoading()) {
        m_next = STATE_GAME;
        SendEvent(m_gameCore.isGridOn() ? "SerialEventHexGridOn" : "SerialEventHexGridOff");
        SendEvent("SequenceGameInitComplete");
    }
}

void App::SetSize(int width, int height)
{
    GetScreenState().height = height;
    m_interface->SetScreenSize(width, height);
}

// f_0049d0d0, f_0049c160
bool App::HandleMessage(unsigned int message, int wide, int extra)
{
    if (message == CLOSE || (message == SYSTEM_KEY_DOWN && wide == KEY_F4)) {
        if (m_interface)
            SendEvent("UserRequestClose");
        else
            m_finished = true;
        return true;
    }
    if (!m_interface)
        return false;
    if (message == KEY_UP && wide == KEY_PRINT_SCREEN)
        return true;
    // The start of f_00687920
    if (message == START_COMPOSITION || m_interface->HandleMessage(message, wide, extra))
        return true;
    if ((message == KEY_DOWN_MESSAGE && wide == KEY_F4 && m_interface->heldKeys & UI::Manager::HELD_ALT) || (message == END_SESSION && wide == 1)) {
        m_finished = true;
        return true;
    }
    return false;
}

// f_00682d80, f_0082bb10
const UI::InterfaceFrame& App::Draw()
{
    m_worldQueue.pool = m_queue.pool;
    m_queue.world = &m_worldQueue;
    for (UI::DrawQueue* queue : {&m_queue, &m_worldQueue}) {
        queue->entries.clear();
        queue->constants.bytes.clear();
    }
    m_queue.pool->Recycle();
    m_interface->Draw(0, m_queue, &m_frame);
    return m_frame;
}

const UI::Control* App::GetTopScreen() const
{
    const auto& modals = m_interface->GetModals();
    return modals.empty() ? m_interface->GetShownPopup() : modals.back();
}

std::string App::GetScreenName() const
{
    const UI::Control* const screen = GetTopScreen();
    const UI::Context* const context = dynamic_cast<const UI::Context*>(screen);
    if (!context)
        return screen ? screen->name : "";
    return context->file.substr(context->file.find_last_of('/') + 1);
}

// Parts of 0049f600
bool App::Update(unsigned int now)
{
    if (!m_started)
        m_last = now;
    m_started = true;
    const unsigned int passed = now < m_last ? now : now - m_last;
    m_last = now;
    if (m_interface) {
        m_interface->Update((float)passed * 0.001f);
        DispatchEvents_004958b0();
        GetScreenState().heldKeys = (int)m_interface->heldKeys;
        if (m_save.empty())
            UpdateState((float)passed * 0.001f);
        else
            LoadGame();
        if (m_next != m_state)
            ChangeState(m_next);
        const std::string screen = GetScreenName();
        if (screen != m_screen && screenHandler)
            screenHandler(screen);
        m_screen = screen;
    }
    return !m_finished && !GetScreenState().exit;
}

}
