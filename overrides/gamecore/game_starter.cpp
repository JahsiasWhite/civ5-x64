// Starting a new single player game, read from the original (CvInitMgr).
// The original also tells the network and the graphics about each step; neither is ported.
#include "CvGameCoreDLLPCH.h"
#include "CvEnumSerialization.h"
#include "CvGameDatabase.h"
#include "ICvDLLDatabaseUtility.h"
#include "ICvDLLScriptSystem.h"
#include "engine_ref.h"
#include "game_core.h"
#include "game_starter.h"
#include "not_ported.h"
#include "turn_state.h"
#include <vector>

static Ref<ICvPreGame1> GetPreGame() { return Own(DllGetGameContext()->GetPreGame()); }
static Ref<ICvGame1> GetGame() { return Own(DllGetGameContext()->GetGame()); }
static const int g_humansAndAI = MAX_CIV_PLAYERS;

// The random numbers of the setup
class SetupRandom {
public:
    SetupRandom() : m_iID(DllGetGameContext()->CreateRandomNumberGenerator()),
        m_pRandom(DllGetGameContext()->GetRandomNumberGenerator(m_iID)) {}
    ~SetupRandom()
    {
        delete m_pRandom;
        DllGetGameContext()->DestroyRandomNumberGenerator(m_iID);
    }
    ICvRandom1* operator->() const { return m_pRandom; }

private:
    int m_iID;
    ICvRandom1* m_pRandom;
};

// 004ad910
static void OpenSlots(ICvPreGame1& pregame)
{
    const auto shared = [&] { return pregame.isPitBoss() || pregame.isHotSeat() || pregame.isPlayByEmail(); };
    bool open = false;
    for (int i = 0; i < g_humansAndAI; ++i) {
        const PlayerTypes player = static_cast<PlayerTypes>(i);
        if (pregame.slotStatus(player) == SS_COMPUTER)
            return;
        if (shared() && pregame.slotStatus(player) == SS_OPEN)
            open = true;
    }
    if (open)
        return;
    const Ref<ICvWorldInfo1> world = Own(pregame.GetWorldInfo());
    int free = world->GetDefaultPlayers();
    for (int i = 0; i < g_humansAndAI; ++i) {
        const PlayerTypes player = static_cast<PlayerTypes>(i);
        free -= pregame.isHuman(player) || pregame.slotStatus(player) == SS_COMPUTER;
    }
    if (free <= 0)
        return;
    int i = 0;
    for (; i < g_humansAndAI && free > 0; ++i) {
        const PlayerTypes player = static_cast<PlayerTypes>(i);
        if (pregame.slotStatus(player) == SS_CLOSED) {
            pregame.setSlotStatus(player, shared() ? SS_OPEN : SS_COMPUTER);
            --free;
        }
    }
    for (; i < MAX_MAJOR_CIVS; ++i)
        pregame.setSlotStatus(static_cast<PlayerTypes>(i), SS_OBSERVER);
}

