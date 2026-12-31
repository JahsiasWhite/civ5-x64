// Starts a game with fixed random seeds and plays some turns, frame by frame as the engine does.
// Then the game ends, and leaves a replay and a place in the hall of fame.
// usage: gamecore_turns <game folder> <databases folder, as a full path>
#include "gamecore_play.h"
#include "FFileStream.h"
#include "FFileSystem.h"

static const int g_turns = 100;

static void EndGame(const std::string& folder)
{
    const std::string replays = folder + "/Replays";
    const std::string hallOfFame = replays + "/HallOfFameDatabase.db";
    for (const std::string& file : Engine::ListFolder(replays, "*.Civ5Replay"))
        FFILESYSTEM.Delete(file.c_str());
    FFILESYSTEM.Delete(hallOfFame.c_str());
    const auto countWins = [&] {
        Database::Connection database;
        Database::Results results;
        return database.Open(hallOfFame.c_str(), 0x8002)
            && database.Execute(results, "select count(*) from Victories where VictoryType = 'VICTORY_TIME' and WinningTurn = 101 "
                "and PlayerHandicapType is not null and WinningTeamLeaderCivilizationType is not null and GameEndTime > 0", -1)
            && results.Step() ? results.GetInt(0) : 0;
    };

    CvGame& game = GC.getGame();
    game.setMaxTurns(g_turns + 1);
    game.setEstimateEndTurn(g_turns + 1);
    Totals totals;
    PlayUntil(g_turns + 1, totals);
    Check(game.getGameState() == GAMESTATE_OVER && game.getWinner() != NO_TEAM, "the game ends");
    Check(countWins() == 1, "the hall of fame");

    const std::vector<std::string> files = Engine::ListFolder(replays, "*_0101*_0.Civ5Replay");
    Check(files.size() == 1, "the replay");
    if (files.empty())
        return;
    FFileStream stream;
    char magic[4] = {};
    int version = 0, turn = 0;
    std::string appVersion, appBuild;
    Check(stream.Open(files[0].c_str(), FIFile::modeRead), "the replay opens");
    stream.ReadIt(sizeof(magic), magic);
    stream >> version >> appVersion >> appBuild >> turn;
    Check(std::memcmp(magic, "CIV5", 4) == 0 && version == 1 && turn == g_turns + 1, "the replay's start");
    stream.Close();
    game.saveReplay();
    Check(Engine::ListFolder(replays, "*_0101*_1.Civ5Replay").size() == 1 && countWins() == 2, "a second replay");
}

int main(int argc, char** argv)
{
    if (argc != 3)
        return std::printf("usage: gamecore_turns <game folder> <databases folder>\n"), 1;
    LOGFILEMGR.DisableLogging(); // as config.ini's default does
    if (!StartEngine(argv[1], argv[2], "gamecore_turns"))
        return 1;
    {
        Engine::LuaHost lua(g_databases->m_kRules, Log);
        ICvGameContext1* context = StartDLL(lua, argv[2], "gamecore_turns");
        if (!context)
            return 1;
        StartFixedGame(context);
        Totals totals;
        PlayUntil(g_turns, totals);
        Check(totals.majors == 6 && totals.minors == 12, "every civilization and city state has a city");
        // The one at the start, the first turn's and the last five
        Check(Engine::ListFolder(std::string(argv[2]) + "/gamecore_turns/Saves/single/auto", "AutoSave_*").size() == 7, "the automatic saves");
        // Asked when nobody is winning; this crashed on x64.
        GET_TEAM(GC.getGame().getActiveTeam()).isHasMet(NO_TEAM);
        EndGame(std::string(argv[2]) + "/gamecore_turns");
        for (const auto& message : GetMissedMessages())
            std::printf("Not sent: %s, %d\n", message.first.c_str(), message.second);
        context->Uninit();
    }
    return Finish("Turns");
}
