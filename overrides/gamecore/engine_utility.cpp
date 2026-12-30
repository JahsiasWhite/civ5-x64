// What the gameplay DLL asks of the engine (CvEngineUtilityImpl, table 009854a0), read from the original.
// The network, graphics, sound and interface aren't ported: what needs them stops with NotPorted. Steam is never there.
#include "CvGameCoreDLLPCH.h"
#include "CvEnumSerialization.h"
#include "FILogFile.h"
#include "ICvDLLUtility.h"
#include "engine_ref.h"
#include "game_core.h"
#include "not_ported.h"
#include "../include/Engine/Packages.h"
#include <algorithm>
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
// 006c7d10
static bool TryLock()
{
    if (!TryEnterCriticalSection(GetSection()))
        return false;
    Locked();
    return true;
}
// 006c7d40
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

// These do nothing until the game is set up; then they tell the graphics or the interface.
static void NotPortedInGame(const char* name)
{
    if (Game()->IsFinalInitialized())
        NotPorted(name);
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
    void sendPlayerOption(PlayerOptionTypes, bool) override { NotPorted("sendPlayerOption"); }
    void sendExtendedGame() override { NotPorted("sendExtendedGame"); }
    void SendFoundPantheon(PlayerTypes, BeliefTypes) override { NotPorted("SendFoundPantheon"); }
    void SendFoundReligion(PlayerTypes, ReligionTypes, const char*, BeliefTypes, BeliefTypes, BeliefTypes, BeliefTypes, int, int) override
        { NotPorted("SendFoundReligion"); }
    void SendEnhanceReligion(PlayerTypes, ReligionTypes, const char*, BeliefTypes, BeliefTypes, int, int) override
        { NotPorted("SendEnhanceReligion"); }
    void SendMoveSpy(PlayerTypes, int, int, int, bool) override { NotPorted("SendMoveSpy"); }
    void SendStageCoup(PlayerTypes, int) override { NotPorted("SendStageCoup"); }
    void SendFaithPurchase(PlayerTypes, FaithPurchaseTypes, int) override { NotPorted("SendFaithPurchase"); }
    void sendAutoMoves() override { NotPorted("sendAutoMoves"); }
    void sendTurnComplete() override { NotPorted("sendTurnComplete"); }
    bool HasSentTurnComplete() override { NotPorted("HasSentTurnComplete"); }
    bool HasReceivedTurnComplete(PlayerTypes) override { NotPorted("HasReceivedTurnComplete"); }
    bool HasSentTurnAllComplete() override { NotPorted("HasSentTurnAllComplete"); }
    bool HasReceivedTurnAllComplete(PlayerTypes) override { NotPorted("HasReceivedTurnAllComplete"); }
    bool HasReceivedTurnAllCompleteFromAllPlayers() override { NotPorted("HasReceivedTurnAllCompleteFromAllPlayers"); }
    bool sendTurnUnready() override { NotPorted("sendTurnUnready"); }
    void sendPushMission(int, MissionTypes, int, int, int, bool) override { NotPorted("sendPushMission"); }
    void sendAutoMission(int) override { NotPorted("sendAutoMission"); }
    void sendDoCommand(int, CommandTypes, int, int, bool) override { NotPorted("sendDoCommand"); }
    void sendPushOrder(int, OrderTypes, int, bool, bool, bool) override { NotPorted("sendPushOrder"); }
    void sendPopOrder(int, int) override { NotPorted("sendPopOrder"); }
    void sendSwapOrder(int, int) override { NotPorted("sendSwapOrder"); }
    void sendPurchase(int, UnitTypes, BuildingTypes, ProjectTypes) override { NotPorted("sendPurchase"); }
    void sendDoTask(int, TaskTypes, int, int, bool, bool, bool, bool) override { NotPorted("sendDoTask"); }
    void sendResearch(TechTypes, int, PlayerTypes, bool) override { NotPorted("sendResearch"); }
    void sendChat(const CvString&, ChatTargetTypes, PlayerTypes) override { NotPorted("sendChat"); }
    void sendPing(int, int) override { NotPorted("sendPing"); }
    void sendPause(int) override { NotPorted("sendPause"); }
    void sendChangeWar(TeamTypes, bool) override { NotPorted("sendChangeWar"); }
    void sendIgnoreWarning(TeamTypes) override { NotPorted("sendIgnoreWarning"); }
    void SendPledgeMinorProtection(PlayerTypes, bool) override { NotPorted("SendPledgeMinorProtection"); }
    void SendMinorNoUnitSpawning(PlayerTypes, bool) override { NotPorted("SendMinorNoUnitSpawning"); }
    void SendLiberateMinor(PlayerTypes, int) override { NotPorted("SendLiberateMinor"); }
    void sendUpdatePolicies(bool, int, bool) override { NotPorted("sendUpdatePolicies"); }
    void SendDiploVote(PlayerTypes) override { NotPorted("SendDiploVote"); }
    void sendLaunch(PlayerTypes, VictoryTypes) override { NotPorted("sendLaunch"); }
    void sendAdvancedStartAction(AdvancedStartActionTypes, PlayerTypes, int, int, int, bool) override {}
    void sendMinorCivQuestNoInterest(PlayerTypes, bool) override {}
    void sendMinorCivQuestCompleted(PlayerTypes, bool) override {}
    void sendMinorCivIntrusion(PlayerTypes, int) override {}
    void sendMinorCivEnterTerritory(PlayerTypes) override { NotPorted("sendMinorCivEnterTerritory"); }
    void sendBarbarianRansom(int, int) override { NotPorted("sendBarbarianRansom"); }
    void sendGiftUnit(PlayerTypes, int) override { NotPorted("sendGiftUnit"); }
    void sendReturnCivilian(bool, PlayerTypes, int) override { NotPorted("sendReturnCivilian"); }
    void SendUpdateCityCitizens(int) override { NotPorted("SendUpdateCityCitizens"); }
    void SendSellBuilding(int, BuildingTypes) override { NotPorted("SendSellBuilding"); }
    void SendRenameCity(int, CvString) override { NotPorted("SendRenameCity"); }
    void SendRenameUnit(int, CvString) override { NotPorted("SendRenameUnit"); }
    void sendPlayerHurry(HurryTypes) override {}
    void sendSwapUnits(int, MissionTypes, int, int, int, bool) override { NotPorted("sendSwapUnits"); }
    void sendCityBuyPlot(int, int, int) override { NotPorted("sendCityBuyPlot"); }
    void sendMinorPledgeProtection(PlayerTypes, PlayerTypes, bool, bool) override { NotPorted("sendMinorPledgeProtection"); }
    void sendMinorGiftGold(PlayerTypes, int) override { NotPorted("sendMinorGiftGold"); }
    void sendMinorGiftTileImprovement(PlayerTypes, PlayerTypes, int, int) override
        { NotPorted("sendMinorGiftTileImprovement"); }
    void sendMinorBullyGold(PlayerTypes, PlayerTypes, int) override { NotPorted("sendMinorBullyGold"); }
    void sendMinorBullyUnit(PlayerTypes, PlayerTypes, UnitTypes) override { NotPorted("sendMinorBullyUnit"); }
    void sendMinorBuyout(PlayerTypes, PlayerTypes) override { NotPorted("sendMinorBuyout"); }
    void sendGreatPersonChoice(PlayerTypes, UnitTypes) override { NotPorted("sendGreatPersonChoice"); }
    void sendMayaBonusChoice(PlayerTypes, UnitTypes) override { NotPorted("sendMayaBonusChoice"); }
    void sendFaithGreatPersonChoice(PlayerTypes, UnitTypes) override { NotPorted("sendFaithGreatPersonChoice"); }
    void sendSetCityAIFocus(int, CityAIFocusTypes) override { NotPorted("sendSetCityAIFocus"); }
    void sendSetCityAvoidGrowth(int, bool) override { NotPorted("sendSetCityAvoidGrowth"); }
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
    void sendFromUIDiploEvent(PlayerTypes, FromUIDiploEventTypes, int, int) override { NotPorted("sendFromUIDiploEvent"); }
    void sendNetDealAccepted(PlayerTypes, PlayerTypes, ICvDeal1*, int, int, int) const override
        { NotPorted("sendNetDealAccepted"); }
    void sendNetDemandAccepted(PlayerTypes, PlayerTypes, ICvDeal1*) const override { NotPorted("sendNetDemandAccepted"); }
    void sendTurnReminder(PlayerTypes) override { NotPorted("sendTurnReminder"); }
    void sendGoodyChoice(PlayerTypes, int, int, GoodyTypes, int) override { NotPorted("sendGoodyChoice"); }
    void sendSetSwappableGreatWork(PlayerTypes, int, int) override { NotPorted("sendSetSwappableGreatWork"); }
    void sendSwapGreatWorks(PlayerTypes, int, PlayerTypes, int) override { NotPorted("sendSwapGreatWorks"); }
    void sendMoveGreatWorks(PlayerTypes, int, int, int, int, int, int) override { NotPorted("sendMoveGreatWorks"); }
    void netDisconnect() override { NotPorted("netDisconnect"); }
    void sendPlayerInitialAIProcessed() const override { NotPorted("sendPlayerInitialAIProcessed"); }
    void hotJoinComplete() const override {}
    bool allAIProcessedThisTurn() const override { return allAICivsProcessedThisTurn(); }
    int getMillisecsPerTurn() override { return 100; }
    float getSecsPerTurn() override { return 0.1f; }
    int getTurnsPerSecond() override { return 10; }
    int getTurnsPerMinute() override { return 600; }
    bool CanAdvanceTurn() override { NotPorted("CanAdvanceTurn"); }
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
    bool altKey() override { NotPorted("altKey"); }
    bool shiftKey() override { NotPorted("shiftKey"); }
    bool ctrlKey() override { NotPorted("ctrlKey"); }
    void EnumerateFiles(EnumeratedFilesList&, const char*, const size_t, const char*, const size_t, const bool) override
        { NotPorted("EnumerateFiles"); }
    void ReleaseEnumeratedFilesList(EnumeratedFilesList &) override { NotPorted("ReleaseEnumeratedFilesList"); }
    void SaveGame(SaveGameTypes) override { NotPorted("SaveGame"); }
    void LoadGame() override { NotPorted("LoadGame"); }
    void AutoSave(bool, bool) override { NotPorted("AutoSave"); }
    bool saveReplay() override { NotPorted("saveReplay"); }
    void QuickSave() override { NotPorted("QuickSave"); }
    void QuickLoad() override { NotPorted("QuickLoad"); }
    void sendPbemTurn(PlayerTypes) override {}
    void getPassword(PlayerTypes) override { NotPorted("getPassword"); }
    void RestartGame() override { NotPorted("RestartGame"); }
    bool getPlayerOption(PlayerOptionTypes) override { NotPorted("getPlayerOption"); }
    const char* GetCacheFolderPath() override { return GetGameCoreOwner().m_sCacheFolder.c_str(); }
    void GameplayEraChanged(PlayerTypes, EraTypes) override { NotPortedInGame("GameplayEraChanged"); }
    void GameplayBridgeChanged(bool, unsigned char) override { NotPortedInGame("GameplayBridgeChanged"); }
    void GameplayUnitCreated(ICvUnit1*) override { NotPortedInGame("GameplayUnitCreated"); }
    void GameplayUnitMoved(ICvUnit1*, const CvPlotIndexVector&) override { NotPortedInGame("GameplayUnitMoved"); }
    void GameplayUnitTeleported(ICvUnit1*, ICvPlot1*) override { NotPortedInGame("GameplayUnitTeleported"); }
    void GameplayUnitDestroyed(ICvUnit1*) override { NotPorted("GameplayUnitDestroyed"); }
    void GameplayUnitDestroyedInCombat(ICvUnit1*) override { NotPorted("GameplayUnitDestroyedInCombat"); }
    void GameplayUnitSetDamage(ICvUnit1*, int, int) override { NotPortedInGame("GameplayUnitSetDamage"); }
    void GameplayUnitFortify(ICvUnit1*, bool) override { NotPortedInGame("GameplayUnitFortify"); }
    void GameplayUnitWork(ICvUnit1*, int) override { NotPortedInGame("GameplayUnitWork"); }
    void GameplayUnitParadrop(ICvUnit1*) override { NotPorted("GameplayUnitParadrop"); }
    void GameplayUnitActivate(ICvUnit1*) override { NotPortedInGame("GameplayUnitActivate"); }
    void GameplayUnitEmbark(ICvUnit1*, bool) override { NotPortedInGame("GameplayUnitEmbark"); }
    void GameplayUnitGarrison(ICvUnit1*, bool) override { NotPortedInGame("GameplayUnitGarrison"); }
    void GameplayUnitShouldDimFlag(ICvUnit1*, bool) override { NotPortedInGame("GameplayUnitShouldDimFlag"); }
    void GameplayUnitMarkThreatening(ICvUnit1*, bool) override { NotPorted("GameplayUnitMarkThreatening"); }
    void GameplayUnitVisibility(ICvUnit1*, bool, bool, const float) override { NotPortedInGame("GameplayUnitVisibility"); }
    uint GameplayUnitCombat(ICvCombatInfo1*) override { NotPorted("GameplayUnitCombat"); }
    void GameplayCityCreated(ICvCity1*, EraTypes) override { NotPortedInGame("GameplayCityCreated"); }
    void GameplayCityDestroyed(ICvCity1*, PlayerTypes) override { NotPorted("GameplayCityDestroyed"); }
    void GameplayCityCaptured(ICvCity1*, PlayerTypes) override { NotPorted("GameplayCityCaptured"); }
    void GameplayCitySetDamage(ICvCity1*, int, int) override { NotPortedInGame("GameplayCitySetDamage"); }
    void GameplayCityPopulationChanged(ICvCity1*, int) override { NotPortedInGame("GameplayCityPopulationChanged"); }
    uint GameplayCityCombat(ICvCombatInfo1*) override { NotPorted("GameplayCityCombat"); }
    void GameplayUnitMissionEnd(ICvUnit1*) override { NotPortedInGame("GameplayUnitMissionEnd"); }
    void GameplayUnitRebased(ICvUnit1*, ICvPlot1*, ICvPlot1*) override { NotPortedInGame("GameplayUnitRebased"); }
    void GameplayUnitResetAnimationState(ICvUnit1*) override { NotPortedInGame("GameplayUnitResetAnimationState"); }
    void GameplayTechAcquired(TeamTypes, TechTypes) override { MessageNotPorted("GameplayTechAcquired"); }
    void GameplayFeatureChanged(ICvPlot1*, FeatureTypes) override { NotPortedInGame("GameplayFeatureChanged"); }
    void GameplayPlotStateChange(const ICvPlot1*, const ResourceTypes, const ImprovementTypes, const int, const RouteTypes, const int) override
        { NotPortedInGame("GameplayPlotStateChange"); }
    void GameplayPlotIconStateChange(const ICvPlot1*, const ResourceTypes, const ImprovementTypes, const int) override
        { NotPortedInGame("GameplayPlotIconStateChange"); }
    void GameplayNaturalWonderRevealed(ICvPlot1*) override { NotPorted("GameplayNaturalWonderRevealed"); }
    void GameplayWallCreated(ICvPlot1*) override { NotPorted("GameplayWallCreated"); }
    void GameplayDoFX(ICvPlot1*, int) override { NotPorted("GameplayDoFX"); }
    void GameplayFOWChanged(int, int, int, bool) override { NotPorted("GameplayFOWChanged"); }
    void GameplayYieldMightHaveChanged(ICvPlot1*) override { NotPortedInGame("GameplayYieldMightHaveChanged"); }
    void NotifyAILeadersInGame() override { NotPortedInGame("NotifyAILeadersInGame"); }
    void NotifySpecificAILeaderInGame(PlayerTypes) override { NotPortedInGame("NotifySpecificAILeaderInGame"); }
    void GameplayWarStateChanged(TeamTypes, TeamTypes, bool) override { NotPortedInGame("GameplayWarStateChanged"); }
    void DoClearDiplomacyTradeTable() override { NotPortedInGame("DoClearDiplomacyTradeTable"); }
    void GameplayDiplomacyAILeaderMessage(PlayerTypes, DiploUIStateTypes, const char*, LeaderheadAnimationTypes, int) override
        { NotPorted("GameplayDiplomacyAILeaderMessage"); }
    void GameplayMetTeam(TeamTypes, TeamTypes) override { NotPortedInGame("GameplayMetTeam"); }
    void NetMessageDebug(const std::string &) const override { NotPorted("NetMessageDebug"); }
    void endTurnTimerLength(float seconds) override;
    float endTurnTimerLength() const override;
    void GameplayWonderCreated(PlayerTypes, ICvPlot1*, BuildingTypes, int) override { NotPorted("GameplayWonderCreated"); }
    void GameplayWonderEdited(PlayerTypes, ICvPlot1*, BuildingTypes, int) override { NotPorted("GameplayWonderEdited"); }
    void GameplayWonderRemoved(PlayerTypes, ICvPlot1*, BuildingTypes) override { NotPorted("GameplayWonderRemoved"); }
    void GameplaySpaceshipCreated(ICvPlot1*, int) override { NotPorted("GameplaySpaceshipCreated"); }
    void GameplaySpaceshipEdited(ICvPlot1*, int) override { NotPorted("GameplaySpaceshipEdited"); }
    void GameplaySpaceshipRemoved(ICvPlot1*) override { NotPorted("GameplaySpaceshipRemoved"); }
    void GameplayOpenOptionsScreen() override { NotPorted("GameplayOpenOptionsScreen"); }
    void GameplaySearchForPediaEntry(const char *) override { NotPorted("GameplaySearchForPediaEntry"); }
    void GameplayOpenInfoCorner(int) override { MessageNotPorted("GameplayOpenInfoCorner"); }
    void GameplayWorldAnchor(GenericWorldAnchorTypes, bool, int, int, int) override { NotPorted("GameplayWorldAnchor"); }
    void GameplayMinimapUnitSelect(int, int) override { NotPorted("GameplayMinimapUnitSelect"); }
    void GameplayMinimapNotification(int, int, int) override { NotPorted("GameplayMinimapNotification"); }
    void GameplayGoldenAgeStarted() override { MessageNotPorted("GameplayGoldenAgeStarted"); }
    void GameplayGoldenAgeEnded() override { MessageNotPorted("GameplayGoldenAgeEnded"); }
    void GameplayTurnChanged(int) override { NotPorted("GameplayTurnChanged"); }
    void GameplayActivePlayerChanged(PlayerTypes) override { NotPorted("GameplayActivePlayerChanged"); }
    void PublishActivePlayer(PlayerTypes, PlayerTypes) override { MessageNotPorted("PublishActivePlayer"); }
    void PublishNewGameTurn(int) override { MessageNotPorted("PublishNewGameTurn"); }
    // As the original does without Steam
    void UnlockAchievement(EAchievement) override {}
    bool IsAchievementUnlocked(EAchievement) const override { return false; }
    bool GetSteamStat(ESteamStat, int32 *) const override { return false; }
    bool SetSteamStat(ESteamStat, int32) override { return false; }
    bool IncrementSteamStat(ESteamStat) override { return false; }
    bool IncrementSteamStatAndUnlock(ESteamStat, int, EAchievement) override { return false; }
    void SetAdvisorBadAttackInterrupt(bool) override { NotPorted("SetAdvisorBadAttackInterrupt"); }
    bool GetAdvisorBadAttackInterrupt() override { NotPorted("GetAdvisorBadAttackInterrupt"); }
    void SetAdvisorCityAttackInterrupt(bool) override { NotPorted("SetAdvisorCityAttackInterrupt"); }
    bool GetAdvisorCityAttackInterrupt() override { NotPorted("GetAdvisorCityAttackInterrupt"); }
    int GetTutorialLevel() override { NotPorted("GetTutorialLevel"); }
    void ReseatPlayer(PlayerTypes, bool) const override { NotPorted("ReseatPlayer"); }
    bool IsNetPlayer(PlayerTypes) const override { return false; }
    void SendGameDoTurnProcessed() const override { NotPorted("SendGameDoTurnProcessed"); }
    bool RecordVictoryInformation(int) override { NotPorted("RecordVictoryInformation"); }
    bool RecordLeaderboardScore(int) override { NotPorted("RecordLeaderboardScore"); }
    bool TunerConnected() override { NotPorted("TunerConnected"); }
    bool TunerEverConnected() override { NotPorted("TunerEverConnected"); }
    void PublishEraChanges() override { NotPorted("PublishEraChanges"); }
    void RecordGameCoreMessages(bool) override { NotPorted("RecordGameCoreMessages"); }
    bool IsProcessingGameCoreMessages() override { NotPorted("IsProcessingGameCoreMessages"); }
    void GetGameCoreLock() override { Lock(); }
    void ReleaseGameCoreLock() override { Unlock(); }
    bool TryGameCoreLock() override { return TryLock(); }
    bool HasGameCoreLock() override { return HasLock(); }
    bool IsGameCoreThread() override { return false; }
    bool IsGameCoreExecuting() override { return false; }
    void sendPurchase(int, UnitTypes, BuildingTypes, ProjectTypes, int) override { NotPorted("sendPurchase"); }
    bool ReseatConnectedPlayer(PlayerTypes) const override { NotPorted("ReseatConnectedPlayer"); }
    void SendLeagueVoteEnact(LeagueTypes, int, PlayerTypes, int, int) override { NotPorted("SendLeagueVoteEnact"); }
    void SendLeagueVoteRepeal(LeagueTypes, int, PlayerTypes, int, int) override { NotPorted("SendLeagueVoteRepeal"); }
    void SendLeagueVoteAbstain(LeagueTypes, PlayerTypes, int) override { NotPorted("SendLeagueVoteAbstain"); }
    void SendLeagueProposeEnact(LeagueTypes, ResolutionTypes, PlayerTypes, int) override
        { NotPorted("SendLeagueProposeEnact"); }
    void SendLeagueProposeRepeal(LeagueTypes, int, PlayerTypes) override { NotPorted("SendLeagueProposeRepeal"); }
    void SendLeagueEditName(LeagueTypes, PlayerTypes, const char*) override { NotPorted("SendLeagueEditName"); }
    void sendChangeIdeology() override { NotPorted("sendChangeIdeology"); }
    void TradeVisuals_NewRoute(int, int, TradeConnectionType, int, int*, int*) override
        { NotPorted("TradeVisuals_NewRoute"); }
    void TradeVisuals_UpdateRouteDirection(int, bool) override { NotPorted("TradeVisuals_UpdateRouteDirection"); }
    void TradeVisuals_DestroyRoute(int, int) override { NotPorted("TradeVisuals_DestroyRoute"); }
    void TradeVisuals_ActivatePopupRoute(int) override { NotPorted("TradeVisuals_ActivatePopupRoute"); }
    void TradeVisuals_DeactivatePopupRoute() override { NotPorted("TradeVisuals_DeactivatePopupRoute"); }
    void FlushTurnReminders() override { NotPorted("FlushTurnReminders"); }
    void BeginSendBundle() override { m_abBundle[IsGameCoreThread()] = true; }
    void EndSendBundle() override { m_abBundle[IsGameCoreThread()] = false; }
    bool IsPlayerKicked(int) override { NotPorted("IsPlayerKicked"); }
    bool IsPlayerHotJoining(int) override { NotPorted("IsPlayerHotJoining"); }
    bool allAICivsProcessedThisTurn() const override { NotPorted("allAICivsProcessedThisTurn"); }
    void SendAICivsProcessed() const override { NotPorted("SendAICivsProcessed"); }
    bool HasReceivedAICivsProcessed(PlayerTypes) const override { NotPorted("HasReceivedAICivsProcessed"); }
    int GetNumAICivsProcessed() const override { NotPorted("GetNumAICivsProcessed"); }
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
    // Whether messages are being collected, for each thread. None is ported, so there is never one to send.
    bool m_abBundle[2] = {};
};

static const char* const g_resources[] = {"RESOURCE_FUR", "RESOURCE_OIL", "RESOURCE_ALUMINUM", "RESOURCE_COAL",
    "RESOURCE_GEMS", "RESOURCE_GOLD", "RESOURCE_IRON", "RESOURCE_MARBLE", "RESOURCE_URANIUM"};

// 006c9610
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

ICvEngineUtility4* CreateEngineUtility() { return new EngineUtility; }
