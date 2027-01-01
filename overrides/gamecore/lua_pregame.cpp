// PreGame: the choices for the next game, for the interface's scripts. Read from the original (00775880).
// Left out: saved games in the cloud.
#include "CvGameCoreDLLPCH.h"
#include "engine_ref.h"
#include "engine_settings.h"
#include "FFileStream.h"
#include "FFileSystem.h"
#include "game_core.h"
#include "screen_libs.h"
#include "save_header.h"
#include "../include/Engine/Packages.h"
#include <algorithm>

bool ExtractGUID(const char* text, GUID& guid, UINT* start = nullptr);

static UserConfig* s_config;
static std::string s_history;
static Ref<ICvPreGame1> PreGame() { return Own(DllGetGameContext()->GetPreGame()); }

static std::string Text(lua_State* L, int index)
{
    const char* const text = lua_tostring(L, index);
    return text ? text : "";
}
static std::wstring WidePath(const std::string& path) { return Wide(path.c_str()); }

static int Push(lua_State* L, bool value) { lua_pushboolean(L, value); return 1; }
static int Push(lua_State* L, int value) { lua_pushinteger(L, value); return 1; }
static int Push(lua_State* L, const std::string& value) { lua_pushstring(L, value.c_str()); return 1; }

// The functions that only pass something on
#define GET(name, function) static int name(lua_State* L) { return Push(L, PreGame()->function()); }
#define GET_NUMBER(name, function) static int name(lua_State* L) { return Push(L, static_cast<int>(PreGame()->function())); }
#define GET_TEXT(name, function) static int name(lua_State* L) { return Push(L, std::string(PreGame()->function().c_str())); }
#define SET_BOOL(name, function) static int name(lua_State* L) { PreGame()->function(lua_toboolean(L, 1) != 0); return 0; }
#define SET_NUMBER(name, function, Type) static int name(lua_State* L) { PreGame()->function(static_cast<Type>(lua_tointeger(L, 1))); return 0; }
#define GET_OF_PLAYER(name, function) \
    static int name(lua_State* L) { return Push(L, static_cast<int>(PreGame()->function(static_cast<PlayerTypes>(lua_tointeger(L, 1))))); }
#define GET_BOOL_OF_PLAYER(name, function) \
    static int name(lua_State* L) { return Push(L, static_cast<bool>(PreGame()->function(static_cast<PlayerTypes>(lua_tointeger(L, 1))))); }
#define SET_OF_PLAYER(name, function, Type) \
    static int name(lua_State* L) { PreGame()->function(static_cast<PlayerTypes>(lua_tointeger(L, 1)), static_cast<Type>(lua_tointeger(L, 2))); return 0; }
#define GET_TEXT_OF_PLAYER(name, function) \
    static int name(lua_State* L) { return Push(L, std::string(PreGame()->function(static_cast<PlayerTypes>(luaL_checkinteger(L, 1))).c_str())); }
#define SET_TEXT_OF_PLAYER(name, function) \
    static int name(lua_State* L) \
    { \
        const PlayerTypes player = static_cast<PlayerTypes>(luaL_checkinteger(L, 1)); \
        PreGame()->function(player, CvString(luaL_checkstring(L, 2))); \
        return 0; \
    }

