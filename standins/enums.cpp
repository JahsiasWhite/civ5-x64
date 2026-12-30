// Enums are stored as 32-bit integers.
#include "CvGameCoreDLLPCH.h"
#include "FDataStream.h"
#include "CvEnumSerialization.h"

#define ENUM_STREAM(T) \
    FDataStream& operator<<(FDataStream& stream, const T& value) { return stream << static_cast<int>(value); } \
    FDataStream& operator>>(FDataStream& stream, T& value) \
    { \
        int number = 0; \
        stream >> number; \
        value = static_cast<T>(number); \
        return stream; \
    }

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
ENUM_STREAM(GameTypes)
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
