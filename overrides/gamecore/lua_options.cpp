// OptionsManager: the player's options, for the interface's scripts. Read from the original (00771380, 004b50d0, 004b61a0).
// Options come from the player's files, which are only read: what scripts change lasts until the program ends.
#include "CvGameCoreDLLPCH.h"
#include "game_core.h"
#include "screen_libs.h"
#include "../include/Engine/LuaHost.h"

enum Kind { KIND_BOOL, KIND_INT, KIND_NUMBER, KIND_FLOAT, KIND_TEXT };
struct OptionInfo {
    const char* prefix;
    const char* name;
    Kind kind;
    const char* section;
    const char* key;
    int fallback;
    int reset; // 004b4ee0; f_004b41e0 has the graphics options'
};
static const OptionInfo s_infos[] = {
    {"Get", "TutorialLevel", KIND_INT, "TutorialSettings", "AdvisorLevel", 2, 0},
    {"Is", "AutoWorkersDontReplace", KIND_BOOL, "GameSettings", "AutoWorkersDontReplace", 0, 0},
    {"Is", "AutoWorkersDontRemoveFeatures", KIND_BOOL, "GameSettings", "AutoWorkersDontRemoveFeatures", 0, 0},
    {"Is", "NoCitizenWarning", KIND_BOOL, "GameSettings", "NoCitizenWarning", 0, 0},
    {"Is", "NoRewardPopups", KIND_BOOL, "GameSettings", "NoRewardPopups", 0, 0},
    {"Is", "NoTileRecommendations", KIND_BOOL, "GameSettings", "NoTileRecommendations", 0, 0},
    {"Is", "CivilianYields", KIND_BOOL, "GameSettings", "CivilianYields", 0, 0},
    {"Is", "NoBasicHelp", KIND_BOOL, "GameSettings", "NoBasicHelp", 0, 0},
    {"Get", "StraightZoom", KIND_BOOL, "GameSettings", "StraightZoom", 0, 0},
    {"Get", "GridOn", KIND_BOOL, "GameSettings", "GridOn", 0, 0},
    {"Get", "ScoreList", KIND_BOOL, "GameSettings", "ScoreList", 0, 0},
    {"Get", "MPScoreList", KIND_BOOL, "GameSettings", "MPScoreList", 1, 1},
    {"Get", "ResourceOn", KIND_BOOL, "GameSettings", "ResourceOn", 0, 0},
    {"Get", "YieldOn", KIND_BOOL, "GameSettings", "YieldOn", 0, 0},
    {"Get", "ShowTradeOn", KIND_BOOL, "GameSettings", "ShowTradeOn", 0, 0},
    {"Get", "HideTouchHelp", KIND_BOOL, "GameSettings", "HideTouchHelp", 0, 0},
    {"Get", "PolicyInfo", KIND_BOOL, "GameSettings", "PolicyInfo", 0, 0},
    {"Get", "EnableMapInertia", KIND_BOOL, "GameSettings", "EnableMapInertia", 1, 1},
    {"Get", "SkipIntroVideo", KIND_BOOL, "GameSettings", "SkipIntroVideo", 0, 0},
    {"Get", "SmallUIAssets", KIND_BOOL, "InterfaceSettings", "SmallUIAssets", 0, 0},
    {"Get", "AutoUIAssets", KIND_BOOL, "InterfaceSettings", "AutoUIAssets", 1, 1},
    {"Get", "AutoUnitCycle", KIND_BOOL, "InterfaceSettings", "AutoUnitCycle", 1, 1},
    {"Get", "BindMouseMode", KIND_NUMBER, "GameSettings", "BindMouse", 0, 1},
    {"Get", "Tooltip1Seconds", KIND_NUMBER, "GameSettings", "Tooltip1Seconds", 150, 150},
    {"Get", "Tooltip2Seconds", KIND_NUMBER, "GameSettings", "Tooltip2Seconds", 500, 500},
    {"Is", "DebugMode", KIND_BOOL, "GameSettings", "DebugMode", 0, 0},
    {"Get", "TurnsBetweenAutosave", KIND_NUMBER, "AutoSave", "TurnsBetweenAutosave", 10, 10},
    {"Get", "NumAutosavesKept", KIND_NUMBER, "AutoSave", "NumAutosavesKept", 5, 5},
    {"Get", "SinglePlayerAutoEndTurnEnabled", KIND_BOOL, "GameSettings", "SinglePlayerAutoEndTurnEnabled", 0, 0},
    {"Get", "MultiplayerAutoEndTurnEnabled", KIND_BOOL, "GameSettings", "MultiplayerAutoEndTurnEnabled", 0, 0},
    {"Get", "SinglePlayerQuickCombatEnabled", KIND_BOOL, "GameSettings", "SinglePlayerQuickCombatEnabled", 0, 0},
    {"Get", "SinglePlayerQuickMovementEnabled", KIND_BOOL, "GameSettings", "SinglePlayerQuickMovementEnabled", 0, 0},
    {"Get", "MultiplayerQuickCombatEnabled", KIND_BOOL, "GameSettings", "MultiplayerQuickCombatEnabled", 1, 0},
    {"Get", "MultiplayerQuickMovementEnabled", KIND_BOOL, "GameSettings", "MultiplayerQuickMovementEnabled", 0, 0},
    {"Get", "DragSpeed", KIND_FLOAT, "GameSettings", "DragSpeed", 1, 1},
    {"Get", "PinchSpeed", KIND_FLOAT, "GameSettings", "PinchSpeed", 1, 1},
    {"Get", "QuickSelectionAdvanceEnabled", KIND_BOOL, "GameSettings", "QuickSelectionAdvance", 0, 0},
    {"Get", "LANNickName", KIND_TEXT, "GameSettings", "LANNickName", 0, 0},
    {"Get", "TurnNotifySteamInvite", KIND_BOOL, "GameSettings", "TurnNotifySteamInvite", 0, 0},
    {"Get", "TurnNotifyEmail", KIND_BOOL, "GameSettings", "TurnNotifyEmail", 0, 0},
    {"Get", "TurnNotifyEmailAddress", KIND_TEXT, "GameSettings", "TurnNotifyEmailAddress", 0, 0},
    {"Get", "TurnNotifySmtpEmailAddress", KIND_TEXT, "GameSettings", "TurnNotifySmtpEmailAddress", 0, 0},
    {"Get", "TurnNotifySmtpHost", KIND_TEXT, "GameSettings", "TurnNotifySmtpHost", 0, 0},
    {"Get", "TurnNotifySmtpPort", KIND_INT, "GameSettings", "TurnNotifySmtpPort", 0, 0},
    {"Get", "TurnNotifySmtpUsername", KIND_TEXT, "GameSettings", "TurnNotifySmtpUsername", 0, 0},
    {"Get", "TurnNotifySmtpTLS", KIND_BOOL, "GameSettings", "TurnNotifySmtpTLS", 0, 0},
};
enum { OPTION_COUNT = sizeof(s_infos) / sizeof(s_infos[0]) };

