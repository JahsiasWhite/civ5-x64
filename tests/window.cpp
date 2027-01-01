// Opens the main menu, clicks its screens open and plays two games. On x64 the messages go through a real window that isn't shown, and
// each screen is drawn.
// usage: window <game folder> <databases folder> [<folder for pictures of the screens>]
#include "Engine/App.h"
#include "Database/Connection.h"
#include "Database/Results.h"
#include "sqlite3.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <windows.h>
extern "C" {
#include "lauxlib.h"
#include "lualib.h"
}
#ifdef _WIN32
#include "../platform/win64/renderer.h"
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

#ifdef _WIN32
static bool SavePicture(const std::string& file, const std::vector<unsigned char>& pixels, int width, int height)
{
    BITMAPFILEHEADER header = {};
    header.bfType = 0x4d42;
    header.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    header.bfSize = header.bfOffBits + (DWORD)pixels.size();
    BITMAPINFOHEADER picture = {};
    picture.biSize = sizeof(picture);
    picture.biWidth = width;
    picture.biHeight = -height;
    picture.biPlanes = 1;
    picture.biBitCount = 32;
    std::vector<unsigned char> swapped(pixels);
    for (size_t i = 0; i < swapped.size(); i += 4)
        std::swap(swapped[i], swapped[i + 2]);
    FILE* const out = std::fopen(file.c_str(), "wb");
    if (!out)
        return false;
    std::fwrite(&header, sizeof(header), 1, out);
    std::fwrite(&picture, sizeof(picture), 1, out);
    std::fwrite(swapped.data(), 1, swapped.size(), out);
    return std::fclose(out) == 0;
}
#endif

int OpenUI_00760d50(lua_State* L);

// How many files a call of the UI library lists, or -1
static int CountFiles(const char* call)
{
    lua_State* const L = luaL_newstate();
    luaL_openlibs(L);
    OpenUI_00760d50(L);
    lua_setglobal(L, "UI");
    const int count = luaL_dostring(L, call) == 0 ? (int)lua_tointeger(L, -1) : -1;
    lua_close(L);
    return count;
}

static bool CheckFileLists(const std::string& user)
{
    const char* const saves = "return UI.SaveFileList({}, 1, false, false)";
    const char* const replays = "return #UI.GetReplayFiles()";
    for (const char* folder : {"Saves", "Saves/multi", "Replays", "Replays/window_test.Civ5Replay"}) {
        const std::string path = user + folder;
        CreateDirectoryW(std::wstring(path.begin(), path.end()).c_str(), nullptr);
    }
    const std::string files[] = {user + "Saves/multi/window_test.Civ5Save", user + "Saves/multi/AutoSave_window_test.Civ5Save",
        user + "Replays/window_test.Civ5Replay/inside.Civ5Replay"};
    for (const std::string& file : files)
        std::remove(file.c_str());
    const int savesBefore = CountFiles(saves), replaysBefore = CountFiles(replays);
    for (const std::string& file : files)
        std::ofstream(file) << "test";
    // Automatic saves are there twice. A folder with the extension counts too.
    const bool right = savesBefore >= 0 && CountFiles(saves) == savesBefore + 3 && replaysBefore >= 1 && CountFiles(replays) == replaysBefore + 1;
    for (const std::string& file : files)
        std::remove(file.c_str());
    return right;
}

