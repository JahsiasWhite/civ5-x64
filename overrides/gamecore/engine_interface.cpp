// The engine's interface object for the gameplay DLL (CvUserInterfaceImpl), read from the original.
#include "CvGameCoreDLLPCH.h"
#include "engine_ref.h"
#include "game_core.h"
#include "not_ported.h"
#include <algorithm>
#include <bitset>
#include <deque>
#include <vector>

static Ref<ICvGame1> Game() { return Own(DllGetGameContext()->GetGame()); }

// 006c84e0
static ICvUnit1* FindUnit(const IDInfo& id)
{
    if (id.eOwner < 0 || id.eOwner >= MAX_PLAYERS)
        return nullptr;
    return Own(Game()->GetPlayer(id.eOwner))->GetUnit(id.iID);
}

class EngineInterface : public ICvUserInterface2 {
public:
    // 00674210
    EngineInterface() : m_iScratchDeal(Own(Game()->GetGameDeals())->CreateDeal()) {}

    // 00665b20
    void* DLLCALL QueryInterface(GUID id) override
    {
        if (id != ICvUnknown::GetInterfaceId() && id != ICvUserInterface1::GetInterfaceId()
            && id != ICvUserInterface2::GetInterfaceId())
            return nullptr;
        ++m_iReferences;
        return this;
    }