// 004b50d0, as on a computer with an unknown graphics card. f_004b41e0 has the defaults that scripts can ask for.
static const OptionInfo s_graphics[] = {
    {"Get", "HDStrategicView", KIND_BOOL, "GraphicsDetailSettings", "HDStrategicView", 0},
    {"Get", "GPUTextureDecode", KIND_BOOL, "LeaderheadSettings", "UseGPUDecompress", 0},
    {"Get", "OverlayLevel", KIND_INT, "GraphicsDetailSettings", "OverlayLevel", 0},
    {"Get", "ShadowLevel", KIND_INT, "GraphicsDetailSettings", "ShadowLevel", 1},
    {"Get", "FOWLevel", KIND_INT, "GraphicsDetailSettings", "FOWLevel", 0},
    {"Get", "TerrainDetailLevel", KIND_INT, "GraphicsDetailSettings", "TerrainDetailLevel", 1},
    {"Get", "TerrainTessLevel", KIND_INT, "GraphicsDetailSettings", "TerrainTessLevel", 0},
    {"Get", "TerrainShadowQuality", KIND_INT, "GraphicsDetailSettings", "TerrainShadowQuality", 0},
    {"Get", "WaterQuality", KIND_INT, "GraphicsDetailSettings", "TerrainWaterQuality", 0},
    {"Get", "TextureQuality", KIND_INT, "GraphicsDetailSettings", "TextureQuality", 0},
    {"Get", "NumContinents", KIND_INT, "GraphicsDetailSettings", "NumberContinents", 2},
    {"Get", "VSync", KIND_BOOL, "UserSettings", "WaitForVSync", 1},
    {"Get", "MinimizeGrayTiles", KIND_BOOL, "GraphicsDetailSettings", "MinimizeGrayTiles", 0},
    {"Get", "FadeShadows", KIND_BOOL, "GraphicsDetailSettings", "FadeShadows", 1},
    {"Get", "LeaderQuality", KIND_INT, "LeaderheadSettings", "LeaderQuality", 0},
    // These four are the resolution's.
    {"Get", "AASamples", KIND_INT, "UserSettings", "MSAASamples", 1},
    {"Get", "Fullscreen", KIND_BOOL, "UserSettings", "FullScreen", 1},
    {"Get", "Resolution", KIND_INT, "UserSettings", "FSResID", -1},
    {"Get", "WindowResolutionX", KIND_INT, "UserSettings", "WindowResX", 0},
    {"Get", "WindowResolutionY", KIND_INT, "UserSettings", "WindowResY", 0},
};
enum { GRAPHICS_COUNT = sizeof(s_graphics) / sizeof(s_graphics[0]), FIRST_RESOLUTION = GRAPHICS_COUNT - 5, AA = FIRST_RESOLUTION, FULLSCREEN, RESOLUTION, WINDOW_X, WINDOW_Y };
enum { HD_STRATEGIC_VIEW, GPU_DECODE, OVERLAY, SHADOW, FOG, TERRAIN, TESSELLATION, TERRAIN_SHADOW, WATER, TEXTURE, CONTINENTS, VSYNC,
    MINIMIZE_GRAY_TILES, FADE_SHADOWS, LEADERS };