// The player's files, as a game that was started leaves them
// A file that goes away and comes back as it was hasn't changed.
static bool CheckFileWatch(const std::string& folder)
{
    const std::string file = folder + "watched.txt", away = folder + "away.txt";
    std::remove(file.c_str());
    std::remove(away.c_str());
    Engine::UI::FileWatch watch;
    watch.Start(std::wstring(file.begin(), file.end()));
    std::ofstream(file) << "text";
    if (!watch.IsChanged())
        return false;
    watch.Reset();
    if (watch.IsChanged() || std::rename(file.c_str(), away.c_str()) != 0)
        return false;
    watch.Reset();
    return std::rename(away.c_str(), file.c_str()) == 0 && !watch.IsChanged();
}
static bool WriteSettings(const std::string& folder)
{
    for (const std::string& name : {folder, folder + "cache"})
        CreateDirectoryW(std::wstring(name.begin(), name.end()).c_str(), nullptr);
    std::ofstream(folder + "config.ini") << "[UserSettings]\nLastSpeed = 1\nLastDifficulty = 2\nLastMapSize = 3\n";
    const std::string file = folder + "cache/Civ5UserHistoryDatabase.db";
    std::remove(file.c_str());
    Database::Connection history(file.c_str(), 6);
    return history.ExecuteMultiple(
        "CREATE TABLE AdvancedSettings(NumCityStates, MapType, MapSize, GameSpeed, StartEra, MaxTurns);"
        "CREATE TABLE AdvancedSettings_Civilizations(PlayerId, TeamId, CivilizationType, LeaderName, CivilizationDescription,"
        " CivilizationShortDescription, CivilizationAdjective, Difficulty);"
        "CREATE TABLE AdvancedSettings_DisabledVictoryTypes(VictoryType);"
        "CREATE TABLE AdvancedSettings_GameOptions(Name, Value);"
        "CREATE TABLE AdvancedSettings_MapOptions(Name, Value);"
        "INSERT INTO AdvancedSettings VALUES(7, NULL, NULL, 'GAMESPEED_QUICK', 'ERA_MEDIEVAL', 123);"
        "INSERT INTO AdvancedSettings_Civilizations VALUES(0, 0, 'CIVILIZATION_ROME', 'Somebody', NULL, NULL, NULL, 'HANDICAP_KING');"
        "INSERT INTO AdvancedSettings_Civilizations VALUES(1, 0, NULL, NULL, NULL, NULL, NULL, 'HANDICAP_AI_DEFAULT');"
        "INSERT INTO AdvancedSettings_DisabledVictoryTypes VALUES('VICTORY_SPACE_RACE');"
        "INSERT INTO AdvancedSettings_GameOptions VALUES('GAMEOPTION_RAGING_BARBARIANS', 1);", -1);
}
int OpenPreGame_00774d50(lua_State* L);
int OpenOptions_0076fef0(lua_State* L);
// The defaults of f_004b41e0 for some graphics cards
static bool CheckGraphicsDefaults()
{
    static const struct { Engine::GraphicsCard card; const char* wanted; } cases[] = {
        {{6, 0, 0, 0}, "0 1 0 0 1 0 0 0 2 1 0"},
        {{6, 0, 7, 0}, "1 2 1 1 2 0 1 0 2 1 1"},
        {{6, 0, 10, 0x114}, "2 3 3 1 3 1 2 1 4 2 2"},
        {{4, 0, 10, 0x114}, "2 3 3 1 3 2 3 2 4 4 3"},
        {{5, 5, 10, 0x114}, "2 3 3 1 3 2 3 2 4 8 3"},
        {{5, 0, 10, 0x4}, "2 3 3 1 3 2 3 2 4 2 3"},
        {{5, 0, 6, 0x114}, "1 2 1 1 2 0 1 0 2 1 1"},
        {{2, 0, 10, 0x114}, "1 2 1 1 2 0 1 0 2 1 9"}, // the leaders' option stays
    };
    Engine::GraphicsCard& card = Engine::GetScreenState().card;
    const Engine::GraphicsCard real = card;
    lua_State* const L = luaL_newstate();
    luaL_openlibs(L);
    OpenOptions_0076fef0(L);
    lua_setglobal(L, "O");
    bool right = true;
    for (const auto& test : cases) {
        card = test.card;
        right = right && luaL_dostring(L, "O.SetLeaderQuality_Cached(9) O.ResetDefaultGraphicsOptions() local t = {}"
            "for _, n in ipairs{'OverlayLevel', 'ShadowLevel', 'FOWLevel', 'TextureQuality', 'TerrainDetailLevel', 'TerrainTessLevel',"
            " 'TerrainShadowQuality', 'WaterQuality', 'NumContinents', 'AASamples', 'LeaderQuality'} do t[#t + 1] = O['Get' .. n .. '_Cached']() end "
            "assert(O.IsAALevelSupported(1)) return table.concat(t, ' ')") == 0 && std::string(lua_tostring(L, -1)) == test.wanted;
        if (!right)
            std::printf("card %d: %s\n", test.card.level, lua_tostring(L, -1));
    }
    card = real;
    right = right && luaL_dostring(L, "O.SyncGraphicsOptionsCache() O.SyncResolutionOptionsCache()") == 0;
    lua_close(L);
    return right;
}
static bool CheckSettings(Database::Connection& rules)
{
    const auto find = [&](const char* table, const char* type) {
        Database::Results row(0);
        return rules.SelectAt(row, table, "Type", type) && row.Step() ? row.GetInt("ID") : -2;
    };
    lua_State* const L = luaL_newstate();
    luaL_openlibs(L);
    OpenPreGame_00774d50(L);
    lua_setglobal(L, "PreGame");
    lua_pushinteger(L, find("GameSpeeds", "GAMESPEED_QUICK"));
    lua_setglobal(L, "quick");
    lua_pushinteger(L, find("Eras", "ERA_MEDIEVAL"));
    lua_setglobal(L, "medieval");
    lua_pushinteger(L, find("HandicapInfos", "HANDICAP_KING"));
    lua_setglobal(L, "king");
    lua_pushinteger(L, find("Civilizations", "CIVILIZATION_ROME"));
    lua_setglobal(L, "rome");
    lua_pushinteger(L, find("Victories", "VICTORY_SPACE_RACE"));
    lua_setglobal(L, "space");
    const bool right = luaL_dostring(L, "assert(PreGame.GetNumMinorCivs() == 7 and PreGame.GetGameSpeed() == quick and PreGame.GetEra() == medieval)"
        "assert(PreGame.GetMaxTurns() == 123 and PreGame.IsRandomMapScript() and PreGame.IsRandomWorldSize() and PreGame.GetWorldSize() == 3)"
        "assert(PreGame.GetCivilization(0) == rome and PreGame.GetLeaderName(0) == 'Somebody' and PreGame.GetHandicap(0) == king)"
        "assert(PreGame.GetTeam(1) == 0 and PreGame.GetCivilization(1) == -1)"
        "for i = 0, 4 do assert(PreGame.IsVictory(i) == (i ~= space)) end "
        "assert(PreGame.GetGameOption('GAMEOPTION_RAGING_BARBARIANS') == 1)") == 0;
    if (!right)
        Log(lua_tostring(L, -1));
    lua_close(L);
    return right;
}