GET_OF_PLAYER(GetCivilization, civilization)
SET_OF_PLAYER(SetCivilization, setCivilization, CivilizationTypes)
GET(GetMultiplayerAIEnabled, multiplayerAIEnabled)
SET_BOOL(SetMultiplayerAIEnabled, setMultiplayerAIEnabled)
GET_TEXT(GetMapScript, mapScriptName)
static int SetMapScript(lua_State* L) { PreGame()->setMapScriptName(CvString(Text(L, 1).c_str())); return 0; }
static int RandomizeMapSeed(lua_State*) { PreGame()->setMapRandomSeed(timeGetTime()); return 0; }
GET(GetLoadWBScenario, loadWBScenario)
SET_BOOL(SetLoadWBScenario, setLoadWBScenario)
GET(GetOverrideScenarioHandicap, overrideScenarioHandicap)
SET_BOOL(SetOverrideScenarioHandicap, setOverrideScenarioHandicap)
GET(IsRandomMapScript, randomMapScript)
SET_BOOL(SetRandomMapScript, setRandomMapScript)
GET_NUMBER(GetGameSpeed, gameSpeed)
SET_NUMBER(SetGameSpeed, setGameSpeed, GameSpeedTypes)
GET_NUMBER(GetWorldSize, worldSize)
static int SetWorldSize(lua_State* L) { PreGame()->setWorldSize(static_cast<WorldSizeTypes>(lua_tointeger(L, 1)), true); return 0; }
static int IsEarthMap(lua_State* L) { return Push(L, false); }
static int SetEarthMap(lua_State*) { return 0; }
GET(IsRandomWorldSize, randomWorldSize)
SET_BOOL(SetRandomWorldSize, setRandomWorldSize)
GET_OF_PLAYER(GetHandicap, handicap)
SET_OF_PLAYER(SetHandicap, setHandicap, HandicapTypes)
GET_OF_PLAYER(GetTeam, teamType)
SET_OF_PLAYER(SetTeam, setTeamType, TeamTypes)
GET_TEXT_OF_PLAYER(GetLeaderName, leaderName)
SET_TEXT_OF_PLAYER(SetLeaderName, setLeaderName)
static int GetLeaderType(lua_State* L) { return Push(L, static_cast<int>(PreGame()->leaderHead(static_cast<PlayerTypes>(luaL_checkinteger(L, 1))))); }
static int SetLeaderType(lua_State* L)
{
    const PlayerTypes player = static_cast<PlayerTypes>(luaL_checkinteger(L, 1));
    PreGame()->setLeaderHead(player, static_cast<LeaderHeadTypes>(luaL_checkinteger(L, 2)));
    return 0;
}
static int SetPlayerColor(lua_State* L)
{
    const PlayerTypes player = static_cast<PlayerTypes>(luaL_checkinteger(L, 1));
    PreGame()->setPlayerColor(player, static_cast<PlayerColorTypes>(luaL_checkinteger(L, 2)));
    return 0;
}
static int GetLeaderKey(lua_State* L) { return Push(L, std::string(PreGame()->leaderKey(static_cast<PlayerTypes>(lua_tointeger(L, 1))).c_str())); }
SET_TEXT_OF_PLAYER(SetLeaderKey, setLeaderKey)
GET_BOOL_OF_PLAYER(IsLeaderKeyAvailable, leaderKeyAvailable)
static int GetLeaderPackageID(lua_State* L) { return Push(L, GuidText(PreGame()->leaderKeyPackageID(static_cast<PlayerTypes>(lua_tointeger(L, 1))), false)); }
static int SetLeaderPackageID(lua_State* L) // f_00772680
{
    const PlayerTypes player = static_cast<PlayerTypes>(luaL_checkinteger(L, 1));
    GUID id = {}; // the original sets what was in memory if the text is wrong
    ParseGuid(luaL_checkstring(L, 2), id);
    PreGame()->setLeaderKeyPackageID(player, id);
    return 0;
}
static int GetLeaderPackageTextKey(lua_State*) { return 1; } // 007727e0 makes the key, but gives back its argument
GET_TEXT_OF_PLAYER(GetCivilizationDescription, civilizationDescription)
SET_TEXT_OF_PLAYER(SetCivilizationDescription, setCivilizationDescription)
GET_TEXT_OF_PLAYER(GetCivilizationShortDescription, civilizationShortDescription)
SET_TEXT_OF_PLAYER(SetCivilizationShortDescription, setCivilizationShortDescription)
GET_TEXT_OF_PLAYER(GetCivilizationAdjective, civilizationAdjective)
SET_TEXT_OF_PLAYER(SetCivilizationAdjective, setCivilizationAdjective)
static int GetCivilizationColor(lua_State* L) { return Push(L, static_cast<int>(PreGame()->playerColor(static_cast<PlayerTypes>(luaL_checkinteger(L, 1))))); }
static int GetCivilizationKey(lua_State* L) { return Push(L, std::string(PreGame()->civilizationKey(static_cast<PlayerTypes>(lua_tointeger(L, 1))).c_str())); }
SET_TEXT_OF_PLAYER(SetCivilizationKey, setCivilizationKey)
GET_BOOL_OF_PLAYER(IsCivilizationKeyAvailable, civilizationKeyAvailable)
static int GetCivilizationPackageID(lua_State* L) { return Push(L, GuidText(PreGame()->civilizationKeyPackageID(static_cast<PlayerTypes>(lua_tointeger(L, 1))), false)); }
static int SetCivilizationPackageID(lua_State* L) // f_00771c00
{
    const PlayerTypes player = static_cast<PlayerTypes>(luaL_checkinteger(L, 1));
    GUID id;
    if (ParseGuid(luaL_checkstring(L, 2), id))
        PreGame()->setCivilizationKeyPackageID(player, id);
    return 0;
}
static int GetCivilizationPackageTextKey(lua_State* L)
{
    const GUID id = PreGame()->civilizationKeyPackageID(static_cast<PlayerTypes>(lua_tointeger(L, 1)));
    return Push(L, "TXT_KEY_" + GuidText(id, false) + "_NAME");
}
GET_TEXT_OF_PLAYER(GetPassword, civilizationPassword)
static int SetPassword(lua_State* L)
{
    const PlayerTypes player = static_cast<PlayerTypes>(luaL_checkinteger(L, 1));
    const CvString password(luaL_checkstring(L, 2)), old(luaL_optstring(L, 3, ""));
    if (PreGame()->civilizationPassword(player).empty() || old == PreGame()->civilizationPassword(player) || !PreGame()->gameStarted())
        PreGame()->setCivilizationPassword(player, password);
    return 0;
}
static int HasPassword(lua_State* L) { return Push(L, !PreGame()->civilizationPassword(static_cast<PlayerTypes>(luaL_checkinteger(L, 1))).empty()); }
static int TestPassword(lua_State* L)
{
    const PlayerTypes player = static_cast<PlayerTypes>(luaL_checkinteger(L, 1));
    const CvString password(luaL_checkstring(L, 2));
    return Push(L, PreGame()->civilizationPassword(player).empty() || password == PreGame()->civilizationPassword(player));
}
GET_TEXT(GetLoadFileName, loadFileName)