// Part of 004b61a0: whether the advisor warns of an attack. OptionsManager has no functions for them.
static const OptionInfo s_interruptInfos[] = {
    {"", "AdvisorBadAttackInterrupt", KIND_BOOL, "TutorialSettings", "AdvisorBadAttackInterrupt", 1, 1},
    {"", "AdvisorCityAttackInterrupt", KIND_BOOL, "TutorialSettings", "AdvisorCityAttackInterrupt", 1, 1},
};
enum { BAD_ATTACK, CITY_ATTACK };

struct Value {
    double number = 0; // enough for every option
    std::string text;
    bool operator!=(const Value& other) const { return number != other.number || text != other.text; }
};
struct Option {
    const OptionInfo* info;
    Value now, cached;
};
static Option s_options[OPTION_COUNT], s_graphicsOptions[GRAPHICS_COUNT], s_interrupts[2];
static std::string s_password, s_cachedPassword; // not read from the file

static double s_graphicsInUse[GRAPHICS_COUNT]; // most only change when the game starts

static Option& Find(const char* name)
{
    for (Option& option : s_options) {
        if (strcmp(option.info->name, name) == 0)
            return option;
    }
    return s_options[0]; // never
}
static bool IsOn(const char* name) { return Find(name).now.number != 0; }

// For the DLL
static void ApplyOptions()
{
    GameCoreOwner owner = GetGameCoreOwner();
    owner.m_bQuickCombat = owner.m_bSinglePlayerQuickCombat = IsOn("SinglePlayerQuickCombatEnabled");
    owner.m_bQuickMovement = IsOn("SinglePlayerQuickMovementEnabled");
    owner.m_bWorkersDontReplace = IsOn("AutoWorkersDontReplace");
    owner.m_bWorkersLeaveFeatures = IsOn("AutoWorkersDontRemoveFeatures");
    owner.m_bQuickSelectionAdvance = IsOn("QuickSelectionAdvanceEnabled");
    owner.m_bAutoUnitCycle = IsOn("AutoUnitCycle");
    owner.m_bAutoEndTurn = IsOn("SinglePlayerAutoEndTurnEnabled");
    owner.m_bMultiplayerAutoEndTurn = IsOn("MultiplayerAutoEndTurnEnabled");
    owner.m_bNoRewardPopups = IsOn("NoRewardPopups");
    owner.m_bMultiplayerQuickCombat = IsOn("MultiplayerQuickCombatEnabled");
    owner.m_iAdvisorLevel = (int)Find("TutorialLevel").now.number;
    owner.m_iTurnsBetweenAutosave = (int)Find("TurnsBetweenAutosave").now.number;
    owner.m_iNumAutosavesKept = (int)Find("NumAutosavesKept").now.number;
    owner.m_bAdvisorBadAttackInterrupt = s_interrupts[BAD_ATTACK].now.number != 0;
    owner.m_bAdvisorCityAttackInterrupt = s_interrupts[CITY_ATTACK].now.number != 0;
    SetGameCoreOptions(owner);
}