    // 00666450
    void lookAtSelectionPlot(bool bRelease) override
    {
        const Ref<ICvPlot1> plot = Own(getSelectionPlot());
        if (plot && !bRelease)
            lookAt(plot.get(), isCityScreenUp() ? CAMERALOOKAT_CITY_ZOOM_IN : CAMERALOOKAT_NORMAL);
        else
            releaseLockedCamera();
        setDirty(SelectionCamera_DIRTY_BIT, false);
    }
    bool CanDoInterfaceMode(InterfaceModeTypes, bool) override { NotPorted("CanDoInterfaceMode"); }
    // 00666560
    ICvPlot1* getSelectionPlot() override
    {
        if (const Ref<ICvCity1> city = Own(getHeadSelectedCity()))
            return city->Plot();
        const Ref<ICvUnit1> unit = Own(GetHeadSelectedUnit());
        return unit ? unit->GetPlot() : nullptr;
    }
    // 006690e0
    ICvUnit1* GetHeadSelectedUnit() override
    {
        if (m_akSelected.empty())
            return nullptr;
        ICvUnit1* unit = FindUnit(m_akSelected.front());
        if (unit && !unit->IsDelayedDeathExported())
            return unit;
        delete unit;
        return nullptr;
    }
    bool DoAutoUnitCycle() override { return GetGameCoreOwner().m_bAutoUnitCycle; }
    ICvDeal1* GetScratchDeal() override { return Own(Game()->GetGameDeals())->GetDeal(m_iScratchDeal); }
    void SetScratchDeal(ICvDeal1* pDeal) override
        { Own(Own(Game()->GetGameDeals())->GetDeal(m_iScratchDeal))->CopyFrom(pDeal); }
    bool isPopupUp() override { return m_iPopups > 0; }
    bool isPopupQueued() override { return false; }
    // 006666d0
    bool isDiploOrPopupWaiting() override { return Game()->GetActivePlayer() != NO_PLAYER && isPopupUp(); }
    // 00666770
    bool isDiploActive() override { return Game()->GetActivePlayer() != NO_PLAYER && m_bLeaderView; }
    bool IsUnitSelected(PlayerTypes playerID, int unitID) override
        { return std::find(m_akSelected.begin(), m_akSelected.end(), IDInfo(playerID, unitID)) != m_akSelected.end(); }
    // 006665c0
    void selectUnit(ICvUnit1* pUnit, bool bClear, bool bToggle, bool bSound) override
    {
        setNoSelectionListCycle(false);
        Game()->SelectUnit(pUnit, bClear, bToggle, bSound);
    }
    void selectGroup(ICvUnit1*, bool, bool, bool) override { NotPorted("selectGroup"); }
    void selectAll(ICvPlot1*) override { NotPorted("selectAll"); }
    // 0066cbc0
    bool RemoveFromSelectionList(ICvUnit1* pUnit) override
    {
        const auto end = std::remove(m_akSelected.begin(), m_akSelected.end(), pUnit->GetIDInfo());
        const bool found = end != m_akSelected.end();
        m_akSelected.erase(end, m_akSelected.end());
        return found;
    }
    // 0066a5f0
    void makeSelectionListDirty() override
    {
        DllGetGameContext()->ResetPathFinder();
        for (const InterfaceDirtyBits i : { Waypoints_DIRTY_BIT, MiscButtons_DIRTY_BIT, PlotListButtons_DIRTY_BIT,
                 SelectionButtons_DIRTY_BIT, InfoPane_DIRTY_BIT, UnitInfo_DIRTY_BIT, ColoredPlots_DIRTY_BIT })
            setDirty(i, true);
        const Ref<ICvUnit1> head = Own(GetHeadSelectedUnit());
        if (!head) {
            m_iOriginalPlotIndex = m_iOriginalPlotCount = -1;
            return;
        }
        const Ref<ICvPlot1> plot = Own(head->GetPlot());
        m_iOriginalPlotIndex = plot->GetPlotIndex();
        m_iOriginalPlotCount = 0;
        for (const IDInfo* node = plot->HeadUnitNode(); node; node = plot->NextUnitNode(node)) {
            const Ref<ICvUnit1> unit = Own(FindUnit(*node));
            if (unit->GetID() == head->GetID())
                m_iOriginalPlotCount = getOriginalPlotCount() + 1;
        }
        if (head->GetOwner() == Game()->GetActivePlayer())
            MessageNotPorted("SelectionList");
    }
    // 00669180
    bool CanSelectionListFound() override
    {
        for (const IDInfo& id : m_akSelected) {
            const Ref<ICvUnit1> unit = Own(FindUnit(id));
            if (unit && unit->CanFound())
                return true;
        }
        return false;
    }
    ICvUnit1* getLastSelectedUnit() override { return FindUnit(m_kLastSelected); }
    void setLastSelectedUnit(ICvUnit1* pUnit) override { m_kLastSelected = pUnit ? pUnit->GetIDInfo() : IDInfo(); }
    void changePlotListColumn(int) override {}
    int getOriginalPlotIndex() override { return m_iOriginalPlotIndex; }
    // 006706a0
    void ClearSelectionList() override
    {
        const Ref<ICvUnit1> head = Own(GetHeadSelectedUnit());
        setLastSelectedUnit(head.get());
        if (!m_akSelected.empty())
            MessageNotPorted("ClearSelectionList");
        m_akSelected.clear();
        makeSelectionListDirty();
        setCycleSelectionCounter(1);
    }
    // 0066fed0
    void InsertIntoSelectionList(ICvUnit1* pUnit, bool bClear, bool bToggle, bool, bool, bool bMinimalChange) override
    {
        if (pUnit && pUnit->IsBusy())
            return;
        const Ref<ICvGame1> game = Game();
        const bool ignoresDefense = !bMinimalChange && game->SelectionListIgnoreBuildingDefense();
        const bool found = !bMinimalChange && CanSelectionListFound();
        const bool work = !bMinimalChange && CanSelectionListWork();
        if (bClear)
            ClearSelectionList();
        else if (RemoveFromSelectionList(pUnit) && bToggle)
            return;
        // 0066fe20
        const IDInfo id = pUnit->GetIDInfo();
        if (std::find(m_akSelected.begin(), m_akSelected.end(), id) == m_akSelected.end())
            m_akSelected.push_back(id);
        makeSelectionListDirty();
        setCycleSelectionCounter(0);
        if (GetLengthSelectionList() == 1)
            verifyPlotListColumn();
        if (bMinimalChange)
            return;
        if (ignoresDefense != game->SelectionListIgnoreBuildingDefense())
            setDirty(CityInfo_DIRTY_BIT, true);
        if (found != CanSelectionListFound() || work != CanSelectionListWork())
            Own(DllGetGameContext()->GetMap())->UpdateSymbolVisibility();
    }
    int GetLengthSelectionList() override { return static_cast<int>(m_akSelected.size()); }
    void VisuallyDeselectUnit(ICvUnit1*) override { MessageNotPorted("VisuallyDeselectUnit"); }
    ICvEnumerator* GetSelectedUnits() override { NotPorted("GetSelectedUnits"); }
    void selectCity(ICvCity1*, bool) override { NotPorted("selectCity"); }
    void selectLookAtCity(bool) override { NotPorted("selectLookAtCity"); }
    void addSelectedCity(ICvCity1*, bool) override { NotPorted("addSelectedCity"); }
    // 0066a9e0
    void clearSelectedCities() override
    {
        const Ref<ICvCity1> city = Own(getHeadSelectedCity());
        if (!city)
            return;
        setDirty(CityScreen_DIRTY_BIT, true);
        m_akSelectedCities.clear();
        if (isCityScreenUp()) {
            setCityScreenUp(false);
            updateCityScreen(city.get());
        }
    }
    // 00665c60
    bool isCitySelected(ICvCity1* pCity) override
    {
        return pCity && std::find(m_akSelectedCities.begin(), m_akSelectedCities.end(), pCity->GetIDInfo())
            != m_akSelectedCities.end();
    }
    // 006668e0
    ICvCity1* getHeadSelectedCity() override
    {
        const IDInfo* id = headSelectedCitiesNode();
        if (!id || id->eOwner < 0 || id->eOwner >= MAX_PLAYERS)
            return nullptr;
        return Own(Game()->GetPlayer(id->eOwner))->GetCity(id->iID);
    }
    bool isCitySelection() override { return Own(getHeadSelectedCity()) != nullptr; }
    // 00669370
    IDInfo* nextSelectedCitiesNode(IDInfo* pNode) override
    {
        const size_t next = pNode - m_akSelectedCities.data() + 1;
        return next < m_akSelectedCities.size() ? &m_akSelectedCities[next] : nullptr;
    }
    const IDInfo* nextSelectedCitiesNode(const IDInfo* pNode) const override
    {
        const size_t next = pNode - m_akSelectedCities.data() + 1;
        return next < m_akSelectedCities.size() ? &m_akSelectedCities[next] : nullptr;
    }
    IDInfo* headSelectedCitiesNode() override
        { return m_akSelectedCities.empty() ? nullptr : m_akSelectedCities.data(); }
    void updateCityScreen(ICvCity1*) override { NotPorted("updateCityScreen"); }
    uint AddMessage(uint, PlayerTypes, bool, int, const char*, LPCTSTR, InterfaceMessageTypes, LPCSTR,
        ColorTypes, int, int, bool, bool) override
        { MessageNotPorted("AddMessage"); return 0; }
    uint AddUnitMessage(uint, const IDInfo&, PlayerTypes, bool, int, const char*, LPCTSTR,
        InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) override
        { MessageNotPorted("AddUnitMessage"); return 0; }
    uint AddPlotMessage(uint, int, PlayerTypes, bool, int, const char*, LPCTSTR, InterfaceMessageTypes, LPCSTR,
        ColorTypes, int, int, bool, bool) override
        { MessageNotPorted("AddPlotMessage"); return 0; }
    uint AddCityMessage(uint, const IDInfo&, PlayerTypes, bool, int, const char*, LPCTSTR,
        InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) override
        { MessageNotPorted("AddCityMessage"); return 0; }
    void clearEventMessages() override {}
    void AddPopup(const CvPopupInfo&) override { MessageNotPorted("AddPopup"); }
    void AddPopupText(int, int, const char*, float) override { MessageNotPorted("AddPopupText"); }
    void PublishActivePlayerTurnStart() override { MessageNotPorted("PublishActivePlayerTurnStart"); }
    void PublishActivePlayerTurnEnd() override { MessageNotPorted("PublishActivePlayerTurnEnd"); }
    void PublishRemotePlayerTurnEnd() override { MessageNotPorted("PublishRemotePlayerTurnEnd"); }
    void PublishPlayerTurnStatus(CvDLLInterfaceIFaceBase::TURN_STATUS_TYPE, PlayerTypes, const char*) override
        { MessageNotPorted("PublishPlayerTurnStatus"); }
    void AddNotification(int, NotificationTypes, const char*, const char*, int, int, PlayerTypes, int, int) override
        { MessageNotPorted("AddNotification"); }
    void RemoveNotification(int, PlayerTypes) override { MessageNotPorted("RemoveNotification"); }
    void ActivateNotification(int, NotificationTypes, const char*, int, int, int, int, PlayerTypes) override
        { MessageNotPorted("ActivateNotification"); }
    int getCycleSelectionCounter() override { return m_iCycleSelectionCounter; }
    // 006669b0
    void setCycleSelectionCounter(int iNewValue) override
    {
        const Ref<ICvGame1> game = Game();
        const Ref<ICvPlayer1> player = Own(game->GetPlayer(game->GetActivePlayer()));
        if (player && (player->IsTurnActive() || !Own(DllGetGameContext()->GetPreGame())->isNetworkMultiplayerGame()))
            m_iCycleSelectionCounter = iNewValue;
    }
    void changeCycleSelectionCounter(int iChange) override
        { setCycleSelectionCounter(getCycleSelectionCounter() + iChange); }
    bool IsSelectedUnitRevealingNewPlots() const override { return m_bRevealingNewPlots; }
    void SetSelectedUnitRevealingNewPlots(bool bValue) override { m_bRevealingNewPlots = bValue; }
    int getEndTurnCounter() override { return m_iEndTurnCounter; }
    void setEndTurnCounter(int iNewValue) override { m_iEndTurnCounter = iNewValue; }
    void changeEndTurnCounter(int iChange) override { setEndTurnCounter(getEndTurnCounter() + iChange); }
    bool isCombatFocus() override { return m_bCombatFocus; }
    // 00665080
    void setCombatFocus(bool bNewValue) override
    {
        if (m_bCombatFocus == bNewValue)
            return;
        m_bCombatFocus = bNewValue;
        setDirty(Waypoints_DIRTY_BIT, true);
        setDirty(CityInfo_DIRTY_BIT, true);
    }
    bool isDirty(InterfaceDirtyBits eDirtyItem) override { return m_abDirty[eDirtyItem]; }
    // 00670c00. The DLL's thread, which isn't ported, has flags of its own.
    void setDirty(InterfaceDirtyBits eDirtyItem, bool bNewValue) override
    {
        if (eDirtyItem == Score_DIRTY_BIT)
            MessageNotPorted("ScoreDirty");
        m_abDirty[eDirtyItem] = bNewValue;
    }
    // 006650c0
    void makeInterfaceDirty() override
    {
        for (int i = PercentButtons_DIRTY_BIT; i <= Help_DIRTY_BIT; ++i)
            setDirty(static_cast<InterfaceDirtyBits>(i), true);
        for (const InterfaceDirtyBits i : { CityScreen_DIRTY_BIT, InfoPane_DIRTY_BIT, UnitInfo_DIRTY_BIT, MinimapSection_DIRTY_BIT })
            setDirty(i, true);
    }
    bool updateCursorType() override { return true; }
    // 00670ce0
    void lookAt(const ICvPlot1* pPlot, CameraLookAtTypes) override
    {
        if (pPlot && DllGetGameContext()->IsGraphicsInitialized())
            MessageNotPorted("LookAt");
    }
    void centerCamera(ICvUnit1*) override { NotPorted("centerCamera"); }
    void releaseLockedCamera() override {}
    bool isFocusedWidget() override { return m_bFocusedWidget; }
    // 00666ad0
    bool isFocused() override
    {
        if (isFocusedWidget() || isCombatFocus())
            return true;
        const Ref<ICvUnit1> unit = Own(GetHeadSelectedUnit());
        if (unit && unit->IsBusy())
            return true;
        const Ref<ICvGame1> game = Game();
        return game->CountNumHumanGameTurnActive() == 0 && game->GetGameState() != GAMESTATE_OVER;
    }
    void refreshYieldVisibleMode() override { NotPorted("refreshYieldVisibleMode"); }
    void toggleYieldVisibleMode() override { NotPorted("toggleYieldVisibleMode"); }
    void toggleResourceVisibleMode() override { NotPorted("toggleResourceVisibleMode"); }
    void toggleGridVisibleMode() override { NotPorted("toggleGridVisibleMode"); }
    int getOriginalPlotCount() override { return m_iOriginalPlotCount; }
    bool isCityScreenUp() override { return m_bCityScreenUp; }
    void setCityScreenUp(bool) override { NotPorted("setCityScreenUp"); }
    void setNoSelectionListCycle(bool bValue) override { m_bNoSelectionListCycle = bValue; }
    bool canEndTurn() const override { return m_bCanEndTurn; }
    void UpdateEndTurn() override { MessageNotPorted("PublishEndTurnDirty"); }
    void SetEndTurnBlockingChanged(EndTurnBlockingTypes, EndTurnBlockingTypes) override
        { MessageNotPorted("SetEndTurnBlockingChanged"); }
    // 006693c0
    void setInterfaceMode(InterfaceModeTypes eNewValue) override
    {
        if (m_eInterfaceMode != eNewValue) {
            m_eInterfaceMode = eNewValue;
            MessageNotPorted("InterfaceMode");
            for (const InterfaceDirtyBits i : { Center_DIRTY_BIT, Help_DIRTY_BIT, SelectionButtons_DIRTY_BIT,
                     Cursor_DIRTY_BIT, HighlightPlot_DIRTY_BIT, ColoredPlots_DIRTY_BIT, CityInfo_DIRTY_BIT })
                setDirty(i, true);
            m_iInterfaceModeValue = -1;
        } else if (getInterfaceMode() != INTERFACEMODE_SELECTION) {
            setInterfaceMode(INTERFACEMODE_SELECTION);
        }
    }
    InterfaceModeTypes getInterfaceMode() override { return m_eInterfaceMode; }
    int GetInterfaceModeValue() override { return m_iInterfaceModeValue; }
    void setFlashing(PlayerTypes, bool) override {}
    bool isFlashing(PlayerTypes) override { return false; }
    void setDiplomacyLocked(bool) override {}
    bool isDiplomacyLocked() override { return false; }
    // 00671130
    void setCanEndTurn(bool bNewValue) override
    {
        const bool changed = m_bCanEndTurn != bNewValue;
        m_bCanEndTurn = bNewValue;
        if (changed)
            MessageNotPorted("EndTurnDirty");
    }
    void updateEndTurnTimer(float) const override { NotPorted("updateEndTurnTimer"); }
    bool waitingForRemotePlayers() const override { NotPorted("waitingForRemotePlayers"); }
    bool isHasMovedUnit() override { return m_bHasMovedUnit; }
    void setHasMovedUnit(bool bNewValue) override { m_bHasMovedUnit = bNewValue; }
    bool isForcePopup() override { return false; }
    void setForcePopup(bool) override {}
    void lookAtCityOffset(int) override {}
    int getPlotListColumn() override { return 0; }
    void verifyPlotListColumn() override {}
    int getPlotListOffset() override { return 0; }
    void exitingToMainMenu(const char*) override {}
    bool isInAdvancedStart() const override { return false; }
    void setInAdvancedStart(bool) override {}
    void setBusy(bool) override {}
    void UpdateCountryBorder(ICvPlot1*) override { MessageNotPorted("UpdateCountryBorder"); }
    void UpdateAllCountryBorders() override { MessageNotPorted("UpdateAllCountryBorders"); }
    void DebugCityRoutePlots(ICvPlot1*, bool) override { NotPorted("DebugCityRoutePlots"); }
    void DirectionAction(DirectionTypes) override { NotPorted("DirectionAction"); }
    void SetSpecificCityInfoDirty(ICvCity1* pCity, CityUpdateTypes) override
    {
        if (pCity)
            MessageNotPorted("SpecificCityInfoDirty");
    }
    void AddHexToUIRange(ICvPlot1*) override { NotPorted("AddHexToUIRange"); }
    void OpenEndGameMenu() override { MessageNotPorted("OpenEndGameMenu"); }
    void doTurn() override;
    bool IsOptionNoRewardPopups() override { return GetGameCoreOwner().m_bNoRewardPopups; }
    bool IsAIRequestingConcessions() const override { return m_bAIRequestingConcessions; }
    void SetAIRequestingConcessions(bool bValue) override { m_bAIRequestingConcessions = bValue; }
    bool IsHumanMakingDemand() const override { return m_bHumanMakingDemand; }
    void SetHumanMakingDemand(bool bValue) override { m_bHumanMakingDemand = bValue; }
    int GetStartDiploRepeatCount() const override { return m_iStartDiploRepeats; }
    void SetStartDiploRepeatCount(int iValue) override { m_iStartDiploRepeats = iValue; }
    void ChangeStartDiploRepeatCount(int iChange) override { m_iStartDiploRepeats += iChange; }
    int GetOfferTradeRepeatCount() const override { return m_iOfferTradeRepeats; }
    void SetOfferTradeRepeatCount(int iValue) override { m_iOfferTradeRepeats = iValue; }
    void ChangeOfferTradeRepeatCount(int iChange) override { m_iOfferTradeRepeats += iChange; }
    void OpenTechTree() override { NotPorted("OpenTechTree"); }
    void OpenPlayerDealScreen(PlayerTypes) override { MessageNotPorted("OpenPlayerDealScreen"); }
    bool IsPolicyNotificationSeen() const override { return m_bPolicyNotificationSeen; }
    void SetPolicyNotificationSeen(bool bValue) override { m_bPolicyNotificationSeen = bValue; }
    bool IsForceDiscussionModeQuitOnBack() const override { return m_bQuitDiscussionOnBack; }
    void SetForceDiscussionModeQuitOnBack(bool bValue) override { m_bQuitDiscussionOnBack = bValue; }
    void SetTempString(CvString strString) override { m_sTemp = strString; }
    void PublishEndTurnDirty() const override { MessageNotPorted("PublishEndTurnDirty"); }
    // 0066d310
    void AddDeferredWonderCommand(WonderCommandType eType, ICvCity1* pCity, BuildingTypes eWonder, int iState) override
    {
        if (Game()->IsFinalInitialized())
            m_akWonderCommands.push_back({ eType, pCity->GetOwner(), Own(pCity->Plot()), eWonder, iState });
    }
    bool IsLoadedGame() const override { return m_bLoadedGame; }
    void ToggleStrategicView() override { NotPorted("ToggleStrategicView"); }
    bool IsPopupQueueEmpty() override { return true; }
    bool IsModalStackEmpty() override { return true; }
    bool IsDontShowPopups() const override { return m_bDontShowPopups || Game()->IsPaused(); }
    void SetDontShowPopups(bool bValue) override { m_bDontShowPopups = bValue; }
    bool IsDealInTransit() override { return m_bDealInTransit; }
    void SetDealInTransit(bool bValue) override { m_bDealInTransit = bValue; }
    bool IsSPAutoEndTurnEnabled() override { return GetGameCoreOwner().m_bAutoEndTurn; }
    void SetSPAutoEndTurnEnabled(bool) override { NotPorted("SetSPAutoEndTurnEnabled"); }
    bool IsMPAutoEndTurnEnabled() override { NotPorted("IsMPAutoEndTurnEnabled"); }
    void SetMPAutoEndTurnEnabled(bool) override { NotPorted("SetMPAutoEndTurnEnabled"); }
    bool IsSPQuickCombatEnabled() override { return GetGameCoreOwner().m_bSinglePlayerQuickCombat; }
    void SetSPQuickCombatEnabled(bool) override { NotPorted("SetSPQuickCombatEnabled"); }
    bool IsMPQuickCombatEnabled() override { return GetGameCoreOwner().m_bMultiplayerQuickCombat; }
    void SetMPQuickCombatEnabled(bool) override { NotPorted("SetMPQuickCombatEnabled"); }
    void PublishRemotePlayerTurnStart() override { MessageNotPorted("PublishRemotePlayerTurnStart"); }
    void AddPopup(int, int, const int*, int, const bool*) override { NotPorted("AddPopup"); }

