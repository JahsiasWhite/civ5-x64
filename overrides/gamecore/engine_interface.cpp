// The engine's interface object for the gameplay DLL (CvUserInterfaceImpl), read from the original.
#include "CvGameCoreDLLPCH.h"
#include "engine_ref.h"
#include "game_core.h"
#include "interface_state.h"
#include "screen_events.h"
#include "screen_libs.h"
#include <algorithm>
#include <bitset>
#include <deque>
#include <set>
#include <vector>

ScreenValues g_screenValues;

static Ref<ICvGame1> Game() { return Own(DllGetGameContext()->GetGame()); }

// 006c84e0
static ICvUnit1* FindUnit(const IDInfo& id)
{
    if (id.eOwner < 0 || id.eOwner >= MAX_PLAYERS)
        return nullptr;
    return Own(Game()->GetPlayer(id.eOwner))->GetUnit(id.iID);
}

// 00664ef0
class SelectedUnits : public ICvEnumerator {
public:
    explicit SelectedUnits(const std::vector<IDInfo>& ids) : m_ids(ids) {}
    void* DLLCALL QueryInterface(GUID id) override
        { return id == ICvUnknown::GetInterfaceId() || id == ICvEnumerator::GetInterfaceId() ? this : nullptr; }
    bool DLLCALL MoveNext() override { return ++m_at < static_cast<int>(m_ids.size()); }
    void DLLCALL Reset() override { m_at = -1; }
    ICvUnknown* DLLCALL GetCurrent() override
        { return m_at >= 0 && m_at < static_cast<int>(m_ids.size()) ? FindUnit(m_ids[m_at]) : nullptr; }

protected:
    void DLLCALL Destroy() override { ::delete this; }

private:
    std::vector<IDInfo> m_ids;
    int m_at = -1;
};

struct Popup {
    int type;
    std::string text;
    std::vector<int> data;
    std::vector<bool> options;
};
// The popups that the rules know, without BUTTONPOPUP_ (00b21598)
static const char* const s_popupNames[] = {
    "TEXT", "MAIN_MENU", "CONFIRM_MENU", "DECLAREWARMOVE", "DECLAREWARRANGESTRIKE", "CONFIRMCOMMAND", "CONFIRM_CITY_TASK",
    "CONFIRM_IMPROVEMENT_REBUILD", "GREAT_PERSON", "LOADUNIT", "LEADUNIT", "CHOOSETECH", "CITY_CAPTURED", "ANNEX_CITY",
    "LIBERATE_MINOR", "DISBANDCITY", "CHOOSEPRODUCTION", "CHOOSEPOLICY", "CHOOSECITYPURCHASE", "CHOOSEELECTION", "DIPLOVOTE",
    "ALARM", "DEAL_CANCELED", "PYTHON", "PYTHON_SCREEN", "DETAILS", "ADMIN", "ADMIN_PASSWORD", "EXTENDED_GAME", "DIPLOMACY",
    "ADDBUDDY", "FORCED_DISCONNECT", "PITBOSS_DISCONNECT", "KICKED", "FREE_COLONY", "LAUNCH", "MINOR_GOLD", "MINOR_CIV_QUEST",
    "MINOR_CIV_QUEST_COMPLETED", "MINOR_CIV_INTRUSION", "MINOR_CIV_GREETING_AND_WAR", "BARBARIAN_RANSOM",
    "MINOR_CIV_ENTER_TERRITORY", "TEMP_SPECIALISTS", "NOTIFICATION_LOG", "ECONOMIC_OVERVIEW", "MILITARY_OVERVIEW",
    "DIPLOMATIC_OVERVIEW", "DEMOGRAPHICS", "VICTORY_INFO", "MINOR_CIVS_LIST", "GIFT_CONFIRM", "RETURN_CIVILIAN",
    "CONFIRM_POLICY_BRANCH_SWITCH", "WHOS_WINNING", "NEW_ERA", "NATURAL_WONDER_REWARD", "GOODY_HUT_REWARD",
    "BARBARIAN_CAMP_REWARD", "GOLDEN_AGE_REWARD", "GREAT_PERSON_REWARD", "CITY_STATE_GREETING", "CITY_STATE_MESSAGE",
    "CITY_STATE_DIPLO", "CITY_PLOT_MANAGEMENT", "DIPLO_VOTE", "VOTE_RESULTS", "TECH_TREE", "TECH_AWARD",
    "WONDER_COMPLETED_ACTIVE_PLAYER", "ADVISOR_INFO", "ADVISOR_COUNSEL", "ADVISOR_MODAL", "RENAME_CITY", "RENAME_UNIT",
    "CHOOSE_FREE_GREAT_PERSON", "FOUND_PANTHEON", "FOUND_RELIGION", "ESPIONAGE_OVERVIEW", "RELIGION_OVERVIEW",
    "CHOOSE_TECH_TO_STEAL", "CHOOSE_MAYA_BONUS", "CHOOSE_FAITH_GREAT_PERSON", "MODDER_0", "MODDER_1", "MODDER_2", "MODDER_3",
    "MODDER_4", "MODDER_5", "MODDER_6", "MODDER_7", "MODDER_8", "MODDER_9", "MODDER_10", "MODDER_11",
};