// 00774a40
static int SetLoadFileName(lua_State* L)
{
    const std::string path = lua_gettop(L) > 0 ? luaL_optstring(L, 1, "") : "";
    PreGame()->setLoadFileName(CvString(path.c_str()));
    FFileStream stream;
    SaveHeader header;
    if (!path.empty() && stream.Open(WidePath(path).c_str(), FIFile::modeRead) && ReadSaveHeader(stream, header))
        PreGame()->readPlayerSlotInfo(stream, header.fileVersion >= 7);
    return 0;
}
// 007747e0
static int ReadActiveSlotCountFromSaveGame(lua_State* L)
{
    const std::string path = PreGame()->loadFileName().c_str();
    FFileStream stream;
    SaveHeader header;
    int count = -1;
    if (!path.empty() && stream.Open(WidePath(path).c_str(), FIFile::modeRead) && ReadSaveHeader(stream, header))
        count = PreGame()->readActiveSlotCountFromSaveGame(stream, header.fileVersion >= 7);
    return Push(L, count);
}
// 007743e0
static int GetFileHeader(lua_State* L)
{
    FFileStream stream;
    SaveHeader header;
    if (!stream.Open(WidePath(luaL_checkstring(L, 1)).c_str(), FIFile::modeRead) || !ReadSaveHeader(stream, header))
        return 0;
    const struct {
        const char* name;
        const std::string& text;
    } texts[] = {{"PlayerCivilization", header.civilization}, {"GameSpeed", header.gameSpeed}, {"StartEra", header.startEra},
        {"CurrentEra", header.currentEra}, {"Difficulty", header.handicap}, {"WorldSize", header.worldSize}, {"MapScript", header.mapScript},
        {"CivilizationName", header.civilizationName}, {"LeaderName", header.leaderName}, {"PlayerColor", header.playerColor}};
    lua_newtable(L);
    for (const auto& text : texts) {
        lua_pushstring(L, text.text.c_str());
        lua_setfield(L, -2, text.name);
    }
    lua_pushnumber(L, header.turn);
    lua_setfield(L, -2, "TurnNumber");
    lua_pushnumber(L, header.gameType);
    lua_setfield(L, -2, "GameType");
    lua_newtable(L);
    for (size_t i = 0; i < header.mods.size(); ++i) {
        lua_newtable(L);
        lua_pushstring(L, header.mods[i].id.c_str());
        lua_setfield(L, -2, "ModID");
        lua_pushnumber(L, header.mods[i].version);
        lua_setfield(L, -2, "Version");
        lua_rawseti(L, -2, static_cast<int>(i) + 1);
    }
    lua_setfield(L, -2, "ActivatedMods");
    return 1;
}