// 004b7230, 004b4dd0
static void PickSmallInterface()
{
    if (!IsOn("AutoUIAssets"))
        return;
    Option& small = Find("SmallUIAssets");
    small.now.number = small.cached.number = Engine::GetScreenState().height < 1100;
}

static void Read(Option& option, const OptionInfo& info, UserConfig& config)
{
    option.info = &info;
    if (info.kind == KIND_TEXT) {
        config.GetString(info.section, info.key, &option.now.text, "", "");
    } else if (info.kind == KIND_FLOAT) {
        float value;
        config.GetFloat(info.section, info.key, &value, "", (float)info.fallback);
        option.now.number = value;
    } else if (info.kind == KIND_BOOL) {
        bool on;
        config.GetBool(info.section, info.key, &on, "", info.fallback != 0);
        option.now.number = on;
    } else {
        int value;
        config.GetInt(info.section, info.key, &value, "", info.fallback);
        option.now.number = value;
    }
    option.cached = option.now;
}

void ReadOptions(UserConfig& user, UserConfig& graphics)
{
    for (int i = 0; i < OPTION_COUNT; ++i)
        Read(s_options[i], s_infos[i], user);
    for (int i = 0; i < 2; ++i)
        Read(s_interrupts[i], s_interruptInfos[i], user);
    for (int i = 0; i < GRAPHICS_COUNT; ++i)
        Read(s_graphicsOptions[i], s_graphics[i], graphics);
    const Engine::ScreenState& screen = Engine::GetScreenState();
    for (const int i : {WINDOW_X, WINDOW_Y}) {
        Option& size = s_graphicsOptions[i];
        if (size.now.number == 0)
            size.now.number = size.cached.number = (i == WINDOW_X ? screen.desktopWidth : screen.desktopHeight);
    }
    for (int i = 0; i < GRAPHICS_COUNT; ++i)
        s_graphicsInUse[i] = s_graphicsOptions[i].now.number;
    PickSmallInterface();
    ApplyOptions();
}

// f_00494d50. Mode 1 keeps the mouse only on the whole screen, which isn't ported.
static void BindMouse()
{
    if (Engine::GetScreenState().bindMouse)
        Engine::GetScreenState().bindMouse(Find("BindMouseMode").cached.number == 2);
}

