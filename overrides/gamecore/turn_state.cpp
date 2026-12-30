// The engine's turn state, read from the original. What only a network game uses is left out.
#include "CvGameCoreDLLPCH.h"
#include "ICvDLLUtility.h"
#include "engine_ref.h"
#include "game_core.h"
#include "not_ported.h"
#include "turn_state.h"
#include <algorithm>
#include <deque>

namespace Turns {
struct Slot {
    int m_iAICivsTurn = -1;
    bool m_bTurnComplete = false;
    int m_iAllCompleteTurn = -1;
};
static Slot g_slots[MAX_PLAYERS];
static bool g_sentTurnComplete;
static bool g_sentAllComplete;
static bool g_sentUnready;
static bool g_inBarrier;
static bool g_playerReady;
static int g_syncedTurn = -1;
static int g_aiCivsTurn = -1;
static int g_lastStartTurn = -1;
static std::deque<std::function<void()>> g_messages;

static Ref<ICvPreGame1> PreGame() { return Own(DllGetGameContext()->GetPreGame()); }
static Ref<ICvGame1> Game() { return Own(DllGetGameContext()->GetGame()); }
static int GameTurn() { return Game()->GetGameTurn(); }
static bool IsNetwork() { return PreGame()->isNetworkMultiplayerGame(); }

// 007bdc00
static void LogMessage(const char* message) { GetEngineUtility()->netMessageDebugLog(message); }

static void ClearDeltas()
{
    const Ref<ICvNetworkSyncronization1> sync = Own(DllGetGameContext()->GetNetworkSyncronizer());
    sync->ClearCityDeltas();
    sync->ClearPlayerDeltas();
    sync->ClearPlotDeltas();
    sync->ClearRandomDeltas();
    sync->ClearUnitDeltas();
}

void Reset()
{
    std::fill(std::begin(g_slots), std::end(g_slots), Slot());
    g_sentTurnComplete = g_sentAllComplete = g_sentUnready = false;
    g_syncedTurn = -1;
}

void Send(const std::function<void()>& message) { g_messages.push_back(message); }

void NetworkFrame()
{
    while (!g_messages.empty()) {
        const std::function<void()> message = g_messages.front();
        g_messages.pop_front();
        message();
    }
}

// 007d2ad0
static void SetTurnComplete(PlayerTypes player, bool complete)
{
    const Ref<ICvGame1> game = Game();
    if (game->IsGameMultiPlayer() && Own(game->GetPlayer(player))->IsHuman())
        NotPorted("SetTurnComplete in multiplayer");
    g_slots[player].m_bTurnComplete = complete;
}

// 007d1970
static void ResetSlot(PlayerTypes player, bool sent)
{
    if (player == Game()->GetActivePlayer())
        g_sentTurnComplete = sent;
    SetTurnComplete(player, false);
}

// 007d1340
void TurnChanged()
{
    g_sentTurnComplete = g_sentAllComplete = g_sentUnready = false;
    for (Slot& slot : g_slots)
        slot.m_bTurnComplete = false;
}

// 007d22c0
void ActivePlayerChanged(PlayerTypes player)
{
    if (player == NO_PLAYER || !Own(Game()->GetPlayer(player))->IsHuman() || !PreGame()->isHotSeatGame())
        return;
    g_sentTurnComplete = g_sentUnready = false;
}

// 007d2400
void SendTurnComplete()
{
    const PlayerTypes player = Game()->GetActivePlayer();
    if (player == NO_PLAYER || g_sentTurnComplete)
        return;
    ResetSlot(player, true);
    // 007d06e0
    Send([player] {
        SetTurnComplete(player, true);
        MessageNotPorted("TurnComplete");
    });
}

// 007d1ef0: takes the end of the turn back, unless it is too late.
bool SendTurnUnready()
{
    const Ref<ICvGame1> game = Game();
    const PlayerTypes id = game->GetActivePlayer();
    if (id == NO_PLAYER)
        return false;
    const Ref<ICvPlayer1> player = Own(game->GetPlayer(id));
    if (const Ref<ICvPlayer2> player2 = Own(player->QueryInterface<ICvPlayer2>())) {
        if (!player2->IsTurnActive() || player2->HasTurnTimerExpired() || (!player2->IsSimultaneousTurns() && IsNetwork()))
            return false;
    } else if (game->HasTurnTimerExpired()) {
        return false;
    }
    if (g_sentAllComplete && IsNetwork())
        return false;
    if (g_sentUnready)
        return true;
    // 007d0820
    Send([id] {
        SetTurnComplete(id, false);
        if (id == Game()->GetActivePlayer())
            g_sentUnready = false;
        MessageNotPorted("TurnUnready");
    });
    g_sentUnready = true;
    ResetSlot(id, false);
    g_sentAllComplete = false;
    return true;
}

void SendCommand(const std::function<void()>& command)
{
    if (g_sentTurnComplete && !g_sentUnready)
        SendTurnUnready();
    Send(command);
}

void SendAICivsProcessed()
{
    const PlayerTypes player = Game()->GetActivePlayer();
    const int turn = GameTurn();
    // 007cb2b0
    Send([player, turn] {
        g_slots[player].m_iAICivsTurn = turn;
        if (IsNetwork())
            NotPorted("AICivsProcessed in a network game");
        g_aiCivsTurn = GameTurn();
    });
}

void SendPlayerReady()
{
    g_playerReady = false;
    // 007c7bb0
    Send([] {
        const Ref<ICvGame1> game = Game();
        game->DoGameStarted();
        game->SendPlayerOptions(true);
        ClearDeltas();
        g_playerReady = true;
    });
}

bool HasSentTurnComplete() { return Game()->GetActivePlayer() != NO_PLAYER && g_sentTurnComplete; }
bool HasReceivedTurnComplete(PlayerTypes player) { return g_slots[player].m_bTurnComplete; }
bool HasSentAllComplete() { return g_sentAllComplete; }
// 007d2c20
bool HasReceivedAllComplete(PlayerTypes player) { return g_slots[player].m_iAllCompleteTurn == GameTurn(); }

// 007d1420
bool AllSlotsReady()
{
    if (IsNetwork())
        NotPorted("AllSlotsReady in a network game");
    return true;
}
// 007d1540
bool AllSlotsSynced()
{
    if (IsNetwork())
        NotPorted("AllSlotsSynced in a network game");
    return true;
}
// 007d21a0
bool CanAdvanceTurn() { return AllSlotsReady() && AllSlotsSynced(); }

// 007d1b00
bool HasProcessedAICivs(PlayerTypes player) { return g_slots[player].m_iAICivsTurn == GameTurn(); }
// 007d1b60 counts the connected humans. Here that is the active player.
int CountProcessedAICivs()
{
    const PlayerTypes player = Game()->GetActivePlayer();
    return player != NO_PLAYER && Own(Game()->GetPlayer(player))->IsHuman() && HasProcessedAICivs(player);
}
// 007c9110
bool AreAICivsProcessed() { return g_aiCivsTurn == GameTurn(); }

bool IsPlayerReady() { return g_playerReady; }
bool IsInBarrier() { return g_inBarrier; }
bool IsTurnSynced() { return g_syncedTurn == GameTurn(); }

static void QueueAllComplete(PlayerTypes player)
{
    // 007d07e0
    Send([player] {
        Own(Game()->GetPlayer(player))->SetBusyUnitUpdatesRemaining(600);
        g_slots[player].m_iAllCompleteTurn = GameTurn();
        MessageNotPorted("TurnAllComplete");
    });
}

// 007d1740
void SendAllComplete()
{
    if (g_sentAllComplete)
        return;
    const Ref<ICvGame1> game = Game();
    const PlayerTypes player = game->GetActivePlayer();
    if (player != NO_PLAYER) {
        MessageNotPorted("StartTurnAllComplete");
        game->EndTurnTimerReset();
        g_lastStartTurn = game->GetGameTurn();
        QueueAllComplete(player);
    }
    g_sentAllComplete = true;
}

// 007c9010
static void LeaveBarrier()
{
    g_aiCivsTurn = -1;
    LogMessage("NetLoopBarrier EXIT");
    g_inBarrier = false;
    g_syncedTurn = GameTurn();
    ClearDeltas();
}

// 007d0ce0 and 007d0960, for the only player. Its random numbers are a copy of the game's own.
static void CheckRandom(PlayerTypes player, unsigned int id)
{
    ICvGameContext1* context = DllGetGameContext();
    const bool same = context->RandomNumberGeneratorSyncCheck(player, Own(context->GetRandomNumberGenerator(id)).get(), false);
    context->DestroyRandomNumberGenerator(id);
    if (!same)
        NotPorted("Resynchronizing the game");
    const Ref<ICvNetworkSyncronization1> sync = Own(context->GetNetworkSyncronizer());
    sync->ClearPlotDeltas();
    sync->ClearCityDeltas();
    sync->ClearUnitDeltas();
    sync->ClearPlayerDeltas();
    Send(LeaveBarrier);
}

// 007c7a20
static void EnterBarrier(PlayerTypes player)
{
    GetEngineUtility()->AutoSave(false, false);
    ICvGameContext1* context = DllGetGameContext();
    const unsigned int id = context->CreateRandomNumberGenerator();
    Own(context->GetRandomNumberGenerator(id))->CopyFrom(Own(Game()->GetRandomNumberGenerator()).get());
    Send([player, id] { CheckRandom(player, id); });
    GetEngineUtility()->PublishEraChanges();
}

// 007d0880
void SendLoopBarrier()
{
    const PlayerTypes player = Game()->GetActivePlayer();
    if (g_lastStartTurn != GameTurn())
        QueueAllComplete(player);
    g_inBarrier = true;
    LogMessage("NetLoopBarrier ENTER");
    Send([player] { EnterBarrier(player); });
}
}
