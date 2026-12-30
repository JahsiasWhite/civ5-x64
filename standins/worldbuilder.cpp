#include "CvGameCoreDLLPCH.h"
#define CV_WORLD_BUILDER_MAP_IN_GAME
#include "CvWorldBuilderMap.h"
#include "CvWorldBuilderMapTypeDesc.h"
#include <cstring>

typedef CvWorldBuilderMap Map;

Map::PlotMapData Map::sm_kErrorPlotMapData;
Map::PlotScenarioData Map::sm_kErrorPlotScenarioData;
Map::Player Map::sm_kErrorPlayer;
Map::Team Map::sm_kErrorTeam;

Map::PlotMapData::PlotMapData()
    : m_byTerrainType(0), m_byResourceType(InvalidResource), m_byFeatureType(InvalidFeature), m_byFlags(0),
      m_byPlotHeight(FLAT_TERRAIN), m_byContinentType(0), m_byNaturalWonderType(InvalidNaturalWonder), m_byResourceAmount(0)
{
}
Map::PlotScenarioData::PlotScenarioData()
    : m_byCulture(InvalidCulture), m_byImprovement(InvalidImprovement), m_byRoute(InvalidRoute), m_byRouteOwner(0xff)
{
}
Map::Team::Team() { m_szName[0] = 0; }
Map::Player::Player()
    : m_uiCulture(0), m_uiGold(0), m_uiStartX(uint(-1)), m_uiStartY(uint(-1)), m_byTeam(InvalidTeam), m_bPlayable(false)
{
    m_szLeaderName[0] = m_szCivName[0] = m_szCivType[0] = m_szTeamColor[0] = m_szEra[0] = m_szHandicap[0] = 0;
}
Map::MapDescription::MapDescription() : uiWidth(0), uiHeight(0) {}
Map::GameDescription::GameDescription()
    : uiStartingTurn(0), uiMaxTurns(0), uiTargetScore(0), iStartYear(0), byPlayerCount(0), byCityStateCount(0), byTeamCount(0)
{
    szDefaultSpeed[0] = 0;
}

Map::CvWorldBuilderMap() : m_uiFlags(0)
{
    memset(m_aiCityStateInfluence, 0, sizeof(m_aiCityStateInfluence));
    m_szWorldType[0] = 0;
}
Map::~CvWorldBuilderMap() {}
void Map::Resize(uint width, uint height)
{
    m_kMapDesc.uiWidth = width;
    m_kMapDesc.uiHeight = height;
}
bool Map::Save(const wchar_t*, const CvWorldBuilderMapTypeDesc&, bool) const { return false; }
bool Map::Load(const wchar_t*, const CvWorldBuilderMapTypeDesc&, bool) { return false; }
uint Map::PreviewPlayableCivCount(const wchar_t*) { return 0; }
void Map::ClearScenarioData(bool) {}
void Map::SetWorldType(const char* type)
{
    strncpy(m_szWorldType, type ? type : "", sizeof(m_szWorldType) - 1);
    m_szWorldType[sizeof(m_szWorldType) - 1] = 0;
}
void Map::SwapPlayers(byte first, byte second)
{
    if (first < MaxPlayers && second < MaxPlayers)
        std::swap(m_akPlayers[first], m_akPlayers[second]);
}

CvWorldBuilderMapTypeGroup::CvWorldBuilderMapTypeGroup() : m_szBuffer(nullptr), m_uiBufferSize(0) {}
CvWorldBuilderMapTypeGroup::~CvWorldBuilderMapTypeGroup() {}
bool CvWorldBuilderMapTypeGroup::Contains(const char*) const { return false; }

CvWorldBuilderMapTypeDesc::CvWorldBuilderMapTypeDesc() {}
CvWorldBuilderMapTypeDesc::String::String(const char* text) : m_sz(text) {}
uint CvWorldBuilderMapTypeDesc::TypeMap::Add(const char* type)
{
    asTypes.push_back(String(type));
    return static_cast<uint>(asTypes.size() - 1);
}

// Mod data: maps never have any.

ModDataStringBuffer::ModDataStringBuffer() : m_uiSize(0), m_uiReservedSize(0), m_szBuffer(nullptr) {}
ModDataStringBuffer::~ModDataStringBuffer() {}
CvWorldBuilderMapModData::CvWorldBuilderMapModData() : m_kMapModData(m_kStringBuffer), m_kPlotModData(m_kStringBuffer) {}
ModDataEntry CvWorldBuilderMapModData::GetMapDataEntry() { return ModDataEntry(m_kMapModData, nullptr); }
ModDataEntry CvWorldBuilderMapModData::GetPlotDataEntry(uint) { return ModDataEntry(m_kPlotModData, nullptr); }

ModDataEntry::ModDataEntry(ModType& type, dword* fields) : m_kModType(type), m_aFields(fields) {}
bool ModDataEntry::GetFieldAsBool(uint) const { return false; }
int ModDataEntry::GetFieldAsInt(uint) const { return 0; }
float ModDataEntry::GetFieldAsFloat(uint) const { return 0; }
const char* ModDataEntry::GetFieldAsString(uint) const { return ""; }
bool ModDataEntry::IsFieldDefaultValue(uint) const { return true; }

ModType::ModType(ModDataStringBuffer& strings) : m_kStringBuffer(strings) {}
uint ModType::GetFieldCount() const { return 0; }
const char* ModType::GetFieldName(uint) const { return nullptr; }
ModType::FieldType ModType::GetFieldType(uint) const { return TYPE_INVALID; }
bool ModType::GetFieldDefaultAsBool(uint) const { return false; }
int ModType::GetFieldDefaultAsInt(uint) const { return 0; }
float ModType::GetFieldDefaultAsFloat(uint) const { return 0; }
const char* ModType::GetFieldDefaultAsString(uint) const { return ""; }
const ModEnum* ModType::GetFieldEnumType(uint) const { return nullptr; }
const char* ModEnum::GetMember(uint) const { return nullptr; }