GET_TEXT_OF_PLAYER(GetNickName, nicknameDisplayed)
SET_TEXT_OF_PLAYER(SetNickName, setNickname)
GET_OF_PLAYER(GetSlotStatus, slotStatus)
SET_OF_PLAYER(SetSlotStatus, setSlotStatus, SlotStatus)
GET_OF_PLAYER(GetSlotClaim, slotClaim)
SET_OF_PLAYER(SetSlotClaim, setSlotClaim, SlotClaim)
GET(GetMaxTurns, maxTurns)
SET_NUMBER(SetMaxTurns, setMaxTurns, int)
static int GetPitbossTurnTime(lua_State* L)
{
    const Ref<ICvPreGame1> pregame = PreGame();
    ICvPreGame2* const second = pregame->QueryInterface<ICvPreGame2>();
    return Push(L, second ? static_cast<int>(second->pitBossTurnTime()) : 0);
}
static int SetPitbossTurnTime(lua_State* L)
{
    const Ref<ICvPreGame1> pregame = PreGame();
    if (ICvPreGame2* const second = pregame->QueryInterface<ICvPreGame2>())
        second->setPitBossTurnTime(static_cast<int>(lua_tointeger(L, 1)));
    return 0;
}
GET_NUMBER(GetEra, era)
SET_NUMBER(SetEra, setEra, EraTypes)
GET(GetNumMinorCivs, numMinorCivs)
SET_NUMBER(SetNumMinorCivs, setNumMinorCivs, int)
GET(IsPrivateGame, privateGame)
SET_BOOL(SetPrivateGame, setPrivateGame)
GET(GetPersistSettings, GetPersistSettings)
SET_BOOL(SetPersistSettings, setPersistSettings)
static int SetReady(lua_State* L) { PreGame()->setReady(static_cast<PlayerTypes>(lua_tointeger(L, 1)), lua_toboolean(L, 2) != 0); return 0; }
GET_BOOL_OF_PLAYER(IsReady, isReady)
GET(CanReadyLocalPlayer, canReadyLocalPlayer)
SET_BOOL(SetInternetGame, setInternetGame)
GET(IsInternetGame, isInternetGame)
static int SetMultiplayerGame(lua_State* L)
{
    if (lua_toboolean(L, 1))
        PreGame()->setGameType(GAME_NETWORK_MULTIPLAYER);
    return 0;
}
GET(IsMultiplayerGame, isNetworkMultiplayerGame)
GET(IsHotSeatGame, isHotSeatGame)
SET_NUMBER(SetGameType, setGameType, GameTypes)
GET_NUMBER(GetGameType, gameType)