static int Get(lua_State* L)
{
    const Option& option = *static_cast<const Option*>(lua_touserdata(L, lua_upvalueindex(1)));
    const Value& value = lua_toboolean(L, lua_upvalueindex(2)) ? option.cached : option.now;
    switch (option.info->kind) {
    case KIND_BOOL: lua_pushboolean(L, value.number != 0); break;
    case KIND_INT: lua_pushinteger(L, (int)value.number); break;
    case KIND_TEXT: lua_pushstring(L, value.text.c_str()); break;
    default: lua_pushnumber(L, value.number); break;
    }
    return 1;
}
static unsigned int ToUnsigned(double number)
{
    return number > -9.2e18 && number < 9.2e18 ? (unsigned int)(long long)number : 0;
}
static int Set(lua_State* L)
{
    Option& option = *static_cast<Option*>(lua_touserdata(L, lua_upvalueindex(1)));
    switch (option.info->kind) {
    case KIND_BOOL: option.cached.number = lua_toboolean(L, 1) != 0; break;
    case KIND_INT: option.cached.number = lua_tointeger(L, 1); break;
    case KIND_TEXT: option.cached.text = lua_tostring(L, 1) ? lua_tostring(L, 1) : ""; break;
    case KIND_NUMBER: option.cached.number = ToUnsigned(lua_tonumber(L, 1)); break;
    default: option.cached.number = (float)lua_tonumber(L, 1); break;
    }
    if (strcmp(option.info->name, "BindMouseMode") == 0)
        BindMouse(); // f_004b4660
    return 0;
}

bool IsGridOn() { return IsOn("GridOn"); }
bool ToggleOption(const char* name)
{
    Option& option = Find(name);
    option.now.number = option.cached.number = option.now.number == 0;
    return option.now.number != 0;
}

static int GetPassword(lua_State* L)
{
    lua_pushstring(L, s_cachedPassword.empty() ? "" : "*****");
    return 1;
}
static int SetPassword(lua_State* L)
{
    s_cachedPassword = lua_tostring(L, 1) ? lua_tostring(L, 1) : "";
    return 0;
}

// f_004b7230
static void Commit()
{
    for (Option& option : s_options)
        option.now = option.cached;
    for (Option& option : s_interrupts)
        option.now = option.cached;
    s_password = s_cachedPassword;
    PickSmallInterface();
    ApplyOptions();
}
static int CommitGameOptions(lua_State*) { Commit(); return 0; }
static int SyncGameOptionsCache(lua_State*)
{
    for (Option& option : s_options)
        option.cached = option.now;
    for (Option& option : s_interrupts)
        option.cached = option.now;
    s_cachedPassword = s_password;
    BindMouse(); // f_004b4680
    return 0;
}

// f_006c8d50, f_006c8d80
static void SetInterrupt(int which, bool on)
{
    if (!s_interrupts[which].info)
        return; // a program without the interface
    s_interrupts[which].cached.number = on;
    Commit();
}
void SetBadAttackInterrupt(bool on) { SetInterrupt(BAD_ATTACK, on); }
void SetCityAttackInterrupt(bool on) { SetInterrupt(CITY_ATTACK, on); }

// f_004b41c0
static int ResetTutorial(lua_State*)
{
    for (Option& option : s_interrupts)
        option.cached.number = true;
    ForgetAdvisorMessages();
    return 0;
}

