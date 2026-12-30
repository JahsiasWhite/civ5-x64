// Playing turns, frame by frame as the engine does, for the tests that need a running game.
#pragma once
#include "gamecore_run.h"
#include "CvTypes.h"
#include "engine_ref.h"
#include "game_core.h"
#include "game_starter.h"
#include "game_view.h"
#include "not_ported.h"
#include "turn_state.h"
#include <cstring>

static void Log(const char* text)
{
    if (std::strncmp(text, "Map Script: ", 12) == 0)
        return;
    std::printf("  %s\n", text);
    g_passed = false;
}

static const unsigned int g_noSum = 2166136261u;
static unsigned int g_sum = g_noSum;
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

// Plays until the game reaches the turn. False if it gets stuck.
static bool PlayUntil(int last, Totals& totals)
{
    const Ref<ICvGame1> game = Own(DllGetGameContext()->GetGame());
    int frames = 0;
    for (int turn = game->GetGameTurn(); turn < last;) {
        UpdateGameView(0.11f);
        if (++frames > 20000) {
            std::printf("Stuck on turn %d, blocked by %d\n", turn, GET_PLAYER(game->GetActivePlayer()).GetEndTurnBlockingType());
            Check(false, "the turns go on");
            return false;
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
    Turns::NetworkFrame(); // what was sent arrives before anything else happens
    return true;
}

static void StartFixedGame(ICvGameContext1* context)
{
    {
        const Ref<ICvPreGame1> pregame = Own(context->GetPreGame());
        pregame->setMapRandomSeed(1234);
        pregame->setSyncRandomSeed(5678);
    }
    ConnectLocalPlayer(0, "Player");
    StartNewGame();
    EnterGameView();
}
