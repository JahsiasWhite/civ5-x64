// UI: what the screens of a running game ask the engine. Read from the original (00760d50).
// Left out: what needs the map, sound or Steam, the hall of fame, saving and deleting, and what only tablets or the original's tools use.
#include "CvGameCoreDLLPCH.h"
#include "engine_catalog.h"
#include "engine_ref.h"
#include "game_core.h"
#include "game_saver.h"
#include "interface_state.h"
#include "screen_events.h"
#include "screen_libs.h"
#include <map>

static ICvUserInterface2* Screen() { return GC.GetEngineUserInterface(); }
static Ref<ICvGame1> Game() { return Own(DllGetGameContext()->GetGame()); }
static Ref<ICvGameDeals1> Deals() { return Own(Game()->GetGameDeals()); }
static Ref<ICvPlayer1> Player(PlayerTypes player) { return Own(Game()->GetPlayer(player)); }
static Ref<ICvScriptSystemUtility1> Scripts() { return Own(DllGetGameContext()->GetScriptSystemUtility()); }
static int PushBool(lua_State* L, bool value) { lua_pushboolean(L, value); return 1; }
static int PushInt(lua_State* L, int value) { lua_pushinteger(L, value); return 1; }

// Functions that only call the interface
#define CALL(name, call) static int name(lua_State*) { call; return 0; }
#define GET_BOOL(name, value) static int name(lua_State* L) { return PushBool(L, value); }
#define GET_INT(name, value) static int name(lua_State* L) { return PushInt(L, value); }
#define SET_BOOL(name, call) static int name(lua_State* L) { const bool value = lua_toboolean(L, 1) != 0; call; return 0; }
#define SET_INT(name, call) static int name(lua_State* L) { const int value = static_cast<int>(lua_tointeger(L, 1)); call; return 0; }

GET_BOOL(DebugFlag, false)
GET_BOOL(GetDontShowPopups, Screen()->IsDontShowPopups())
GET_BOOL(IsPopupUp, Screen()->isPopupUp())
GET_BOOL(IsPopupQueued, Screen()->isPopupQueued())
GET_BOOL(IsDiploOrPopupWaiting, Screen()->isDiploOrPopupWaiting())
GET_BOOL(ShiftKeyDown, gDLL->shiftKey())
GET_BOOL(AltKeyDown, gDLL->altKey())
GET_BOOL(CtrlKeyDown, gDLL->ctrlKey())

CALL(MakeSelectionListDirty, Screen()->makeSelectionListDirty())
GET_BOOL(CanSelectionListFound, Screen()->CanSelectionListFound())
static int CanSelectionListWork(lua_State* L) { return PushBool(L, ::CanSelectionListWork()); }
CALL(ClearSelectionList, Screen()->ClearSelectionList())
CALL(ClearSelectedCities, Screen()->clearSelectedCities())
GET_BOOL(IsCitySelection, Screen()->isCitySelection())
GET_INT(GetCycleSelectionCounter, Screen()->getCycleSelectionCounter())
GET_INT(GetEndTurnCounter, Screen()->getEndTurnCounter())
SET_INT(SetCycleSelectionCounter, Screen()->setCycleSelectionCounter(value))
SET_INT(ChangeCycleSelectionCounter, Screen()->changeCycleSelectionCounter(value))
SET_INT(SetEndTurnCounter, Screen()->setEndTurnCounter(value))
SET_INT(ChangeEndTurnCounter, Screen()->changeEndTurnCounter(value))
SET_BOOL(SetNoSelectionListCycle, Screen()->setNoSelectionListCycle(value))
GET_BOOL(IsCombatFocus, Screen()->isCombatFocus())
GET_BOOL(IsFocused, Screen()->isFocused())
CALL(MakeInterfaceDirty, Screen()->makeInterfaceDirty())

