// What the gameplay DLL asks of the engine (CvEngineUtilityImpl, table 009854a0), read from the original.
// The network, graphics, sound and interface aren't ported: what needs them stops with NotPorted. Steam is never there.
#include "CvGameCoreDLLPCH.h"
#include "CvEnumSerialization.h"
#include "FILogFile.h"
#include "ICvDLLUtility.h"
#include "engine_ref.h"
#include "game_core.h"
#include "game_saver.h"
#include "hall_of_fame.h"
#include "interface_state.h"
#include "screen_libs.h"
#include "screen_events.h"
#include "turn_state.h"
#include "../include/Engine/Packages.h"
#include <algorithm>
#include <map>
#include <memory>

static bool g_netMessageLog;
void SetNetMessageLog(bool on) { g_netMessageLog = on; }

// The settings are kept, but the DLL's own thread isn't ported: everything runs on the caller's.
static bool g_threading;
static bool g_threadUsesJobManager;
void SetGameCoreThreading(bool on, bool usesJobManager)
{
    g_threading = on;
    g_threadUsesJobManager = usesJobManager;
}

// The lock on the DLL
static DWORD g_lockOwner;
static volatile LONG g_lockCount;
static CRITICAL_SECTION* GetSection()
{
    static CRITICAL_SECTION* const lock = [] {
        static CRITICAL_SECTION section;
        InitializeCriticalSection(&section);
        return &section;
    }();
    return lock;
}
static void Locked()
{
    InterlockedIncrement(&g_lockCount);
    g_lockOwner = GetCurrentThreadId();
}
// 006c7ce0
static void Lock()
{
    EnterCriticalSection(GetSection());
    Locked();
}
// f_006c7d10
static bool TryLock()
{
    if (!TryEnterCriticalSection(GetSection()))
        return false;
    Locked();
    return true;
}
// f_006c7d40
static bool HasLock() { return GetCurrentThreadId() == g_lockOwner; }
// 006c7d60
static void Unlock()
{
    if (!HasLock())
        return;
    InterlockedDecrement(&g_lockCount);
    if (g_lockCount == 0)
        g_lockOwner = 0;
    LeaveCriticalSection(GetSection());
}

static Ref<ICvPreGame1> PreGame() { return Own(DllGetGameContext()->GetPreGame()); }
static Ref<ICvGame1> Game() { return Own(DllGetGameContext()->GetGame()); }
static Ref<ICvPlayer1> Player(PlayerTypes player) { return Own(Game()->GetPlayer(player)); }

// These do nothing until the game is set up; then they only tell the graphics or the interface.
static void MessageInGame(const char* name)
{
    if (Game()->IsFinalInitialized())
        MessageNotPorted(name);
}

static void SendInGame(const char* name, const std::vector<EventValue>& values = {})
{
    if (Game()->IsFinalInitialized())
        SendToScreens(name, values);
}

static void Message(const std::function<void(ICvNetMessageHandler3&)>& message, bool isCommand)
{
    const auto run = [message] {
        const Ref<ICvNetMessageHandler1> handler = Own(DllGetGameContext()->GetNetMessageHandler());
        message(*Own(handler->QueryInterface<ICvNetMessageHandler3>()));
    };
    if (isCommand)
        Turns::SendCommand(run);
    else
        Turns::Send(run);
}
// A player's command, which takes back the end of the turn
static void SendCommand(const std::function<void(ICvNetMessageHandler3&)>& command) { Message(command, true); }
static void Broadcast(const std::function<void(ICvNetMessageHandler3&)>& message) { Message(message, false); }
// The active player, if there is one
static void SendCommand(const std::function<void(ICvNetMessageHandler3&, PlayerTypes)>& command)
{
    const PlayerTypes player = Game()->GetActivePlayer();
    if (player != NO_PLAYER)
        Message([=](ICvNetMessageHandler3& handler) { command(handler, player); }, true);
}
static void Broadcast(const std::function<void(ICvNetMessageHandler3&, PlayerTypes)>& message)
{
    const PlayerTypes player = Game()->GetActivePlayer();
    if (player != NO_PLAYER)
        Message([=](ICvNetMessageHandler3& handler) { message(handler, player); }, false);
}

// A copy of the deal goes with the message.
static void SendDeal(PlayerTypes from, PlayerTypes to, ICvDeal1* deal, const std::function<void(ICvDealAI1&, ICvDeal1*)>& accept)
{
    const int id = Own(Game()->GetGameDeals())->CreateDeal();
    if (const Ref<ICvDeal1> copy = Own(Own(Game()->GetGameDeals())->GetDeal(id)))
        copy->CopyFrom(deal);
    Turns::SendCommand([=] {
        ICvUserInterface2* userInterface = CreateEngineInterface();
        if (from == Game()->GetActivePlayer() && userInterface->IsDealInTransit())
            userInterface->SetDealInTransit(false);
        const Ref<ICvGameDeals1> deals = Own(Game()->GetGameDeals());
        accept(*Own(Player(to)->GetDealAI()), Own(deals->GetDeal(id)).get());
        deals->DestroyDeal(id);
    });
}

void SendDealFinalized(PlayerTypes from, PlayerTypes to, bool accepted)
{
    const PlayerTypes active = Game()->GetActivePlayer();
    Broadcast([=](ICvNetMessageHandler3& handler) { handler.ResponsePlayerDealFinalized(from, to, active, accepted); });
}

// 007d3270
static void LogNetMessage(const std::string& message)
{
    if (LOGFILEMGR.IsLoggingEnabled())
        LOGFILEMGR.GetLog("net_message_debug.log", 0)->DebugMsg(message.c_str());
}

class EngineUtility : public ICvEngineUtility4 {
public:
    EngineUtility()
    {
        reset();
        std::fill(std::begin(m_asResources), std::end(m_asResources), static_cast<short>(-1));
    }

    void* DLLCALL QueryInterface(GUID id) override
    {
        if (id != ICvUnknown::GetInterfaceId() && id != ICvEngineUtility1::GetInterfaceId()
            && id != ICvEngineUtility2::GetInterfaceId() && id != ICvEngineUtility3::GetInterfaceId()
            && id != ICvEngineUtility4::GetInterfaceId())
            return nullptr;
        ++m_iReferences;
        return this;
    }