static int GetGameOption(lua_State* L)
{
    int value = 0;
    const bool found = lua_isnumber(L, 1) ? PreGame()->GetGameOption(static_cast<GameOptionTypes>(lua_tointeger(L, 1)), value)
                                          : PreGame()->GetGameOption(luaL_checkstring(L, 1), value);
    return found ? Push(L, value) : 0;
}
static int OptionValue(lua_State* L) { return lua_isboolean(L, 2) ? lua_toboolean(L, 2) : static_cast<int>(luaL_checkinteger(L, 2)); }
static int SetGameOption(lua_State* L)
{
    const char* const name = luaL_checkstring(L, 1);
    PreGame()->SetGameOption(name, OptionValue(L));
    return 0;
}
static int ResetGameOptions(lua_State*) { PreGame()->ResetGameOptions(); return 0; }
static int GetMapOption(lua_State* L)
{
    int value = 0;
    return PreGame()->GetMapOption(luaL_checkstring(L, 1), value) ? Push(L, value) : 0;
}
static int SetMapOption(lua_State* L)
{
    const char* const name = luaL_checkstring(L, 1);
    PreGame()->SetMapOption(name, OptionValue(L));
    return 0;
}
static int ResetMapOptions(lua_State*) { PreGame()->ResetMapOptions(); return 0; }
static int ResetSlots(lua_State*) { PreGame()->resetSlots(); return 0; }

// 00773ca0, without a running network game
static int Reset(lua_State*)
{
    const Ref<ICvPreGame1> pregame = PreGame();
    pregame->resetSlots();
    const unsigned int sync = pregame->syncRandomSeed() ? pregame->syncRandomSeed() : timeGetTime();
    const unsigned int map = pregame->mapRandomSeed() ? pregame->mapRandomSeed() : timeGetTime();
    pregame->resetGame();
    pregame->resetPlayers();
    pregame->setSyncRandomSeed(sync);
    pregame->setMapRandomSeed(map);
    pregame->setQuickCombat(GetGameCoreOwner().m_bQuickCombat);
    pregame->setQuickMovement(GetGameCoreOwner().m_bQuickMovement);
    return 0;
}
static int IsVictory(lua_State* L) { return Push(L, static_cast<bool>(PreGame()->isVictory(static_cast<VictoryTypes>(lua_tointeger(L, 1))))); }
static int SetVictory(lua_State* L) { PreGame()->setVictory(static_cast<VictoryTypes>(lua_tointeger(L, 1)), lua_toboolean(L, 2) != 0); return 0; }
GET(GetQuickCombat, quickCombat)
SET_BOOL(SetQuickCombat, setQuickCombat)
GET(GetQuickMovement, quickMovement)
SET_BOOL(SetQuickMovement, setQuickMovement)

static bool ReadGuid(const std::string& text, GUID& id)
{
    return ExtractGUID(text.c_str(), id);
}
static int IsDLCAllowed(lua_State* L)
{
    GUID id;
    return Push(L, ReadGuid(Text(L, 1), id) && PreGame()->isDLCAllowed(id));
}
static int SetDLCAllowed(lua_State* L)
{
    GUID id;
    if (!ReadGuid(Text(L, 1), id))
        return 0;
    const std::string name = GuidText(id, false);
    for (const Engine::Package& package : Engine::GetPackages()) { // 007aec20
        if (package.id == name && package.flags & Engine::PACKAGE_ENABLED && package.Count(Engine::SET_GAMEPLAY, true) == 0)
            return 0;
    }
    PreGame()->setDLCAllowed(id, lua_toboolean(L, 2) != 0);
    return 0;
}
static int ClearDLCAllowed(lua_State*) { PreGame()->clearDLCAllowed(); return 0; }
GET(GameStarted, gameStarted)