GET_BOOL(IsNoSelectionListCycle, ::IsNoSelectionListCycle())
SET_BOOL(SetCombatFocus, Screen()->setCombatFocus(value))
GET_BOOL(IsHasMovedUnit, Screen()->isHasMovedUnit())
SET_BOOL(SetHasMovedUnit, Screen()->setHasMovedUnit(value))
SET_BOOL(SetCanEndTurn, Screen()->setCanEndTurn(value))
GET_BOOL(UpdateCursorType, Screen()->updateCursorType())
GET_INT(GetOriginalPlotCount, Screen()->getOriginalPlotCount())
SET_BOOL(BulkHideUI, SendToScreens("SystemUpdateUI", {value ? 3 : 4, "", 0, 0, "", ""})) // f_00669e70
CALL(OpenTechTree, Screen()->OpenTechTree())
// These do nothing in the original either.
CALL(ClearEventMessages, Screen()->clearEventMessages())
CALL(ReleaseLockedCamera, Screen()->releaseLockedCamera())
SET_INT(LookAtCityOffset, Screen()->lookAtCityOffset(value))
SET_INT(ChangePlotListColumn, Screen()->changePlotListColumn(value))
GET_INT(GetPlotListColumn, Screen()->getPlotListColumn())
CALL(VerifyPlotListColumn, Screen()->verifyPlotListColumn())
GET_INT(GetPlotListOffset, Screen()->getPlotListOffset())
SET_BOOL(SetDiplomacyLocked, Screen()->setDiplomacyLocked(value))
GET_BOOL(IsDiplomacyLocked, Screen()->isDiplomacyLocked())
SET_BOOL(SetForcePopup, Screen()->setForcePopup(value))
GET_BOOL(IsForcePopup, Screen()->isForcePopup())
SET_BOOL(SetInAdvancedStart, Screen()->setInAdvancedStart(value))
GET_BOOL(IsInAdvancedStart, Screen()->isInAdvancedStart())
SET_BOOL(SetBusy, Screen()->setBusy(value))
static int SetFlashing(lua_State* L)
{
    Screen()->setFlashing(static_cast<PlayerTypes>(lua_tointeger(L, 1)), lua_toboolean(L, 2) != 0);
    return 0;
}
static int IsFlashing(lua_State* L) { return PushBool(L, Screen()->isFlashing(static_cast<PlayerTypes>(lua_tointeger(L, 1)))); }
static int ExitingToMainMenu(lua_State* L) { Screen()->exitingToMainMenu(luaL_optstring(L, 1, nullptr)); return 0; }

GET_BOOL(IsCityScreenUp, Screen()->isCityScreenUp())
SET_BOOL(SetCityScreenUp, Screen()->setCityScreenUp(value))
GET_BOOL(IsCityScreenViewingMode, g_screenValues.viewingCity)
SET_BOOL(SetCityScreenViewingMode, g_screenValues.viewingCity = value)
GET_BOOL(CanEndTurn, Screen()->canEndTurn())
GET_BOOL(WaitingForRemotePlayers, Screen()->waitingForRemotePlayers())
GET_BOOL(IsCameraMoving, false) // there is no camera

GET_INT(GetInterfaceMode, Screen()->getInterfaceMode())
SET_INT(SetInterfaceMode, Screen()->setInterfaceMode(static_cast<InterfaceModeTypes>(value)))
GET_INT(GetInterfaceModeValue, Screen()->GetInterfaceModeValue())
static int SetInterfaceModeValue(lua_State* L) { ::SetInterfaceModeValue(lua_tointeger(L, 1)); return 0; }
GET_INT(GetInterfaceModeDebugItemID1, g_screenValues.modeItem1)
GET_INT(GetInterfaceModeDebugItemID2, g_screenValues.modeItem2)
SET_INT(SetInterfaceModeDebugItemID1, g_screenValues.modeItem1 = value)
SET_INT(SetInterfaceModeDebugItemID2, g_screenValues.modeItem2 = value)
static int CanDoInterfaceMode(lua_State* L)
{
    // The second argument, as scripts call it with a colon
    return PushBool(L, Screen()->CanDoInterfaceMode(static_cast<InterfaceModeTypes>(lua_tointeger(L, 2)), false));
}

CALL(RefreshYieldVisibleMode, Screen()->refreshYieldVisibleMode())
CALL(ToggleYieldVisibleMode, Screen()->toggleYieldVisibleMode())
CALL(ToggleResourceVisibleMode, Screen()->toggleResourceVisibleMode())
CALL(ToggleGridVisibleMode, Screen()->toggleGridVisibleMode())
static void RequestYieldDisplay(int kind) { SendToScreens("RequestYieldDisplay", {kind, 0, EventValue::Hex(0, 0)}); }
SET_BOOL(SetYieldVisibleMode, RequestYieldDisplay(value ? 0 : 1))    // 0066af00
SET_BOOL(SetResourceVisibleMode, RequestYieldDisplay(value ? 2 : 3)) // 0066af40
SET_BOOL(SetGridVisibleMode, SendToScreens(value ? "SerialEventHexGridOn" : "SerialEventHexGridOff")) // 006693a0

CALL(incTurnTimerSemaphore, Game()->EndTurnTimerSemaphoreIncrement())
CALL(decTurnTimerSemaphore, Game()->EndTurnTimerSemaphoreDecrement())
CALL(interruptTurnTimer, Game()->EndTurnTimerReset())