    // Without a network session, there is no host and nobody is connected.
    CvDLLInterfaceIFaceBase* getInterfaceIFace() override { NotPorted("getInterfaceIFace"); }
    ICvEngineScriptSystem1* GetScriptSystem() override { return GetEngineScriptSystem(); }
    void reset() override { std::fill(std::begin(m_aiState), std::end(m_aiState), -1); }
    void DoMapSetup(int iWorldNumPlots) override;
    void DoTurn() override {}
    bool IsHost() const override { return false; }
    bool IsPlayerConnected(PlayerTypes) override { return false; }
    Database::Connection* GetModsDatabase() override { return GetGameCoreOwner().m_pModsDatabase; }
    bool IsModActivated(const char* id) override;
    bool IsModActivated(const char* id, int version) override;
    bool IsDLCValid(const GUID& kID) const override;
    int getAssignedNetworkID(int iPlayerID) override { return PreGame()->netID(static_cast<PlayerTypes>(iPlayerID)); }
    bool IsPitbossHost() const override { return false; }
    CvString GetPitbossSmtpHost() const override { return ""; }
    CvString GetPitbossSmtpLogin() const override { return ""; }
    CvString GetPitbossSmtpPassword() const override { return ""; }
    CvString GetPitbossEmail() const override { return ""; }
    void netMessageDebugLog(const std::string & logMessage) const override { LogNetMessage(logMessage); }
    void sendPlayerInfo(PlayerTypes) override { NotPorted("sendPlayerInfo"); }
    void sendGameInfo(const CvString&, const CvString&) override {}
    void sendPlayerOption(PlayerOptionTypes eOption, bool bValue) override;
    void sendExtendedGame() override
    {
        Broadcast([=](ICvNetMessageHandler3& handler, PlayerTypes player) { handler.ResponseExtendedGame(player); });
    }
    void SendFoundPantheon(PlayerTypes ePlayer, BeliefTypes eBelief) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler) { handler.ResponseFoundPantheon(ePlayer, eBelief); });
    }
    void SendFoundReligion(PlayerTypes ePlayer, ReligionTypes eReligion, const char* szCustomName, BeliefTypes eBelief1,
        BeliefTypes eBelief2, BeliefTypes eBelief3, BeliefTypes eBelief4, int iCityX, int iCityY) override
    {
        const CvString name = szCustomName ? szCustomName : "";
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseFoundReligion(ePlayer, eReligion, name.c_str(), eBelief1, eBelief2, eBelief3, eBelief4, iCityX,
                iCityY); });
    }
    void SendEnhanceReligion(PlayerTypes ePlayer, ReligionTypes eReligion, const char* szCustomName, BeliefTypes eBelief1,
        BeliefTypes eBelief2, int iCityX, int iCityY) override
    {
        const CvString name = szCustomName ? szCustomName : "";
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseEnhanceReligion(ePlayer, eReligion, name.c_str(), eBelief1, eBelief2, iCityX, iCityY); });
    }
    void SendMoveSpy(PlayerTypes ePlayer, int iSpyIndex, int iTargetPlayer, int iTargetCity, bool bAsDiplomat) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseMoveSpy(ePlayer, iSpyIndex, iTargetPlayer, iTargetCity, bAsDiplomat); });
    }
    void SendStageCoup(PlayerTypes eSpyPlayer, int iSpyIndex) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler) { handler.ResponseStageCoup(eSpyPlayer, iSpyIndex); });
    }
    void SendFaithPurchase(PlayerTypes ePlayer, FaithPurchaseTypes eFaithPurchaseType, int iFaithPurchaseIndex) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseFaithPurchase(ePlayer, eFaithPurchaseType, iFaithPurchaseIndex); });
    }
    void sendAutoMoves() override { SendCommand([](ICvNetMessageHandler3&, PlayerTypes) {}); }
    void sendTurnComplete() override { Turns::SendTurnComplete(); }
    bool HasSentTurnComplete() override { return Turns::HasSentTurnComplete(); }
    bool HasReceivedTurnComplete(PlayerTypes eID) override { return Turns::HasReceivedTurnComplete(eID); }
    bool HasSentTurnAllComplete() override { return Turns::HasSentAllComplete(); }
    bool HasReceivedTurnAllComplete(PlayerTypes eID) override { return Turns::HasReceivedAllComplete(eID); }
    bool HasReceivedTurnAllCompleteFromAllPlayers() override { return Turns::AllSlotsSynced(); }
    bool sendTurnUnready() override { return Turns::SendTurnUnready(); }
    // 006ca120
    void sendPushMission(int iUnitID, MissionTypes eMission, int iData1, int iData2, int iFlags, bool bShift) override
    {
        const PlayerTypes active = Game()->GetActivePlayer();
        if (active == NO_PLAYER)
            return;
        const Ref<ICvUnit1> unit = Own(Player(active)->GetUnit(iUnitID));
        if (!bShift && (!unit || unit->IsBusy()))
            return;
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponsePushMission(player, iUnitID, eMission, iData1, iData2, iFlags, bShift); });
    }
    void sendAutoMission(int iUnitID) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player) { handler.ResponseAutoMission(player, iUnitID); });
    }
    void sendDoCommand(int iUnitID, CommandTypes eCommand, int iData1, int iData2, bool bAlt) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseDoCommand(player, iUnitID, eCommand, iData1, iData2, bAlt); });
    }
    void sendPushOrder(int iCityID, OrderTypes eOrder, int iData, bool bAlt, bool bShift, bool bCtrl) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseCityPushOrder(player, iCityID, eOrder, iData, bAlt, bShift, bCtrl); });
    }
    void sendPopOrder(int iCity, int iNum) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player) { handler.ResponseCityPopOrder(player, iCity, iNum); });
    }
    void sendSwapOrder(int iCity, int iNum0) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player) { handler.ResponseCitySwapOrder(player, iCity, iNum0); });
    }
    void sendPurchase(int iCity, UnitTypes eUnitType, BuildingTypes eBuildingType, ProjectTypes eProjectType) override
        { sendPurchase(iCity, eUnitType, eBuildingType, eProjectType, NO_YIELD); }
    void sendDoTask(int iCity, TaskTypes eTask, int iData1, int iData2, bool bOption, bool bAlt, bool bShift,
        bool bCtrl) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseCityDoTask(player, iCity, eTask, iData1, iData2, bOption, bAlt, bShift, bCtrl); });
    }
    void sendResearch(TechTypes eTech, int iDiscover, PlayerTypes ePlayerToStealFrom, bool bShift) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseResearch(player, eTech, iDiscover, ePlayerToStealFrom, bShift); });
    }
    void sendChat(const CvString&, ChatTargetTypes, PlayerTypes) override { NotPorted("sendChat"); }
    void sendPing(int, int) override { NotPorted("sendPing"); }
    void sendPause(int) override { NotPorted("sendPause"); }
    void sendChangeWar(TeamTypes iRivalTeam, bool bWar) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseChangeWar(player, iRivalTeam, bWar); });
    }
    void sendIgnoreWarning(TeamTypes iRivalTeam) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseIgnoreWarning(player, iRivalTeam); });
    }
    void SendPledgeMinorProtection(PlayerTypes eMinor, bool bValue) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponsePledgeMinorProtection(player, eMinor, bValue, false); });
    }
    void SendMinorNoUnitSpawning(PlayerTypes eMinor, bool bValue) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseMinorNoUnitSpawning(player, eMinor, bValue); });
    }
    void SendLiberateMinor(PlayerTypes eMinor, int iCityID) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseLiberatePlayer(player, eMinor, iCityID); });
    }
    void sendUpdatePolicies(bool bNOTPolicyBranch, int iID, bool bValue) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseUpdatePolicies(player, bNOTPolicyBranch, iID, bValue); });
    }
    void SendDiploVote(PlayerTypes eVotePlayer) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseDiploVote(player, eVotePlayer); });
    }
    void sendLaunch(PlayerTypes ePlayer, VictoryTypes eVictory) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler, PlayerTypes) { handler.ResponseLaunchSpaceship(ePlayer, eVictory); });
    }
    void sendAdvancedStartAction(AdvancedStartActionTypes, PlayerTypes, int, int, int, bool) override {}
    void sendMinorCivQuestNoInterest(PlayerTypes, bool) override {}
    void sendMinorCivQuestCompleted(PlayerTypes, bool) override {}
    void sendMinorCivIntrusion(PlayerTypes, int) override {}
    // The message does nothing when it arrives
    void sendMinorCivEnterTerritory(PlayerTypes) override { SendCommand([](ICvNetMessageHandler3&, PlayerTypes) {}); }
    void sendBarbarianRansom(int iOptionChosen, int iUnitID) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseBarbarianRansom(player, iOptionChosen, iUnitID); });
    }
    void sendGiftUnit(PlayerTypes eMinor, int iUnitID) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseGiftUnit(player, eMinor, iUnitID); });
    }
    void sendReturnCivilian(bool bReturn, PlayerTypes ePlayer, int iUnitID) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseReturnCivilian(player, ePlayer, iUnitID, bReturn); });
    }
    void SendUpdateCityCitizens(int iCityID) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseUpdateCityCitizens(player, iCityID); });
    }
    void SendSellBuilding(int iCityID, BuildingTypes eBuilding) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseSellBuilding(player, iCityID, eBuilding); });
    }
    void SendRenameCity(int iCityID, CvString szName) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseRenameCity(player, iCityID, szName.c_str()); });
    }
    void SendRenameUnit(int iUnitID, CvString szName) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseRenameUnit(player, iUnitID, szName.c_str()); });
    }
    void sendPlayerHurry(HurryTypes) override {}
    void sendSwapUnits(int iUnitID, MissionTypes eMission, int iData1, int iData2, int iFlags, bool bShift) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseSwapUnits(player, iUnitID, eMission, iData1, iData2, iFlags, bShift); });
    }
    void sendCityBuyPlot(int iCityID, int iX, int iY) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseCityBuyPlot(player, iCityID, iX, iY); });
    }
    void sendMinorPledgeProtection(PlayerTypes eMajor, PlayerTypes eMinor, bool bProtect, bool bPledgeNowBroken) override
    {
        if (eMajor == NO_PLAYER || eMinor == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler)
            { handler.ResponsePledgeMinorProtection(eMajor, eMinor, bProtect, bPledgeNowBroken); });
    }
    void sendMinorGiftGold(PlayerTypes eMinor, int iGold) override
    {
        if (eMinor == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseMinorCivGiftGold(player, eMinor, iGold); });
    }
    void sendMinorGiftTileImprovement(PlayerTypes eMajor, PlayerTypes eMinor, int iPlotX, int iPlotY) override
    {
        if (eMajor == NO_PLAYER || eMinor == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler)
            { handler.ResponseMinorCivGiftTileImprovement(eMajor, eMinor, iPlotX, iPlotY); });
    }
    void sendMinorBullyGold(PlayerTypes eBully, PlayerTypes eMinor, int iGold) override
    {
        if (eMinor == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler) { handler.ResponseMinorCivBullyGold(eBully, eMinor, iGold); });
    }
    void sendMinorBullyUnit(PlayerTypes eBully, PlayerTypes eMinor, UnitTypes eUnitType) override
    {
        if (eMinor == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler) { handler.ResponseMinorCivBullyUnit(eBully, eMinor, eUnitType); });
    }
    void sendMinorBuyout(PlayerTypes eMajor, PlayerTypes eMinor) override
    {
        if (eMinor == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler) { handler.ResponseMinorCivBuyout(eMajor, eMinor); });
    }
    void sendGreatPersonChoice(PlayerTypes ePlayer, UnitTypes eUnit) override
    {
        if (ePlayer == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler) { handler.ResponseGreatPersonChoice(ePlayer, eUnit); });
    }
    void sendMayaBonusChoice(PlayerTypes ePlayer, UnitTypes eUnit) override
    {
        if (ePlayer == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler) { handler.ResponseMayaBonusChoice(ePlayer, eUnit); });
    }
    void sendFaithGreatPersonChoice(PlayerTypes ePlayer, UnitTypes eUnit) override
    {
        if (ePlayer == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler) { handler.ResponseFaithGreatPersonChoice(ePlayer, eUnit); });
    }
    void sendSetCityAIFocus(int iCityID, CityAIFocusTypes eFocus) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseSetCityAIFocus(player, iCityID, eFocus); });
    }
    void sendSetCityAvoidGrowth(int iCityID, bool bAvoidGrowth) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseSetCityAvoidGrowth(player, iCityID, bAvoidGrowth); });
    }
    void sendUnitSyncCheck(PlayerTypes, int, FMemoryStream &, const std::vector<std::pair<std::string, std::string> > &) const override
        { NotPorted("sendUnitSyncCheck"); }
    void sendPlotSyncCheck(PlayerTypes, short, short, FMemoryStream &, const std::vector<std::pair<std::string, std::string> > &) const override
        { NotPorted("sendPlotSyncCheck"); }
    void sendCitySyncCheck(PlayerTypes, int, FMemoryStream &, const std::vector<std::pair<std::string, std::string> > &) const override
        { NotPorted("sendCitySyncCheck"); }
    void sendRandomNumberGeneratorSyncCheck(PlayerTypes, ICvRandom1*) const override
        { NotPorted("sendRandomNumberGeneratorSyncCheck"); }
    void sendPlayerSyncCheck(PlayerTypes, FMemoryStream &, const std::vector<std::pair<std::string, std::string> > &) const override
        { NotPorted("sendPlayerSyncCheck"); }
    void sendFromUIDiploEvent(PlayerTypes eOtherPlayer, FromUIDiploEventTypes eEvent, int iArg1, int iArg2) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseDiplomacyFromUI(player, eOtherPlayer, eEvent, iArg1, iArg2); });
    }
    // 007c8470
    void sendNetDealAccepted(PlayerTypes fromPlayer, PlayerTypes toPlayer, ICvDeal1* pDeal, int iDealValueToMe,
        int iValueImOffering, int iValueTheyreOffering) const override
    {
        SendDeal(fromPlayer, toPlayer, pDeal, [=](ICvDealAI1& ai, ICvDeal1* deal)
            { ai.DoAcceptedDeal(fromPlayer, deal, iDealValueToMe, iValueImOffering, iValueTheyreOffering); });
    }
    // 007c8800
    void sendNetDemandAccepted(PlayerTypes fromPlayer, PlayerTypes toPlayer, ICvDeal1* pDeal) const override
        { SendDeal(fromPlayer, toPlayer, pDeal, [=](ICvDealAI1& ai, ICvDeal1* deal) { ai.DoAcceptedDemand(fromPlayer, deal); }); }
    void sendTurnReminder(PlayerTypes) override { NotPorted("sendTurnReminder"); }
    void sendGoodyChoice(PlayerTypes ePlayerID, int iPlotX, int iPlotY, GoodyTypes eGoody, int iUnitID) override
    {
        if (ePlayerID == NO_PLAYER)
            return;
        SendCommand([=](ICvNetMessageHandler3& handler)
            { handler.ResponseGoodyChoice(ePlayerID, iPlotX, iPlotY, eGoody, iUnitID); });
    }
    void sendSetSwappableGreatWork(PlayerTypes ePlayer, int iWorkClass, int iWorkIndex) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseSetSwappableGreatWork(ePlayer, iWorkClass, iWorkIndex); });
    }
    void sendSwapGreatWorks(PlayerTypes ePlayer1, int iWork1, PlayerTypes ePlayer2, int iWork2) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseSwapGreatWorks(ePlayer1, iWork1, ePlayer2, iWork2); });
    }
    void sendMoveGreatWorks(PlayerTypes ePlayer, int iCity1, int iBuildingClass1, int iWorkIndex1, int iCity2,
        int iBuildingClass2, int iWorkIndex2) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseMoveGreatWorks(ePlayer, iCity1, iBuildingClass1, iWorkIndex1, iCity2, iBuildingClass2,
                iWorkIndex2); });
    }
    void netDisconnect() override { NotPorted("netDisconnect"); }
    void sendPlayerInitialAIProcessed() const override {} // only for players who join a network game
    void hotJoinComplete() const override {}
    bool allAIProcessedThisTurn() const override { return allAICivsProcessedThisTurn(); }
    int getMillisecsPerTurn() override { return 100; }
    float getSecsPerTurn() override { return 0.1f; }
    int getTurnsPerSecond() override { return 10; }
    int getTurnsPerMinute() override { return 600; }
    bool CanAdvanceTurn() override { return Turns::CanAdvanceTurn(); }
    void openSlot(PlayerTypes eID) override
    {
        if (!Player(eID)->IsBarbarian() && PreGame()->slotStatus(eID) == SS_CLOSED)
            PreGame()->setSlotStatus(eID, SS_COMPUTER);
    }
    void closeSlot(PlayerTypes eID) override
    {
        if (!Player(eID)->IsBarbarian())
            PreGame()->setSlotStatus(eID, SS_CLOSED);
    }
    CvString getMapScriptName() override { return PreGame()->mapScriptName(); }
    bool getTransferredMap() override { return PreGame()->transferredMap(); }
    bool isWBMapScript() override { return PreGame()->isWBMapScript(); }
    bool isWBMapNoPlayers() override { return PreGame()->mapNoPlayers(); }
    CvString getPlayerName(int iIndex, uint) override { return PreGame()->leaderName(static_cast<PlayerTypes>(iIndex)); }
    CvString getPlayerNameKey(int iIndex) override { return PreGame()->leaderNameKey(static_cast<PlayerTypes>(iIndex)); }
    CvString getPlayerDisplayNickName(int iIndex) override
        { return PreGame()->nicknameDisplayed(static_cast<PlayerTypes>(iIndex)); }
    CvString getCivDescription(int iIndex, uint) override
        { return PreGame()->civilizationDescription(static_cast<PlayerTypes>(iIndex)); }
    CvString getCivDescriptionKey(int iIndex) override
        { return PreGame()->civilizationDescriptionKey(static_cast<PlayerTypes>(iIndex)); }
    CvString getCivShortDesc(int iIndex, uint) override
        { return PreGame()->civilizationShortDescription(static_cast<PlayerTypes>(iIndex)); }
    CvString getCivShortDescKey(int iIndex) override
        { return PreGame()->civilizationShortDescriptionKey(static_cast<PlayerTypes>(iIndex)); }
    CvString getCivAdjective(int iIndex, uint) override
        { return PreGame()->civilizationAdjective(static_cast<PlayerTypes>(iIndex)); }
    CvString getCivAdjectiveKey(int iIndex) override
        { return PreGame()->civilizationAdjectiveKey(static_cast<PlayerTypes>(iIndex)); }
    void stripSpecialCharacters(CvString& szName) override;
    void InitGlobals() override {}
    void UninitGlobals() override {}
    void SetDone(bool bDone) override { m_bDone = bDone; }
    bool GetDone() override { return m_bDone; }
    bool GetAutorun() override { return PreGame()->autorun(); }
    int GetAudioTagIndex(const char*, int) override { return -1; } // as the original does without sound
    bool altKey() override { return (Engine::GetScreenState().heldKeys & 2) != 0; }
    bool shiftKey() override { return (Engine::GetScreenState().heldKeys & 4) != 0; }
    bool ctrlKey() override { return (Engine::GetScreenState().heldKeys & 1) != 0; }
    void EnumerateFiles(EnumeratedFilesList&, const char*, const size_t, const char*, const size_t, const bool) override
        { NotPorted("EnumerateFiles"); }
    void ReleaseEnumeratedFilesList(EnumeratedFilesList &) override { NotPorted("ReleaseEnumeratedFilesList"); }
    void SaveGame(SaveGameTypes) override { Saves::OpenSaveMenu(); }
    void LoadGame() override { Saves::OpenLoadMenu(); }
    void AutoSave(bool bInitial, bool bPostTurn) override { Saves::AutoSave(bInitial, bPostTurn); }
    bool saveReplay() override { return Saves::SaveReplay(); }
    void QuickSave() override { Saves::QuickSave(); }
    void QuickLoad() override { Saves::QuickLoad(); }
    void sendPbemTurn(PlayerTypes) override {}
    void getPassword(PlayerTypes) override { NotPorted("getPassword"); }
    void RestartGame() override { NotPorted("RestartGame"); }
    bool getPlayerOption(PlayerOptionTypes eOption) override;
    const char* GetCacheFolderPath() override { return GetGameCoreOwner().m_sCacheFolder.c_str(); }
    void GameplayEraChanged(PlayerTypes ePlayer, EraTypes eEra) override
    {
        if (Game()->IsFinalInitialized())
            m_changedEras[ePlayer] = eEra;
    }
    void GameplayBridgeChanged(bool, unsigned char) override { MessageInGame("GameplayBridgeChanged"); }
    void GameplayUnitCreated(ICvUnit1*) override { MessageInGame("GameplayUnitCreated"); }
    void GameplayUnitMoved(ICvUnit1*, const CvPlotIndexVector&) override { MessageInGame("GameplayUnitMoved"); }
    void GameplayUnitTeleported(ICvUnit1*, ICvPlot1*) override { MessageInGame("GameplayUnitTeleported"); }
    void GameplayUnitDestroyed(ICvUnit1*) override { MessageInGame("GameplayUnitDestroyed"); }
    void GameplayUnitDestroyedInCombat(ICvUnit1*) override { MessageInGame("GameplayUnitDestroyedInCombat"); }
    void GameplayUnitSetDamage(ICvUnit1*, int, int) override { MessageInGame("GameplayUnitSetDamage"); }
    void GameplayUnitFortify(ICvUnit1*, bool) override { MessageInGame("GameplayUnitFortify"); }
    void GameplayUnitWork(ICvUnit1*, int) override { MessageInGame("GameplayUnitWork"); }
    void GameplayUnitParadrop(ICvUnit1*) override { MessageInGame("GameplayUnitParadrop"); }
    void GameplayUnitActivate(ICvUnit1*) override { MessageInGame("GameplayUnitActivate"); }
    void GameplayUnitEmbark(ICvUnit1*, bool) override { MessageInGame("GameplayUnitEmbark"); }
    void GameplayUnitGarrison(ICvUnit1*, bool) override { MessageInGame("GameplayUnitGarrison"); }
    void GameplayUnitShouldDimFlag(ICvUnit1*, bool) override { MessageInGame("GameplayUnitShouldDimFlag"); }
    void GameplayUnitMarkThreatening(ICvUnit1*, bool) override { MessageInGame("GameplayUnitMarkThreatening"); }
    void GameplayUnitVisibility(ICvUnit1*, bool, bool, const float) override { MessageInGame("GameplayUnitVisibility"); }
    uint GameplayUnitCombat(ICvCombatInfo1*) override { MessageNotPorted("GameplayUnitCombat"); return 0; }
    void GameplayCityCreated(ICvCity1*, EraTypes) override { MessageInGame("GameplayCityCreated"); }
    void GameplayCityDestroyed(ICvCity1*, PlayerTypes) override { MessageInGame("GameplayCityDestroyed"); }
    void GameplayCityCaptured(ICvCity1*, PlayerTypes) override { MessageInGame("GameplayCityCaptured"); }
    void GameplayCitySetDamage(ICvCity1*, int, int) override { MessageInGame("GameplayCitySetDamage"); }
    void GameplayCityPopulationChanged(ICvCity1*, int) override { MessageInGame("GameplayCityPopulationChanged"); }
    uint GameplayCityCombat(ICvCombatInfo1*) override { MessageNotPorted("GameplayCityCombat"); return 0; }
    void GameplayUnitMissionEnd(ICvUnit1*) override { MessageInGame("GameplayUnitMissionEnd"); }
    void GameplayUnitRebased(ICvUnit1*, ICvPlot1*, ICvPlot1*) override { MessageInGame("GameplayUnitRebased"); }
    void GameplayUnitResetAnimationState(ICvUnit1*) override { MessageInGame("GameplayUnitResetAnimationState"); }
    void GameplayTechAcquired(TeamTypes eTeam, TechTypes eTech) override { SendToScreens("TechAcquired", {eTeam, eTech}); }
    void GameplayFeatureChanged(ICvPlot1*, FeatureTypes) override { MessageInGame("GameplayFeatureChanged"); }
    void GameplayPlotStateChange(const ICvPlot1*, const ResourceTypes, const ImprovementTypes, const int, const RouteTypes, const int) override
        { MessageInGame("GameplayPlotStateChange"); }
    void GameplayPlotIconStateChange(const ICvPlot1*, const ResourceTypes, const ImprovementTypes, const int) override
        { MessageInGame("GameplayPlotIconStateChange"); }
    void GameplayNaturalWonderRevealed(ICvPlot1*) override { MessageInGame("GameplayNaturalWonderRevealed"); }
    void GameplayWallCreated(ICvPlot1*) override { MessageNotPorted("GameplayWallCreated"); }
    void GameplayDoFX(ICvPlot1*, int) override { MessageInGame("GameplayDoFX"); }
    void GameplayFOWChanged(int, int, int, bool) override { MessageInGame("GameplayFOWChanged"); }
    void GameplayYieldMightHaveChanged(ICvPlot1*) override { MessageInGame("GameplayYieldMightHaveChanged"); }
    void NotifyAILeadersInGame() override { MessageInGame("NotifyAILeadersInGame"); }
    void NotifySpecificAILeaderInGame(PlayerTypes) override { MessageInGame("NotifySpecificAILeaderInGame"); }
    void GameplayWarStateChanged(TeamTypes eTeam1, TeamTypes eTeam2, bool bWar) override
        { SendInGame("WarStateChanged", {eTeam1, eTeam2, bWar}); }
    void DoClearDiplomacyTradeTable() override { SendInGame("ClearDiplomacyTradeTable"); }
    void GameplayDiplomacyAILeaderMessage(PlayerTypes ePlayer, DiploUIStateTypes eState, const char* szLeaderMessage,
        LeaderheadAnimationTypes eAnimationAction, int iData1) override
        { ShowLeader(ePlayer, eState, szLeaderMessage, eAnimationAction, iData1); }
    void GameplayMetTeam(TeamTypes, TeamTypes) override { MessageInGame("GameplayMetTeam"); } // no screen asks for it
    void NetMessageDebug(const std::string &) const override { NotPorted("NetMessageDebug"); }
    void endTurnTimerLength(float seconds) override;
    float endTurnTimerLength() const override;
    void GameplayWonderCreated(PlayerTypes, ICvPlot1*, BuildingTypes, int) override { MessageInGame("GameplayWonderCreated"); }
    void GameplayWonderEdited(PlayerTypes, ICvPlot1*, BuildingTypes, int) override { MessageInGame("GameplayWonderEdited"); }
    void GameplayWonderRemoved(PlayerTypes, ICvPlot1*, BuildingTypes) override { MessageNotPorted("GameplayWonderRemoved"); }
    void GameplaySpaceshipCreated(ICvPlot1*, int) override { MessageNotPorted("GameplaySpaceshipCreated"); }
    void GameplaySpaceshipEdited(ICvPlot1*, int) override { MessageNotPorted("GameplaySpaceshipEdited"); }
    void GameplaySpaceshipRemoved(ICvPlot1*) override { MessageNotPorted("GameplaySpaceshipRemoved"); }
    void GameplayOpenOptionsScreen() override { SendToScreens("EventOpenOptionsScreen"); }
    void GameplaySearchForPediaEntry(const char* szText) override { SendToScreens("SearchForPediaEntry", {szText ? szText : ""}); }
    void GameplayOpenInfoCorner(int iInfoType) override { SendToScreens("OpenInfoCorner", {iInfoType}); }
    void GameplayWorldAnchor(GenericWorldAnchorTypes, bool, int, int, int) override { MessageNotPorted("GameplayWorldAnchor"); }
    void GameplayMinimapUnitSelect(int, int) override { MessageNotPorted("GameplayMinimapUnitSelect"); }
    void GameplayMinimapNotification(int, int, int) override { MessageInGame("GameplayMinimapNotification"); }
    void GameplayGoldenAgeStarted() override { SendToScreens("GoldenAgeStarted"); }
    void GameplayGoldenAgeEnded() override { SendToScreens("GoldenAgeEnded"); }
    void GameplayTurnChanged(int) override { Turns::TurnChanged(); }
    void GameplayActivePlayerChanged(PlayerTypes eID) override { Turns::ActivePlayerChanged(eID); }
    void PublishActivePlayer(PlayerTypes eActive, PlayerTypes eOld) override { SendToScreens("GameplaySetActivePlayer", {eActive, eOld}); }
    void PublishNewGameTurn(int iTurn) override { SendToScreens("NewGameTurn", {iTurn}); }
    // As the original does without Steam
    void UnlockAchievement(EAchievement) override {}
    bool IsAchievementUnlocked(EAchievement) const override { return false; }
    bool GetSteamStat(ESteamStat, int32 *) const override { return false; }
    bool SetSteamStat(ESteamStat, int32) override { return false; }
    bool IncrementSteamStat(ESteamStat) override { return false; }
    bool IncrementSteamStatAndUnlock(ESteamStat, int, EAchievement) override { return false; }
    void SetAdvisorBadAttackInterrupt(bool bOn) override { SetBadAttackInterrupt(bOn); }
    bool GetAdvisorBadAttackInterrupt() override { return GetGameCoreOwner().m_bAdvisorBadAttackInterrupt; }
    void SetAdvisorCityAttackInterrupt(bool bOn) override { SetCityAttackInterrupt(bOn); }
    bool GetAdvisorCityAttackInterrupt() override { return GetGameCoreOwner().m_bAdvisorCityAttackInterrupt; }
    int GetTutorialLevel() override { return GetGameCoreOwner().m_iAdvisorLevel; }
    void ReseatPlayer(PlayerTypes, bool) const override { NotPorted("ReseatPlayer"); }
    bool IsNetPlayer(PlayerTypes) const override { return false; }
    void SendGameDoTurnProcessed() const override { SendAICivsProcessed(); }
    bool RecordVictoryInformation(int iScore) override { return AddToHallOfFame(iScore); }
    bool RecordLeaderboardScore(int) override { return true; } // as the original does without Steam
    bool TunerConnected() override { return false; }
    bool TunerEverConnected() override { return false; }
    void PublishEraChanges() override
    {
        for (const auto& change : m_changedEras)
            SendToScreens("SerialEventEraChanged", {change.second, change.first});
        m_changedEras.clear();
    }
    // 006c8e40, 006c8e60. Nothing is recorded, as everything runs on one thread.
    void RecordGameCoreMessages(bool bState) override { m_bRecording = bState; }
    bool IsProcessingGameCoreMessages() override { return m_bRecording; }
    void GetGameCoreLock() override { Lock(); }
    void ReleaseGameCoreLock() override { Unlock(); }
    bool TryGameCoreLock() override { return TryLock(); }
    bool HasGameCoreLock() override { return HasLock(); }
    bool IsGameCoreThread() override { return false; }
    bool IsGameCoreExecuting() override { return false; }
    void sendPurchase(int iCity, UnitTypes eUnitType, BuildingTypes eBuildingType, ProjectTypes eProjectType,
        int ePurchaseYield) override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player)
            { handler.ResponseCityPurchase(player, iCity, eUnitType, eBuildingType, eProjectType, ePurchaseYield); });
    }
    bool ReseatConnectedPlayer(PlayerTypes) const override { NotPorted("ReseatConnectedPlayer"); }
    void SendLeagueVoteEnact(LeagueTypes eLeague, int iResolutionID, PlayerTypes eVoter, int iNumVotes, int iChoice) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseLeagueVoteEnact(eLeague, iResolutionID, eVoter, iNumVotes, iChoice); });
    }
    void SendLeagueVoteRepeal(LeagueTypes eLeague, int iResolutionID, PlayerTypes eVoter, int iNumVotes, int iChoice) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseLeagueVoteRepeal(eLeague, iResolutionID, eVoter, iNumVotes, iChoice); });
    }
    void SendLeagueVoteAbstain(LeagueTypes eLeague, PlayerTypes eVoter, int iNumVotes) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler) { handler.ResponseLeagueVoteAbstain(eLeague, eVoter, iNumVotes); });
    }
    void SendLeagueProposeEnact(LeagueTypes eLeague, ResolutionTypes eResolution, PlayerTypes eProposer, int iChoice) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseLeagueProposeEnact(eLeague, eResolution, eProposer, iChoice); });
    }
    void SendLeagueProposeRepeal(LeagueTypes eLeague, int iResolutionID, PlayerTypes eProposer) override
    {
        Broadcast([=](ICvNetMessageHandler3& handler)
            { handler.ResponseLeagueProposeRepeal(eLeague, iResolutionID, eProposer); });
    }
    void SendLeagueEditName(LeagueTypes eLeague, PlayerTypes ePlayer, const char* szCustomName) override
    {
        const CvString name = szCustomName ? szCustomName : "";
        Broadcast([=](ICvNetMessageHandler3& handler) { handler.ResponseLeagueEditName(eLeague, ePlayer, name.c_str()); });
    }
    void sendChangeIdeology() override
    {
        SendCommand([=](ICvNetMessageHandler3& handler, PlayerTypes player) { handler.ResponseChangeIdeology(player); });
    }
    void TradeVisuals_NewRoute(int, int, TradeConnectionType, int, int*, int*) override
        { MessageInGame("TradeVisuals_NewRoute"); }
    void TradeVisuals_UpdateRouteDirection(int, bool) override { MessageInGame("TradeVisuals_UpdateRouteDirection"); }
    void TradeVisuals_DestroyRoute(int, int) override { MessageInGame("TradeVisuals_DestroyRoute"); }
    void TradeVisuals_ActivatePopupRoute(int) override { MessageInGame("TradeVisuals_ActivatePopupRoute"); }
    void TradeVisuals_DeactivatePopupRoute() override { MessageInGame("TradeVisuals_DeactivatePopupRoute"); }
    void FlushTurnReminders() override {} // only a network game has any
    void BeginSendBundle() override { m_abBundle[IsGameCoreThread()] = true; }
    void EndSendBundle() override { m_abBundle[IsGameCoreThread()] = false; }
    bool IsPlayerKicked(int) override { NotPorted("IsPlayerKicked"); }
    bool IsPlayerHotJoining(int) override { NotPorted("IsPlayerHotJoining"); }
    bool allAICivsProcessedThisTurn() const override { return Turns::AreAICivsProcessed(); }
    void SendAICivsProcessed() const override { Turns::SendAICivsProcessed(); }
    bool HasReceivedAICivsProcessed(PlayerTypes eID) const override
        { return Turns::HasProcessedAICivs(eID); }
    int GetNumAICivsProcessed() const override { return Turns::CountProcessedAICivs(); }
    void VerifyPlayerSlot(PlayerTypes) const override { NotPorted("VerifyPlayerSlot"); }
    bool ShouldValidateGameDatabase() const override { return GetGameCoreOwner().m_bValidateDatabase; }
    bool GetEvaluatedMapScriptPath(const char*, char*, unsigned int) const override
        { NotPorted("GetEvaluatedMapScriptPath"); }

