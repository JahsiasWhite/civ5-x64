// CvGameCoreDLLUtil, ported from the SDK's CvGameCoreDLLUtilWin32.lib.
#include "CvGameCoreDLLPCH.h"
#include "FDataStream.h"
#include "CvEnumSerialization.h"

#define ENUM_STREAM_AS(T, Stored) \
    FDataStream& operator<<(FDataStream& stream, const T& value) \
    { \
        return stream << static_cast<Stored>(value); \
    } \
    FDataStream& operator>>(FDataStream& stream, T& value) \
    { \
        Stored stored; \
        stream >> stored; \
        value = static_cast<T>(stored); \
        return stream; \
    }
#define ENUM_STREAM(T) ENUM_STREAM_AS(T, int)

ENUM_STREAM(ActivityTypes)
ENUM_STREAM(ArtStyleTypes)
ENUM_STREAM(AutomateTypes)
ENUM_STREAM(BandwidthType)
ENUM_STREAM(BuildTypes)
ENUM_STREAM(BuildingClassTypes)
ENUM_STREAM(BuildingTypes)
ENUM_STREAM(CalendarTypes)
ENUM_STREAM(CityAIFocusTypes)
ENUM_STREAM(CitySpecializationTypes)
ENUM_STREAM(CivilizationTypes)
ENUM_STREAM(ClimateTypes)
ENUM_STREAM(DiploUIStateTypes)
ENUM_STREAM(DirectionTypes)
ENUM_STREAM(EndTurnBlockingTypes)
ENUM_STREAM(EraTypes)
ENUM_STREAM(GameMapTypes)
ENUM_STREAM(GameMode)
ENUM_STREAM(GameOptionTypes)
ENUM_STREAM(GameSpeedTypes)
ENUM_STREAM(GameStateTypes)
ENUM_STREAM_AS(GameTypes, char)
ENUM_STREAM(GreatPeopleDirectiveTypes)
ENUM_STREAM(HandicapTypes)
ENUM_STREAM(ImprovementTypes)
ENUM_STREAM(InvisibleTypes)
ENUM_STREAM(LeaderHeadTypes)
ENUM_STREAM(LeaderheadAnimationTypes)
ENUM_STREAM(LeagueNameTypes)
ENUM_STREAM(LeagueProjectTypes)
ENUM_STREAM(LeagueSpecialSessionTypes)
ENUM_STREAM(LeagueTypes)
ENUM_STREAM(MinorCivTypes)
ENUM_STREAM(MissionAITypes)
ENUM_STREAM(MissionTypes)
ENUM_STREAM(NotificationTypes)
ENUM_STREAM(OrderTypes)
ENUM_STREAM(PlayerColorTypes)
ENUM_STREAM(PlayerTypes)
ENUM_STREAM(PlayerVoteTypes)
ENUM_STREAM(PolicyBranchTypes)
ENUM_STREAM(ReligionTypes)
ENUM_STREAM(ReplayMessageTypes)
ENUM_STREAM(ResolutionDecisionTypes)
ENUM_STREAM(ResolutionTypes)
ENUM_STREAM(ResourceTypes)
ENUM_STREAM(RouteTypes)
ENUM_STREAM(SeaLevelTypes)
ENUM_STREAM(SlotClaim)
ENUM_STREAM(SlotStatus)
ENUM_STREAM(StorageLocation)
ENUM_STREAM(TacticalAIMoveTypes)
ENUM_STREAM(TeamTypes)
ENUM_STREAM(TechTypes)
ENUM_STREAM(TurnTimerTypes)
ENUM_STREAM(UnitAITypes)
ENUM_STREAM(UnitClassTypes)
ENUM_STREAM(UnitTypes)
ENUM_STREAM(VictoryTypes)
ENUM_STREAM(VoteSourceTypes)
ENUM_STREAM(VoteTypes)
ENUM_STREAM(WorldSizeTypes)

namespace CvStringUtils {
std::wstring FromUTF8ToUTF16(const std::string& text)
{
    std::wstring result;
    if (text.size() > 0) {
        const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
        if (size > 0) {
            wchar_t* buffer = static_cast<wchar_t*>(malloc(size * sizeof(wchar_t)));
            if (MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, buffer, size) > 0)
                result = buffer;
            free(buffer);
        }
    }
    return result;
}
}

namespace FSerialization {
std::string toString(const ActivityTypes& value)
{
    switch (value) {
    case NO_ACTIVITY: return "NO_ACTIVITY";
    case ACTIVITY_AWAKE: return "ACTIVITY_AWAKE";
    case ACTIVITY_HOLD: return "ACTIVITY_HOLD";
    case ACTIVITY_SLEEP: return "ACTIVITY_SLEEP";
    case ACTIVITY_HEAL: return "ACTIVITY_HEAL";
    case ACTIVITY_SENTRY: return "ACTIVITY_SENTRY";
    case ACTIVITY_INTERCEPT: return "ACTIVITY_INTERCEPT";
    case ACTIVITY_MISSION: return "ACTIVITY_MISSION";
    case NUM_ACTIVITY_TYPES: return "NUM_ACTIVITY_TYPES";
    }
    return "INVALID ENUM VALUE";
}

std::string toString(const DirectionTypes& value)
{
    switch (value) {
    case NO_DIRECTION: return "NO_DIRECTION";
    case DIRECTION_NORTHEAST: return "DIRECTION_NORTHEAST";
    case DIRECTION_EAST: return "DIRECTION_EAST";
    case DIRECTION_SOUTHEAST: return "DIRECTION_SOUTHEAST";
    case DIRECTION_SOUTHWEST: return "DIRECTION_SOUTHWEST";
    case DIRECTION_WEST: return "DIRECTION_WEST";
    case DIRECTION_NORTHWEST: return "DIRECTION_NORTHWEST";
    case NUM_DIRECTION_TYPES: return "NUM_DIRECTION_TYPES";
    }
    return "INVALID ENUM VALUE";
}
}