CALL(RequestMinimapBroadcast, MessageNotPorted("RequestMinimapBroadcast")) // the map's picture
static int SendPathfinderUpdate(lua_State*) { ::SendPathfinderUpdate(); return 0; }
static int GetTempString(lua_State* L) { lua_pushstring(L, ::GetTempString()); return 1; }
// Where it starts: no map tells where the mouse is.
static int GetMouseOverHex(lua_State* L) { lua_pushinteger(L, 0); lua_pushinteger(L, 0); return 2; }
static int IsDirty(lua_State* L) { return PushBool(L, Screen()->isDirty(static_cast<InterfaceDirtyBits>(lua_tointeger(L, 1)))); }
static int SetDirty(lua_State* L)
{
    Screen()->setDirty(static_cast<InterfaceDirtyBits>(lua_tointeger(L, 1)), lua_toboolean(L, 2) != 0);
    return 0;
}

// Units, cities and plots
static int GetHeadSelectedUnit(lua_State* L)
{
    if (const Ref<ICvUnit1> unit = Own(Screen()->GetHeadSelectedUnit()))
        Scripts()->PushCvUnitInstance(L, unit.get());
    else
        lua_pushnil(L);
    return 1;
}
static int GetLastSelectedUnit(lua_State* L)
{
    Scripts()->PushCvUnitInstance(L, Own(Screen()->getLastSelectedUnit()).get());
    return 1;
}
static int SetLastSelectedUnit(lua_State* L)
{
    Screen()->setLastSelectedUnit(Own(Scripts()->GetCvUnitInstance(L, 1, true)).get());
    return 0;
}
static int SelectUnit(lua_State* L) // 0075c450
{
    const Ref<ICvUnit1> unit = Own(Scripts()->GetCvUnitInstance(L, 1, true));
    Screen()->selectUnit(unit.get(), lua_toboolean(L, 2) != 0, lua_toboolean(L, 3) != 0, lua_toboolean(L, 4) != 0);
    return 0;
}
static int SelectAll(lua_State* L)
{
    Screen()->selectAll(Own(Scripts()->GetCvPlotInstance(L, 1, true)).get());
    return 0;
}
static int RemoveFromSelectionList(lua_State* L)
{
    return PushBool(L, Screen()->RemoveFromSelectionList(Own(Scripts()->GetCvUnitInstance(L, 1, true)).get()));
}
static int GetSelectionPlot(lua_State* L)
{
    Scripts()->PushCvPlotInstance(L, Own(Screen()->getSelectionPlot()).get());
    return 1;
}
static int GetHeadSelectedCity(lua_State* L)
{
    Scripts()->PushCvCityInstance(L, Own(Screen()->getHeadSelectedCity()).get());
    return 1;
}
static int IsCitySelected(lua_State* L) { return PushBool(L, Screen()->isCitySelected(Own(Scripts()->GetCvCityInstance(L, 1, true)).get())); }
static int SelectCity(lua_State* L) // 0075cb10
{
    Screen()->selectCity(Own(Scripts()->GetCvCityInstance(L, 1, true)).get(), lua_toboolean(L, 2) != 0);
    return 0;
}
static int GetSelectedUnitID(lua_State* L)
{
    const Ref<ICvUnit1> unit = Own(Screen()->GetHeadSelectedUnit());
    return PushInt(L, unit ? unit->GetID() : -1);
}
static int SelectGroup(lua_State* L)
{
    const Ref<ICvUnit1> unit = Own(Scripts()->GetCvUnitInstance(L, 1, true));
    Screen()->selectGroup(unit.get(), lua_toboolean(L, 2) != 0, lua_toboolean(L, 3) != 0, lua_toboolean(L, 4) != 0);
    return 0;
}
static int InsertIntoSelectionList(lua_State* L)
{
    const Ref<ICvUnit1> unit = Own(Scripts()->GetCvUnitInstance(L, 1, true));
    Screen()->InsertIntoSelectionList(unit.get(), lua_toboolean(L, 2) != 0, lua_toboolean(L, 3) != 0, luaL_optinteger(L, 4, 0) != 0,
        luaL_optinteger(L, 5, 0) != 0, luaL_optinteger(L, 6, 0) != 0);
    return 0;
}
static int GetOriginalPlot(lua_State* L)
{
    const Ref<ICvMap1> map = Own(DllGetGameContext()->GetMap());
    Scripts()->PushCvPlotInstance(L, Own(map->GetPlotByIndex(Screen()->getOriginalPlotIndex())).get());
    return 1;
}
static int AddSelectedCity(lua_State* L)
{
    Screen()->addSelectedCity(Own(Scripts()->GetCvCityInstance(L, 1, true)).get(), luaL_optinteger(L, 2, 0) != 0);
    return 0;
}
static int SelectLookAtCity(lua_State* L) { Screen()->selectLookAtCity(luaL_optinteger(L, 1, 0) != 0); return 0; }
static int UpdateCityScreen(lua_State* L)
{
    Screen()->updateCityScreen(Own(Scripts()->GetCvCityInstance(L, 1, false)).get());
    return 0;
}
static int DoSelectCityAtPlot(lua_State* L) { return PushBool(L, SelectCityAtPlot(Own(Scripts()->GetCvPlotInstance(L, 1, true)).get())); }
static int LookAt(lua_State* L)
{
    const Ref<ICvPlot1> plot = Own(Scripts()->GetCvPlotInstance(L, 1, true));
    Screen()->lookAt(plot.get(), static_cast<CameraLookAtTypes>(lua_tointeger(L, 2)));
    return 0;
}
static int LookAtSelectionPlot(lua_State* L) { Screen()->lookAtSelectionPlot(luaL_optinteger(L, 1, 0) != 0); return 0; }
static int SetPlaceUnit(lua_State* L) // 00664f60
{
    g_screenValues.placeUnit = Own(Scripts()->GetCvUnitInstance(L, 1, true))->GetIDInfo();
    return 0;
}
static int GetPlaceUnit(lua_State* L)
{
    const IDInfo& id = g_screenValues.placeUnit;
    const bool valid = id.eOwner >= 0 && id.eOwner < MAX_PLAYERS;
    Scripts()->PushCvUnitInstance(L, valid ? Own(Player(id.eOwner)->GetUnit(id.iID)).get() : nullptr);
    return 1;
}
CALL(ClearPlaceUnit, g_screenValues.placeUnit = IDInfo())
static int CanPlaceUnitAt(lua_State* L) // 00666970
{
    const Ref<ICvUnit1> unit = Own(Scripts()->GetCvUnitInstance(L, 1, true));
    const Ref<ICvPlot1> plot = Own(Scripts()->GetCvPlotInstance(L, 2, true));
    return PushBool(L, Game()->CanMoveUnitTo(unit.get(), plot.get()));
}