protected:
    // 006c8850
    void DLLCALL Destroy() override
    {
        if (m_iReferences != 1)
            --m_iReferences;
    }

private:
    std::map<PlayerTypes, EraTypes> m_changedEras;
    bool m_bRecording = false;
    // Five values for each plot, for the graphics
    struct PlotLook {
        short m_asTypes[5];
    };

    int m_iReferences = 1;
    std::vector<PlotLook> m_akPlots[2];
    short m_asResources[9]; // in the order of g_resources
    short m_sRuins = -1;
    short m_sFarm = -1;
    short m_sTradingPost = -1;
    short m_sMarsh = -1;
    int m_aiState[80];
    bool m_bDone = false;
    // Whether messages are being collected, for each thread. That only saves network traffic.
    bool m_abBundle[2] = {};
};

static const char* const g_resources[] = {"RESOURCE_FUR", "RESOURCE_OIL", "RESOURCE_ALUMINUM", "RESOURCE_COAL",
    "RESOURCE_GEMS", "RESOURCE_GOLD", "RESOURCE_IRON", "RESOURCE_MARBLE", "RESOURCE_URANIUM"};

// f_006c9610
void EngineUtility::DoMapSetup(int iWorldNumPlots)
{
    for (std::vector<PlotLook>& plots : m_akPlots)
        plots.assign(iWorldNumPlots > 0 ? iWorldNumPlots : 0, PlotLook{{-1, -1, -1, -1, -1}});
    ICvGameContext1* context = DllGetGameContext();
    for (int i = 0; i < 9; ++i)
        m_asResources[i] = static_cast<short>(context->GetInfoTypeForString(g_resources[i], true));
    m_sRuins = static_cast<short>(context->GetRUINS_IMPROVEMENT());
    m_sFarm = static_cast<short>(context->GetInfoTypeForString("IMPROVEMENT_FARM", true));
    m_sTradingPost = static_cast<short>(context->GetInfoTypeForString("IMPROVEMENT_TRADING_POST", true));
    m_sMarsh = static_cast<short>(context->GetInfoTypeForString("FEATURE_MARSH", true));
}