// The moving picture of the mouse on a 3D screen. Pointer.ani has 15 steps of 6/60 s and one of 12/60 s, and points at 4, 2.
static bool CheckStereoCursor(Engine::UI::Manager& manager)
{
    using namespace Engine::UI;
    const auto getPicture = [&] {
        const WorldAnchor* const anchor = manager.GetStereoCursor();
        return anchor && anchor->children.size() == 1 ? dynamic_cast<const FlipAnimation*>(anchor->children[0]) : nullptr;
    };
    manager.SetCursor(0);
    if (manager.GetStereoCursor())
        return false;
    manager.StartStereoCursor();
    const FlipAnimation* picture = getPicture();
    if (!picture || manager.GetStereoCursor()->depth != -25 || picture->size.x != 32 || picture->size.y != 32
        || picture->position.x != -4 || picture->position.y != -2 || picture->lastFrame != 16 || picture->columns != 17
        || picture->frameRate != 10 || picture->speed != 0.625f || picture->picture.texture->width != 17 * 32)
        return false;
    manager.SetCursor(1); // Waiting.ani
    picture = getPicture();
    if (!picture || picture->lastFrame != 29 || picture->picture.texture->width != 30 * 32)
        return false;
    manager.SetCursor(63); // none has this number
    if (!manager.GetStereoCursor()->children.empty())
        return false;
    manager.SetCursor(0);
    if (!getPicture())
        return false;
    manager.StopStereoCursor();
    return !manager.GetStereoCursor();
}

static bool CheckExtendedFont(Engine::UI::Manager& manager)
{
    Database::Connection rules(":memory:", 0x8006);
    rules.Execute("CREATE TABLE Languages (Type TEXT, UseExtendedFont INTEGER)", -1);
    rules.Execute("INSERT INTO Languages VALUES ('ja_JP', 0)", -1);
    rules.Execute("INSERT INTO Languages VALUES ('en_US', 1)", -1);
    manager.ReadExtendedFont(rules);
    const bool larger = manager.extendedFont;
    rules.Execute("UPDATE Languages SET UseExtendedFont = 1 - UseExtendedFont", -1);
    manager.ReadExtendedFont(rules);
    return larger && !manager.extendedFont;
}

