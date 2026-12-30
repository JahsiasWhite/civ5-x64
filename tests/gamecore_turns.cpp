// Starts a game with fixed random seeds and plays some turns, frame by frame as the engine does.
// usage: gamecore_turns <game folder> <databases folder, as a full path>
#include "gamecore_play.h"

static const int g_turns = 100;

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
        for (const auto& message : GetMissedMessages())
            std::printf("Not sent: %s, %d\n", message.first.c_str(), message.second);
        context->Uninit();
    }
    return Finish("Turns");
}