// 006c98c0
void EngineUtility::sendPlayerOption(PlayerOptionTypes eOption, bool bValue)
{
    switch (static_cast<unsigned int>(eOption)) {
    case PLAYEROPTION_WAIT_END_TURN_HASH: eOption = PLAYEROPTION_WAIT_END_TURN; break;
    case PLAYEROPTION_SHOW_FRIENDLY_MOVES_HASH: eOption = PLAYEROPTION_SHOW_FRIENDLY_MOVES; break;
    case PLAYEROPTION_SHOW_ENEMY_MOVES_HASH: eOption = PLAYEROPTION_SHOW_ENEMY_MOVES; break;
    case PLAYEROPTION_QUICK_MOVES_HASH: eOption = PLAYEROPTION_QUICK_MOVES; break;
    case PLAYEROPTION_START_AUTOMATED_HASH: eOption = PLAYEROPTION_START_AUTOMATED; break;
    case PLAYEROPTION_SAFE_AUTOMATION_HASH: eOption = PLAYEROPTION_SAFE_AUTOMATION; break;
    case PLAYEROPTION_NO_UNIT_CYCLING_HASH: eOption = PLAYEROPTION_NO_UNIT_CYCLING; break;
    case PLAYEROPTION_LEAVE_FORESTS_HASH: eOption = PLAYEROPTION_LEAVE_FORESTS; break;
    case PLAYEROPTION_MODDER_1_HASH: eOption = PLAYEROPTION_MODDER_1; break;
    case PLAYEROPTION_MODDER_2_HASH: eOption = PLAYEROPTION_MODDER_2; break;
    case PLAYEROPTION_MODDER_3_HASH: eOption = PLAYEROPTION_MODDER_3; break;
    default: break;
    }
    const PlayerTypes player = Game()->GetActivePlayer();
    if (player == NO_PLAYER)
        return;
    Turns::Send([player, eOption, bValue] {
        Own(DllGetGameContext()->GetNetMessageHandler())->ResponsePlayerOption(player, eOption, bValue);
    });
}