static void Copy(int first, int end, bool commit)
{
    for (int i = first; i < end; ++i)
        (commit ? s_graphicsOptions[i].now : s_graphicsOptions[i].cached) = commit ? s_graphicsOptions[i].cached : s_graphicsOptions[i].now;
}
static int HasChanged(lua_State* L, int first, int end)
{
    bool changed = false;
    for (int i = first; i < end; ++i)
        changed |= s_graphicsOptions[i].now != s_graphicsOptions[i].cached;
    lua_pushboolean(L, changed);
    return 1;
}
static int CommitGraphicsOptions(lua_State*)
{
    Copy(0, FIRST_RESOLUTION, true);
    for (const int i : {GPU_DECODE, MINIMIZE_GRAY_TILES, FADE_SHADOWS})
        s_graphicsInUse[i] = s_graphicsOptions[i].now.number;
    return 0;
}
static int SyncGraphicsOptionsCache(lua_State*) { Copy(0, FIRST_RESOLUTION, false); return 0; }
static int HasUserChangedGraphicsOptions(lua_State* L)
{
    bool changed = false;
    for (int i = 0; i < FIRST_RESOLUTION; ++i)
        changed |= s_graphicsOptions[i].cached.number != s_graphicsInUse[i];
    lua_pushboolean(L, changed);
    return 1;
}
static bool CanDrawWith(int samples) { return (Engine::GetScreenState().card.samples & (1u << (samples & 31))) != 0; }
static int LimitSamples(int samples)
{
    while (samples > 1 && !CanDrawWith(samples))
        samples >>= 1;
    return samples;
}
// The window doesn't change yet.
static int CommitResolutionOptions(lua_State*)
{
    Copy(FIRST_RESOLUTION, GRAPHICS_COUNT, true);
    // f_004b3ec0
    const int samples = Engine::GetScreenState().card.directX < 7 ? 1 : LimitSamples((int)s_graphicsOptions[AA].now.number);
    s_graphicsOptions[AA].now.number = s_graphicsOptions[AA].cached.number = samples;
    PickSmallInterface();
    return 0;
}
static int SyncResolutionOptionsCache(lua_State*) { Copy(FIRST_RESOLUTION, GRAPHICS_COUNT, false); return 0; }
static int HasUserChangedResolution(lua_State* L) { return HasChanged(L, FIRST_RESOLUTION, GRAPHICS_COUNT); }

// f_004b41e0. The level of reflections has no option.
static int ResetDefaultGraphicsOptions(lua_State*)
{
    static const struct { int overlay, shadow, fog, texture, terrain, tessellation, terrainShadow, water, continents, samples, leaders; } levels[] = {
        {0, 1, 0, 0, 1, 0, 0, 0, 2, 1, 0},
        {1, 2, 1, 1, 2, 0, 1, 0, 2, 1, 1},
        {1, 2, 1, 1, 2, 0, 1, 0, 2, 1, 1},
        {2, 3, 3, 1, 3, 1, 2, 1, 4, 2, 2},
        {2, 3, 3, 1, 3, 2, 3, 2, 4, 4, 3},
        {2, 3, 3, 1, 3, 2, 3, 2, 4, 8, 3},
    };
    const Engine::GraphicsCard& card = Engine::GetScreenState().card;
    int level = card.level;
    if (level == 6)
        level = card.directX == 10 ? 3 : card.directX == 7 || card.directX == 9 ? 1 : 0;
    if (card.directX < 7 && level > 1)
        level = 1;
    const auto& values = levels[level];
    const auto set = [](int option, int value) { s_graphicsOptions[option].cached.number = value; };
    set(OVERLAY, values.overlay);
    set(SHADOW, values.shadow);
    set(FOG, values.fog);
    set(TEXTURE, values.texture);
    set(TERRAIN, values.terrain);
    set(TESSELLATION, values.tessellation);
    set(TERRAIN_SHADOW, values.terrainShadow);
    set(WATER, values.water);
    set(CONTINENTS, values.continents);
    // At level 2 the original sets the leaders that are in use, not the option.
    if (level == 2)
        s_graphicsInUse[LEADERS] = values.leaders;
    else
        set(LEADERS, values.leaders);
    s_graphicsInUse[GPU_DECODE] = level >= 3 && !(card.flags & 4);
    set(VSYNC, 1);
    set(FADE_SHADOWS, 1);
    set(HD_STRATEGIC_VIEW, 0);
    set(MINIMIZE_GRAY_TILES, 0);
    set(AA, LimitSamples(values.samples));
    return 0;
}
static int ResetDefaultGameOptions(lua_State* L)
{
    for (Option& option : s_options) {
        // The original leaves these as they are.
        bool kept = false;
        for (const char* name : {"GridOn", "ResourceOn", "YieldOn", "ShowTradeOn", "HideTouchHelp", "LANNickName", "DebugMode"})
            kept |= strcmp(option.info->name, name) == 0;
        if (kept)
            continue;
        option.cached.number = option.info->reset;
        option.cached.text.clear();
    }
    s_cachedPassword.clear();
    ResetTutorial(L);
    return ResetDefaultGraphicsOptions(L);
}