    void Update();
    void ShowLeader(PlayerTypes player);
    void LeaveLeader();
    bool UpdateLeaderView();
    void SetLoadedGame(bool loaded) { m_bLoadedGame = loaded; }
    void Reset();

protected:
    // 00664ea0
    void DLLCALL Destroy() override
    {
        if (m_iReferences != 1)
            --m_iReferences;
    }

private:
    // 00669200
    bool CanSelectionListWork()
    {
        for (const IDInfo& id : m_akSelected) {
            const Ref<ICvUnit1> unit = Own(FindUnit(id));
            if (unit && unit->CanWork())
                return true;
        }
        return false;
    }

    struct WonderCommand {
        WonderCommandType type;
        PlayerTypes player;
        Ref<ICvPlot1> plot;
        BuildingTypes building;
        int state;
    };
    void RunWonderCommands();

    std::vector<WonderCommand> m_akWonderCommands;
    // The leader talking to the player, and those waiting
    PlayerTypes m_eLeader = NO_PLAYER;
    std::deque<PlayerTypes> m_akWaitingLeaders;
    bool m_bLeaderView = false;
    int m_iReferences = 1;
    int m_iScratchDeal;
    bool m_bFocusedWidget = false;
    std::bitset<NUM_INTERFACE_DIRTY_BITS> m_abDirty;
    std::vector<IDInfo> m_akSelected;
    std::vector<IDInfo> m_akSelectedCities;
    IDInfo m_kLastSelected;
    CvString m_sTemp;
    // Reset gives these the same values.
    InterfaceModeTypes m_eInterfaceMode = INTERFACEMODE_SELECTION;
    int m_iInterfaceModeValue = -1;
    int m_iOriginalPlotCount = -1;
    int m_iOriginalPlotIndex = -1;
    int m_iCycleSelectionCounter = 0;
    int m_iEndTurnCounter = 0;
    int m_iPopups = 0;
    int m_iStartDiploRepeats = 0;
    int m_iOfferTradeRepeats = 0;
    bool m_bNoSelectionListCycle = false;
    bool m_bCityScreenUp = false;
    bool m_bCombatFocus = false;
    bool m_bCanEndTurn = false;
    bool m_bHasMovedUnit = false;
    bool m_bRevealingNewPlots = false;
    bool m_bAIRequestingConcessions = false;
    bool m_bHumanMakingDemand = false;
    bool m_bDealInTransit = false;
    bool m_bPolicyNotificationSeen = false;
    bool m_bQuitDiscussionOnBack = false;
    bool m_bDontShowPopups = false;
    bool m_bLoadedGame = false;
};

