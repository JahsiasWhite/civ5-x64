// Network: the player's commands from the interface's scripts. Read from the original (f_0076d690).
#include "CvGameCoreDLLPCH.h"
#include "engine_ref.h"
#include "ICvDLLUtility.h"
#include "game_core.h"
#include "screen_libs.h"

// What the engine answers without a network game
int OpenNetwork(lua_State* L);
int OpenMatchmaking(lua_State* L);

// One argument of a command, by its type
static void Read(lua_State* L, int index, int& value) { value = static_cast<int>(lua_tointeger(L, index)); }
static void Read(lua_State* L, int index, bool& value) { value = lua_toboolean(L, index) != 0; }
static void Read(lua_State* L, int index, const char*& value) { value = lua_tostring(L, index); }
static void Read(lua_State* L, int index, CvString& value)
{
    const char* const text = lua_tostring(L, index);
    value = text ? text : "";
}
template <class T, class = std::enable_if_t<std::is_enum<T>::value>> static void Read(lua_State* L, int index, T& value)
    { value = static_cast<T>(lua_tointeger(L, index)); }

template <class Method, Method METHOD> struct Command;
template <class Utility, class... Arguments, void (Utility::*METHOD)(Arguments...)>
struct Command<void (Utility::*)(Arguments...), METHOD> {
    template <size_t... I> static void Run(lua_State* L, std::index_sequence<I...>)
    {
        std::tuple<std::decay_t<Arguments>...> arguments;
        (void)std::initializer_list<int>{(Read(L, static_cast<int>(I) + 1, std::get<I>(arguments)), 0)...};
        (gDLL->*METHOD)(std::get<I>(arguments)...);
    }
    static int Call(lua_State* L) { Run(L, std::index_sequence_for<Arguments...>()); return 0; }
};

// 0076bdb0: the number comes first here
static int UpdatePolicies(lua_State* L)
{
    gDLL->sendUpdatePolicies(lua_toboolean(L, 2) != 0, lua_tointeger(L, 1), lua_toboolean(L, 3) != 0);
    return 0;
}
static int ChooseArchaeology(lua_State* L)
{
    SendArchaeologyChoice(static_cast<PlayerTypes>(lua_tointeger(L, 1)), lua_tointeger(L, 2), lua_tointeger(L, 3));
    return 0;
}
static int ChooseIdeology(lua_State* L) { SendIdeologyChoice(static_cast<PlayerTypes>(lua_tointeger(L, 1)), lua_tointeger(L, 2)); return 0; }
static int SendTurnUnready(lua_State* L) { lua_pushboolean(L, gDLL->sendTurnUnready()); return 1; }
static int HasSentNetTurnComplete(lua_State* L) { lua_pushboolean(L, gDLL->HasSentTurnComplete()); return 1; }
static int HasSentNetTurnAllComplete(lua_State* L) { lua_pushboolean(L, gDLL->HasSentTurnAllComplete()); return 1; }
static int GetSynchRandSeed(lua_State* L) { lua_pushinteger(L, Own(DllGetGameContext()->GetPreGame())->syncRandomSeed()); return 1; }
static int GetMapRandSeed(lua_State* L) { lua_pushinteger(L, Own(DllGetGameContext()->GetPreGame())->mapRandomSeed()); return 1; }