static int GetWindowResolution(lua_State* L)
{
    lua_pushinteger(L, (int)s_graphicsOptions[WINDOW_X].cached.number);
    lua_pushinteger(L, (int)s_graphicsOptions[WINDOW_Y].cached.number);
    return 2;
}
static int SetWindowResolution(lua_State* L)
{
    s_graphicsOptions[WINDOW_X].cached.number = lua_tointeger(L, 1);
    s_graphicsOptions[WINDOW_Y].cached.number = lua_tointeger(L, 2);
    return 0;
}
static int GetMaxResolution(lua_State* L)
{
    lua_pushinteger(L, Engine::GetScreenState().desktopWidth);
    lua_pushinteger(L, Engine::GetScreenState().desktopHeight);
    return 2;
}
static int IsAALevelSupported(lua_State* L) // f_0076e880
{
    const int level = lua_tointeger(L, 1);
    lua_pushboolean(L, level == 0 || level == 1 || CanDrawWith(level));
    return 1;
}
static int IsGPUTextureDecodeSupported(lua_State* L)
{
    lua_pushboolean(L, false);
    return 1;
}

static void Add(lua_State* L, Option& option, const std::string& name, lua_CFunction function, bool cached)
{
    lua_pushlightuserdata(L, &option);
    lua_pushboolean(L, cached);
    lua_pushcclosure(L, function, 2);
    lua_setfield(L, -2, name.c_str());
}

int OpenOptions_0076fef0(lua_State* L)
{
    lua_newtable(L);
    for (Option& option : s_options) {
        const std::string name = option.info->name;
        Add(L, option, option.info->prefix + name, Get, false);
        Add(L, option, option.info->prefix + name + "_Cached", Get, true);
        Add(L, option, "Set" + name + "_Cached", Set, true);
    }
    for (int i = 0; i < WINDOW_X; ++i) {
        const std::string name = s_graphics[i].name;
        Add(L, s_graphicsOptions[i], "Get" + name + "_Cached", Get, true);
        Add(L, s_graphicsOptions[i], "Set" + name + "_Cached", Set, true);
    }
    Add(L, s_graphicsOptions[FULLSCREEN], "GetFullscreen", Get, false);
    static const luaL_Reg functions[] = {
        {"GetTurnNotifySmtpPassword_Cached", GetPassword}, {"SetTurnNotifySmtpPassword_Cached", SetPassword},
        {"CommitGameOptions", CommitGameOptions}, {"SyncGameOptionsCache", SyncGameOptionsCache},
        {"CommitGraphicsOptions", CommitGraphicsOptions}, {"SyncGraphicsOptionsCache", SyncGraphicsOptionsCache},
        {"CommitResolutionOptions", CommitResolutionOptions}, {"SyncResolutionOptionsCache", SyncResolutionOptionsCache},
        {"HasUserChangedGraphicsOptions", HasUserChangedGraphicsOptions}, {"HasUserChangedResolution", HasUserChangedResolution},
        {"ResetTutorial", ResetTutorial}, {"ResetDefaultGameOptions", ResetDefaultGameOptions}, {"ResetDefaultGraphicsOptions", ResetDefaultGraphicsOptions},
        {"GetWindowResolution_Cached", GetWindowResolution}, {"SetWindowResolution_Cached", SetWindowResolution},
        {"GetMaxResolution", GetMaxResolution}, {"IsAALevelSupported", IsAALevelSupported},
        {"IsGPUTextureDecodeSupported", IsGPUTextureDecodeSupported}, {nullptr, nullptr},
    };
    for (const luaL_Reg* function = functions; function->name; ++function) {
        lua_pushcfunction(L, function->func);
        lua_setfield(L, -2, function->name);
    }
    return 1;
}