// 0066fc60
void EngineInterface::doTurn()
{
    SetStartDiploRepeatCount(0);
    SetOfferTradeRepeatCount(0);
    const Ref<ICvGame1> game = Game();
    const PlayerTypes active = game->GetActivePlayer();
    for (int i = 0; i < MAX_MAJOR_CIVS; ++i) {
        const Ref<ICvPlayer1> player = Own(game->GetPlayer(static_cast<PlayerTypes>(i)));
        if (!player || !player->IsAlive() || player->GetNumCities() <= 0)
            continue;
        if (i == active && player->IsHuman())
            MessageNotPorted("PlayerSummary"); // 0066dc20
        if (player->GetGold() > 0 || player->CalculateBaseNetGold() > 0)
            continue;
        Localization::String text = Localization::Lookup("TXT_KEY_NTFN_INCOME_DEFICIT");
        text << DllGetGameContext()->GetDEFICIT_UNIT_DISBANDING_THRESHOLD();
        Localization::String summary = Localization::Lookup("TXT_KEY_NTFN_INCOME_DEFICIT_S");
        player->AddNotification(static_cast<NotificationTypes>(0xbe9725c6), text.toUTF8(), summary.toUTF8(), -1, -1, -1, -1);
    }
}

// 00673b60, without the panels
void EngineInterface::Update()
{
    const Ref<ICvGame1> game = Game();
    if (GetEngineUtility()->IsGameCoreExecuting() || game->IsPaused())
        return;
    const PlayerTypes active = game->GetActivePlayer();
    if (active == NO_PLAYER)
        return;
    const Ref<ICvPlayer1> player = Own(game->GetPlayer(active));
    if (!isFocused() && !isCityScreenUp() && !isDiploOrPopupWaiting() && getInterfaceMode() != INTERFACEMODE_PLACE_UNIT
        && !isCitySelection()) {
        if (getCycleSelectionCounter() <= 0) {
            game->UpdateTestEndTurn();
        } else if (!m_bNoSelectionListCycle) {
            changeCycleSelectionCounter(-1);
            if (getCycleSelectionCounter() == 0) {
                SetSelectedUnitRevealingNewPlots(false);
                game->UpdateSelectionList();
                if (!Own(GetHeadSelectedUnit()) && player->HasBusyUnit())
                    setCycleSelectionCounter(1);
            }
        }
        if (isDirty(SelectionCamera_DIRTY_BIT) && player->IsTurnActive())
            lookAtSelectionPlot(false);
    }
    if (game->GetGameState() == GAMESTATE_OVER && Own(DllGetGameContext()->GetPreGame())->isNetworkMultiplayerGame())
        game->UpdateTestEndTurn();
    RunWonderCommands();
}

