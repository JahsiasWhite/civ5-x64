// The view of the game (Mode_004cf080), read from the original. What it draws isn't ported.
#include "CvGameCoreDLLPCH.h"
#include "ICvDLLUtility.h"
#include "engine_ref.h"
#include "game_core.h"
#include "game_view.h"
#include "not_ported.h"
#include "turn_state.h"

static bool g_inView;
static bool g_started;
static float g_waited; // since the last update of the game's rules

void EnterGameView()
{
    // 004d2f80, without the terrain and the cursor
    ICvGameContext1* context = DllGetGameContext();
    const Ref<ICvGame1> game = Own(context->GetGame());
    MessageNotPorted("StartTerrain");
    context->SetGraphicsInitialized(true);
    for (int i = 0; i < MAX_PLAYERS; ++i)
        Own(game->GetPlayer(static_cast<PlayerTypes>(i)))->SetupGraphical();
    Turns::Reset();
    Turns::SendPlayerReady();
    g_started = false;
    g_inView = true;
}

bool IsInGameView() { return g_inView; }

// Putting the last setup's choices back (00496cc0) isn't ported; a saved game brings its own.
void LeaveGameView()
{
    ICvGameContext1* context = DllGetGameContext();
    const Ref<ICvPreGame1> pregame = Own(context->GetPreGame());
    pregame->setGameStarted(false);
    GetEngineUtility()->reset();
    MessageNotPorted("LeaveGameView");
    ResetEngineInterface();
    pregame->setGameTurn(0);
    const unsigned int sync = pregame->syncRandomSeed() ? pregame->syncRandomSeed() : timeGetTime();
    const unsigned int map = pregame->mapRandomSeed() ? pregame->mapRandomSeed() : timeGetTime();
    pregame->resetGame();
    pregame->resetPlayers();
    pregame->setSyncRandomSeed(sync);
    pregame->setMapRandomSeed(map);
    context->SetGraphicsInitialized(false);
    g_inView = false;
}

// 006cc1b0, without the DLL's own thread
static void UpdateGame()
{
    ICvEngineUtility4* utility = GetEngineUtility();
    utility->GetGameCoreLock();
    Own(DllGetGameContext()->GetGame())->Update();
    utility->ReleaseGameCoreLock();
}

// 004cf3f0, without the benchmark, the camera and the lock against the DLL's thread
static void UpdateTurn(float seconds)
{
    ICvGameContext1* context = DllGetGameContext();
    ICvEngineUtility4* utility = GetEngineUtility();
    if (!Turns::IsInBarrier() && context->IsGraphicsInitialized()) {
        bool wait = utility->IsGameCoreExecuting();
        if (!wait && !Turns::IsTurnSynced() && Turns::AreAICivsProcessed() && Turns::AllSlotsReady()) {
            if (!Turns::HasSentAllComplete()) {
                Turns::SendAllComplete();
            } else if (Own(context->GetGame())->GetNumGameTurnActive() == 0 && Turns::AllSlotsSynced()) {
                Turns::SendLoopBarrier();
                wait = true;
            }
        }
        g_waited += seconds;
        if (g_waited > utility->getSecsPerTurn()) {
            if (!wait)
                UpdateGame();
            g_waited = 0.0f;
        }
    }
    if (context->IsGraphicsInitialized())
        UpdateEngineInterface();
}

void UpdateGameView(float seconds)
{
    Turns::NetworkFrame();
    if (!g_inView)
        return;
    if (!g_started) {
        if (!Turns::IsPlayerReady())
            return;
        GetEngineUtility()->NotifyAILeadersInGame();
        g_started = true;
    }
    if (UpdateLeaderView())
        return;
    UpdateTurn(seconds);
}
