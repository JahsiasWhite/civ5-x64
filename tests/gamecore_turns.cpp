// Starts a game with fixed random seeds and plays some turns, frame by frame as the engine does.
// usage: gamecore_turns <game folder> <databases folder, as a full path>
#include "gamecore_run.h"
#include "CvTypes.h"
#include "engine_ref.h"
#include "game_core.h"
#include "game_starter.h"
#include "game_view.h"
#include "not_ported.h"
#include <cstring>

static const int g_turns = 100;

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

struct Totals {
    int majors = 0, minors = 0, cities = 0, units = 0;
};
static Totals Count(ICvGame1& game)
{
    Totals totals;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        const Ref<ICvPlayer1> player = Own(game.GetPlayer(static_cast<PlayerTypes>(i)));
        if (!player->IsAlive())
            continue;
        const int cities = player->GetNumCities();
        totals.majors += i < MAX_MAJOR_CIVS && cities > 0;
        totals.minors += player->IsMinorCiv() && cities > 0;
        totals.cities += cities;
        Add(i);
        Add(cities);
        Add(player->GetGold());
        int next = 0;
        for (Ref<ICvUnit1> unit = Own(player->FirstUnit(&next)); unit; unit = Own(player->NextUnit(&next))) {
            ++totals.units;
            Add(unit->GetUnitType());
            Add(unit->GetX());
            Add(unit->GetY());
            Add(unit->GetDamage());
        }
    }
    Add(static_cast<int>(Own(game.GetRandomNumberGenerator())->GetSeed()));
    return totals;
}

// Founds a city, takes the first technology, policy, belief and building there are, and lets the units find their own work.
static void PlayTurn()
{
    CvPlayer& player = GET_PLAYER(GC.getGame().getActivePlayer());
    int next = 0;
    if (player.getNumCities() > 0 && player.GetPlayerTechs()->GetCurrentResearch() == NO_TECH) {
        for (int i = 0; i < GC.getNumTechInfos(); ++i) {
            if (player.GetPlayerTechs()->CanResearch(static_cast<TechTypes>(i))) {
                gDLL->sendResearch(static_cast<TechTypes>(i), 0, NO_PLAYER, false);
                break;
            }
        }
    }
    if (player.GetEndTurnBlockingType() == ENDTURN_BLOCKING_POLICY) {
        CvPlayerPolicies* policies = player.GetPlayerPolicies();
        for (int i = 0; i < GC.getNumPolicyInfos(); ++i) {
            if (policies->CanAdoptPolicy(static_cast<PolicyTypes>(i))) {
                gDLL->sendUpdatePolicies(true, i, true);
                return;
            }
        }
        for (int i = 0; i < GC.getNumPolicyBranchInfos(); ++i) {
            if (policies->CanUnlockPolicyBranch(static_cast<PolicyBranchTypes>(i))) {
                gDLL->sendUpdatePolicies(false, i, true);
                return;
            }
        }
    }
    if (player.GetEndTurnBlockingType() == ENDTURN_BLOCKING_FOUND_PANTHEON)
        gDLL->SendFoundPantheon(player.GetID(), GC.getGame().GetGameReligions()->GetAvailablePantheonBeliefs().front());
    for (CvCity* city = player.firstCity(&next); city; city = player.nextCity(&next)) {
        if (city->isProduction())
            continue;
        int choice = 0;
        while (choice < GC.getNumBuildingInfos() && !city->canConstruct(static_cast<BuildingTypes>(choice)))
            ++choice;
        if (choice < GC.getNumBuildingInfos()) {
            gDLL->sendPushOrder(city->GetID(), ORDER_CONSTRUCT, choice, false, false, false);
            continue;
        }
        for (choice = 0; choice < GC.getNumUnitInfos(); ++choice) {
            CvUnitEntry* unit = GC.getUnitInfo(static_cast<UnitTypes>(choice));
            if (unit && unit->GetCombat() > 0 && city->canTrain(static_cast<UnitTypes>(choice))) {
                gDLL->sendPushOrder(city->GetID(), ORDER_TRAIN, choice, false, false, false);
                break;
            }
        }
    }
    for (CvUnit* unit = player.firstUnit(&next); unit; unit = player.nextUnit(&next)) {
        if (!unit->ReadyToMove())
            continue;
        if (unit->canFound(unit->plot()))
            gDLL->sendPushMission(unit->GetID(), CvTypes::getMISSION_FOUND(), -1, -1, 0, false);
        else if (unit->CanAutomate(AUTOMATE_EXPLORE))
            gDLL->sendDoCommand(unit->GetID(), COMMAND_AUTOMATE, AUTOMATE_EXPLORE, -1, false);
        else if (unit->CanAutomate(AUTOMATE_BUILD))
            gDLL->sendDoCommand(unit->GetID(), COMMAND_AUTOMATE, AUTOMATE_BUILD, -1, false);
        else
            gDLL->sendPushMission(unit->GetID(), CvTypes::getMISSION_SKIP(), -1, -1, 0, false);
    }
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
        {
            const Ref<ICvPreGame1> pregame = Own(context->GetPreGame());
            pregame->setMapRandomSeed(1234);
            pregame->setSyncRandomSeed(5678);
        }
        ConnectLocalPlayer(0, "Player");
        StartNewGame();
        EnterGameView();
        const Ref<ICvGame1> game = Own(context->GetGame());
        Totals totals;
        int frames = 0;
        for (int turn = game->GetGameTurn(); turn < g_turns;) {
            UpdateGameView(0.11f);
            if (++frames > 20000) {
                std::printf("Stuck on turn %d, blocked by %d\n", turn, GET_PLAYER(game->GetActivePlayer()).GetEndTurnBlockingType());
                Check(false, "the turns go on");
                break;
            }
            if (game->GetGameTurn() != turn) {
                turn = game->GetGameTurn();
                totals = Count(*game);
                std::printf("Turn %d: %d cities, %d units, checksum %08x\n", turn, totals.cities, totals.units, g_sum);
            }
            const Ref<ICvPlayer1> player = Own(game->GetPlayer(game->GetActivePlayer()));
            if (GC.GetEngineUserInterface()->isDiploActive())
                LeaveLeader();
            if (player->IsTurnActive() && !gDLL->HasSentTurnComplete())
                PlayTurn();
            if (GC.GetEngineUserInterface()->canEndTurn())
                GC.getGame().doControl(CONTROL_ENDTURN);
        }
        Check(totals.majors == 6 && totals.minors == 12, "every civilization and city state has a city");
        for (const auto& message : GetMissedMessages())
            std::printf("Not sent: %s, %d\n", message.first.c_str(), message.second);
        context->Uninit();
    }
    return Finish("Turns");
}