// 0075e880, 0075e680, without the units that look different for some civilizations (006cc660)
static int PushUnitPicture(lua_State* L, const char* query)
{
    int unit = -1;
    if (lua_type(L, 1) == LUA_TNUMBER)
        unit = lua_tointeger(L, 1);
    else if (const Ref<ICvUnit1> object = Own(Scripts()->GetCvUnitInstance(L, 1, true)))
        unit = object->GetUnitType();
    Database::Results results;
    if (unit != -1 && GetGameCoreOwner().m_pGameDatabase->Execute(results, query) && results.Bind(1, unit) && results.Step()) {
        lua_pushinteger(L, results.GetInt(1));
        lua_pushstring(L, results.GetText(0));
    } else {
        lua_pushinteger(L, -1);
        lua_pushstring(L, "");
    }
    return 2;
}
static int GetUnitPortraitIcon(lua_State* L) { return PushUnitPicture(L, "SELECT IconAtlas, PortraitIndex FROM Units WHERE ID = ? LIMIT 1"); }
static int GetUnitFlagIcon(lua_State* L) { return PushUnitPicture(L, "SELECT UnitFlagAtlas, UnitFlagIconOffset FROM Units WHERE ID = ? LIMIT 1"); }

// Notifications and popups
static Ref<ICvPlayer1> ActivePlayer() { return Player(Game()->GetActivePlayer()); }
static int ActivateNotification(lua_State* L) // 00667670
{
    const Ref<ICvPlayer1> player = ActivePlayer();
    if (player && player->IsTurnActive())
        player->ActivateNotification(lua_tointeger(L, 1));
    return 0;
}
static int RemoveNotification(lua_State* L) // 00667530
{
    const int id = lua_tointeger(L, 1);
    const Ref<ICvPlayer1> player = ActivePlayer();
    if (player && (player->IsTurnActive() || Own(DllGetGameContext()->GetPreGame())->slotStatus(player->GetID()) == SS_OBSERVER)
        && player->MayUserDismissNotification(id))
        player->DismissNotification(id, true);
    return 0;
}
static int RebroadcastNotifications(lua_State*) // 00667740
{
    if (const Ref<ICvPlayer1> player = ActivePlayer())
        player->RebroadcastNotifications();
    return 0;
}
static int AddPopup(lua_State* L) // 0075f910
{
    luaL_checktype(L, 1, LUA_TTABLE);
    const auto number = [L](const char* name) {
        lua_getfield(L, 1, name);
        const int value = lua_tointeger(L, -1);
        lua_pop(L, 1);
        return value;
    };
    const auto flag = [L](const char* name) {
        lua_getfield(L, 1, name);
        const bool value = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        return value;
    };
    CvPopupInfo info(static_cast<ButtonPopupTypes>(number("Type")), number("Data1"), number("Data2"), number("Data3"), number("Data4"),
        flag("Option1"), flag("Option2"));
    lua_getfield(L, 1, "Text");
    const char* const text = lua_tostring(L, -1);
    snprintf(info.szText, sizeof(info.szText), "%s", text ? text : "");
    lua_pop(L, 1);
    Screen()->AddPopup(info);
    return 0;
}