// 006cbc70
bool EngineUtility::getPlayerOption(PlayerOptionTypes eOption)
{
    switch (static_cast<unsigned int>(eOption)) {
    case PLAYEROPTION_SAFE_AUTOMATION:
    case PLAYEROPTION_SAFE_AUTOMATION_HASH:
        return GetGameCoreOwner().m_bWorkersDontReplace;
    case PLAYEROPTION_LEAVE_FORESTS:
    case PLAYEROPTION_LEAVE_FORESTS_HASH:
        return GetGameCoreOwner().m_bWorkersLeaveFeatures;
    case PLAYEROPTION_QUICK_SELECTION_ADVANCE:
        return GetGameCoreOwner().m_bQuickSelectionAdvance;
    default:
        break;
    }
    ICvGameContext1* context = DllGetGameContext();
    if (eOption < 0 || eOption >= NUM_PLAYEROPTION_TYPES)
        eOption = static_cast<PlayerOptionTypes>(context->GetInfoTypeForHash(eOption, true));
    const Ref<ICvPlayerOptionInfo1> info = Own(context->GetPlayerOptionInfo(eOption));
    return info && info->GetDefault();
}

// 006c88a0
bool EngineUtility::IsModActivated(const char* id)
{
    Database::Connection* mods = GetModsDatabase();
    Database::Results results;
    return mods && mods->Execute(results, "SELECT 1 from Mods where ModID = ? and Activated = 1 LIMIT 1")
        && (results.Bind(1, id), results.Step());
}
// 006c8910
bool EngineUtility::IsModActivated(const char* id, int version)
{
    Database::Connection* mods = GetModsDatabase();
    Database::Results results;
    return mods && mods->Execute(results, "SELECT 1 from Mods where ModID = ? and Version = ? and Activated = 1 LIMIT 1")
        && (results.Bind(1, id), results.Bind(2, version), results.Step());
}

