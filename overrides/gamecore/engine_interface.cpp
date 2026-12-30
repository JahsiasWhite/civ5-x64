// The engine's interface object for the gameplay DLL (CvUserInterfaceImpl), read from the original.
#include "CvGameCoreDLLPCH.h"
#include "engine_ref.h"
#include "game_core.h"
#include "not_ported.h"
#include <algorithm>
#include <bitset>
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

    void lookAtSelectionPlot(bool) override { NotPorted("lookAtSelectionPlot"); }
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
    bool DoAutoUnitCycle() override { NotPorted("DoAutoUnitCycle"); }
    ICvDeal1* GetScratchDeal() override { return Own(Game()->GetGameDeals())->GetDeal(m_iScratchDeal); }
    void SetScratchDeal(ICvDeal1* pDeal) override
        { Own(Own(Game()->GetGameDeals())->GetDeal(m_iScratchDeal))->CopyFrom(pDeal); }
    bool isPopupUp() override { return m_iPopups > 0; }
    bool isPopupQueued() override { return false; }
    bool isDiploOrPopupWaiting() override { NotPorted("isDiploOrPopupWaiting"); }
    bool isDiploActive() override { NotPorted("isDiploActive"); }
    bool IsUnitSelected(PlayerTypes playerID, int unitID) override
        { return std::find(m_akSelected.begin(), m_akSelected.end(), IDInfo(playerID, unitID)) != m_akSelected.end(); }
    void selectUnit(ICvUnit1*, bool, bool, bool) override { NotPorted("selectUnit"); }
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
    void InsertIntoSelectionList(ICvUnit1*, bool, bool, bool, bool, bool) override
        { NotPorted("InsertIntoSelectionList"); }
    int GetLengthSelectionList() override { return static_cast<int>(m_akSelected.size()); }
    void VisuallyDeselectUnit(ICvUnit1*) override { NotPorted("VisuallyDeselectUnit"); }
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
        { NotPorted("AddMessage"); }
    uint AddUnitMessage(uint, const IDInfo&, PlayerTypes, bool, int, const char*, LPCTSTR,
        InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) override
        { NotPorted("AddUnitMessage"); }
    uint AddPlotMessage(uint, int, PlayerTypes, bool, int, const char*, LPCTSTR, InterfaceMessageTypes, LPCSTR,
        ColorTypes, int, int, bool, bool) override
        { NotPorted("AddPlotMessage"); }
    uint AddCityMessage(uint, const IDInfo&, PlayerTypes, bool, int, const char*, LPCTSTR,
        InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) override
        { NotPorted("AddCityMessage"); }
    void clearEventMessages() override {}
    void AddPopup(const CvPopupInfo&) override { NotPorted("AddPopup"); }
    void AddPopupText(int, int, const char*, float) override { NotPorted("AddPopupText"); }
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
    void lookAt(const ICvPlot1*, CameraLookAtTypes) override { NotPorted("lookAt"); }
    void centerCamera(ICvUnit1*) override { NotPorted("centerCamera"); }
    void releaseLockedCamera() override {}
    bool isFocusedWidget() override { return m_bFocusedWidget; }
    bool isFocused() override { NotPorted("isFocused"); }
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
    void setInterfaceMode(InterfaceModeTypes) override { NotPorted("setInterfaceMode"); }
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
    void UpdateCountryBorder(ICvPlot1*) override { NotPorted("UpdateCountryBorder"); }
    void UpdateAllCountryBorders() override { NotPorted("UpdateAllCountryBorders"); }
    void DebugCityRoutePlots(ICvPlot1*, bool) override { NotPorted("DebugCityRoutePlots"); }
    void DirectionAction(DirectionTypes) override { NotPorted("DirectionAction"); }
    void SetSpecificCityInfoDirty(ICvCity1*, CityUpdateTypes) override { NotPorted("SetSpecificCityInfoDirty"); }
    void AddHexToUIRange(ICvPlot1*) override { NotPorted("AddHexToUIRange"); }
    void OpenEndGameMenu() override { MessageNotPorted("OpenEndGameMenu"); }
    void doTurn() override { NotPorted("doTurn"); }
    bool IsOptionNoRewardPopups() override { NotPorted("IsOptionNoRewardPopups"); }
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
    void AddDeferredWonderCommand(WonderCommandType, ICvCity1*, BuildingTypes, int) override
        { NotPorted("AddDeferredWonderCommand"); }
    bool IsLoadedGame() const override { return m_bLoadedGame; }
    void ToggleStrategicView() override { NotPorted("ToggleStrategicView"); }
    bool IsPopupQueueEmpty() override { NotPorted("IsPopupQueueEmpty"); }
    bool IsModalStackEmpty() override { NotPorted("IsModalStackEmpty"); }
    bool IsDontShowPopups() const override { return m_bDontShowPopups || Game()->IsPaused(); }
    void SetDontShowPopups(bool bValue) override { m_bDontShowPopups = bValue; }
    bool IsDealInTransit() override { return m_bDealInTransit; }
    void SetDealInTransit(bool bValue) override { m_bDealInTransit = bValue; }
    bool IsSPAutoEndTurnEnabled() override { NotPorted("IsSPAutoEndTurnEnabled"); }
    void SetSPAutoEndTurnEnabled(bool) override { NotPorted("SetSPAutoEndTurnEnabled"); }
    bool IsMPAutoEndTurnEnabled() override { NotPorted("IsMPAutoEndTurnEnabled"); }
    void SetMPAutoEndTurnEnabled(bool) override { NotPorted("SetMPAutoEndTurnEnabled"); }
    bool IsSPQuickCombatEnabled() override { NotPorted("IsSPQuickCombatEnabled"); }
    void SetSPQuickCombatEnabled(bool) override { NotPorted("SetSPQuickCombatEnabled"); }
    bool IsMPQuickCombatEnabled() override { NotPorted("IsMPQuickCombatEnabled"); }
    void SetMPQuickCombatEnabled(bool) override { NotPorted("SetMPQuickCombatEnabled"); }
    void PublishRemotePlayerTurnStart() override { MessageNotPorted("PublishRemotePlayerTurnStart"); }
    void AddPopup(int, int, const int*, int, const bool*) override { NotPorted("AddPopup"); }

protected:
    // 00664ea0
    void DLLCALL Destroy() override
    {
        if (m_iReferences != 1)
            --m_iReferences;
    }

private:
    // As 00671d90 leaves them
    int m_iReferences = 1;
    int m_iScratchDeal;
    std::bitset<NUM_INTERFACE_DIRTY_BITS> m_abDirty;
    std::vector<IDInfo> m_akSelected;
    std::vector<IDInfo> m_akSelectedCities;
    IDInfo m_kLastSelected;
    CvString m_sTemp;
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
    bool m_bFocusedWidget = false;
    bool m_bPolicyNotificationSeen = false;
    bool m_bQuitDiscussionOnBack = false;
    bool m_bDontShowPopups = false;
    bool m_bLoadedGame = false;
};

ICvUserInterface2* CreateEngineInterface()
{
    static EngineInterface* s_interface = new EngineInterface;
    return s_interface;
}