static int IsPopupTypeOpen(lua_State* L) { return PushBool(L, ::IsPopupTypeOpen(luaL_optinteger(L, 1, -1))); }
static int RegisterPopupType(lua_State* L)
{
    return PushInt(L, ::RegisterPopupType(luaL_checkstring(L, 1), !lua_isnoneornil(L, 2) && lua_toboolean(L, 2)));
}
GET_INT(GetPopupTypeCount, static_cast<int>(GetPopupNames().size()))
static int GetPopupTypeByIndex(lua_State* L) // f_00669300
{
    int index = luaL_checkinteger(L, 1);
    for (const auto& popup : GetPopupNames()) {
        if (index-- == 0)
            return PushInt(L, static_cast<int>(popup.first));
    }
    return PushInt(L, -1);
}
static int GetPopupType(lua_State* L) // f_00669280
{
    if (lua_type(L, 1) != LUA_TSTRING)
        return PushInt(L, luaL_checkinteger(L, 1));
    const char* const name = lua_tostring(L, 1);
    for (const auto& popup : GetPopupNames()) {
        if (*name && popup.second == name)
            return PushInt(L, static_cast<int>(popup.first));
    }
    return PushInt(L, -1);
}
static int GetPopupTypeName(lua_State* L)
{
    const char* name = "";
    if (lua_type(L, 1) == LUA_TSTRING) {
        name = lua_tostring(L, 1);
    } else if (lua_type(L, 1) == LUA_TNUMBER) {
        const auto popup = GetPopupNames().find(static_cast<unsigned int>(lua_tointeger(L, 1)));
        if (popup != GetPopupNames().end())
            name = popup->second.c_str();
    }
    lua_pushstring(L, name);
    return 1;
}

// Leaders and deals
SET_BOOL(SetLeaderHeadRootUp, g_screenValues.leaderScreenUp = value)
GET_BOOL(GetLeaderHeadRootUp, g_screenValues.leaderScreenUp)
CALL(RequestLeaveLeader, LeaveLeader())
GET_BOOL(IsAIRequestingConcessions, Screen()->IsAIRequestingConcessions())
GET_BOOL(IsHumanMakingDemand, Screen()->IsHumanMakingDemand())
GET_BOOL(IsForceDiscussionModeQuitOnBack, Screen()->IsForceDiscussionModeQuitOnBack())
SET_BOOL(SetForceDiscussionModeQuitOnBack, Screen()->SetForceDiscussionModeQuitOnBack(value))
GET_INT(GetStartDiploRepeatCount, Screen()->GetStartDiploRepeatCount())
SET_INT(ChangeStartDiploRepeatCount, Screen()->ChangeStartDiploRepeatCount(value))
GET_INT(GetOfferTradeRepeatCount, Screen()->GetOfferTradeRepeatCount())
SET_INT(SetOfferTradeRepeatCount, Screen()->SetOfferTradeRepeatCount(value))
SET_INT(ChangeOfferTradeRepeatCount, Screen()->ChangeOfferTradeRepeatCount(value))
GET_INT(GetRepeatActionPlayer, g_screenValues.repeatPlayer)
SET_INT(SetRepeatActionPlayer, g_screenValues.repeatPlayer = value)