// f_004b94f0
static void LoadAdvancedSettings(ICvPreGame1& pregame)
{
    if (s_history.empty() || GetFileAttributesW(WidePath(s_history).c_str()) == INVALID_FILE_ATTRIBUTES)
        return;
    Database::Connection history(s_history.c_str(), 1); // only to read
    ICvGameContext1* const context = DllGetGameContext();
    const auto find = [context](const char* type) { return context->GetInfoTypeForString(type, true); };
    const auto isNull = [](Database::Results& row, int column) { return row.ColumnType(column) == Database::COLTYPE_NULL; };
    {
        Database::Results row(0);
        if (history.Execute(row, "SELECT NumCityStates, MapType, MapSize, GameSpeed, StartEra, MaxTurns from AdvancedSettings LIMIT 1", -1)
            && row.Step()) {
            pregame.setRandomMapScript(isNull(row, 1));
            if (!isNull(row, 1))
                pregame.setMapScriptName(CvString(row.GetText(1)));
            pregame.setRandomWorldSize(isNull(row, 2));
            if (!isNull(row, 2))
                pregame.setWorldSize(static_cast<WorldSizeTypes>(std::max(find(row.GetText(2)), 0)), true);
            pregame.setGameSpeed(static_cast<GameSpeedTypes>(std::max(find(row.GetText(3)), 0)));
            pregame.setEra(static_cast<EraTypes>(std::max(find(row.GetText(4)), 0)));
            pregame.setNumMinorCivs(row.GetInt(0));
            pregame.setMaxTurns(isNull(row, 5) ? 0 : row.GetInt(5));
        }
    }
    {
        Database::Results row(0);
        if (history.Execute(row, "SELECT PlayerId, TeamId, CivilizationType, LeaderName, CivilizationDescription, CivilizationShortDescription, "
                "CivilizationAdjective, Difficulty from AdvancedSettings_Civilizations", -1)) {
            while (row.Step()) {
                const PlayerTypes player = static_cast<PlayerTypes>(row.GetInt(0));
                pregame.setTeamType(player, static_cast<TeamTypes>(row.GetInt(1)));
                pregame.setCivilization(player, static_cast<CivilizationTypes>(isNull(row, 2) ? -1 : find(row.GetText(2))));
                if (!isNull(row, 2)) {
                    if (!isNull(row, 3))
                        pregame.setLeaderName(player, CvString(row.GetText(3)));
                    if (!isNull(row, 4))
                        pregame.setCivilizationDescription(player, CvString(row.GetText(4)));
                    if (!isNull(row, 5))
                        pregame.setCivilizationShortDescription(player, CvString(row.GetText(5)));
                    if (!isNull(row, 6))
                        pregame.setCivilizationAdjective(player, CvString(row.GetText(6)));
                }
                pregame.setHandicap(player, static_cast<HandicapTypes>(find(row.GetText(7))));
            }
        }
    }
    pregame.ResetGameOptions();
    {
        Database::Results row(0);
        if (history.Execute(row, "SELECT VictoryType FROM AdvancedSettings_DisabledVictoryTypes", -1)) {
            std::vector<bool> victories(context->GetNumVictoryInfos(), true);
            while (row.Step()) {
                const int victory = find(row.GetText(0));
                if (victory >= 0 && victory < static_cast<int>(victories.size())) // the original doesn't look
                    victories[victory] = false;
            }
            pregame.setVictories(victories);
        }
    }
    {
        Database::Results row(0);
        if (history.Execute(row, "SELECT Name, Value from AdvancedSettings_GameOptions;", -1)) {
            while (row.Step())
                pregame.SetGameOption(row.GetText(0), row.GetInt(1));
        }
    }
    pregame.ResetMapOptions();
    Database::Results row(0);
    if (history.Execute(row, "SELECT Name, Value from AdvancedSettings_MapOptions;", -1)) {
        while (row.Step())
            pregame.SetMapOption(row.GetText(0), row.GetInt(1));
    }
}

