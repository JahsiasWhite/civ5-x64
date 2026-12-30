// Who has finished the turn, as the engine keeps it for each player, and the messages about it.
// Single player only: a message reaches just this machine, on the next NetworkFrame.
#pragma once
#include <functional>

namespace Turns {
// 007d12e0
void Reset();

// 007d3080
void Send(const std::function<void()>& message);
// 007d2370: a player's command, which also takes back the end of the turn.
void SendCommand(const std::function<void()>& command);
// 007d96b0: runs the waiting messages, with the ones they send.
void NetworkFrame();

// From the DLL
void TurnChanged();
void ActivePlayerChanged(PlayerTypes player);
void SendTurnComplete();
bool SendTurnUnready();
void SendAICivsProcessed();
void SendPlayerReady();

bool HasSentTurnComplete();
bool HasReceivedTurnComplete(PlayerTypes player);
bool HasSentAllComplete();
bool HasReceivedAllComplete(PlayerTypes player);
bool AllSlotsReady();
bool AllSlotsSynced();
bool CanAdvanceTurn();
bool HasProcessedAICivs(PlayerTypes player);
int CountProcessedAICivs();
bool AreAICivsProcessed();

// The view of the game drives the end of the turn with these.
bool IsPlayerReady();
bool IsInBarrier();
bool IsTurnSynced();
void SendAllComplete();
void SendLoopBarrier();
}