// Gives every unit, city, research and policy something to do, so that the turn can end.
static const char* const s_player = R"(
    function GetTurn() return Game.GetGameTurn() end
    function IsBusy() return UI.IsDiploOrPopupWaiting() and 1 or 0 end
    function GetBlocking() return Players[Game.GetActivePlayer()]:GetEndTurnBlockingType() end
    function CallLeader()
        for id = 1, GameDefines.MAX_MAJOR_CIVS - 1 do
            if Players[id]:IsAlive() then
                Teams[Game.GetActiveTeam()]:Meet(Players[id]:GetTeam(), false)
                Players[id]:DoBeginDiploWithHuman()
                return 1
            end
        end
        return 0
    end
    function CountCities() return Players[Game.GetActivePlayer()]:GetNumCities() end
    function Play()
        local player = Players[Game.GetActivePlayer()]
        if not player:IsTurnActive() then return 0 end
        if player:GetCurrentResearch() == -1 then
            for tech in GameInfo.Technologies() do
                if player:CanResearch(tech.ID) then Network.SendResearch(tech.ID, 0, -1, false) break end
            end
        end
        if player:GetEndTurnBlockingType() == EndTurnBlockingTypes.ENDTURN_BLOCKING_POLICY then
            for branch in GameInfo.PolicyBranchTypes() do
                if player:CanUnlockPolicyBranch(branch.ID) and not player:IsPolicyBranchUnlocked(branch.ID) then
                    Network.SendUpdatePolicies(branch.ID, false, true)
                    break
                end
            end
        end
        if player:GetEndTurnBlockingType() == EndTurnBlockingTypes.ENDTURN_BLOCKING_FOUND_PANTHEON then
            Network.SendFoundPantheon(Game.GetActivePlayer(), Game.GetAvailablePantheonBeliefs()[1])
        end
        local unit = player:GetFirstReadyUnit()
        if unit then
            UI.SelectUnit(unit, true)
            local mission = unit:CanFound(unit:GetPlot()) and GameInfoTypes.MISSION_FOUND or GameInfoTypes.MISSION_SKIP
            Game.SelectionListGameNetMessage(GameMessageTypes.GAMEMESSAGE_PUSH_MISSION, mission, unit:GetX(), unit:GetY(), 0, false, false)
        end
        for city in player:Cities() do
            if city:GetOrderQueueLength() == 0 then
                Game.CityPushOrder(city, OrderTypes.ORDER_TRAIN, GameInfoTypes.UNIT_WORKER, false, true, false)
            end
        end
        return UI.CanEndTurn() and 1 or 0
    end

    -- The interface's simple functions
    shown, hidden = 0, {}
    function StartUICheck()
        local function same(what, value, wanted)
            if value ~= wanted then error(what .. ": " .. tostring(value) .. " instead of " .. tostring(wanted)) end
        end
        same("fixed popup type", UI.GetPopupType("BUTTONPOPUP_TECH_TREE"), ButtonPopupTypes.BUTTONPOPUP_TECH_TREE)
        same("unknown popup type", UI.GetPopupType("BUTTONPOPUP_TEST"), -1)
        same("popup type of a number", UI.GetPopupType(7), 7)
        same("popup name", UI.GetPopupTypeName(ButtonPopupTypes.BUTTONPOPUP_TECH_TREE), "BUTTONPOPUP_TECH_TREE")
        same("name of an unknown popup", UI.GetPopupTypeName(1000), "")
        same("popup types", UI.GetPopupTypeCount(), 95 + 13)
        local mine = UI.RegisterPopupType("BUTTONPOPUP_TEST")
        same("registered popup type", UI.GetPopupType("BUTTONPOPUP_TEST"), mine)
        same("registered popup name", UI.GetPopupTypeName(mine), "BUTTONPOPUP_TEST")
        same("popup types with the new one", UI.GetPopupTypeCount(), 95 + 14)
        same("popup type without a name", UI.RegisterPopupType(""), -1)
        same("first popup type", UI.GetPopupTypeByIndex(0), 0)
        same("popup type after the last", UI.GetPopupTypeByIndex(95 + 14), -1)
        local known = false
        for i = 0, UI.GetPopupTypeCount() - 1 do known = known or UI.GetPopupTypeByIndex(i) == mine end
        same("the new type in the list", known, true)

        local player = Players[Game.GetActivePlayer()]
        local unit
        for other in player:Units() do unit = other break end
        if unit then
            UI.ClearSelectionList()
            same("no selected unit", UI.GetSelectedUnitID(), -1)
            UI.InsertIntoSelectionList(unit, true, false)
            same("selected unit", UI.GetSelectedUnitID(), unit:GetID())
            same("the selected unit's plot", UI.GetOriginalPlot():GetPlotIndex(), unit:GetPlot():GetPlotIndex())
            UI.ClearSelectionList()
            UI.SelectGroup(unit, false, false, false)
            same("selected group", UI.GetHeadSelectedUnit() ~= nil, true)
        end
        for city in player:Cities() do
            UI.ClearSelectedCities()
            UI.AddSelectedCity(city)
            same("selected city", UI.IsCitySelected(city), true)
            UI.AddSelectedCity(city, 1)
            same("city that isn't selected anymore", UI.IsCitySelected(city), false)
        end
        for _, name in ipairs({"CombatFocus", "HasMovedUnit", "NoSelectionListCycle"}) do
            local before = UI["Is" .. name]()
            UI["Set" .. name](not before)
            same(name, UI["Is" .. name](), not before)
            UI["Set" .. name](before)
        end
        local canEnd = UI.CanEndTurn()
        UI.SetCanEndTurn(not canEnd)
        same("end of the turn", UI.CanEndTurn(), not canEnd)
        UI.SetCanEndTurn(canEnd)
        same("player's flash", UI.IsFlashing(0), false)
        same("DLL", UI.GetDllGUID():match("^%x+%-%x+%-%x+%-%x+%-%x+$") ~= nil, true)
        same("leader's message", UI.TestLeaderMessage(-1, 0, 0, 12), 12)

        -- This type shows while another of it does.
        Events.SerialEventGameMessagePopup.Add(function(popup)
            if popup.Type == ButtonPopupTypes.BUTTONPOPUP_MODDER_6 then shown = shown + 1 end
        end)
        Events.SystemUpdateUI.Add(function(kind) hidden[kind] = true end)
        UI.AddPopup({Type = ButtonPopupTypes.BUTTONPOPUP_MODDER_6})
        UI.AddPopup({Type = ButtonPopupTypes.BUTTONPOPUP_MODDER_6})
        same("open popup", UI.IsPopupTypeOpen(ButtonPopupTypes.BUTTONPOPUP_MODDER_6), true)
        same("any open popup", UI.IsPopupTypeOpen(), true)
        UI.BulkHideUI(true)
        UI.BulkHideUI(false)
        return 1
    end
    function EndUICheck()
        Events.SerialEventGameMessagePopupProcessed.CallImmediate(ButtonPopupTypes.BUTTONPOPUP_MODDER_6, 0)
        if UI.IsPopupTypeOpen(ButtonPopupTypes.BUTTONPOPUP_MODDER_6) then error("the popup stays open") end
        if not hidden[SystemUpdateUIType.BulkHideUI] or not hidden[SystemUpdateUIType.BulkShowUI] then error("the interface isn't hidden and shown") end
        return shown
    end
)";