// f_00496cc0: what was chosen for the last game
void RestoreGameSetup()
{
    const char* const section = "UserSettings";
    const Ref<ICvPreGame1> pregame = PreGame();
    ICvGameContext1* const context = DllGetGameContext();
    int value = 0;
    bool random = false;
    std::string map;
    s_config->GetInt(section, "LastCiv", &value, "Last Civilization Played", -1);
    if (value >= 0 && value < context->GetNumCivilizationInfos()) {
        if (const Ref<ICvCivilizationInfo1> civilization = Own(context->GetCivilizationInfo(static_cast<CivilizationTypes>(value)))) {
            if (civilization->IsPlayable())
                pregame->setCivilization(static_cast<PlayerTypes>(0), static_cast<CivilizationTypes>(value));
        }
    }
    s_config->GetInt(section, "LastSpeed", &value, "Last Game Speed Played", 2);
    pregame->setGameSpeed(static_cast<GameSpeedTypes>(value >= 0 && value < context->GetNumGameSpeedInfos() ? value : 0));
    s_config->GetString(section, "LastMapScript", &map, "Last Map Type Played", "Assets\\Maps\\Continents.lua");
    if (GetFileAttributesW(WidePath(map).c_str()) == INVALID_FILE_ATTRIBUTES) {
        pregame->setRandomMapScript(true);
        pregame->setLoadWBScenario(false);
    } else {
        pregame->setMapScriptName(CvString(map.c_str()));
    }
    s_config->GetBool(section, "LastMapScriptRandom", &random, "Last Map Script Was Random", false);
    pregame->setRandomMapScript(random);
    s_config->GetInt(section, "LastMapSize", &value, "Last Map Size Played", 2);
    pregame->setWorldSize(static_cast<WorldSizeTypes>(value < GetGameCoreOwner().m_pGameDatabase->Count("Worlds", true) ? value : 0), true);
    s_config->GetBool(section, "LastMapSizeRandom", &random, "Last Map Size Was Random", false);
    pregame->setRandomWorldSize(random);
    s_config->GetInt(section, "LastDifficulty", &value, "Last Game Difficulty Played", 1);
    pregame->setHandicap(static_cast<PlayerTypes>(0), static_cast<HandicapTypes>(value));
    bool persist = false;
    s_config->GetBool(section, "PersistAdvancedSettings", &persist, "Store advanced settings in Cache folder", true);
    if (persist)
        LoadAdvancedSettings(*pregame);
    pregame->setQuickCombat(GetGameCoreOwner().m_bQuickCombat);
    pregame->setQuickMovement(GetGameCoreOwner().m_bQuickMovement);
    pregame->setVersionString(GetVersionText());
}
static int LoadPreGameSettings(lua_State*) { RestoreGameSetup(); return 0; } // f_00771850