static int GetScratchDeal(lua_State* L)
{
    Scripts()->PushCvDealInstance(L, Own(Screen()->GetScratchDeal()).get());
    return 1;
}
static void AskLeader(PlayerTypes other, DiploMessageTypes message, DiploUIStateTypes state, int animation)
{
    const Ref<ICvPlayer1> player = Player(other);
    if (player->IsHuman())
        return;
    const Ref<ICvDiplomacyAI1> diplomacy = Own(player->GetDiplomacyAI());
    gDLL->GameplayDiplomacyAILeaderMessage(player->GetID(), state, diplomacy->GetDiploStringForMessage(message, NO_PLAYER, ""),
        static_cast<LeaderheadAnimationTypes>(animation), -1);
}
SET_INT(OnHumanOpenedTradeScreen, AskLeader(static_cast<PlayerTypes>(value), static_cast<DiploMessageTypes>(0x1f), DIPLO_UI_STATE_TRADE, 0xf)) // 00667bb0
SET_INT(OnHumanDemand, AskLeader(static_cast<PlayerTypes>(value), static_cast<DiploMessageTypes>(0x1e), DIPLO_UI_STATE_HUMAN_DEMAND, 0x1f)) // 00667c50
// 00667cf0, 00667e40. An offer to another person, which the original sends over the network, isn't ported.
static void Offer(bool demand)
{
    const Ref<ICvDeal1> deal = Own(Screen()->GetScratchDeal());
    const Ref<ICvPlayer1> player = Player(deal->GetOtherPlayer(Game()->GetActivePlayer()));
    if (player->IsHuman()) {
        if (!demand)
            MessageNotPorted("DoProposeDeal");
    } else if (!Screen()->IsDealInTransit()) {
        const Ref<ICvDealAI1> leader = Own(player->GetDealAI());
        demand ? leader->DoHumanDemand(deal.get()) : leader->DoHumanOfferDealToThisAI(deal.get());
    }
}
CALL(DoProposeDeal, Offer(false))
CALL(DoDemand, Offer(true))
CALL(DoEqualizeDealWithHuman, EqualizeDeal(false, false))
CALL(DoWhatWillAIGive, EqualizeDeal(false, true))
CALL(DoWhatDoesAIWant, EqualizeDeal(true, false))
static int HasMadeProposal(lua_State* L) { return PushInt(L, Deals()->HasMadeProposal(static_cast<PlayerTypes>(lua_tointeger(L, 1)))); }
static int ProposedDealExists(lua_State* L)
{
    return PushBool(L, Deals()->ProposedDealExists(static_cast<PlayerTypes>(lua_tointeger(L, 1)), static_cast<PlayerTypes>(lua_tointeger(L, 2))));
}
// 006681d0, 00668330, 006683d0
static int Load(const Ref<ICvDeal1>& deal)
{
    if (deal)
        Screen()->SetScratchDeal(deal.get());
    return 0;
}
static int LoadProposedDeal(lua_State* L)
{
    return Load(Own(Deals()->GetProposedDeal(static_cast<PlayerTypes>(lua_tointeger(L, 1)), static_cast<PlayerTypes>(lua_tointeger(L, 2)))));
}
static int LoadCurrentDeal(lua_State* L) { return Load(Own(Deals()->GetCurrentDeal(static_cast<PlayerTypes>(lua_tointeger(L, 1)), lua_tointeger(L, 2)))); }
static int LoadHistoricDeal(lua_State* L) { return Load(Own(Deals()->GetHistoricDeal(static_cast<PlayerTypes>(lua_tointeger(L, 1)), lua_tointeger(L, 2)))); }
static int GetNumCurrentDeals(lua_State* L) { return PushInt(L, Deals()->GetNumCurrentDeals(static_cast<PlayerTypes>(lua_tointeger(L, 1)))); }
static int GetNumHistoricDeals(lua_State* L) { return PushInt(L, Deals()->GetNumHistoricDeals(static_cast<PlayerTypes>(lua_tointeger(L, 1)))); }

static int DoFinalizePlayerDeal(lua_State* L)
{
    SendDealFinalized(static_cast<PlayerTypes>(lua_tointeger(L, 1)), static_cast<PlayerTypes>(lua_tointeger(L, 2)), lua_toboolean(L, 3) != 0);
    return 0;
}
static int TestLeaderMessage(lua_State* L) // f_0075e5d0
{
    const int from = lua_tointeger(L, 1), to = lua_tointeger(L, 2);
    if (from >= 0 && from <= 63 && to >= 0 && to <= 63) {
        if (const Ref<ICvDiplomacyAI1> leader = Own(Player(static_cast<PlayerTypes>(from))->GetDiplomacyAI()))
            leader->TestUIDiploStatement(static_cast<PlayerTypes>(to), static_cast<DiploStatementTypes>(lua_tointeger(L, 3)), lua_tointeger(L, 4));
    }
    return 1; // the last argument, as in the original
}