int main(int argc, char** argv)
{
    if (argc != 3 && argc != 4)
        return Fail("usage: window <game folder> <databases folder> [<folder for pictures of the screens>]");
    std::vector<std::string> cursors;
    Engine::App app(g_gameCoreStart);
    int width = 1024, height = 768;
#ifdef _WIN32
    Window window(app);
    if (!window.Create(GetModuleHandleA(nullptr), "window test", width, height, nullptr, false))
        return Fail("make the window");
    width = window.GetSize().cx;
    height = window.GetSize().cy;
    const HMODULE original = LoadLibraryExA((std::string(argv[1]) + "/CivilizationV_DX11.exe").c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    Renderer renderer;
    if (!renderer.Open(window.GetHandle(), width, height, 1, false, original, Log))
        return Fail("start DirectX 11");
    const Engine::GraphicsCard card = renderer.GetCard(original);
    std::printf("Graphics card: level %d, flags %d, DirectX %d, samples %x\n", card.level, card.flags, card.directX, card.samples);
    Engine::GetScreenState().card = card;
    app.textureHandler = [&](unsigned int record, const Engine::TextureFile& file) { renderer.AddTexture(record, file); };
    const auto send = [&](unsigned int message, int wide, int extra) { PostMessageW(window.GetHandle(), message, wide, extra); };
#else
    const auto send = [&](unsigned int message, int wide, int extra) { app.HandleMessage(message, wide, extra); };
#endif
    Engine::GetScreenState().modes = {{1024, 768, 60, 0, 0, 0}, {1920, 1080, 60, 0, 0, 0}};
    app.cursorHandler = [&](const std::string& file) {
        cursors.push_back(file);
#ifdef _WIN32
        window.SetCursorFile(file);
#endif
    };
    app.stereo = true;
    app.settings = std::string(argv[2]) + "/settings/";
    if (!WriteSettings(app.settings))
        return Fail("write the player's files");
    if (!CheckFileWatch(app.settings))
        return Fail("watch a file");
    if (!app.Open(argv[1], argv[2], width, height, Log))
        return Fail("open the main menu");
    if (cursors.size() < 2 || cursors[0] != "Assets/UI/Cursors/Waiting.ani" || cursors.back() != "Assets/UI/Cursors/Pointer.ani")
        return Fail("change the mouse's picture");
#ifdef _WIN32
    if (!GetClassLongPtrW(window.GetHandle(), GCLP_HCURSOR) || (HCURSOR)GetClassLongPtrW(window.GetHandle(), GCLP_HCURSOR) == LoadCursorA(nullptr, (LPCSTR)IDC_ARROW))
        return Fail("read the mouse's picture");
#endif
    {
        Database::Connection rules((std::string(argv[2]) + "/Civ5DebugDatabase.db").c_str(), SQLITE_OPEN_READONLY);
        if (!CheckSettings(rules))
            return Fail("read the last game's settings");
    }
    if (!CheckGraphicsDefaults())
        return Fail("choose the graphics options' defaults");
    if (!CheckStereoCursor(*app.GetInterface()))
        return Fail("show the mouse's picture on a 3D screen");
    if (app.GetInterface()->extendedFont || !CheckExtendedFont(*app.GetInterface()))
        return Fail("read whether the language needs the larger font");
    if (!CheckFileLists(std::string(argv[2]) + "/user/"))
        return Fail("list saves and replays");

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
    // Clicks the middle of a control.
    const auto clickIn = [&](const Engine::UI::Context* screen, const char* name) {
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
    // In the screen that is shown
    const auto click = [&](const char* name) { return clickIn(dynamic_cast<const Engine::UI::Context*>(app.GetTopScreen()), name); };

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
    int number = 0;
    for (const auto& next : steps) {
        if (*next.button && !click(next.button))
            return Fail(std::string("no ") + next.button + " in " + getName());
        if (getName() != next.screen)
            return Fail(std::string("click ") + next.button + ": the screen is " + getName());
#ifdef _WIN32
        std::vector<unsigned char> pixels;
        renderer.Draw(app.Draw());
        if (!renderer.ReadPixels(&pixels))
            return Fail(std::string("draw ") + next.screen);
        size_t drawn = 0; // pixels that aren't as they were cleared
        for (size_t i = 0; i < pixels.size(); i += 4)
            drawn += pixels[i] != 51 || pixels[i + 1] != 51 || pixels[i + 2] != 51;
        if (drawn < pixels.size() / 4 / 2)
            return Fail(std::string("draw more of ") + next.screen);
        if (argc == 4 && !SavePicture(std::string(argv[3]) + "/" + std::to_string(number) + next.screen + ".bmp", pixels, width, height))
            return Fail("save a picture");
#endif
        ++number;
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

    // Two games: each is set up, loaded, played with its own End Turn button and left from its menu.
    const auto press = [&](int key) {
        send(0x100, key, 0);
        step();
        send(0x101, key, 0);
        step();
    };
    for (int game = 0; game < 2; ++game) {
        if (!click("SinglePlayerButton") || !click("GameSetupButton") || !click("StartButton"))
            return Fail("start a game: the screen is " + getName());
        for (int i = 0; i < 50 && Engine::GetScreenState().gameState != 9; ++i)
            step();
        if (Engine::GetScreenState().gameState != 9 || !app.GetGameScreen())
            return Fail("load a game");
        press(0x0d); // the loading screen's button
        lua_State* const player = app.GetInterface()->scripts->CreateInterfaceThread("Player");
        if (luaL_dostring(player, s_player))
            return Fail(std::string("read the player's script: ") + lua_tostring(player, -1));
        const auto ask = [&](const char* function) {
            lua_getglobal(player, function);
            const bool failed = lua_pcall(player, 0, 1, 0) != 0;
            if (failed)
                std::printf("%s: %s\n", function, lua_tostring(player, -1));
            const int answer = failed ? -1 : (int)lua_tointeger(player, -1);
            lua_settop(player, 0);
            return answer;
        };
        const int first = ask("GetTurn");
        const int wanted = game == 0 ? 4 : 1;
        int turn = first;
        for (int i = 0; i < 1000 && turn >= first && turn < first + wanted; ++i) {
            if (ask("IsBusy") == 1 || !getName().empty())
                press(0x1b); // closes a popup, or leaves a leader
            else if (ask("Play") == 1 && !clickIn(app.GetGameScreen(), "WorldView/ActionInfoPanel/EndTurnButton"))
                return Fail("find the End Turn button");
            step();
            turn = ask("GetTurn");
        }
        if (first < 0 || turn != first + wanted)
            return Fail("play: turn " + std::to_string(first) + " became " + std::to_string(turn) + ", waiting for "
                + std::to_string(ask("GetBlocking")) + ", busy " + std::to_string(ask("IsBusy")) + ", with the screen " + getName());
        if (ask("CountCities") < 1)
            return Fail("found a city");
        if (ask("StartUICheck") != 1)
            return Fail("use the interface's simple functions");
        step();
        if (ask("EndUICheck") != 2)
            return Fail("show two popups of one type, and hide and show the interface");
        // Meeting a leader can open their screen too, so they may have to be left twice.
        if (ask("CallLeader") != 1)
            return Fail("call a leader");
        step();
        if (getName() != "LeaderHeadRoot" && getName() != "DiscussionDialog")
            return Fail("show a leader: the screen is " + getName());
        for (int i = 0; i < 10 && !getName().empty(); ++i)
            press(0x1b);
        if (!getName().empty())
            return Fail("leave a leader: the screen is " + getName());
        app.GetInterface()->scripts->DestroyThread(player);
        for (int i = 0; i < 10 && getName() != "GameMenu"; ++i)
            press(0x1b);
        if (!click("MainMenuButton") || !click("Yes"))
            return Fail("leave the game: the screen is " + getName());
        for (int i = 0; i < 10 && getName() != "MainMenu"; ++i)
            step();
        if (getName() != "MainMenu" || app.GetGameScreen())
            return Fail("go from the game to the main menu: the screen is " + getName());
    }

    send(0x10, 0, 0); // the window's close button
    step();
    if (getName() != "ExitConfirm" || !click("No") || !running || getName() != "MainMenu")
        return Fail("ask before the game closes: the screen is " + getName());
    if (!click("ExitButton") || !running || !click("Yes") || running)
        return Fail("end the game");
    for (const std::string& line : s_log) {
        if (line.find("DirectX") != std::string::npos)
            return Fail("draw without errors");
        // These draw the map or change how it is drawn.
        static const char* const needMap[] = {"/MiniMapPanel.lua:6:", "/TerrainPanel.lua:24:", "/PlotHelpManager.lua:349:", "/DebugMode.lua:197:",
            "/DebugMenu.lua:254:"};
        if (std::any_of(std::begin(needMap), std::end(needMap), [&](const char* script) { return line.find(script) != std::string::npos; }))
            continue;
        if (line.find("Runtime Error") != std::string::npos || line.find("could not be called") != std::string::npos)
            return Fail("run the scripts without errors");
    }
    std::printf("Window test: passed\n");
    return 0;
}