// 006218c0
bool EngineUtility::IsDLCValid(const GUID& kID) const
{
    const std::string id = GuidText(kID, false);
    for (const Engine::Package& package : Engine::GetPackages()) {
        if (_stricmp(package.id.c_str(), id.c_str()) == 0 && (package.flags & Engine::PACKAGE_ENABLED)
            && !(package.flags & Engine::PACKAGE_BROKEN))
            return true;
    }
    return false;
}

// 006cb9f0
void EngineUtility::stripSpecialCharacters(CvString& szName)
{
    szName.erase(std::remove_if(szName.begin(), szName.end(), [](char c) { return c == '<' || c == '>' || c == '&'; }),
        szName.end());
}

void EngineUtility::endTurnTimerLength(float seconds) { PreGame()->setEndTurnTimerLength(seconds); }
float EngineUtility::endTurnTimerLength() const { return PreGame()->endTurnTimerLength(); }

// 006cb1c0, 006cb200
void SendArchaeologyChoice(PlayerTypes player, int, int choice)
{
    if (player != NO_PLAYER)
        SendCommand([=](ICvNetMessageHandler3& handler) { handler.ResponseArchaeologyChoice(player, static_cast<ArchaeologyChoiceType>(choice)); });
}
void SendIdeologyChoice(PlayerTypes player, int choice)
{
    if (player != NO_PLAYER)
        SendCommand([=](ICvNetMessageHandler3& handler) { handler.ResponseIdeologyChoice(player, static_cast<PolicyBranchTypes>(choice)); });
}

static ICvEngineUtility4* g_utility;
ICvEngineUtility4* CreateEngineUtility() { return g_utility = new EngineUtility; }
ICvEngineUtility4* GetEngineUtility() { return g_utility; }