static int GetDllGUID(lua_State* L) // f_0075dfd0
{
    const std::string id = GuidText(DllGetGameContext()->GetDLLGUID(), true);
    lua_pushstring(L, id.substr(1, id.size() - 2).c_str()); // without the braces
    return 1;
}
GET_INT(GetLeaderboardUserDataVersion, 1)

CALL(QuickSave, Saves::QuickSave())

// 004b8320, 004b8360. What the player saw before is only read; what they see now is forgotten at the end.
static std::map<std::string, bool> s_messagesSeen;
static bool s_messagesForgotten;
static int SetAdvisorMessageHasBeenSeen(lua_State* L) { s_messagesSeen[luaL_checkstring(L, 1)] = lua_toboolean(L, 2) != 0; return 0; }
static int HasAdvisorMessageBeenSeen(lua_State* L)
{
    const char* const name = luaL_checkstring(L, 1);
    const auto known = s_messagesSeen.find(name);
    if (known != s_messagesSeen.end())
        return PushBool(L, known->second);
    bool seen = false;
    if (!s_messagesForgotten && !GetHistoryFile().empty() && GetFileAttributesW(Wide(GetHistoryFile().c_str()).c_str()) != INVALID_FILE_ATTRIBUTES) {
        Database::Connection history(GetHistoryFile().c_str(), 1); // only to read
        Database::Results results;
        seen = history.Execute(results, "select 1 from AdvisorMessagesViewed where MessageName = ? LIMIT 1") && results.Bind(1, name)
            && results.Step();
    }
    s_messagesSeen[name] = seen;
    return PushBool(L, seen);
}
// f_004b83f0
void ForgetAdvisorMessages()
{
    s_messagesSeen.clear();
    s_messagesForgotten = true;
}

