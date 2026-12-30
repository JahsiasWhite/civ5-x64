#include "headless_game.h"
#include "CvGame.h"
#include "CvGameDatabase.h"
#include "CvMap.h"
#include "CvPlayerAI.h"
#include "CvPreGame.h"
#include "CvTacticalAnalysisMap.h"
#include <random>
#include <vector>

// The game needs a local player. This one only watches.
static const PlayerTypes kWatcher = (PlayerTypes)(MAX_MAJOR_CIVS - 1);

static std::vector<int> Numbers(const char* sql)
{
    std::vector<int> numbers;
    Database::Results results;
    if (GC.GetGameDatabase()->Execute(results, sql)) {
        while (results.Step())
            numbers.push_back(results.GetInt(0));
    }
    return numbers;
}

// std::shuffle's result depends on the library, so x64 and web would differ.
static void Shuffle(std::vector<int>& numbers, std::mt19937& random)
{
    for (size_t i = numbers.size(); i > 1; --i)
        std::swap(numbers[i - 1], numbers[random() % i]);
}

static void SetCivilization(PlayerTypes player, int civilization)
{
    CvPreGame::setCivilization(player, (CivilizationTypes)civilization);
    Database::Results leader;
    if (GC.GetGameDatabase()->Execute(leader,
            "SELECT Leaders.ID FROM Leaders JOIN Civilization_Leaders ON LeaderheadType = Leaders.Type "
            "JOIN Civilizations ON CivilizationType = Civilizations.Type WHERE Civilizations.ID = ?")
        && leader.Bind(1, civilization) && leader.Step())
        CvPreGame::setLeaderHead(player, (LeaderHeadTypes)leader.GetInt(0));
}

// Sets each option the map script offers to its default. Scripts read them by number, from 1.
static int SetMapOptions(lua_State* L)
{
    lua_getglobal(L, "GetMapScriptInfo");
    if (!lua_isfunction(L, -1))
        return 0;
    lua_call(L, 0, 1);
    lua_getfield(L, -1, "CustomOptions");
    if (!lua_istable(L, -1))
        return 0;
    for (int i = 1;; ++i) {
        lua_rawgeti(L, -1, i);
        if (!lua_istable(L, -1))
            return 0;
        lua_getfield(L, -1, "DefaultValue");
        lua_pushinteger(L, i);
        CvPreGame::SetMapOption(lua_tostring(L, -1), lua_tointeger(L, -2));
        lua_pop(L, 3);
    }
}

bool StartHeadlessGame(const HeadlessGameSettings& settings)
{
    std::mt19937 random(settings.seed);
    std::vector<int> civilizations = Numbers("SELECT ID FROM Civilizations WHERE Playable = 1 ORDER BY ID");
    std::vector<int> cityStates = Numbers("SELECT ID FROM MinorCivilizations ORDER BY ID");
    Shuffle(civilizations, random);
    Shuffle(cityStates, random);

    CvPreGame::resetGame();
    CvPreGame::resetPlayers();
    CvPreGame::setGameType(GAME_SINGLE_PLAYER);
    CvPreGame::setMapScriptName(settings.map.c_str());
    CvPreGame::setMapRandomSeed(random());
    CvPreGame::setSyncRandomSeed(random());

    ICvEngineScriptSystem1* scripts = gDLL->GetScriptSystem();
    lua_State* L = scripts->CreateLuaThread("Map options");
    const bool found = scripts->LoadFile(L, settings.map.c_str()) && scripts->CallCFunction(L, SetMapOptions, nullptr);
    scripts->FreeLuaThread(L);
    if (!found)
        return false;

    const int world = GC.getInfoTypeForString(settings.world.c_str());
    if (world < 0)
        return false;
    CvPreGame::setWorldSize((WorldSizeTypes)world, false);
    const int players = settings.players > 0 ? settings.players : CvPreGame::worldInfo().getDefaultPlayers();
    const int states = settings.cityStates >= 0 ? settings.cityStates : CvPreGame::worldInfo().getDefaultMinorCivs();
    if (players >= kWatcher || players >= (int)civilizations.size() || states > MAX_MINOR_CIVS || states > (int)cityStates.size())
        return false;

    for (int i = 0; i < players; ++i) {
        CvPreGame::setSlotStatus((PlayerTypes)i, SS_COMPUTER);
        CvPreGame::setSlotClaim((PlayerTypes)i, SLOTCLAIM_ASSIGNED);
        SetCivilization((PlayerTypes)i, civilizations[i]);
    }
    CvPreGame::setNumMinorCivs(states);
    for (int i = 0; i < states; ++i)
        CvPreGame::setMinorCivType((PlayerTypes)(MAX_MAJOR_CIVS + i), (MinorCivTypes)cityStates[i]);
    CvPreGame::setSlotStatus(kWatcher, SS_OBSERVER);
    CvPreGame::setSlotClaim(kWatcher, SLOTCLAIM_ASSIGNED);
    SetCivilization(kWatcher, civilizations[players]);
    CvPreGame::setActivePlayer(kWatcher);

    CvGame& game = GC.getGame();
    game.init(CvPreGame::handicap(kWatcher));
    if (!game.init2())
        return false;
    CvPreGame::setGameStarted(true);
    game.GetTacticalAnalysisMap()->Init(GC.getMap().numPlots());
    for (int i = 0; i < MAX_PLAYERS; ++i)
        GET_PLAYER((PlayerTypes)i).gameStartInit();
    game.DoGameStarted();
    return true;
}

HeadlessTurn PlayHeadlessTurn()
{
    CvGame& game = GC.getGame();
    const int turn = game.getGameTurn();
    for (int update = 0; update < 10000; ++update) {
        game.update();
        if (game.getGameState() != GAMESTATE_ON)
            return TURN_GAME_WON;
        if (game.getGameTurn() != turn)
            return TURN_PLAYED;
    }
    return TURN_STUCK;
}