// 00672850. The leader, the text and the choices aren't shown.
void EngineInterface::ShowLeader(PlayerTypes player)
{
    const Ref<ICvGame1> game = Game();
    if (!game->IsFinalInitialized() || (game->GetVictory() != NO_VICTORY && game->GetGameState() == GAMESTATE_OVER))
        return;
    if (m_eLeader != NO_PLAYER && m_eLeader != player) {
        m_akWaitingLeaders.push_back(player);
        return;
    }
    if (m_eLeader == NO_PLAYER && Own(DllGetGameContext()->GetPreGame())->isNetworkMultiplayerGame())
        NotPorted("ShowLeader in a network game");
    m_eLeader = player;
    MessageNotPorted("AILeaderMessage");
}

// 006726a0
void EngineInterface::LeaveLeader()
{
    if (!m_akWaitingLeaders.empty()) {
        m_eLeader = m_akWaitingLeaders.front();
        m_akWaitingLeaders.pop_front();
        MessageNotPorted("AILeaderMessage");
        return;
    }
    m_eLeader = NO_PLAYER;
    m_bLeaderView = false;
    const Ref<ICvGame1> game = Game();
    if (const Ref<ICvPlayer1> player = Own(game->GetPlayer(game->GetActivePlayer())))
        player->ActiveDiplomacyRequestComplete();
}