void AddGameUI(lua_State* L)
{
#define FUNCTION(name) {#name, name}
    static const luaL_Reg functions[] = {
        FUNCTION(DebugFlag), FUNCTION(GetDontShowPopups), FUNCTION(IsPopupUp), FUNCTION(IsPopupQueued), FUNCTION(IsDiploOrPopupWaiting),
        FUNCTION(ShiftKeyDown), FUNCTION(AltKeyDown), FUNCTION(CtrlKeyDown), FUNCTION(MakeSelectionListDirty),
        FUNCTION(CanSelectionListFound), FUNCTION(CanSelectionListWork), FUNCTION(ClearSelectionList), FUNCTION(ClearSelectedCities),
        FUNCTION(IsCitySelection), FUNCTION(GetCycleSelectionCounter), FUNCTION(GetEndTurnCounter), FUNCTION(SetCycleSelectionCounter),
        FUNCTION(ChangeCycleSelectionCounter), FUNCTION(SetEndTurnCounter), FUNCTION(ChangeEndTurnCounter),
        FUNCTION(SetNoSelectionListCycle), FUNCTION(IsCombatFocus), FUNCTION(IsFocused), FUNCTION(MakeInterfaceDirty),
        FUNCTION(IsCityScreenUp), FUNCTION(SetCityScreenUp), FUNCTION(IsCityScreenViewingMode), FUNCTION(SetCityScreenViewingMode),
        FUNCTION(CanEndTurn), FUNCTION(WaitingForRemotePlayers), FUNCTION(IsCameraMoving), FUNCTION(GetInterfaceMode),
        FUNCTION(SetInterfaceMode), FUNCTION(GetInterfaceModeValue), FUNCTION(SetInterfaceModeValue),
        FUNCTION(GetInterfaceModeDebugItemID1), FUNCTION(GetInterfaceModeDebugItemID2), FUNCTION(SetInterfaceModeDebugItemID1),
        FUNCTION(SetInterfaceModeDebugItemID2), FUNCTION(CanDoInterfaceMode), FUNCTION(RefreshYieldVisibleMode),
        FUNCTION(ToggleYieldVisibleMode), FUNCTION(ToggleResourceVisibleMode), FUNCTION(ToggleGridVisibleMode),
        FUNCTION(SetYieldVisibleMode), FUNCTION(SetResourceVisibleMode), FUNCTION(SetGridVisibleMode), FUNCTION(incTurnTimerSemaphore),
        FUNCTION(decTurnTimerSemaphore), FUNCTION(interruptTurnTimer), FUNCTION(RequestMinimapBroadcast), FUNCTION(SendPathfinderUpdate),
        FUNCTION(GetTempString), FUNCTION(GetMouseOverHex), FUNCTION(IsDirty), FUNCTION(SetDirty), FUNCTION(GetHeadSelectedUnit),
        FUNCTION(GetLastSelectedUnit), FUNCTION(SetLastSelectedUnit), FUNCTION(SelectUnit), FUNCTION(SelectAll),
        FUNCTION(RemoveFromSelectionList), FUNCTION(GetSelectionPlot), FUNCTION(GetHeadSelectedCity), FUNCTION(IsCitySelected),
        FUNCTION(SelectCity), FUNCTION(UpdateCityScreen), FUNCTION(DoSelectCityAtPlot), FUNCTION(LookAt), FUNCTION(LookAtSelectionPlot),
        FUNCTION(SetPlaceUnit), FUNCTION(GetPlaceUnit), FUNCTION(ClearPlaceUnit), FUNCTION(CanPlaceUnitAt), FUNCTION(GetUnitPortraitIcon),
        FUNCTION(GetUnitFlagIcon), FUNCTION(ActivateNotification), FUNCTION(RemoveNotification), FUNCTION(RebroadcastNotifications),
        FUNCTION(AddPopup), FUNCTION(SetLeaderHeadRootUp), FUNCTION(GetLeaderHeadRootUp), FUNCTION(RequestLeaveLeader),
        FUNCTION(IsAIRequestingConcessions), FUNCTION(IsHumanMakingDemand), FUNCTION(IsForceDiscussionModeQuitOnBack),
        FUNCTION(SetForceDiscussionModeQuitOnBack), FUNCTION(GetStartDiploRepeatCount), FUNCTION(ChangeStartDiploRepeatCount),
        FUNCTION(GetOfferTradeRepeatCount), FUNCTION(SetOfferTradeRepeatCount), FUNCTION(ChangeOfferTradeRepeatCount),
        FUNCTION(GetRepeatActionPlayer), FUNCTION(SetRepeatActionPlayer), FUNCTION(GetScratchDeal), FUNCTION(OnHumanOpenedTradeScreen),
        FUNCTION(OnHumanDemand), FUNCTION(DoProposeDeal), FUNCTION(DoDemand), FUNCTION(DoEqualizeDealWithHuman), FUNCTION(DoWhatWillAIGive),
        FUNCTION(DoWhatDoesAIWant), FUNCTION(HasMadeProposal), FUNCTION(ProposedDealExists), FUNCTION(LoadProposedDeal),
        FUNCTION(LoadCurrentDeal), FUNCTION(LoadHistoricDeal), FUNCTION(GetNumCurrentDeals), FUNCTION(GetNumHistoricDeals),
        FUNCTION(QuickSave), FUNCTION(SetAdvisorMessageHasBeenSeen), FUNCTION(HasAdvisorMessageBeenSeen),
        FUNCTION(IsNoSelectionListCycle), FUNCTION(SetCombatFocus), FUNCTION(IsHasMovedUnit), FUNCTION(SetHasMovedUnit),
        FUNCTION(SetCanEndTurn), FUNCTION(UpdateCursorType), FUNCTION(GetOriginalPlotCount), FUNCTION(BulkHideUI), FUNCTION(OpenTechTree),
        FUNCTION(ClearEventMessages), FUNCTION(ReleaseLockedCamera), FUNCTION(LookAtCityOffset), FUNCTION(ChangePlotListColumn),
        FUNCTION(GetPlotListColumn), FUNCTION(VerifyPlotListColumn), FUNCTION(GetPlotListOffset), FUNCTION(SetDiplomacyLocked),
        FUNCTION(IsDiplomacyLocked), FUNCTION(SetForcePopup), FUNCTION(IsForcePopup), FUNCTION(SetInAdvancedStart),
        FUNCTION(IsInAdvancedStart), FUNCTION(SetBusy), FUNCTION(SetFlashing), FUNCTION(IsFlashing), FUNCTION(ExitingToMainMenu),
        FUNCTION(GetSelectedUnitID), FUNCTION(SelectGroup), FUNCTION(InsertIntoSelectionList), FUNCTION(GetOriginalPlot),
        FUNCTION(AddSelectedCity), FUNCTION(SelectLookAtCity), FUNCTION(IsPopupTypeOpen), FUNCTION(RegisterPopupType),
        FUNCTION(GetPopupTypeCount), FUNCTION(GetPopupTypeByIndex), FUNCTION(GetPopupType), FUNCTION(GetPopupTypeName),
        FUNCTION(DoFinalizePlayerDeal), FUNCTION(TestLeaderMessage), FUNCTION(GetDllGUID), FUNCTION(GetLeaderboardUserDataVersion), {nullptr, nullptr},
    };
#undef FUNCTION
    for (const luaL_Reg* function = functions; function->name; ++function) {
        lua_pushcfunction(L, function->func);
        lua_setfield(L, -2, function->name);
    }
}