// 004ae8f0
static void ChooseRandomSettings()
{
    const Ref<ICvPreGame1> pregame = GetPreGame();
    ICvGameContext1* context = DllGetGameContext();
    const SetupRandom random;
    random->Init(pregame->syncRandomSeed());
    if (pregame->randomWorldSize() || pregame->worldSize() == NO_WORLDSIZE) {
        bool chosen = false;
        const std::string map = pregame->mapScriptName();
        const Database::Connection& database = *GetGameCoreOwner().m_pGameDatabase;
        Database::Results type;
        if (database.Execute(type, "SELECT MapType FROM Map_Sizes where FileName = ? LIMIT 1")) {
            type.Bind(1, map.c_str());
            if (type.Step()) {
                const char* text = type.GetText(0);
                const std::string mapType = text ? text : "";
                Database::Results files;
                if (database.Execute(files, "Select Worlds.ID, Map_Sizes.FileName from Map_Sizes inner join Worlds on "
                        "Map_Sizes.WorldSizeType = Worlds.Type where Map_Sizes.MapType = ? ORDER BY Worlds.ID")) {
                    std::vector<std::pair<int, std::string>> sizes;
                    files.Bind(1, mapType.c_str());
                    while (files.Step()) {
                        const char* file = files.GetText(1);
                        sizes.emplace_back(files.GetInt(0), file ? file : "");
                    }
                    const auto& size = sizes[random->Get(static_cast<unsigned short>(sizes.size()), "Choosing world size at random")];
                    pregame->setWorldSize(static_cast<WorldSizeTypes>(size.first), true);
                    OpenSlots(*pregame);
                    pregame->setMapScriptName(size.second);
                    chosen = true;
                }
            }
        }
        if (!chosen) {
            pregame->setWorldSize(static_cast<WorldSizeTypes>(random->Get(static_cast<unsigned short>(context->GetNumWorldInfos()),
                "Choosing world size at random")), true);
            OpenSlots(*pregame);
        }
    }
    if (pregame->climate() == NO_CLIMATE)
        pregame->setClimate(static_cast<ClimateTypes>(random->Get(static_cast<unsigned short>(context->GetNumClimateInfos()),
            "Choosing climate at random")));
    if (pregame->seaLevel() == NO_SEALEVEL)
        pregame->setSeaLevel(static_cast<SeaLevelTypes>(random->Get(static_cast<unsigned short>(context->GetNumSeaLevelInfos()),
            "Choosing sea level at random")));
    if (pregame->era() == NO_ERA)
        pregame->setEra(static_cast<EraTypes>(random->Get(static_cast<unsigned short>(context->GetNumEraInfos()),
            "Choosing era at random")));
}

// Gives each choice that isn't taken a random number; the highest wins. -1 if all are taken.
template <class Taken>
static int ChooseFree(const SetupRandom& random, const std::vector<int>& choices, const char* log, Taken taken)
{
    int chosen = -1;
    int best = 0;
    for (const int choice : choices) {
        if (taken(choice))
            continue;
        const int number = random->Get(10000, log) + 1;
        if (number > best) {
            best = number;
            chosen = choice;
        }
    }
    return chosen;
}

template <class Value>
static bool AnyPlayer(int first, int value, Value get)
{
    for (int i = first; i < g_humansAndAI; ++i) {
        if (get(static_cast<PlayerTypes>(i)) == value)
            return true;
    }
    return false;
}