int OpenNetwork_0076d690(lua_State* L)
{
#define COMMAND(name, method) {name, Command<decltype(&ICvEngineUtility4::method), &ICvEngineUtility4::method>::Call}
#define FUNCTION(name) {#name, name}
    static const luaL_Reg functions[] = {
        COMMAND("SendChangeWar", sendChangeWar), COMMAND("SendIgnoreWarning", sendIgnoreWarning),
        COMMAND("SendPledgeMinorProtection", SendPledgeMinorProtection), COMMAND("SendMinorNoUnitSpawning", SendMinorNoUnitSpawning),
        COMMAND("SendLiberateMinor", SendLiberateMinor), COMMAND("SendResearch", sendResearch), COMMAND("SendDoTask", sendDoTask),
        COMMAND("SendCityBuyPlot", sendCityBuyPlot), COMMAND("SendSetCityAIFocus", sendSetCityAIFocus),
        COMMAND("SendSetCityAvoidGrowth", sendSetCityAvoidGrowth), COMMAND("SendMinorCivEnterTerritory", sendMinorCivEnterTerritory),
        {"SendUpdatePolicies", UpdatePolicies}, COMMAND("SendDiploVote", SendDiploVote),
        COMMAND("SendBarbarianRansom", sendBarbarianRansom), COMMAND("SendGiftUnit", sendGiftUnit),
        COMMAND("SendReturnCivilian", sendReturnCivilian), COMMAND("SendGreatPersonChoice", sendGreatPersonChoice),
        COMMAND("SendMayaBonusChoice", sendMayaBonusChoice), COMMAND("SendFaithGreatPersonChoice", sendFaithGreatPersonChoice),
        COMMAND("SendGoodyChoice", sendGoodyChoice), COMMAND("SendExtendedGame", sendExtendedGame),
        COMMAND("SendFoundPantheon", SendFoundPantheon), COMMAND("SendFoundReligion", SendFoundReligion),
        COMMAND("SendEnhanceReligion", SendEnhanceReligion), COMMAND("SendMoveSpy", SendMoveSpy), COMMAND("SendStageCoup", SendStageCoup),
        COMMAND("SendFaithPurchase", SendFaithPurchase), COMMAND("SendLeagueVoteEnact", SendLeagueVoteEnact),
        COMMAND("SendLeagueVoteRepeal", SendLeagueVoteRepeal), COMMAND("SendLeagueVoteAbstain", SendLeagueVoteAbstain),
        COMMAND("SendLeagueProposeEnact", SendLeagueProposeEnact), COMMAND("SendLeagueProposeRepeal", SendLeagueProposeRepeal),
        COMMAND("SendLeagueEditName", SendLeagueEditName), COMMAND("SendSetSwappableGreatWork", sendSetSwappableGreatWork),
        COMMAND("SendSwapGreatWorks", sendSwapGreatWorks), COMMAND("SendMoveGreatWorks", sendMoveGreatWorks),
        COMMAND("SendChangeIdeology", sendChangeIdeology), COMMAND("SendUpdateCityCitizens", SendUpdateCityCitizens),
        COMMAND("SendSellBuilding", SendSellBuilding), COMMAND("SendRenameCity", SendRenameCity), COMMAND("SendRenameUnit", SendRenameUnit),
        {"SendArchaeologyChoice", ChooseArchaeology}, {"SendIdeologyChoice", ChooseIdeology},
        FUNCTION(SendTurnUnready), FUNCTION(HasSentNetTurnComplete), FUNCTION(HasSentNetTurnAllComplete), FUNCTION(GetSynchRandSeed),
        FUNCTION(GetMapRandSeed), {nullptr, nullptr},
    };
#undef FUNCTION
#undef COMMAND
    OpenNetwork(L);
    for (const luaL_Reg* function = functions; function->name; ++function) {
        lua_pushcfunction(L, function->func);
        lua_setfield(L, -2, function->name);
    }
    return 1;
}

// f_00764ae0
static int GetPlayerList(lua_State* L)
{
    const Ref<ICvPreGame1> pregame = Own(DllGetGameContext()->GetPreGame());
    int count = 0;
    lua_newtable(L);
    for (int i = 0; i < 63; ++i) {
        const PlayerTypes player = static_cast<PlayerTypes>(i);
        const SlotClaim claim = pregame->slotClaim(player);
        if (claim != SLOTCLAIM_ASSIGNED && claim != SLOTCLAIM_RESERVED)
            continue;
        lua_newtable(L);
        const CvString name = pregame->nicknameDisplayed(player);
        if (!name.empty()) {
            lua_pushstring(L, name.c_str());
        } else if (pregame->slotStatus(player) == SS_TAKEN) {
            Localization::String text = Localization::Lookup("TXT_KEY_MULTIPLAYER_DEFAULT_PLAYER_NAME");
            text << i + 1;
            lua_pushstring(L, text.toUTF8());
        } else {
            lua_pushstring(L, Localization::Lookup("TXT_KEY_AI_NICKNAME").toUTF8());
        }
        lua_setfield(L, -2, "playerName");
        lua_pushinteger(L, i);
        lua_setfield(L, -2, "playerID");
        lua_rawseti(L, -2, ++count);
    }
    return count > 0;
}
int OpenMatchmaking_00765690(lua_State* L)
{
    OpenMatchmaking(L);
    lua_pushcfunction(L, GetPlayerList);
    lua_setfield(L, -2, "GetPlayerList");
    return 1;
}