// The leader's view replaces the game's, and the rules wait.
bool EngineInterface::UpdateLeaderView()
{
    m_bLeaderView = m_eLeader != NO_PLAYER;
    return m_bLeaderView;
}

// 0066ce00
void EngineInterface::RunWonderCommands()
{
    for (size_t i = 0; i < m_akWonderCommands.size(); ++i) {
        WonderCommand& a = m_akWonderCommands[i];
        for (size_t j = i + 1; j < m_akWonderCommands.size(); ++j) {
            WonderCommand& b = m_akWonderCommands[j];
            // The same object, as the original compares it
            if (a.plot != b.plot || a.building != b.building)
                continue;
            if ((a.type == WONDER_REMOVED && b.type == WONDER_CREATED) || (a.type == WONDER_CREATED && b.type == WONDER_REMOVED))
                a.type = b.type = WONDER_NO_OP;
            else if (a.type == WONDER_EDITED && b.type == WONDER_EDITED)
                a.type = WONDER_NO_OP;
        }
    }
    for (const WonderCommand& command : m_akWonderCommands) {
        if (command.type == WONDER_CREATED)
            gDLL->GameplayWonderCreated(command.player, command.plot.get(), command.building, command.state);
        else if (command.type == WONDER_EDITED)
            gDLL->GameplayWonderEdited(command.player, command.plot.get(), command.building, command.state);
        else if (command.type == WONDER_REMOVED)
            gDLL->GameplayWonderRemoved(command.player, command.plot.get(), command.building);
    }
    m_akWonderCommands.clear();
}