struct LeaderMessage {
    PlayerTypes player;
    int state;
    std::string text;
    int animation, data;
};

class EngineInterface : public ICvUserInterface2 {
public:
    // 00674210
    EngineInterface() : m_iScratchDeal(Own(Game()->GetGameDeals())->CreateDeal()) { ListPopups(); }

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
    // 006664c0
    bool CanDoInterfaceMode(InterfaceModeTypes eInterfaceMode, bool bTestVisibility) override
    {
        if (eInterfaceMode == NO_INTERFACEMODE)
            return false;
        if (Own(DllGetGameContext()->GetInterfaceModeInfo(eInterfaceMode))->GetMissionType() == NO_MISSION)
            return true;
        const Ref<ICvUnit1> unit = Own(GetHeadSelectedUnit());
        return unit && unit->CanDoInterfaceMode(eInterfaceMode, bTestVisibility);
    }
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
    bool isPopupUp() override { return !m_akShownPopups.empty(); }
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
    // 00666620
    void selectGroup(ICvUnit1* pUnit, bool bShift, bool bCtrl, bool bAlt) override
    {
        setNoSelectionListCycle(false);
        Game()->SelectGroup(pUnit, bShift, bCtrl, bAlt);
    }
    // 00666680
    void selectAll(ICvPlot1* pPlot) override
    {
        setNoSelectionListCycle(false);
        Game()->SelectAll(pPlot);
    }
    // 0066cbc0
    bool RemoveFromSelectionList(ICvUnit1* pUnit) override
    {
        const auto end = std::remove(m_akSelected.begin(), m_akSelected.end(), pUnit->GetIDInfo());
        const bool found = end != m_akSelected.end();
        m_akSelected.erase(end, m_akSelected.end());
        return found;
    }
    // f_0066a5f0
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
                break;
            m_iOriginalPlotCount = getOriginalPlotCount() + 1;
        }
        if (head->GetOwner() == Game()->GetActivePlayer())
            SendToScreens("UIPathFinderUpdate", {EventValue('L', 0, "")});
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
            SendToScreens("UnitSelectionCleared");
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
    // f_00671f70
    void VisuallyDeselectUnit(ICvUnit1* pUnit) override
    {
        if (pUnit && pUnit->IsSelected()) {
            const EventValue hex = HexOf(pUnit->GetX(), pUnit->GetY());
            SendToScreens("UnitSelectionChanged", {pUnit->GetOwner(), pUnit->GetID(), hex.fields[0].second, hex.fields[1].second,
                hex.fields[2].second, false, false});
        }
    }
    ICvEnumerator* GetSelectedUnits() override { return new SelectedUnits(m_akSelected); }
    // 00670750
    void selectCity(ICvCity1* pNewValue, bool) override
    {
        if (Game()->IsCityScreenBlocked())
            return;
        const Ref<ICvCity1> old = Own(getHeadSelectedCity());
        const int oldID = old ? old->GetID() : -1;
        const int newID = pNewValue ? pNewValue->GetID() : -1;
        if (oldID == newID && (newID == -1 || isCityScreenUp()))
            return;
        setDirty(CityScreen_DIRTY_BIT, true);
        m_akSelectedCities.clear();
        if (pNewValue)
            m_akSelectedCities.push_back(pNewValue->GetIDInfo());
        else
            setCityScreenUp(false);
        updateCityScreen(old.get());
    }
    // 00666810
    void selectLookAtCity(bool bAdd) override
    {
        const Ref<ICvGame1> game = Game();
        const Ref<ICvPlayer1> player = Own(game->GetPlayer(game->GetActivePlayer()));
        const Ref<ICvCity1> city = player ? Own(player->GetCapitalCity()) : nullptr;
        if (!city)
            return;
        if (bAdd) {
            clearSelectedCities();
            addSelectedCity(city.get(), false);
        } else {
            selectCity(city.get(), false);
        }
        setCityScreenUp(true);
    }
    // 0066a8c0
    void addSelectedCity(ICvCity1* pNewValue, bool bToggle) override
    {
        if (isCityScreenUp())
            clearSelectedCities();
        const auto found = std::find(m_akSelectedCities.begin(), m_akSelectedCities.end(), pNewValue->GetIDInfo());
        if (bToggle && found != m_akSelectedCities.end())
            m_akSelectedCities.erase(found);
        else
            m_akSelectedCities.push_back(pNewValue->GetIDInfo());
        setDirty(CityScreen_DIRTY_BIT, true);
    }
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
    // 0066b640, without the borders of the city's plots
    void updateCityScreen(ICvCity1*) override
    {
        for (const InterfaceDirtyBits i : { Waypoints_DIRTY_BIT, Fog_DIRTY_BIT, PercentButtons_DIRTY_BIT, MiscButtons_DIRTY_BIT,
                 CitizenButtons_DIRTY_BIT, ResearchButtons_DIRTY_BIT, GameData_DIRTY_BIT, Help_DIRTY_BIT, Score_DIRTY_BIT,
                 UnitInfo_DIRTY_BIT, CityScreen_DIRTY_BIT, ColoredPlots_DIRTY_BIT })
            setDirty(i, true);
        Own(DllGetGameContext()->GetMap())->UpdateSymbolVisibility();
        if (Own(getHeadSelectedCity()))
            setInterfaceMode(INTERFACEMODE_SELECTION);
    }
    // 00672080, 00672180
    uint AddMessage(uint, PlayerTypes ePlayer, bool, int, const char* szString, LPCTSTR, InterfaceMessageTypes, LPCSTR,
        ColorTypes, int, int, bool, bool) override
    {
        if (ePlayer != NO_PLAYER && szString && *szString && Game()->GetActivePlayer() == ePlayer)
            SendToScreens("GameplayAlertMessage", {std::string(szString).substr(0, 255).c_str()});
        return 0;
    }
    uint AddUnitMessage(uint uiParentEvent, const IDInfo&, PlayerTypes ePlayer, bool bForce, int iLength, const char* szString,
        LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY,
        bool bShowOffScreenArrows, bool bShowOnScreenArrows) override
    {
        return AddMessage(uiParentEvent, ePlayer, bForce, iLength, szString, pszSound, eType, pszIcon, eFlashColor, iFlashX,
            iFlashY, bShowOffScreenArrows, bShowOnScreenArrows);
    }
    uint AddPlotMessage(uint, int, PlayerTypes, bool, int, const char*, LPCTSTR, InterfaceMessageTypes, LPCSTR,
        ColorTypes, int, int, bool, bool) override
        { MessageNotPorted("AddPlotMessage"); return 0; }
    uint AddCityMessage(uint, const IDInfo&, PlayerTypes, bool, int, const char*, LPCTSTR,
        InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) override
        { MessageNotPorted("AddCityMessage"); return 0; }
    void clearEventMessages() override {}
    // 00672600
    void AddPopup(const CvPopupInfo& info) override
    {
        AddPopup({info.eButtonPopupType, std::string(info.szText, strnlen(info.szText, sizeof(info.szText) - 1)),
            {info.iData1, info.iData2, info.iData3, info.iFlags}, {info.bOption1, info.bOption2}});
    }
    void AddPopupText(int, int, const char*, float) override { MessageNotPorted("AddPopupText"); }
    void PublishActivePlayerTurnStart() override { SendToScreens("ActivePlayerTurnStart"); }
    void PublishActivePlayerTurnEnd() override { SendToScreens("ActivePlayerTurnEnd"); }
    void PublishRemotePlayerTurnEnd() override { SendToScreens("RemotePlayerTurnEnd"); }
    // 00671400. Scripts have no event for a step.
    void PublishPlayerTurnStatus(CvDLLInterfaceIFaceBase::TURN_STATUS_TYPE eType, PlayerTypes ePlayer, const char* pszText) override
    {
        const std::string text = std::string(pszText ? pszText : "").substr(0, 63);
        if (eType == CvDLLInterfaceIFaceBase::TURN_START)
            SendToScreens("AIProcessingStartedForPlayer", {ePlayer, text.c_str()});
        else if (eType == CvDLLInterfaceIFaceBase::TURN_END)
            SendToScreens("AIProcessingEndedForPlayer", {ePlayer, text.c_str()});
    }
    // 00672ae0
    void AddNotification(int iID, NotificationTypes eType, const char* strToolTip, const char* strSummary, int iGameValue,
        int iExtraGameData, PlayerTypes ePlayer, int iX, int iY) override
    {
        std::vector<EventValue> values = {iID, static_cast<int>(eType), std::string(strToolTip ? strToolTip : "").substr(0, 1023).c_str(),
            std::string(strSummary ? strSummary : "").substr(0, 255).c_str(), iGameValue, iExtraGameData, ePlayer};
        if (iX >= 0 && iY >= 0) {
            values.push_back(iX);
            values.push_back(iY);
        }
        SendToScreens("NotificationAdded", values);
    }
    void RemoveNotification(int iID, PlayerTypes ePlayer) override { SendToScreens("NotificationRemoved", {iID, ePlayer}); }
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
            SendToScreens("SerialEventScoreDirty");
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
    void centerCamera(ICvUnit1*) override { MessageNotPorted("centerCamera"); }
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
    // 0066aec0
    void refreshYieldVisibleMode() override { toggleResourceVisibleMode(); }
    // 0066b7b0, 0066b810
    void toggleYieldVisibleMode() override { RequestYieldDisplay(ToggleOption("YieldOn") ? 0 : 1); }
    void toggleResourceVisibleMode() override { RequestYieldDisplay(ToggleOption("ResourceOn") ? 2 : 3); }
    // 0066af80
    void toggleGridVisibleMode() override { SendToScreens(ToggleOption("GridOn") ? "SerialEventHexGridOn" : "SerialEventHexGridOff"); }
    int getOriginalPlotCount() override { return m_iOriginalPlotCount; }
    bool isCityScreenUp() override { return m_bCityScreenUp; }
    // 0066b060, without the borders of the city's plots
    void setCityScreenUp(bool bUp) override
    {
        const Ref<ICvGame1> game = Game();
        if (game->IsCityScreenBlocked() || m_bCityScreenUp == bUp)
            return;
        if (bUp)
            game->EndTurnTimerSemaphoreIncrement();
        else
            game->EndTurnTimerSemaphoreDecrement();
        SendToScreens(bUp ? "SerialEventEnterCityScreen" : "SerialEventExitCityScreen");
        m_bCityScreenUp = bUp;
    }
    void setNoSelectionListCycle(bool bValue) override { m_bNoSelectionListCycle = bValue; }
    bool canEndTurn() const override { return m_bCanEndTurn; }
    void UpdateEndTurn() override { SendToScreens("SerialEventEndTurnDirty"); } // 00671180
    void SetEndTurnBlockingChanged(EndTurnBlockingTypes ePrev, EndTurnBlockingTypes eNew) override
        { SendToScreens("EndTurnBlockingChanged", {ePrev, eNew}); }
    // 006693c0
    void setInterfaceMode(InterfaceModeTypes eNewValue) override
    {
        if (m_eInterfaceMode != eNewValue) {
            SendToScreens("InterfaceModeChanged", {m_eInterfaceMode, eNewValue});
            m_eInterfaceMode = eNewValue;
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
            UpdateEndTurn();
    }
    void updateEndTurnTimer(float percentComplete) const override { SendToScreens("EndTurnTimerUpdate", {percentComplete}); }
    bool waitingForRemotePlayers() const override { return false; } // only in a network game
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
    void DebugCityRoutePlots(ICvPlot1*, bool) override { MessageNotPorted("DebugCityRoutePlots"); }
    void DirectionAction(DirectionTypes) override { MessageNotPorted("DirectionAction"); }
    void SetSpecificCityInfoDirty(ICvCity1* pCity, CityUpdateTypes eUpdateType) override
    {
        if (pCity)
            SendToScreens("SpecificCityInfoDirty", {pCity->GetOwner(), pCity->GetID(), eUpdateType});
    }
    void AddHexToUIRange(ICvPlot1*) override { MessageNotPorted("AddHexToUIRange"); }
    // 00671550
    void OpenEndGameMenu() override
    {
        const Ref<ICvGame1> game = Game();
        int kind = 10;
        if (game->GetVictory() != NO_VICTORY) {
            static const char* const types[] = {"VICTORY_SPACE_RACE", "VICTORY_CULTURAL", "VICTORY_DOMINATION", "VICTORY_DIPLOMATIC"};
            const Ref<ICvVictoryInfo1> victory = Own(DllGetGameContext()->GetVictoryInfo(game->GetVictory()));
            kind = static_cast<int>(std::find_if(std::begin(types), std::end(types),
                [&](const char* type) { return strcmp(type, victory->GetType()) == 0; }) - std::begin(types));
        }
        SendToScreens("EndGameShow", {kind, game->GetWinner()});
    }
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
    void OpenTechTree() override { AddPopup(CvPopupInfo(BUTTONPOPUP_TECH_TREE)); } // 00665d00
    void OpenPlayerDealScreen(PlayerTypes ePlayer) override { SendToScreens("OpenPlayerDealScreenEvent", {ePlayer}); }
    bool IsPolicyNotificationSeen() const override { return m_bPolicyNotificationSeen; }
    void SetPolicyNotificationSeen(bool bValue) override { m_bPolicyNotificationSeen = bValue; }
    bool IsForceDiscussionModeQuitOnBack() const override { return m_bQuitDiscussionOnBack; }
    void SetForceDiscussionModeQuitOnBack(bool bValue) override { m_bQuitDiscussionOnBack = bValue; }
    void SetTempString(CvString strString) override { m_sTemp = strString; }
    void PublishEndTurnDirty() const override { SendToScreens("SerialEventEndTurnDirty"); }
    // 0066d310
    void AddDeferredWonderCommand(WonderCommandType eType, ICvCity1* pCity, BuildingTypes eWonder, int iState) override
    {
        if (Game()->IsFinalInitialized())
            m_akWonderCommands.push_back({ eType, pCity->GetOwner(), Own(pCity->Plot()), eWonder, iState });
    }
    bool IsLoadedGame() const override { return m_bLoadedGame; }
    void ToggleStrategicView() override { MessageNotPorted("ToggleStrategicView"); }
    bool IsPopupQueueEmpty() override { return true; }
    bool IsModalStackEmpty() override { return true; }
    bool IsDontShowPopups() const override { return m_bDontShowPopups || Game()->IsPaused(); }
    void SetDontShowPopups(bool bValue) override { m_bDontShowPopups = bValue; }
    bool IsDealInTransit() override { return m_bDealInTransit; }
    void SetDealInTransit(bool bValue) override { m_bDealInTransit = bValue; }
    bool IsSPAutoEndTurnEnabled() override { return GetGameCoreOwner().m_bAutoEndTurn; }
    void SetSPAutoEndTurnEnabled(bool bEnable) override { SetOption(&GameCoreOwner::m_bAutoEndTurn, bEnable); }
    bool IsMPAutoEndTurnEnabled() override { return GetGameCoreOwner().m_bMultiplayerAutoEndTurn; }
    void SetMPAutoEndTurnEnabled(bool bEnable) override { SetOption(&GameCoreOwner::m_bMultiplayerAutoEndTurn, bEnable); }
    bool IsSPQuickCombatEnabled() override { return GetGameCoreOwner().m_bSinglePlayerQuickCombat; }
    void SetSPQuickCombatEnabled(bool bEnable) override { SetOption(&GameCoreOwner::m_bSinglePlayerQuickCombat, bEnable); }
    bool IsMPQuickCombatEnabled() override { return GetGameCoreOwner().m_bMultiplayerQuickCombat; }
    void SetMPQuickCombatEnabled(bool bEnable) override { SetOption(&GameCoreOwner::m_bMultiplayerQuickCombat, bEnable); }
    void PublishRemotePlayerTurnStart() override { SendToScreens("RemotePlayerTurnStart"); }
    // 006725f0
    void AddPopup(int iPopupType, int iNumData, const int* pData, int iNumFlags, const bool* pFlags) override
        { AddPopup({iPopupType, "", {pData, pData + iNumData}, {pFlags, pFlags + iNumFlags}}); }

    void Update();
    void ShowLeader(const LeaderMessage& message);
    void LeaveLeader();
    bool UpdateLeaderView();
    void SetLoadedGame(bool loaded) { m_bLoadedGame = loaded; }
    void Reset();
    bool SelectCityAtPlot(ICvPlot1* plot);
    void EqualizeDeal(bool keepMine, bool keepTheirs);
    void PopupProcessed(int type);
    int RegisterPopupType(const char* name, bool alwaysShown);
    // f_0066a810
    bool IsPopupTypeOpen(int type) const { return type == -1 ? !m_akShownPopups.empty() : m_akShownPopups.count(type) != 0; }
    const std::map<unsigned int, std::string>& GetPopupNames() const { return m_kPopupNames; }
    bool IsNoSelectionListCycle() const { return m_bNoSelectionListCycle; }
    const char* GetTempString() const { return m_sTemp.c_str(); }
    void SetInterfaceModeValue(int value) { m_iInterfaceModeValue = value; }

protected:
    // 00664ea0
    void DLLCALL Destroy() override
    {
        if (m_iReferences != 1)
            --m_iReferences;
    }

public:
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

private:
    static void SetOption(bool GameCoreOwner::* option, bool value)
    {
        GameCoreOwner owner = GetGameCoreOwner();
        owner.*option = value;
        SetGameCoreOptions(owner);
    }
    static void RequestYieldDisplay(int kind) { SendToScreens("RequestYieldDisplay", {kind, 0, EventValue::Hex(0, 0)}); }
    void AddPopup(const Popup& popup);
    void ShowPopup(const Popup& popup);
    static void SendPopup(const Popup& popup);
    void SendDirty();
    void ListPopups();
    bool IsAlwaysShown(int type) const { return m_akAlwaysShown.count(type) != 0; }

    std::map<unsigned int, std::string> m_kPopupNames; // +b38
    // +270: these show while another of the same type does, or while others keep the rest waiting.
    std::set<int> m_akAlwaysShown;
    std::set<int> m_akShownPopups;      // +20c: types that the player hasn't closed
    std::deque<Popup> m_akWaitingPopups; // +1f4: for one of their own type
    std::deque<Popup> m_akHeldPopups;    // +200: while none may show
    int m_iCleanTurn = -1;               // +1dc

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
    std::deque<LeaderMessage> m_akWaitingLeaders;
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

// 00673b60
void EngineInterface::Update()
{
    const Ref<ICvGame1> game = Game();
    if (GetEngineUtility()->IsGameCoreExecuting() || game->IsPaused())
        return;
    // 00672480
    for (size_t i = 0; i < m_akHeldPopups.size() && !IsDontShowPopups();) {
        if (!m_akShownPopups.empty() && !IsAlwaysShown(m_akHeldPopups[i].type)) {
            ++i;
            continue;
        }
        const Popup popup = m_akHeldPopups[i];
        m_akHeldPopups.erase(m_akHeldPopups.begin() + i);
        ShowPopup(popup);
    }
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
    SendDirty();
    RunWonderCommands();
}

// The end of 00673b60, without the borders
void EngineInterface::SendDirty()
{
    static const struct { InterfaceDirtyBits bit; const char* event; } events[] = {
        {CityInfo_DIRTY_BIT, "SerialEventCityInfoDirty"}, {CityScreen_DIRTY_BIT, "SerialEventCityScreenDirty"},
        {InfoPane_DIRTY_BIT, "SerialEventInfoPaneDirty"}, {UnitInfo_DIRTY_BIT, "SerialEventUnitInfoDirty"},
        {ResearchButtons_DIRTY_BIT, "SerialEventResearchDirty"}, {GameData_DIRTY_BIT, "SerialEventGameDataDirty"},
        {TurnTimer_DIRTY_BIT, "SerialEventTurnTimerDirty"}, {ColoredPlots_DIRTY_BIT, "SerialEventCityHexHighlightDirty"},
        {Policies_DIRTY_BIT, "EventPoliciesDirty"}, {PlotData_DIRTY_BIT, nullptr},
        {EspionageScreen_DIRTY_BIT, "SerialEventEspionageScreenDirty"}, {LeagueScreen_DIRTY_BIT, "SerialEventLeagueScreenDirty"},
        {GreatWorksScreen_DIRTY_BIT, "SerialEventGreatWorksScreenDirty"}};
    if (!HasScreens())
        return;
    for (const auto& event : events) {
        if (!isDirty(event.bit))
            continue;
        if (event.event)
            SendToScreens(event.event);
        else
            Own(DllGetGameContext()->GetMap())->UpdateLayout(false);
        setDirty(event.bit, false);
    }
    const int turn = Game()->GetGameTurn();
    if (m_iCleanTurn != turn) {
        for (int i = 0; i < NUM_INTERFACE_DIRTY_BITS; ++i) {
            if (isDirty(static_cast<InterfaceDirtyBits>(i)))
                setDirty(static_cast<InterfaceDirtyBits>(i), false);
        }
        m_iCleanTurn = turn;
    }
}

void EngineInterface::SendPopup(const Popup& popup)
{
    const auto data = [&popup](size_t i) { return i < popup.data.size() ? popup.data[i] : 0; };
    const auto option = [&popup](size_t i) { return i < popup.options.size() && popup.options[i]; };
    SendToScreens("SerialEventGameMessagePopup", {EventValue::Table({{"Type", popup.type}, {"Text", popup.text.c_str()},
        {"Option1", option(0)}, {"Option2", option(1)}, {"Data1", data(0)}, {"Data2", data(1)}, {"Data3", data(2)}, {"Data4", data(3)},
        {"Data5", data(4)}})});
}
// 00672560. Without screens nobody would close it.
void EngineInterface::AddPopup(const Popup& popup)
{
    if (!HasScreens())
        MessageNotPorted("AddPopup");
    else if (IsDontShowPopups())
        m_akHeldPopups.push_back(popup);
    else
        ShowPopup(popup);
}
// 006703c0
int EngineInterface::RegisterPopupType(const char* name, bool alwaysShown)
{
    if (!name || !*name)
        return -1;
    const int type = static_cast<int>(FString::Hash(name));
    m_kPopupNames[type] = name;
    if (alwaysShown)
        m_akAlwaysShown.insert(type);
    return type;
}
// f_006716e0
void EngineInterface::ListPopups()
{
    m_kPopupNames.clear();
    for (size_t i = 0; i < sizeof(s_popupNames) / sizeof(*s_popupNames); ++i)
        m_kPopupNames[static_cast<unsigned int>(i)] = std::string("BUTTONPOPUP_") + s_popupNames[i];
    m_akAlwaysShown = {0x05, 0x0b, 0x10, 0x11, 0x12, 0x1d, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x43, 0x46, 0x47, 0x4c, 0x4d, 0x4e, 0x4f,
        0x50, 0x51, 0x52, 0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x5e};
    for (const char* name : {"BUTTONPOPUP_LEAGUE_OVERVIEW", "BUTTONPOPUP_DECLAREWAR_PLUNDER_TRADE_ROUTE", "BUTTONPOPUP_CHOOSE_ARCHAEOLOGY",
             "BUTTONPOPUP_CHOOSE_IDEOLOGY", "BUTTONPOPUP_CHOOSE_INTERNATIONAL_TRADE_ROUTE", "BUTTONPOPUP_CULTURE_OVERVIEW",
             "BUTTONPOPUP_CHOOSE_TRADE_UNIT_NEW_HOME", "BUTTONPOPUP_GREAT_WORK_COMPLETED_ACTIVE_PLAYER", "BUTTONPOPUP_TRADE_ROUTE_OVERVIEW",
             "BUTTONPOPUP_CHOOSE_GOODY_HUT_REWARD", "BUTTONPOPUP_LEAGUE_SPLASH", "BUTTONPOPUP_CHOOSE_ADMIRAL_PORT"})
        RegisterPopupType(name, true);
    RegisterPopupType("BUTTONPOPUP_LEAGUE_PROJECT_COMPLETED", false);
}
// 006708b0
void EngineInterface::ShowPopup(const Popup& popup)
{
    if (m_akShownPopups.count(popup.type) && !IsAlwaysShown(popup.type)) {
        m_akWaitingPopups.push_back(popup);
        return;
    }
    m_akShownPopups.insert(popup.type);
    SendPopup(popup);
}
// 00670aa0
void EngineInterface::PopupProcessed(int type)
{
    const auto next = std::find_if(m_akWaitingPopups.begin(), m_akWaitingPopups.end(), [type](const Popup& popup) { return popup.type == type; });
    if (next == m_akWaitingPopups.end()) {
        m_akShownPopups.erase(type);
        return;
    }
    SendPopup(*next);
    m_akWaitingPopups.erase(next);
}

// 00666c80
bool EngineInterface::SelectCityAtPlot(ICvPlot1* plot)
{
    const Ref<ICvCity1> city = plot ? Own(plot->GetPlotCity()) : nullptr;
    if (!city)
        return false;
    const Ref<ICvGame1> game = Game();
    const PlayerTypes active = game->GetActivePlayer();
    const PlayerTypes owner = city->GetOwner();
    if (!game->CanOpenCityScreen(active, city.get())) {
        if (Own(game->GetPlayer(owner))->IsMinorCiv() && plot->IsRevealed(game->GetActiveTeam(), false)
            && Own(DllGetGameContext()->GetTeam(game->GetActiveTeam()))->IsHasMet(city->GetTeam()))
            AddPopup(CvPopupInfo(BUTTONPOPUP_CITY_STATE_DIPLO, owner));
        return false;
    }
    const Ref<ICvPlayer1> player = Own(game->GetPlayer(active));
    if (city->IsPuppet() || (player && !player->IsTurnActive()))
        g_screenValues.viewingCity = true;
    ClearSelectionList();
    selectCity(city.get(), false);
    setCityScreenUp(true);
    lookAt(plot, CAMERALOOKAT_CITY_ZOOM_IN);
    return true;
}

// 00667f10: the other player changes the deal until it is fair.
void EngineInterface::EqualizeDeal(bool keepMine, bool keepTheirs)
{
    const Ref<ICvGame1> game = Game();
    const PlayerTypes active = game->GetActivePlayer();
    const Ref<ICvDeal1> deal = Own(GetScratchDeal());
    const PlayerTypes other = deal->GetOtherPlayer(active);
    const Ref<ICvPlayer1> player = Own(game->GetPlayer(other));
    const Ref<ICvGameDeals1> deals = Own(game->GetGameDeals());
    deals->SetTempDeal(deal.get());
    const Ref<ICvDeal1> changed = Own(deals->GetTempDeal());
    bool good = false, impossible = false;
    const bool fair = Own(player->GetDealAI())->DoEqualizeDealWithHuman(changed.get(), active, keepMine, keepTheirs, good, impossible);
    const Ref<ICvDiplomacyAI1> diplomacy = Own(player->GetDiplomacyAI());
    const auto text = [&diplomacy](int message) { return diplomacy->GetDiploStringForMessage(static_cast<DiploMessageTypes>(message), NO_PLAYER, ""); };
    if (fair) {
        const char* const said = text(good ? 0x8c : 0x8d);
        SetScratchDeal(changed.get());
        GetEngineUtility()->GameplayDiplomacyAILeaderMessage(other, DIPLO_UI_STATE_TRADE_AI_MAKES_OFFER, said,
            static_cast<LeaderheadAnimationTypes>(good ? 0x1e : 9), -1);
    } else {
        GetEngineUtility()->GameplayDiplomacyAILeaderMessage(other, DIPLO_UI_STATE_TRADE_AI_REJECTS_OFFER, text(impossible ? 0x8f : 0x8e),
            static_cast<LeaderheadAnimationTypes>(0x11), -1);
    }
}

static void SendLeader(const LeaderMessage& message)
{
    SendToScreens("AILeaderMessage", {message.player, message.state, message.text.c_str(), message.animation, message.data});
}

// 00672850. Only the text and the choices are shown.
void EngineInterface::ShowLeader(const LeaderMessage& message)
{
    const PlayerTypes player = message.player;
    const Ref<ICvGame1> game = Game();
    if (!game->IsFinalInitialized() || (game->GetVictory() != NO_VICTORY && game->GetGameState() == GAMESTATE_OVER))
        return;
    if (m_eLeader != NO_PLAYER && m_eLeader != player) {
        m_akWaitingLeaders.push_back(message);
        return;
    }
    if (m_eLeader == NO_PLAYER && Own(DllGetGameContext()->GetPreGame())->isNetworkMultiplayerGame())
        NotPorted("ShowLeader in a network game");
    m_eLeader = player;
    SendLeader(message);
}

// 006726a0
void EngineInterface::LeaveLeader()
{
    if (g_screenValues.leaderScreenUp)
        return;
    if (!m_akWaitingLeaders.empty()) {
        const LeaderMessage message = m_akWaitingLeaders.front();
        m_akWaitingLeaders.pop_front();
        m_eLeader = message.player;
        SendLeader(message);
        return;
    }
    if (m_eLeader != NO_PLAYER)
        SendToScreens("LeavingLeaderViewMode");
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
    m_akShownPopups.clear();
    m_akWaitingPopups.clear();
    m_akHeldPopups.clear();
    m_iCleanTurn = -1;
    g_screenValues = ScreenValues();
    m_eLeader = NO_PLAYER;
    m_bLoadedGame = false;
    // f_00671d90
    ListPopups();
    m_abDirty.reset();
    m_kLastSelected = IDInfo();
    m_sTemp.clear();
    m_eInterfaceMode = INTERFACEMODE_SELECTION;
    m_iInterfaceModeValue = m_iOriginalPlotCount = m_iOriginalPlotIndex = -1;
    m_iCycleSelectionCounter = m_iEndTurnCounter = m_iStartDiploRepeats = m_iOfferTradeRepeats = 0;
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
void ShowLeader(PlayerTypes player, int state, const char* text, int animation, int data)
    { g_interface->ShowLeader({player, state, std::string(text ? text : "").substr(0, 1023), animation, data}); }
void LeaveLeader() { g_interface->LeaveLeader(); }
bool UpdateLeaderView() { return g_interface->UpdateLeaderView(); }
void ResetEngineInterface() { g_interface->Reset(); }
void SetLoadedGame(bool loaded) { g_interface->SetLoadedGame(loaded); }

bool CanSelectionListWork() { return g_interface->CanSelectionListWork(); }
void SetInterfaceModeValue(int value) { g_interface->SetInterfaceModeValue(value); }
const char* GetTempString() { return g_interface->GetTempString(); }
bool SelectCityAtPlot(ICvPlot1* plot) { return g_interface->SelectCityAtPlot(plot); }
void EqualizeDeal(bool keepMine, bool keepTheirs) { g_interface->EqualizeDeal(keepMine, keepTheirs); }
void PopupProcessed(int type) { g_interface->PopupProcessed(type); }
int RegisterPopupType(const char* name, bool alwaysShown) { return g_interface->RegisterPopupType(name, alwaysShown); }
bool IsPopupTypeOpen(int type) { return g_interface->IsPopupTypeOpen(type); }
const std::map<unsigned int, std::string>& GetPopupNames() { return g_interface->GetPopupNames(); }
bool IsNoSelectionListCycle() { return g_interface->IsNoSelectionListCycle(); }
// 0066b0f0, without a map for the mouse to point at
void SendPathfinderUpdate() { SendToScreens("UIPathFinderUpdate", {EventValue('L', 0, "")}); }