// 004adde0
static void ChooseCivilizations()
{
    ICvGameContext1* context = DllGetGameContext();
    const Ref<ICvPreGame1> pregame = GetPreGame();
    Own(context->GetDatabaseLoadUtility())->CacheGameDatabaseData();
    const SetupRandom random;
    random->Init(pregame->syncRandomSeed());

    const int playable = context->GetNumPlayableCivilizationInfos();
    const int playableByAI = context->GetNumAIPlayableCivilizationInfos();
    std::vector<int> forHumans;
    std::vector<int> forAI;
    for (int i = 0; i < context->GetNumCivilizationInfos(); ++i) {
        const Ref<ICvCivilizationInfo1> civilization = Own(context->GetCivilizationInfo(static_cast<CivilizationTypes>(i)));
        if (!civilization)
            continue;
        if (civilization->IsPlayable())
            forHumans.push_back(i);
        if (civilization->IsAIPlayable())
            forAI.push_back(i);
    }
    const auto plays = [&](PlayerTypes player) {
        const SlotStatus status = pregame->slotStatus(player);
        return status == SS_TAKEN || status == SS_COMPUTER || status == SS_OBSERVER;
    };
    const auto civilizationOf = [&](PlayerTypes player) { return static_cast<int>(pregame->civilization(player)); };
    const auto leaderOf = [&](PlayerTypes player) { return static_cast<int>(pregame->leaderHead(player)); };

    for (int i = 0; i < g_humansAndAI; ++i) {
        const PlayerTypes player = static_cast<PlayerTypes>(i);
        if (!plays(player) || pregame->civilization(player) != NO_CIVILIZATION)
            continue;
        pregame->setLeaderHead(player, NO_LEADER);
        const int chosen = ChooseFree(random, pregame->slotStatus(player) == SS_COMPUTER ? forAI : forHumans, "Choosing Civ",
            [&](int civilization) { return AnyPlayer(0, civilization, civilizationOf); });
        if (chosen != -1)
            pregame->setCivilization(player, static_cast<CivilizationTypes>(chosen));
        if (pregame->civilization(player) != NO_CIVILIZATION)
            continue;
        const int any = pregame->slotStatus(player) == SS_TAKEN
            ? forHumans[random->Get(static_cast<unsigned short>(playable), "Choosing Civ")]
            : forAI[random->Get(static_cast<unsigned short>(playableByAI), "Choosing Civ")];
        pregame->setCivilization(player, static_cast<CivilizationTypes>(any));
    }

    for (int i = 0; i < g_humansAndAI; ++i) {
        const PlayerTypes player = static_cast<PlayerTypes>(i);
        if (!plays(player))
            continue;
        // First a leader that nobody has, then any of the civilization's, then anyone.
        for (int unused = 1; unused >= 0 && pregame->leaderHead(player) == NO_LEADER; --unused) {
            int chosen = -1;
            int best = 0;
            const int leaders = context->GetNumLeaderHeadInfos();
            for (int leader = 0; leader < leaders; ++leader) {
                const Ref<ICvCivilizationInfo1> civilization = Own(context->GetCivilizationInfo(pregame->civilization(player)));
                if (!civilization->IsLeaders(static_cast<LeaderHeadTypes>(leader)) || (unused && AnyPlayer(0, leader, leaderOf)))
                    continue;
                const int number = random->Get(10000, "Choosing Leader") + 1;
                if (number > best) {
                    best = number;
                    chosen = leader;
                }
            }
            if (chosen != -1)
                pregame->setLeaderHead(player, static_cast<LeaderHeadTypes>(chosen));
        }
        if (pregame->leaderHead(player) == NO_LEADER)
            pregame->setLeaderHead(player, static_cast<LeaderHeadTypes>(
                random->Get(static_cast<unsigned short>(context->GetNumLeaderHeadInfos()), "Choosing Leader")));
    }

    std::vector<int> minors;
    const int minorCount = context->GetNumMinorCivInfos();
    for (int i = 0; i < minorCount; ++i) {
        if (Own(context->GetMinorCivInfo(static_cast<MinorCivTypes>(i))))
            minors.push_back(i);
    }
    if (pregame->numMinorCivs() < 0)
        pregame->setNumMinorCivs(Own(pregame->GetWorldInfo())->GetDefaultMinorCivs());
    for (int i = MAX_MAJOR_CIVS; i < pregame->numMinorCivs() + MAX_MAJOR_CIVS; ++i) {
        const PlayerTypes player = static_cast<PlayerTypes>(i);
        if (pregame->minorCivType(player) != NO_MINORCIV)
            continue;
        int chosen = ChooseFree(random, minors, "Choosing Minor Civ", [&](int minor) {
            return AnyPlayer(MAX_MAJOR_CIVS, minor, [&](PlayerTypes other) { return static_cast<int>(pregame->minorCivType(other)); });
        });
        if (chosen == -1)
            chosen = minors[random->Get(static_cast<unsigned short>(context->GetNumPlayableMinorCivs()), "Choosing Minor Civ")];
        pregame->setMinorCivType(player, static_cast<MinorCivTypes>(chosen));
    }
}

// 004ad7f0. Its achievement for playing with mods needs Steam.
static void InitGame()
{
    const Ref<ICvPreGame1> pregame = GetPreGame();
    int sum = 0;
    int count = 0;
    for (int i = 0; i < g_humansAndAI; ++i) {
        const PlayerTypes player = static_cast<PlayerTypes>(i);
        const SlotStatus status = pregame->slotStatus(player);
        if (status == SS_TAKEN || status == SS_OPEN) {
            sum += pregame->handicap(player);
            ++count;
        }
    }
    GetGame()->Init(static_cast<HandicapTypes>(count > 0 ? sum / count : DllGetGameContext()->GetSTANDARD_HANDICAP()));
}

