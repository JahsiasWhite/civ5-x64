// Plays AI turns with no graphics, on a map from one of the game's own scripts.
// usage: headless_game <rules.db> <text.db> <Civ V folder> [turns] [seed] [map]
#include "CvGameCoreDLLPCH.h"
#include "CvGameDatabase.h"
#include "CvLocalization.h"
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

// The engine keeps its texts in a second database, attached to the rules.
static bool StartText(Database::Connection& database, const char* path, const std::string& game)
{
    const std::string icu = game + "/Locale/icudt44l.dat";
    const std::wstring wideIcu(icu.begin(), icu.end());
    Database::Results attach;
    return database.Execute(attach, "ATTACH ? AS Localization") && attach.Bind(1, path) && attach.Execute()
        && Localization::Initialize(wideIcu.c_str(), database, "Languages", "en_US", false);
}

static void PrintPlayers()
{
    CvGame& game = GC.getGame();
    std::printf("turn %d, random %u\n", game.getGameTurn(), (unsigned)game.getJonRand().getSeed());
    for (int i = 0; i < MAX_MAJOR_CIVS; ++i) {
        CvPlayer& player = GET_PLAYER((PlayerTypes)i);
        if (!player.isEverAlive())
            continue;
        std::printf("  %-16s %s cities %2d, population %3d, units %3d, technologies %2d, gold %5d, score %4d\n",
            player.getCivilizationShortDescription(), player.isAlive() ? "" : "(dead)",
            player.getNumCities(), player.getTotalPopulation(), player.getNumUnits(),
            GET_TEAM(player.getTeam()).GetTeamTechs()->GetNumTechsKnown(), player.GetTreasury()->GetGold(), player.GetScore());
    }
}

int main(int argc, char** argv)
{
    if (argc < 4) {
        std::printf("usage: headless_game <rules.db> <text.db> <Civ V folder> [turns] [seed] [map]\n");
        return 2;
    }
    const int turns = argc > 4 ? std::atoi(argv[4]) : 50;
    HeadlessGameSettings settings;
    if (argc > 5)
        settings.seed = std::strtoul(argv[5], nullptr, 10);
    if (argc > 6)
        settings.map = argv[6];

    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // Never freed: the DLL still holds queries on it when the program exits.
    alignas(Database::Connection) static char storage[sizeof(Database::Connection)];
    Database::Connection& database = *::new (storage) Database::Connection;
    // As in the engine, the rules are a copy in memory; the DLL adds to them when it starts.
    if (!database.Open(":memory:", 0x8006) || !Database::BinaryIO(argv[1]).Load(database)) {
        std::printf("can't open %s\n", argv[1]);
        return 1;
    }
    const std::string gameFolder = argv[3];
    if (!StartText(database, argv[2], gameFolder)) {
        std::printf("can't read the texts from %s and %s/Locale\n", argv[2], argv[3]);
        return 1;
    }
    DllMain(nullptr, DLL_PROCESS_ATTACH, nullptr);
    ICvGameContext1* context = DllGetGameContext();
    static HeadlessEngine engine;
    const std::string assets = gameFolder + "/Assets";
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
        std::printf("%s wins: %s\n", GET_PLAYER(winner).getCivilizationShortDescription(),
            GC.getVictoryInfo(game.getVictory())->GetDescription());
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