#define FUNCTION(name) {#name, name}
static const luaL_Reg s_functions[] = {
    FUNCTION(GetCivilization), FUNCTION(SetCivilization), FUNCTION(GetMultiplayerAIEnabled), FUNCTION(SetMultiplayerAIEnabled),
    FUNCTION(GetMapScript), FUNCTION(SetMapScript), FUNCTION(RandomizeMapSeed), FUNCTION(GetLoadWBScenario), FUNCTION(SetLoadWBScenario),
    FUNCTION(GetOverrideScenarioHandicap), FUNCTION(SetOverrideScenarioHandicap), FUNCTION(IsRandomMapScript), FUNCTION(SetRandomMapScript),
    FUNCTION(GetGameSpeed), FUNCTION(SetGameSpeed), FUNCTION(GetWorldSize), FUNCTION(SetWorldSize), FUNCTION(IsEarthMap), FUNCTION(SetEarthMap),
    FUNCTION(IsRandomWorldSize), FUNCTION(SetRandomWorldSize), FUNCTION(GetHandicap), FUNCTION(SetHandicap), FUNCTION(GetTeam), FUNCTION(SetTeam),
    FUNCTION(GetLeaderName), FUNCTION(SetLeaderName), FUNCTION(GetLeaderType), FUNCTION(SetLeaderType), FUNCTION(SetPlayerColor),
    FUNCTION(GetLeaderKey), FUNCTION(SetLeaderKey), FUNCTION(IsLeaderKeyAvailable), FUNCTION(GetLeaderPackageID), FUNCTION(SetLeaderPackageID), FUNCTION(GetLeaderPackageTextKey),
    FUNCTION(GetCivilizationDescription), FUNCTION(SetCivilizationDescription), FUNCTION(GetCivilizationShortDescription),
    FUNCTION(SetCivilizationShortDescription), FUNCTION(GetCivilizationAdjective), FUNCTION(SetCivilizationAdjective),
    FUNCTION(GetCivilizationColor), FUNCTION(GetCivilizationKey), FUNCTION(SetCivilizationKey), FUNCTION(IsCivilizationKeyAvailable),
    FUNCTION(GetCivilizationPackageID), FUNCTION(SetCivilizationPackageID), FUNCTION(GetCivilizationPackageTextKey), FUNCTION(GetPassword), FUNCTION(SetPassword),
    FUNCTION(HasPassword), FUNCTION(TestPassword), FUNCTION(GetLoadFileName), FUNCTION(SetLoadFileName), FUNCTION(GetNickName),
    FUNCTION(SetNickName), FUNCTION(GetSlotStatus), FUNCTION(SetSlotStatus), FUNCTION(GetSlotClaim), FUNCTION(SetSlotClaim),
    FUNCTION(GetMaxTurns), FUNCTION(SetMaxTurns), FUNCTION(GetPitbossTurnTime), FUNCTION(SetPitbossTurnTime), FUNCTION(GetEra), FUNCTION(SetEra),
    FUNCTION(GetNumMinorCivs), FUNCTION(SetNumMinorCivs), FUNCTION(SetPrivateGame), FUNCTION(IsPrivateGame), FUNCTION(GetPersistSettings),
    FUNCTION(SetPersistSettings), FUNCTION(LoadPreGameSettings), FUNCTION(SetReady), FUNCTION(IsReady), FUNCTION(CanReadyLocalPlayer),
    FUNCTION(SetInternetGame), FUNCTION(IsInternetGame), FUNCTION(SetMultiplayerGame), FUNCTION(IsMultiplayerGame), FUNCTION(IsHotSeatGame),
    FUNCTION(SetGameType), FUNCTION(GetGameType), FUNCTION(GetGameOption), FUNCTION(SetGameOption), FUNCTION(ResetGameOptions),
    FUNCTION(GetMapOption), FUNCTION(SetMapOption), FUNCTION(ResetMapOptions), FUNCTION(ResetSlots), FUNCTION(Reset), FUNCTION(GetFileHeader),
    FUNCTION(IsVictory), FUNCTION(SetVictory), FUNCTION(SetQuickCombat), FUNCTION(GetQuickCombat), FUNCTION(SetQuickMovement),
    FUNCTION(GetQuickMovement), FUNCTION(ReadActiveSlotCountFromSaveGame), FUNCTION(IsDLCAllowed), FUNCTION(SetDLCAllowed),
    FUNCTION(ClearDLCAllowed), FUNCTION(GameStarted), {nullptr, nullptr},
};

int OpenPreGame_00774d50(lua_State* L)
{
    lua_newtable(L);
    for (const luaL_Reg* function = s_functions; function->name; ++function) {
        lua_pushcfunction(L, function->func);
        lua_setfield(L, -2, function->name);
    }
    return 1;
}

const std::string& GetHistoryFile() { return s_history; }
void SetPreGameConfig(UserConfig* config, const std::string& history)
{
    s_config = config;
    s_history = history;
}