// 004aed70, on the machine of the one player, who hosts
static void LaunchGame()
{
    ICvGameContext1* context = DllGetGameContext();
    const Ref<ICvPreGame1> pregame = GetPreGame();
    const Ref<ICvWorldBuilderMapLoader1> loader = Own(context->GetWorldBuilderMapLoader());
    Own(context->GetDatabaseLoadUtility())->CacheGameDatabaseData();
    ChooseRandomSettings();
    if (pregame->isWBMapScript()) {
        const CvString map = pregame->mapScriptName();
        std::vector<wchar_t> path(map.length() + 1); // UTF-8 never gets longer
        MultiByteToWideChar(CP_UTF8, 0, map.c_str(), -1, path.data(), static_cast<int>(path.size()));
        if (loader->Preload(path.data(), pregame->loadWBScenario())) {
            const CvWorldBuilderMapLoaderMapInfo& info = loader->GetCurrentMapInfo();
            pregame->setMapNoPlayers(info.uiPlayers == 0 && info.uiCityStates == 0);
            ICvWorldBuilderMapLoader2* loader2 = loader->QueryInterface<ICvWorldBuilderMapLoader2>(); // the same object
            const WorldSizeTypes size = loader2 ? loader2->GetWorldSizeType() : NO_WORLDSIZE;
            if (size == NO_WORLDSIZE)
                pregame->setCustomWorldSize(info.uiWidth, info.uiHeight, info.uiMajorCivStartingPositions,
                    info.uiMinorCivStartingPositions);
            else
                pregame->setWorldSize(size, false);
        } else {
            OutputDebugString("Failed to load map file.");
        }
    }
    pregame->closeInactiveSlots();
    InitGame();
    if (pregame->isWBMapScript() && pregame->loadWBScenario()) {
        loader->SetupGameOptions();
        loader->SetupPlayers();
        pregame->setQuickCombat(GetGameCoreOwner().m_bQuickCombat);
        pregame->setQuickMovement(GetGameCoreOwner().m_bQuickMovement);
    }
    ChooseCivilizations();
    GetGame()->Init2(); // the original doesn't look at the result either
    MessageNotPorted("LaunchGame");
}

// 004adb80 and 004adaa0
static void BeginGame()
{
    bool result = false;
    if (ICvEngineScriptSystem1* scripts = GetEngineScriptSystem())
        scripts->CallHook("PreGameStart", nullptr, result);
    const Ref<ICvGame1> game = GetGame();
    for (int i = 0; i < MAX_PLAYERS; ++i)
        Own(game->GetPlayer(static_cast<PlayerTypes>(i)))->LaterInit();
    game->InitTacticalAnalysisMap(Own(DllGetGameContext()->GetMap())->NumPlots());
    Turns::Reset();
}

void BeginLoadedGame()
{
    MessageNotPorted("LaunchGame");
    BeginGame();
}

void ConnectLocalPlayer(int number, const char* nickname)
{
    const PlayerTypes player = static_cast<PlayerTypes>(number);
    const Ref<ICvPreGame1> pregame = GetPreGame();
    ICvPreGame2* pregame2 = pregame->QueryInterface<ICvPreGame2>(); // the same object
    if (pregame->slotStatus(player) != SS_OBSERVER)
        pregame->setSlotStatus(player, SS_TAKEN);
    pregame->setSlotClaim(player, SLOTCLAIM_ASSIGNED);
    pregame->setReady(player, false);
    if (pregame2)
        pregame2->VerifyHandicap(player);
    pregame->setActivePlayer(player);
    const auto allowed = Own(pregame->GetDLCAllowed());
    pregame->SetDLCAvailable(player, allowed.get());
    pregame->setNickname(player, nickname);
}

void StartNewGame()
{
    {
        // The start message (007c5650) carries these.
        const Ref<ICvPreGame1> pregame = GetPreGame();
        pregame->setWorldSize(pregame->worldSize(), false);
        pregame->setClimate(pregame->climate());
        pregame->setSeaLevel(pregame->seaLevel());
        pregame->setEra(pregame->era());
    }
    LaunchGame();
    BeginGame();
}
