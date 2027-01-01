// Starts a new game with the default settings and fixed random seeds, and checks what the DLL made of it.
// usage: gamecore_game <game folder> <databases folder, as a full path>
#include "gamecore_run.h"
#include "CvEnumSerialization.h"
#include "engine_ref.h"
#include "game_starter.h"
#include "not_ported.h"
#include <cstring>
#include <map>
#include <set>

// The map scripts print what they do. Anything else is an error.
static void Log(const char* text)
{
    if (std::strncmp(text, "Map Script: ", 12) == 0)
        return;
    std::printf("  %s\n", text);
    g_passed = false;
}

static unsigned int g_sum = 2166136261u;
static void Add(int value)
{
    for (int i = 0; i < 4; ++i)
        g_sum = (g_sum ^ ((static_cast<unsigned int>(value) >> (8 * i)) & 0xff)) * 16777619u;
}

static void CheckMap(ICvGameContext1* context)
{
    const Ref<ICvMap1> map = Own(context->GetMap());
    std::map<int, int> types;
    int resources = 0;
    for (int i = 0; i < map->NumPlots(); ++i) {
        const Ref<ICvPlot1> plot = Own(map->GetPlotByIndex(i));
        ++types[plot->GetPlotType()];
        resources += plot->GetResourceType() != NO_RESOURCE;
        Add(plot->GetPlotType());
        Add(plot->GetTerrainType());
        Add(plot->GetFeatureType());
        Add(plot->GetResourceType());
    }
    std::printf("Map: %d x %d, %d mountains, %d hills, %d flat, %d water, %d resources\n", map->GetGridWidth(),
        map->GetGridHeight(), types[PLOT_MOUNTAIN], types[PLOT_HILLS], types[PLOT_LAND], types[PLOT_OCEAN], resources);
    Check(map->GetGridWidth() == 66 && map->GetGridHeight() == 42, "the size of a small map");
    Check(types[PLOT_MOUNTAIN] && types[PLOT_HILLS] && types[PLOT_LAND] && types[PLOT_OCEAN] && resources, "a full map");
}

static void CheckPlayers(ICvGameContext1* context)
{
    const Ref<ICvGame1> game = Own(context->GetGame());
    const Ref<ICvPreGame1> pregame = Own(context->GetPreGame());
    const int settler = context->GetInfoTypeForString("UNIT_SETTLER");
    int majors = 0;
    int minors = 0;
    std::set<int> starts;
    for (int i = 0; i < MAX_CIV_PLAYERS; ++i) {
        const PlayerTypes id = static_cast<PlayerTypes>(i);
        const Ref<ICvPlayer1> player = Own(game->GetPlayer(id));
        if (!player->IsAlive())
            continue;
        ++(player->IsMinorCiv() ? minors : majors);
        const Ref<ICvPlot1> start = Own(player->GetStartingPlot());
        Check(start && starts.insert(start->GetPlotIndex()).second, "a starting plot of its own");
        int settlers = 0;
        std::string units;
        int next = 0;
        for (Ref<ICvUnit1> unit = Own(player->FirstUnit(&next)); unit; unit = Own(player->NextUnit(&next))) {
            const int type = unit->GetUnitType();
            settlers += type == settler;
            units += units.empty() ? "" : ", ";
            units += Own(context->GetUnitInfo(static_cast<UnitTypes>(type)))->GetType();
            Add(type);
        }
        Add(i);
        Add(pregame->civilization(id));
        Add(pregame->minorCivType(id));
        Add(start ? start->GetPlotIndex() : -1);
        const std::string name = player->IsMinorCiv()
            ? Own(context->GetMinorCivInfo(pregame->minorCivType(id)))->GetType()
            : Own(context->GetCivilizationInfo(pregame->civilization(id)))->GetType();
        std::printf("%d %s: %s\n", i, name.c_str(), units.c_str());
        Check(settlers == 1, "a settler");
    }
    Check(majors == 6 && minors == 12, "a small map's civilizations and city states");
}

// Selecting a unit notes how many units stand before it on its plot.
static void CheckSelection(ICvGameContext1* context)
{
    const Ref<ICvPlayer1> player = Own(Own(context->GetGame())->GetPlayer(static_cast<PlayerTypes>(0)));
    const Ref<ICvPlot1> plot = Own(player->GetStartingPlot());
    int next = 0;
    CvPlayer& owner = GET_PLAYER(static_cast<PlayerTypes>(0));
    for (CvUnit* unit = owner.firstUnit(&next); unit; unit = owner.nextUnit(&next))
        unit->setXY(plot->GetPlotIndex() % GC.getMap().getGridWidth(), plot->GetPlotIndex() / GC.getMap().getGridWidth());
    ICvUserInterface2* const screen = GC.GetEngineUserInterface();
    int before = 0;
    for (const IDInfo* node = plot->HeadUnitNode(); node; node = plot->NextUnitNode(node)) {
        const Ref<ICvUnit1> unit = Own(player->GetUnit(node->iID));
        screen->selectUnit(unit.get(), true, false, false);
        Check(screen->getOriginalPlotIndex() == plot->GetPlotIndex() && screen->getOriginalPlotCount() == before, "the units before the selected one");
        ++before;
    }
    Check(before > 1, "more than one unit on the first plot");
}

int main(int argc, char** argv)
{
    if (argc != 3)
        return std::printf("usage: gamecore_game <game folder> <databases folder>\n"), 1;
    LOGFILEMGR.DisableLogging(); // as config.ini's default does
    if (!StartEngine(argv[1], argv[2], "gamecore_game"))
        return 1;
    {
        Engine::LuaHost lua(g_databases->m_kRules, Log);
        ICvGameContext1* context = StartDLL(lua, argv[2], "gamecore_game");
        if (!context)
            return 1;
        {
            const Ref<ICvPreGame1> pregame = Own(context->GetPreGame());
            pregame->setMapRandomSeed(1234);
            pregame->setSyncRandomSeed(5678);
        }
        ConnectLocalPlayer(0, "Player");
        StartNewGame();
        Check(Own(context->GetGame())->IsFinalInitialized(), "the game is set up");
        CheckMap(context);
        CheckPlayers(context);
        std::printf("Checksum: %08x\n", g_sum);
        CheckSelection(context);
        for (const auto& message : GetMissedMessages())
            std::printf("Not sent: %s, %d\n", message.first.c_str(), message.second);
        context->Uninit();
    }
    return Finish("New game");
}