// 00673b40. The leader's view ends by itself.
void EngineInterface::Reset()
{
    // 0066daf0
    m_akSelected.clear();
    m_akSelectedCities.clear();
    m_akWonderCommands.clear();
    m_akWaitingLeaders.clear();
    m_eLeader = NO_PLAYER;
    m_bLoadedGame = false;
    // 00671d90
    m_abDirty.reset();
    m_kLastSelected = IDInfo();
    m_sTemp.clear();
    m_eInterfaceMode = INTERFACEMODE_SELECTION;
    m_iInterfaceModeValue = m_iOriginalPlotCount = m_iOriginalPlotIndex = -1;
    m_iCycleSelectionCounter = m_iEndTurnCounter = m_iPopups = m_iStartDiploRepeats = m_iOfferTradeRepeats = 0;
    m_bNoSelectionListCycle = m_bCityScreenUp = m_bCombatFocus = m_bCanEndTurn = m_bHasMovedUnit = false;
    m_bRevealingNewPlots = m_bAIRequestingConcessions = m_bHumanMakingDemand = m_bDealInTransit = false;
    m_bPolicyNotificationSeen = m_bQuitDiscussionOnBack = m_bDontShowPopups = false;
}

static EngineInterface* g_interface;
ICvUserInterface2* CreateEngineInterface()
{
    if (!g_interface)
        g_interface = new EngineInterface;
    return g_interface;
}
void UpdateEngineInterface() { g_interface->Update(); }
void ShowLeader(PlayerTypes player) { g_interface->ShowLeader(player); }
void LeaveLeader() { g_interface->LeaveLeader(); }
bool UpdateLeaderView() { return g_interface->UpdateLeaderView(); }
void ResetEngineInterface() { g_interface->Reset(); }
void SetLoadedGame(bool loaded) { g_interface->SetLoadedGame(loaded); }
