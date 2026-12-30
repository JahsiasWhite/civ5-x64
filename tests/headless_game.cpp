// Plays AI turns with no graphics, on a map from one of the game's own scripts.
// usage: headless_game <rules.db> <Civ V Assets folder> [turns] [seed] [map]
#include "CvGameCoreDLLPCH.h"
#include "CvGameDatabase.h"
#include "CvMap.h"
#include "CvPlayerAI.h"
#include "CvTeam.h"
#include "headless_engine.h"
#include "headless_game.h"
#include <cstdio>
#include <cstdlib>
#include <new>

extern "C" ICvGameContext1* DllGetGameContext();
BOOL APIENTRY DllMain(HANDLE, DWORD, LPVOID);

static void PrintPlayers()
{
    CvGame& game = GC.getGame();
    std::printf("turn %d, random %u\n", game.getGameTurn(), (unsigned)game.getJonRand().getSeed());
    for (int i = 0; i < MAX_MAJOR_CIVS; ++i) {
        CvPlayer& player = GET_PLAYER((PlayerTypes)i);
        if (!player.isEverAlive())
            continue;
        std::printf("  %-26s %s cities %2d, population %3d, units %3d, technologies %2d, gold %5d, score %4d\n",
            GC.getCivilizationInfo(player.getCivilizationType())->GetType(), player.isAlive() ? "" : "(dead)",
            player.getNumCities(), player.getTotalPopulation(), player.getNumUnits(),
            GET_TEAM(player.getTeam()).GetTeamTechs()->GetNumTechsKnown(), player.GetTreasury()->GetGold(), player.GetScore());
    }
}

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::printf("usage: headless_game <rules.db> <Civ V Assets folder> [turns] [seed] [map]\n");
        return 2;
    }
    const int turns = argc > 3 ? std::atoi(argv[3]) : 50;
    HeadlessGameSettings settings;
    if (argc > 4)
        settings.seed = std::strtoul(argv[4], nullptr, 10);
    if (argc > 5)
        settings.map = argv[5];

    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // Never freed: the DLL still holds queries on it when the program exits.
    alignas(Database::Connection) static char storage[sizeof(Database::Connection)];
    Database::Connection& database = *::new (storage) Database::Connection;
    if (!database.Open(argv[1], 2 /* read, write */)) {
        std::printf("can't open %s\n", argv[1]);
        return 1;
    }
    DllMain(nullptr, DLL_PROCESS_ATTACH, nullptr);
    ICvGameContext1* context = DllGetGameContext();
    static HeadlessEngine engine;
    const std::string assets = argv[2];
    engine.Scripts().SetFolders({assets + "/DLC/Expansion2/Gameplay/Lua", assets + "/Gameplay/Lua", assets + "/Maps"});
    context->SetDLLIFace(&engine);
    static_cast<ICvGameContext2*>(context)->SetEngineUserInterface(engine.UserInterface());
    context->SetGameDatabase(&database);
    context->Init();

    const bool ok = StartHeadlessGame(settings) && engine.Scripts().Errors() == 0;
    if (!ok) {
        std::printf("FAILED: the game doesn't start\n");
        return 1;
    }
    const CvMap& map = GC.getMap();
    std::printf("%s, %dx%d, %d land plots\n", settings.map.c_str(), map.getGridWidth(), map.getGridHeight(), GC.getMap().getLandPlots());
    PrintPlayers();
    int turn = 0;
    HeadlessTurn result = TURN_PLAYED;
    while (turn < turns && result == TURN_PLAYED) {
        result = PlayHeadlessTurn();
        ++turn;
        if (turn % 25 == 0 || turn == turns || result != TURN_PLAYED)
            PrintPlayers();
    }
    if (result == TURN_GAME_WON) {
        CvGame& game = GC.getGame();
        const PlayerTypes winner = GET_TEAM(game.getWinner()).getLeaderID();
        std::printf("%s wins: %s\n", GC.getCivilizationInfo(GET_PLAYER(winner).getCivilizationType())->GetType(),
            GC.getVictoryInfo(game.getVictory())->GetType());
    }
    if (result == TURN_STUCK) {
        std::printf("FAILED: turn %d never ends\n", turn);
        return 1;
    }
    std::printf("Headless game: %d turns played\n", turn);
    context->Uninit();
    DllMain(nullptr, DLL_PROCESS_DETACH, nullptr);
    return 0;
}
