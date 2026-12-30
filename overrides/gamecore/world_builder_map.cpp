// CvWorldBuilderMap, ported from the copy inside the original gameplay DLL. Addresses are that DLL's.
#include "CvGameCoreDLLPCH.h"
#define CV_WORLD_BUILDER_MAP_IN_GAME
#include "CvWorldBuilderMap.h"
#include "CvWorldBuilderMapTypeDesc.h"
#include "FIFile.h"
#include "FTempHeap.h"
#include <initializer_list>
#include <set>

typedef CvWorldBuilderMap Map;

Map::PlotMapData Map::sm_kErrorPlotMapData;
Map::PlotScenarioData Map::sm_kErrorPlotScenarioData;
Map::Player Map::sm_kErrorPlayer;
Map::Team Map::sm_kErrorTeam;

// These are all part of 100011b0.
Map::PlotMapData::PlotMapData()
    : m_byTerrainType(0), m_byResourceType(InvalidResource), m_byFeatureType(InvalidFeature), m_byFlags(0),
      m_byPlotHeight(0), m_byContinentType(0), m_byNaturalWonderType(InvalidNaturalWonder), m_byResourceAmount(0)
{
}
Map::PlotScenarioData::PlotScenarioData()
    : m_byCulture(InvalidCulture), m_byImprovement(InvalidImprovement), m_byRoute(InvalidRoute), m_byRouteOwner(0xff)
{
}
Map::Team::Team() { m_szName[0] = 0; }
Map::Player::Player()
    : m_uiCulture(0), m_uiGold(0), m_uiStartX(uint(-1)), m_uiStartY(uint(-1)), m_byTeam(InvalidTeam), m_bPlayable(true)
{
    m_szLeaderName[0] = m_szCivName[0] = m_szCivType[0] = m_szTeamColor[0] = m_szEra[0] = m_szHandicap[0] = 0;
}
Map::MapDescription::MapDescription() : uiWidth(0), uiHeight(0) {}
Map::GameDescription::GameDescription()
    : uiStartingTurn(0), uiMaxTurns(0), uiTargetScore(0), iStartYear(-4000), byPlayerCount(0), byCityStateCount(0), byTeamCount(0)
{
    szDefaultSpeed[0] = 0;
}

// 100011b0
Map::CvWorldBuilderMap() : m_uiFlags(FLAG_WORLD_WRAP | FLAG_TRANSFERABLE)
{
    memset(m_aiCityStateInfluence, 0, sizeof(m_aiCityStateInfluence));
    memset(m_szWorldType, 0, sizeof(m_szWorldType));
}
Map::~CvWorldBuilderMap() {}

// 10001710
void Map::Resize(uint width, uint height)
{
    if (width * height <= MaxMapSize && width > 0 && height > 0) {
        m_kMapDesc.uiWidth = width;
        m_kMapDesc.uiHeight = height;
    }
}

// 100024d0
void Map::SetWorldType(const char* type)
{
    if (type && *type && strlen(type) < sizeof(m_szWorldType))
        strcpy_s(m_szWorldType, type);
    else
        memset(m_szWorldType, 0, sizeof(m_szWorldType));
}

// Old kinds of record, for loading old maps

// 1000b460
Map::Unit::Unit(const OldUnit& old)
    : m_hStackedUnit(reinterpret_cast<const Handle&>(old.m_hStackedUnit)), m_uiExperience(old.m_wExperience),
      m_byUnitType(old.m_byUnitType), m_byOwner(old.m_byOwner), m_byDirection(old.m_byDirection), m_byFlags(0)
{
    SetHealthAsFloat(old.m_fHealth);
    SetFlag(UNIT_FORTIFIED, old.m_bFortified);
    SetFlag(UNIT_EMBARKED, old.m_bEmbarked);
}

template <size_t To, size_t From> static void CopyBits(std::bitset<To>& to, const std::bitset<From>& from)
{
    for (size_t i = 0; i < From; ++i)
        to[i] = from[i];
}

// 1000b510
Map::Unit::Unit(const UnitV2& old)
    : m_hStackedUnit(reinterpret_cast<const Handle&>(old.m_hStackedUnit)), m_uiExperience(old.m_uiExperience),
      m_uiHealth(old.m_uiHealth), m_byUnitType(old.m_byUnitType), m_byOwner(old.m_byOwner),
      m_byDirection(old.m_byDirection), m_byFlags(old.m_byFlags)
{
    CopyBits(m_kPromotions, old.m_kPromotions);
}

// 1000b5e0
Map::City::City(const OldCity& old)
    : m_byOwner(old.m_byOwner), m_byFlags(old.m_bLocalizedName ? CITY_LOCALIZED_NAME : 0),
      m_wPopulation(static_cast<word>(old.m_uiPopulation)), m_uiHealth(MaxHealth)
{
    strcpy_s(m_szName, old.m_szName);
}

// 1000b640
Map::City::City(const CityV2& old)
    : m_byOwner(old.m_byOwner), m_byFlags(old.m_byFlags), m_wPopulation(old.m_wPopulation), m_uiHealth(old.m_uiHealth)
{
    strcpy_s(m_szName, old.m_szName);
    CopyBits(m_kBuildings, old.m_kBuildings);
}

// 1000b700
Map::Player::Player(const OldPlayer& old)
    : m_uiCulture(old.m_uiCulture), m_uiGold(old.m_uiGold), m_uiStartX(old.m_uiStartX), m_uiStartY(old.m_uiStartY),
      m_byTeam(old.m_byTeam), m_bPlayable(old.m_bPlayable)
{
    m_szLeaderName[0] = m_szCivName[0] = 0;
    strcpy_s(m_szCivType, old.m_szCivType);
    strcpy_s(m_szTeamColor, old.m_szTeamColor);
    strcpy_s(m_szEra, old.m_szEra);
    strcpy_s(m_szHandicap, old.m_szHandicap);
}

// The file holds these as they are in memory.
static_assert(sizeof(Map::PlotMapData) == 8 && sizeof(Map::PlotScenarioData) == 8, "plots");
static_assert(sizeof(Map::OldUnit) == 0xc && sizeof(Map::UnitV2) == 0x30 && sizeof(Map::Unit) == 0x54, "units");
static_assert(sizeof(Map::OldCity) == 0x64 && sizeof(Map::CityV2) == 0x68 && sizeof(Map::City) == 0x88, "cities");
static_assert(sizeof(Map::OldPlayer) == 0x130 && sizeof(Map::Player) == 0x1b4 && sizeof(Map::Team) == 0x40, "players");

typedef FTempArray<byte, c_eMPoolTypeGame, 0> TempBuffer;
typedef CvWorldBuilderMapTypeDesc Types;

static const byte ScenarioFlag = 0x80;
static const uint MaxTypeData = 0x100000;
static const uint MaxScenarioData = 0x800000;

#pragma pack(push, 1)
struct MapHeader {
    byte version;
    dword width;
    dword height;
    byte playable;
};
#pragma pack(pop)
static const uint MapHeaderSize = 9; // up to the playable count, which version 5 added

static uint BitBytes(uint bits) { return bits / 8 + (bits % 8 ? 1 : 0); }

// Reads blocks that hold several things in a row.
class BlockReader {
public:
    explicit BlockReader(byte* at) : m_at(at) {}
    byte* Take(uint size)
    {
        byte* at = m_at;
        m_at += size;
        return at;
    }
    void TypeList(CvWorldBuilderMapTypeDesc::TypeMap& types, uint size) { types.Deserialize(Take(size), size); }
    template <class Allocator> void Elements(Allocator& elements, uint size) { elements.Deserialize(Take(size), size); }
    template <class Old, class New> void OldElements(New& elements, uint size)
    {
        Old old;
        Elements(old, size);
        old.ConvertTo(elements);
    }
    template <class Bits> void Relations(Bits& bits, uint teams) { bits.Deserialize(Take(Bits::GetSerializedSize(teams)), teams); }

private:
    byte* m_at;
};

// 10001ff0
bool Map::Load(const wchar_t* name, const Types& types, bool scenario)
{
    FIFile* file = FIFileSystem::GetInstance().Create(name, FIFile::modeRead, 0, 0);
    bool loaded = false;
    if (file->IsOpen()) {
        MapHeader header;
        if (file->Read(&header, MapHeaderSize) >= MapHeaderSize && header.width * header.height <= MaxMapSize) {
            m_kMapDesc.uiWidth = header.width;
            m_kMapDesc.uiHeight = header.height;
            m_sMapName.Empty();
            m_sMapDescription.Empty();
            memset(m_szWorldType, 0, sizeof(m_szWorldType));

            const bool hasScenario = (header.version & ScenarioFlag) != 0;
            const byte version = header.version & ~ScenarioFlag;
            const bool loadScenario = hasScenario && scenario;
            switch (version) {
            case 0: loaded = Load0(*file, types, loadScenario); break;
            case 1: loaded = Load1(*file, types, loadScenario); break;
            case 2: loaded = Load2(*file, types, loadScenario); break;
            case 3: // The original has a copy for each version up to 10.
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12: loaded = Load11Plus(*file, types, loadScenario, version); break;
            }
            if (loaded && scenario && !hasScenario)
                ClearScenarioData(false);
        }
        file->Close();
    }
    delete file;
    return loaded;
}

// Matching the file's types with the game's

typedef std::vector<uint> LookupTable;

static byte NewType(byte type, const LookupTable& table, byte none)
{
    return type < table.size() ? static_cast<byte>(table[type]) : none;
}

template <size_t N> static void MoveBits(std::bitset<N>& bits, const LookupTable& table)
{
    std::bitset<N> moved;
    const size_t count = table.size() < N ? table.size() : N;
    for (size_t i = 0; i < count; ++i)
        if (table[i] < N)
            moved[table[i]] = bits[i];
    bits = moved;
}

static void MoveTerrain(Map::PlotMapData* plots, uint count, const LookupTable& terrain, const LookupTable& features,
                        const LookupTable& wonders, const LookupTable& resources)
{
    for (Map::PlotMapData* plot = plots; plot != plots + count; ++plot) {
        plot->SetTerrainType(NewType(plot->GetTerrainType(), terrain, 0));
        plot->SetFeatureType(NewType(plot->GetFeatureType(), features, Map::PlotMapData::InvalidFeature));
        plot->SetNaturalWonderType(NewType(plot->GetNaturalWonderType(), wonders, Map::PlotMapData::InvalidNaturalWonder));
        plot->SetResourceType(NewType(plot->GetResourceType(), resources, Map::PlotMapData::InvalidResource));
    }
}

static void AddTypes(Types::TypeMap& types, std::initializer_list<const char*> names)
{
    for (const char* name : names)
        types.Add(name);
}

// The game's types when the first map versions were made, which those files leave out.
static void AddOldTerrain(Types::TypeMap& types)
{
    AddTypes(types, {"TERRAIN_GRASS", "TERRAIN_PLAINS", "TERRAIN_DESERT", "TERRAIN_TUNDRA", "TERRAIN_SNOW", "TERRAIN_COAST",
                     "TERRAIN_OCEAN"});
}
static void AddOldFeatures(Types::TypeMap& types)
{
    AddTypes(types, {"FEATURE_ICE", "FEATURE_JUNGLE", "FEATURE_MARSH", "FEATURE_OASIS", "FEATURE_FLOOD_PLAINS", "FEATURE_FOREST",
                     "FEATURE_FALLOUT"});
}
static void AddOldWonders(Types::TypeMap& types)
{
    AddTypes(types, {"FEATURE_EVEREST", "FEATURE_CRATER", "FEATURE_TITICACA", "FEATURE_FUJI", "FEATURE_MESA", "FEATURE_REEF",
                     "FEATURE_VOLCANO"});
}

static const uint OldFlags = Map::FLAG_WORLD_WRAP | Map::FLAG_OLD_GOODIE_RULES | Map::FLAG_TRANSFERABLE;

// 10002ac0
bool Map::Load0(FIFile& file, const Types& types, bool scenario)
{
    m_uiFlags = OldFlags;
    m_kModData.ResetTypes();
    const uint plots = GetPlotCount();
    if (file.Read(m_akMapData, plots * sizeof(PlotMapData)) < plots * sizeof(PlotMapData))
        return false;
    if (scenario)
        ClearScenarioData(false);

    // The first files have no natural wonders: 0 stood for none.
    bool wonders = false;
    for (uint i = 0; i < 10 && !wonders; ++i)
        wonders = m_akMapData[i].GetNaturalWonderType() != 0;
    for (uint i = 0; i < plots && !wonders; ++i)
        m_akMapData[i].SetNaturalWonderType(PlotMapData::InvalidNaturalWonder);

    static Types old;
    static bool filled = false;
    if (!filled) {
        filled = true;
        AddOldTerrain(old.m_kTerrainTypes);
        AddOldFeatures(old.m_kFeatures);
        AddOldWonders(old.m_kNaturalWonders);
        AddTypes(old.m_kResources,
                 {"RESOURCE_IRON", "RESOURCE_HORSE", "RESOURCE_COAL", "RESOURCE_OIL", "RESOURCE_ALUMINUM", "RESOURCE_URANIUM",
                  "RESOURCE_WHEAT", "RESOURCE_COW", "RESOURCE_DEER", "RESOURCE_FISH", "RESOURCE_WHALE", "RESOURCE_BANANA",
                  "RESOURCE_GOLD", "RESOURCE_GEMS", "RESOURCE_MARBLE", "RESOURCE_IVORY", "RESOURCE_DYE", "RESOURCE_SPICES",
                  "RESOURCE_SILK", "RESOURCE_SUGAR", "RESOURCE_COTTON"});
    }
    LookupTable terrain, features, wonderTypes, resources;
    Types::BuildLookupTable(old.m_kTerrainTypes, types.m_kTerrainTypes, terrain);
    Types::BuildLookupTable(old.m_kFeatures, types.m_kFeatures, features);
    Types::BuildLookupTable(old.m_kNaturalWonders, types.m_kNaturalWonders, wonderTypes);
    Types::BuildLookupTable(old.m_kResources, types.m_kResources, resources);
    for (uint i = 0; i < plots; ++i) {
        // Bananas in the sea become whales, and whales on land bananas.
        // The original goes by the new terrain type, but the old resource type.
        PlotMapData& plot = m_akMapData[i];
        const byte type = NewType(plot.GetTerrainType(), terrain, 0);
        const bool water = type == 5 || type == 6;
        if (plot.GetResourceType() == 11 && water)
            plot.SetResourceType(10);
        else if (plot.GetResourceType() == 10 && !water)
            plot.SetResourceType(11);
    }
    MoveTerrain(m_akMapData, plots, terrain, features, wonderTypes, resources);
    return true;
}

static bool ReadBlock(FIFile& file, TempBuffer& block, uint size)
{
    return file.Read(block.get(), size) >= size;
}

// 10003340
bool Map::Load1(FIFile& file, const Types& types, bool scenario)
{
    m_uiFlags = OldFlags;
    m_kModData.ResetTypes();
    dword size = 0;
    if (file.Read(&size, sizeof(size)) < sizeof(size) || size == 0 || size > MaxTypeData)
        return false;
    Types::TypeMap fileResources;
    {
        TempBuffer block(size);
        if (!ReadBlock(file, block, size))
            return false;
        fileResources.Deserialize(block.get(), size);
    }
    const uint plots = GetPlotCount();
    if (file.Read(m_akMapData, plots * sizeof(PlotMapData)) < plots * sizeof(PlotMapData))
        return false;
    if (scenario)
        ClearScenarioData(false);

    static Types old;
    static bool filled = false;
    if (!filled) {
        filled = true;
        AddOldTerrain(old.m_kTerrainTypes);
        AddOldFeatures(old.m_kFeatures);
        AddOldWonders(old.m_kNaturalWonders);
    }
    LookupTable terrain, features, wonders, resources;
    Types::BuildLookupTable(old.m_kTerrainTypes, types.m_kTerrainTypes, terrain);
    Types::BuildLookupTable(old.m_kFeatures, types.m_kFeatures, features);
    Types::BuildLookupTable(old.m_kNaturalWonders, types.m_kNaturalWonders, wonders);
    Types::BuildLookupTable(fileResources, types.m_kResources, resources);
    MoveTerrain(m_akMapData, plots, terrain, features, wonders, resources);
    return true;
}

// 10003790
bool Map::Load2(FIFile& file, const Types& types, bool scenario)
{
    m_uiFlags = OldFlags;
    m_kModData.ResetTypes();
    dword sizes[3] = {};
    const uint read = file.Read(sizes, sizeof(sizes));
    const uint size = sizes[0] + sizes[1] + sizes[2];
    if (read < sizeof(sizes) || size == 0 || size > MaxTypeData)
        return false;
    Types fileTypes;
    {
        TempBuffer block(size);
        if (!ReadBlock(file, block, size))
            return false;
        BlockReader reader(block.get());
        reader.TypeList(fileTypes.m_kTerrainTypes, sizes[0]);
        reader.TypeList(fileTypes.m_kFeatures, sizes[1]);
        reader.TypeList(fileTypes.m_kResources, sizes[2]);
    }
    const uint plots = GetPlotCount();
    if (file.Read(m_akMapData, plots * sizeof(PlotMapData)) < plots * sizeof(PlotMapData))
        return false;
    if (scenario)
        ClearScenarioData(false);

    // The original adds these again for every file.
    static Types::TypeMap oldWonders;
    AddOldWonders(oldWonders);
    LookupTable terrain, features, wonders, resources;
    Types::BuildLookupTable(fileTypes.m_kTerrainTypes, types.m_kTerrainTypes, terrain);
    Types::BuildLookupTable(fileTypes.m_kFeatures, types.m_kFeatures, features);
    Types::BuildLookupTable(oldWonders, types.m_kNaturalWonders, wonders);
    Types::BuildLookupTable(fileTypes.m_kResources, types.m_kResources, resources);
    MoveTerrain(m_akMapData, plots, terrain, features, wonders, resources);
    return true;
}

// 1000b700 for every player in the file
static bool ReadOldPlayers(FIFile& file, Map::Player* players, byte count, bool clearCulture)
{
    const uint size = count * sizeof(Map::OldPlayer);
    TempBuffer block(size);
    if (!ReadBlock(file, block, size))
        return false;
    const Map::OldPlayer* old = reinterpret_cast<const Map::OldPlayer*>(block.get());
    for (byte i = 0; i < count; ++i) {
        new (&players[i]) Map::Player(old[i]);
        if (clearCulture)
            players[i].m_uiCulture = 0;
    }
    return true;
}

// 1000a4b0. The original has a function for each older version: 10003af0 (3), 100043e0 (4), 10004cb0 (5),
// 10005a90 (6), 10006850 (7), 10007620 (8), 100085e0 (9) and 10009540 (10).
bool Map::Load11Plus(FIFile& file, const Types& types, bool scenario, byte version)
{
    m_uiFlags = version < 6 ? OldFlags : FLAG_WORLD_WRAP | FLAG_TRANSFERABLE;
    if (version >= 5) {
        byte playable;
        if (file.Read(&playable, 1) != 1)
            return false;
    }

    // The map
    enum { Flags, Terrain, Features, Wonders, Resources, ModData, Name, Description, SizeCount };
    dword sizes[SizeCount] = {};
    const uint first = version >= 6 ? Flags : Terrain;
    uint listed[SizeCount], count = 0;
    for (uint i = first; i < SizeCount; ++i) {
        const bool inFile = i == ModData ? version >= 4 : i == Name ? version >= 7 : i == Description ? version >= 5 : true;
        if (inFile)
            listed[count++] = i;
    }
    dword header[SizeCount];
    if (file.Read(header, count * sizeof(dword)) < count * sizeof(dword))
        return false;
    for (uint i = 0; i < count; ++i)
        sizes[listed[i]] = header[i];
    uint size = 0;
    for (uint i = Terrain; i < SizeCount; ++i)
        size += sizes[i];
    if (size == 0 || size > MaxTypeData)
        return false;
    if (version >= 6)
        m_uiFlags = version < 8 ? sizes[Flags] | FLAG_OLD_GOODIE_RULES | FLAG_TRANSFERABLE : sizes[Flags];

    Types fileTypes;
    {
        TempBuffer block(size);
        if (!ReadBlock(file, block, size))
            return false;
        BlockReader reader(block.get());
        reader.TypeList(fileTypes.m_kTerrainTypes, sizes[Terrain]);
        reader.TypeList(fileTypes.m_kFeatures, sizes[Features]);
        reader.TypeList(fileTypes.m_kNaturalWonders, sizes[Wonders]);
        reader.TypeList(fileTypes.m_kResources, sizes[Resources]);
        const byte* modData = reader.Take(sizes[ModData]);
        if (sizes[ModData] > 0)
            m_kModData.Deserialize(modData);
        else
            m_kModData.ResetTypes();
        if (version >= 7)
            m_sMapName = reinterpret_cast<const char*>(reader.Take(sizes[Name]));
        if (version >= 5)
            m_sMapDescription = reinterpret_cast<const char*>(reader.Take(sizes[Description]));
    }

    if (version >= 11) {
        dword length = 0;
        file.Read(&length, sizeof(length));
        if (length > sizeof(m_szWorldType))
            return false;
        file.Read(m_szWorldType, length);
    }
    const uint plots = GetPlotCount();
    const uint plotBytes = plots * sizeof(PlotMapData);
    if (file.Read(m_akMapData, plotBytes) < plotBytes)
        return false;

    // The scenario
    if (scenario) {
        if (version < 8)
            ClearScenarioData(false);
        enum { Improvements, UnitTypes, Techs, Policies, Buildings, Promotions, Units, Names, Cities, Victory, Options, PartCount };
        dword parts[PartCount] = {};
        bool complete;
        if (version < 5) {
            struct {
                byte unused[0xd0];
                byte players, cityStates, teams, barbarians;
                dword improvements, unitTypes, units, cities;
            } old;
            static_assert(sizeof(old) == 0xe4, "the old game description");
            complete = file.Read(&old, sizeof(old)) >= sizeof(old);
            m_kGameDesc = GameDescription();
            m_kGameDesc.byPlayerCount = old.players;
            m_kGameDesc.byCityStateCount = old.cityStates;
            m_kGameDesc.byTeamCount = old.teams;
            if (!old.barbarians)
                m_kGameOptions.Add("GAMEOPTION_NO_BARBARIANS");
            parts[Improvements] = old.improvements;
            parts[UnitTypes] = old.unitTypes;
            parts[Units] = old.units;
            parts[Cities] = old.cities;
        } else {
            struct {
                GameDescription game;
                dword parts[PartCount];
            } description = {};
            static_assert(sizeof(description) == 0x80, "the game description");
            const uint partCount = version < 8 ? PartCount - 2 : PartCount;
            const uint length = sizeof(GameDescription) + partCount * sizeof(dword);
            complete = file.Read(&description, length) >= length;
            m_kGameDesc = description.game;
            uint at = 0;
            for (uint i = 0; i < PartCount; ++i)
                if (version >= 8 || (i != Promotions && i != Names))
                    parts[i] = description.parts[at++];
        }
        const uint teams = m_kGameDesc.byTeamCount;
        const uint influence = version >= 8 ? m_kGameDesc.byPlayerCount * sizeof(m_aiCityStateInfluence[0]) : 0;
        uint length = 5 * m_kTeamsInContact.GetSerializedSize(teams) + BitBytes(teams * plots);
        for (uint i = 0; i < PartCount; ++i)
            length += parts[i];
        // Versions 8 and 9 don't count it, but read it.
        if (version >= 10)
            length += influence;
        if (!complete || length > MaxScenarioData)
            return false;
        {
            TempBuffer block(length);
            if (!ReadBlock(file, block, length))
                return false;
            BlockReader reader(block.get());
            reader.TypeList(fileTypes.m_kImprovements, parts[Improvements]);
            reader.TypeList(fileTypes.m_kUnits, parts[UnitTypes]);
            reader.TypeList(fileTypes.m_kTechs, parts[Techs]);
            reader.TypeList(fileTypes.m_kPolicies, parts[Policies]);
            reader.TypeList(fileTypes.m_kBuildingTypes, parts[Buildings]);
            reader.TypeList(fileTypes.m_kUnitPromotions, parts[Promotions]);
            if (version < 8)
                reader.OldElements<OldUnit::Map>(m_kUnits, parts[Units]);
            else if (version < 12)
                reader.OldElements<UnitV2::Map>(m_kUnits, parts[Units]);
            else
                reader.Elements(m_kUnits, parts[Units]);
            if (version >= 8)
                reader.Elements(m_kUnitNames, parts[Names]);
            if (version < 8)
                reader.OldElements<OldCity::Map>(m_kCities, parts[Cities]);
            else if (version < 12)
                reader.OldElements<CityV2::Map>(m_kCities, parts[Cities]);
            else
                reader.Elements(m_kCities, parts[Cities]);
            if (version >= 5) {
                m_kVictoryTypes.Deserialize(reader.Take(parts[Victory]), parts[Victory]);
                m_kGameOptions.Deserialize(reader.Take(parts[Options]), parts[Options]);
            }
            reader.Relations(m_kTeamsInContact, teams);
            reader.Relations(m_kTeamsAtWar, teams);
            reader.Relations(m_kTeamsAtPermanentWarOrPeace, teams);
            reader.Relations(m_kTeamsSharingOpenBorders, teams);
            reader.Relations(m_kTeamsSharingDefensivePacts, teams);
            memcpy(m_aiCityStateInfluence, reader.Take(influence), influence);
            m_kVisibility.Deserialize(reader.Take(BitBytes(teams * plots)), teams * plots);
        }

        const uint teamBytes = teams * sizeof(Team);
        if (file.Read(m_akTeams, teamBytes) < teamBytes)
            return false;
        if (version < 9) {
            if (!ReadOldPlayers(file, m_akPlayers, m_kGameDesc.byPlayerCount, version < 8)
                || !ReadOldPlayers(file, m_akCityStates, m_kGameDesc.byCityStateCount, version < 8))
                return false;
        } else {
            const uint playerBytes = m_kGameDesc.byPlayerCount * sizeof(Player);
            const uint cityStateBytes = m_kGameDesc.byCityStateCount * sizeof(Player);
            if (file.Read(m_akPlayers, playerBytes) < playerBytes || file.Read(m_akCityStates, cityStateBytes) < cityStateBytes)
                return false;
        }
        const uint scenarioBytes = plots * sizeof(PlotScenarioData);
        if (file.Read(m_akScenarioData, scenarioBytes) < scenarioBytes)
            return false;
    }

    // Before version 8, types are always matched, even if nothing differs.
    const bool always = version < 8;
    LookupTable terrain, features, wonders, resources;
    bool differ = Types::BuildLookupTable(fileTypes.m_kTerrainTypes, types.m_kTerrainTypes, terrain);
    differ |= Types::BuildLookupTable(fileTypes.m_kFeatures, types.m_kFeatures, features);
    differ |= Types::BuildLookupTable(fileTypes.m_kNaturalWonders, types.m_kNaturalWonders, wonders);
    differ |= Types::BuildLookupTable(fileTypes.m_kResources, types.m_kResources, resources);
    if (differ || always)
        MoveTerrain(m_akMapData, plots, terrain, features, wonders, resources);
    if (!scenario)
        return true;

    LookupTable improvements, buildings;
    const bool improvementsDiffer = Types::BuildLookupTable(fileTypes.m_kImprovements, types.m_kImprovements, improvements);
    const bool buildingsDiffer = version >= 5
        && Types::BuildLookupTable(fileTypes.m_kBuildingTypes, types.m_kBuildingTypes, buildings);
    if (improvementsDiffer || buildingsDiffer || always) {
        for (uint i = 0; i < plots; ++i) {
            PlotScenarioData& plot = m_akScenarioData[i];
            plot.m_byImprovement = NewType(plot.m_byImprovement, improvements, PlotScenarioData::InvalidImprovement);
            if ((buildingsDiffer || (always && version >= 5)) && plot.m_hCity.Valid())
                if (City* city = m_kCities[plot.m_hCity])
                    MoveBits(city->m_kBuildings, buildings);
        }
    }

    if (version >= 5) {
        LookupTable techs;
        if (Types::BuildLookupTable(fileTypes.m_kTechs, types.m_kTechs, techs) || always)
            for (uint i = 0; i < m_kGameDesc.byTeamCount; ++i)
                MoveBits(m_akTeams[i].m_kTechs, techs);
        LookupTable policies;
        if (Types::BuildLookupTable(fileTypes.m_kPolicies, types.m_kPolicies, policies) || always)
            for (uint i = 0; i < m_kGameDesc.byPlayerCount; ++i)
                MoveBits(m_akPlayers[i].m_kPolicies, policies);
    }

    LookupTable units, promotions;
    const bool unitsDiffer = Types::BuildLookupTable(fileTypes.m_kUnits, types.m_kUnits, units);
    const bool promotionsDiffer = version >= 8
        && Types::BuildLookupTable(fileTypes.m_kUnitPromotions, types.m_kUnitPromotions, promotions);
    if (unitsDiffer || promotionsDiffer || always) {
        for (uint i = 0; i < plots; ++i) {
            for (Unit* unit = m_kUnits[m_akScenarioData[i].m_hUnitStack]; unit; unit = m_kUnits[unit->m_hStackedUnit]) {
                unit->m_byUnitType = unit->m_byUnitType < units.size() ? units[unit->m_byUnitType] : Unit::InvalidUnitType;
                if (promotionsDiffer)
                    MoveBits(unit->m_kPromotions, promotions);
            }
        }
    }
    return true;
}

// Saving

class BlockWriter {
public:
    explicit BlockWriter(byte* at) : m_at(at) {}
    byte* Take(uint size)
    {
        byte* at = m_at;
        m_at += size;
        return at;
    }
    void TypeList(const Types::TypeMap& types) { types.Serialize(Take(static_cast<uint>(types.GetSerializedSize()))); }
    template <class Item> void Add(const Item& item) { item.Serialize(Take(static_cast<uint>(item.GetSerializedSize()))); }
    template <class Bits> void Relations(const Bits& bits, uint teams) { bits.Serialize(Take(Bits::GetSerializedSize(teams)), teams); }

private:
    byte* m_at;
};

static bool WriteAll(FIFile& file, const void* data, uint size) { return file.Write(data, size) >= size; }

// 10001740
bool Map::Save(const wchar_t* name, const Types& types, bool scenario) const
{
    FIFileSystem& files = FIFileSystem::GetInstance();
    FIFile* file = files.Create(name, FIFile::modeWrite, 0, 0);
    if (!file->IsOpen()) {
        delete file;
        return false;
    }
    const uint plots = GetPlotCount();
    const uint teams = m_kGameDesc.byTeamCount;

    const auto write = [&]() -> bool {
        MapHeader header = {FileVersion, m_kMapDesc.uiWidth, m_kMapDesc.uiHeight, 0};
        if (scenario) {
            header.version |= ScenarioFlag;
            for (uint i = 0; i < m_kGameDesc.byPlayerCount; ++i)
                header.playable += GetPlayer(static_cast<byte>(i)).m_bPlayable;
        }
        if (!WriteAll(*file, &header, sizeof(header)))
            return false;

        const bool hasModData = m_kModData.m_kMapModData.GetFieldCount() > 0 || m_kModData.m_kPlotModData.GetFieldCount() > 0;
        const dword sizes[8] = {
            m_uiFlags,
            static_cast<dword>(types.m_kTerrainTypes.GetSerializedSize()),
            static_cast<dword>(types.m_kFeatures.GetSerializedSize()),
            static_cast<dword>(types.m_kNaturalWonders.GetSerializedSize()),
            static_cast<dword>(types.m_kResources.GetSerializedSize()),
            hasModData ? static_cast<dword>(m_kModData.GetSerializedSize()) : 0,
            static_cast<dword>(m_sMapName.GetLength() + 1),
            static_cast<dword>(m_sMapDescription.GetLength() + 1),
        };
        if (!WriteAll(*file, sizes, sizeof(sizes)))
            return false;
        uint size = 0;
        for (uint i = 1; i < 8; ++i)
            size += sizes[i];
        {
            TempBuffer block(size);
            BlockWriter writer(block.get());
            writer.TypeList(types.m_kTerrainTypes);
            writer.TypeList(types.m_kFeatures);
            writer.TypeList(types.m_kNaturalWonders);
            writer.TypeList(types.m_kResources);
            if (hasModData)
                writer.Add(m_kModData);
            memcpy(writer.Take(sizes[6]), m_sMapName.GetCString(), sizes[6]);
            memcpy(writer.Take(sizes[7]), m_sMapDescription.GetCString(), sizes[7]);
            if (!WriteAll(*file, block.get(), size))
                return false;
        }
        const dword worldTypeSize = sizeof(m_szWorldType);
        file->Write(&worldTypeSize, sizeof(worldTypeSize));
        file->Write(m_szWorldType, worldTypeSize);
        if (!WriteAll(*file, m_akMapData, plots * sizeof(PlotMapData)))
            return false;
        if (!scenario)
            return true;

        struct {
            GameDescription game;
            dword parts[11];
        } description = {};
        description.game = m_kGameDesc;
        dword* parts = description.parts;
        const bool hasUnits = m_kUnits.GetSerializedSize() > 0;
        parts[0] = static_cast<dword>(types.m_kImprovements.GetSerializedSize());
        parts[1] = hasUnits ? static_cast<dword>(types.m_kUnits.GetSerializedSize()) : 0;
        parts[2] = static_cast<dword>(types.m_kTechs.GetSerializedSize());
        parts[3] = static_cast<dword>(types.m_kPolicies.GetSerializedSize());
        parts[4] = static_cast<dword>(types.m_kBuildingTypes.GetSerializedSize());
        parts[5] = hasUnits ? static_cast<dword>(types.m_kUnitPromotions.GetSerializedSize()) : 0;
        parts[6] = m_kUnits.GetSerializedSize();
        parts[7] = m_kUnitNames.GetSerializedSize();
        parts[8] = m_kCities.GetSerializedSize();
        parts[9] = m_kVictoryTypes.GetSerializedSize();
        parts[10] = m_kGameOptions.GetSerializedSize();
        if (!WriteAll(*file, &description, sizeof(description)))
            return false;
        const uint influence = m_kGameDesc.byPlayerCount * sizeof(m_aiCityStateInfluence[0]);
        size = 5 * m_kTeamsInContact.GetSerializedSize(teams) + influence + BitBytes(teams * plots);
        for (uint i = 0; i < 11; ++i)
            size += parts[i];
        {
            TempBuffer block(size);
            BlockWriter writer(block.get());
            writer.TypeList(types.m_kImprovements);
            if (hasUnits)
                writer.TypeList(types.m_kUnits);
            writer.TypeList(types.m_kTechs);
            writer.TypeList(types.m_kPolicies);
            writer.TypeList(types.m_kBuildingTypes);
            if (hasUnits)
                writer.TypeList(types.m_kUnitPromotions);
            writer.Add(m_kUnits);
            writer.Add(m_kUnitNames);
            writer.Add(m_kCities);
            writer.Add(m_kVictoryTypes);
            writer.Add(m_kGameOptions);
            writer.Relations(m_kTeamsInContact, teams);
            writer.Relations(m_kTeamsAtWar, teams);
            writer.Relations(m_kTeamsAtPermanentWarOrPeace, teams);
            writer.Relations(m_kTeamsSharingOpenBorders, teams);
            writer.Relations(m_kTeamsSharingDefensivePacts, teams);
            memcpy(writer.Take(influence), m_aiCityStateInfluence, influence);
            m_kVisibility.Serialize(writer.Take(BitBytes(teams * plots)), teams * plots);
            if (!WriteAll(*file, block.get(), size))
                return false;
        }
        return WriteAll(*file, m_akTeams, teams * sizeof(Team))
            && WriteAll(*file, m_akPlayers, m_kGameDesc.byPlayerCount * sizeof(Player))
            && WriteAll(*file, m_akCityStates, m_kGameDesc.byCityStateCount * sizeof(Player))
            && WriteAll(*file, m_akScenarioData, plots * sizeof(PlotScenarioData));
    };

    const bool saved = write();
    file->Close();
    if (!saved)
        files.Delete(name);
    delete file;
    return saved;
}

// 100026f0
uint Map::PreviewPlayableCivCount(const wchar_t* name)
{
    FIFile* file = FIFileSystem::GetInstance().Create(name, FIFile::modeRead, 0, 0);
    uint count = 0;
    if (file->IsOpen()) {
        MapHeader header;
        const uint read = file->Read(&header, sizeof(header));
        file->Close();
        const byte version = header.version & ~ScenarioFlag;
        if (read == sizeof(header) && (header.version & ScenarioFlag) && version > 2) {
            if (version <= 4) {
                FTempArray<Map, c_eMPoolTypeGame, 0> memory(1);
                if (memory.get()) {
                    Map* map = new (memory.get()) Map;
                    map->Load(name, Types(), true);
                    for (byte i = 0; i < map->GetPlayerCount(); ++i)
                        count += map->GetPlayer(i).m_bPlayable;
                    map->~CvWorldBuilderMap();
                }
            } else {
                count = header.playable;
            }
        }
    }
    delete file;
    return count;
}

// 100022a0
void Map::ClearScenarioData(bool preserveImprovements)
{
    for (uint i = 0; i < GetPlotCount(); ++i) {
        const byte improvement = m_akScenarioData[i].m_byImprovement;
        m_akScenarioData[i] = PlotScenarioData();
        if (preserveImprovements)
            m_akScenarioData[i].m_byImprovement = improvement;
    }
    m_kGameDesc = GameDescription();
    m_kUnits.Release();
    m_kUnitNames.Release();
    m_kCities.Release();
    m_kVictoryTypes.Clear();
    m_kGameOptions.Clear();
    m_kVisibility.Reset();
    memset(m_aiCityStateInfluence, 0, sizeof(m_aiCityStateInfluence));
}

static void SwapOwner(byte& owner, byte first, byte second)
{
    if (owner == first)
        owner = second;
    else if (owner == second)
        owner = first;
}

// 10002530
void Map::SwapPlayers(byte first, byte second)
{
    if (first >= m_kGameDesc.byPlayerCount || second >= m_kGameDesc.byPlayerCount || first == second)
        return;
    const Player player = m_akPlayers[first];
    m_akPlayers[first] = m_akPlayers[second];
    m_akPlayers[second] = player;

    for (uint i = 0; i < GetPlotCount(); ++i) {
        PlotScenarioData& plot = GetPlotScenarioData(i);
        SwapOwner(plot.m_byCulture, first, second);
        SwapOwner(plot.m_byRouteOwner, first, second);
        if (City* city = m_kCities[plot.m_hCity])
            SwapOwner(city->m_byOwner, first, second);
        for (Unit* unit = m_kUnits[plot.m_hUnitStack]; unit; unit = m_kUnits[unit->m_hStackedUnit])
            SwapOwner(unit->m_byOwner, first, second);
    }
    for (uint i = 0; i < m_kGameDesc.byCityStateCount; ++i) {
        const int influence = m_aiCityStateInfluence[first][i];
        m_aiCityStateInfluence[first][i] = m_aiCityStateInfluence[second][i];
        m_aiCityStateInfluence[second][i] = influence;
    }
}

// Lists of names: a length byte, the name and a 0 for each

CvWorldBuilderMapTypeGroup::CvWorldBuilderMapTypeGroup() : m_szBuffer(nullptr), m_uiBufferSize(0) {}
CvWorldBuilderMapTypeGroup::~CvWorldBuilderMapTypeGroup() { Clear(); }

void CvWorldBuilderMapTypeGroup::Clear()
{
    delete[] m_szBuffer;
    m_szBuffer = nullptr;
    m_uiBufferSize = 0;
}

// 1000dcd0
bool CvWorldBuilderMapTypeGroup::Contains(const char* type) const
{
    if (!type || !*type || !m_szBuffer)
        return false;
    for (uint at = 0; at < m_uiBufferSize; at += static_cast<signed char>(m_szBuffer[at]) + 2)
        if (strcmp(m_szBuffer + at + 1, type) == 0)
            return true;
    return false;
}

// 1000dd40
void CvWorldBuilderMapTypeGroup::Add(const char* type)
{
    if (!type || !*type)
        return;
    const uint length = static_cast<uint>(strlen(type));
    if (length > 0xff || Contains(type))
        return;
    char* buffer = new char[m_uiBufferSize + length + 2];
    if (m_szBuffer)
        memcpy(buffer, m_szBuffer, m_uiBufferSize);
    buffer[m_uiBufferSize] = static_cast<char>(length);
    memcpy(buffer + m_uiBufferSize + 1, type, length + 1);
    delete[] m_szBuffer;
    m_szBuffer = buffer;
    m_uiBufferSize += length + 2;
}

// 1000ddf0
void CvWorldBuilderMapTypeGroup::Serialize(void* out) const
{
    if (m_uiBufferSize > 0)
        memcpy(out, m_szBuffer, m_uiBufferSize);
}

// 1000de10
void CvWorldBuilderMapTypeGroup::Deserialize(const void* data, uint size)
{
    Clear();
    if (size == 0)
        return;
    m_szBuffer = new char[size];
    memcpy(m_szBuffer, data, size);
    m_uiBufferSize = size;
}

// Type names

struct NameLess {
    bool operator()(const char* a, const char* b) const { return _stricmp(a, b) < 0; }
};

// 1000e2b0. Names that only differ in case are the same name: the first one seen.
static const char* SharedName(const char* name)
{
    static FCriticalSection lock;
    static std::set<const char*, NameLess> names;
    if (!name)
        return nullptr;
    lock.Enter();
    std::set<const char*, NameLess>::iterator found = names.find(name);
    if (found == names.end()) {
        char* copy = new char[strlen(name) + 1];
        strcpy(copy, name);
        found = names.insert(copy).first;
    }
    const char* shared = *found;
    lock.Leave();
    return shared;
}

// 1000def0
CvWorldBuilderMapTypeDesc::CvWorldBuilderMapTypeDesc()
    : m_kTerrainTypes(0x20), m_kFeatures(0x80), m_kNaturalWonders(0x80), m_kResources(0x40), m_kImprovements(0x40),
      m_kUnits(0x100), m_kBuildingTypes(0x100), m_kTechs(0x100), m_kPolicies(0x100), m_kUnitPromotions(0x100)
{
}

CvWorldBuilderMapTypeDesc::String::String(const char* name) : m_sz(SharedName(name)) {}

const CvWorldBuilderMapTypeDesc::String& CvWorldBuilderMapTypeDesc::TypeMap::Get(uint index) const
{
    static const String none;
    return index < asTypes.size() ? asTypes[index] : none;
}

// 1000e1a0
uint CvWorldBuilderMapTypeDesc::TypeMap::Add(const char* type)
{
    asTypes.push_back(String(type));
    return static_cast<uint>(asTypes.size() - 1);
}

// 1000dfe0
const size_t CvWorldBuilderMapTypeDesc::TypeMap::GetSerializedSize() const
{
    size_t size = 0;
    for (const char* type : asTypes)
        size += (type ? strlen(type) : 0) + 1;
    return size;
}

// 1000e020
void CvWorldBuilderMapTypeDesc::TypeMap::Serialize(void* buffer) const
{
    char* out = static_cast<char*>(buffer);
    for (const char* type : asTypes) {
        const size_t length = type ? strlen(type) : 0;
        memcpy(out, type ? type : "", length + 1);
        out += length + 1;
    }
}

// 1000e060
void CvWorldBuilderMapTypeDesc::TypeMap::Deserialize(void* buffer, size_t size)
{
    asTypes.clear();
    if (!buffer || size == 0)
        return;
    char* at = static_cast<char*>(buffer);
    char* const end = at + size;
    end[-1] = 0;
    for (; at < end; at += strlen(at) + 1)
        asTypes.push_back(String(at));
}

// Mod data

// Reads or writes the parts of a block, which have no size of their own.
template <class T> static T TakeValue(const byte*& at)
{
    T value;
    memcpy(&value, at, sizeof(T));
    at += sizeof(T);
    return value;
}
static void PutValue(byte*& at, dword value)
{
    memcpy(at, &value, sizeof(value));
    at += sizeof(value);
}
static void PutBytes(byte*& at, const void* data, size_t size)
{
    if (size > 0)
        memcpy(at, data, size);
    at += size;
}

ModDataStringBuffer::ModDataStringBuffer() : m_uiSize(0), m_uiReservedSize(0), m_szBuffer(nullptr) {}
ModDataStringBuffer::~ModDataStringBuffer() { Clear(); }

void ModDataStringBuffer::Clear()
{
    free(m_szBuffer);
    m_szBuffer = nullptr;
    m_uiSize = m_uiReservedSize = 0;
}

const char* ModDataStringBuffer::GetString(uint id) const { return id < m_uiSize ? m_szBuffer + id : ""; }

size_t ModDataStringBuffer::GetSerializedSize() const { return sizeof(dword) + m_uiSize; }

void ModDataStringBuffer::Serialize(void* out) const
{
    byte* at = static_cast<byte*>(out);
    PutValue(at, m_uiSize);
    PutBytes(at, m_szBuffer, m_uiSize);
}

// 1000cff0
void ModDataStringBuffer::Deserialize(const void* data)
{
    const byte* at = static_cast<const byte*>(data);
    m_uiSize = TakeValue<dword>(at);
    if (!m_szBuffer || m_uiSize > m_uiReservedSize) {
        free(m_szBuffer);
        m_szBuffer = static_cast<char*>(malloc(m_uiSize ? m_uiSize : 1));
        m_uiReservedSize = m_uiSize;
    }
    memcpy(m_szBuffer, at, m_uiSize);
}

ModEnum::ModEnum() : m_pkStringBuffer(nullptr) {}
ModEnum::ModEnum(ModDataStringBuffer& strings) : m_pkStringBuffer(&strings) {}
ModEnum::ModEnum(const ModEnum& other) : m_pkStringBuffer(other.m_pkStringBuffer)
{
    for (uint i = 0; i < other.m_kMembers.size(); ++i)
        m_kMembers.push_back(other.m_kMembers[i]);
}

uint ModEnum::GetMemberCount() const { return m_kMembers.size(); }

// 1000d0b0
const char* ModEnum::GetMember(uint member) const
{
    return member < m_kMembers.size() && m_pkStringBuffer ? m_pkStringBuffer->GetString(m_kMembers[member]) : nullptr;
}

size_t ModEnum::GetSerializedSize() const { return sizeof(dword) * (1 + m_kMembers.size()); }

void ModEnum::Serialize(void* out) const
{
    byte* at = static_cast<byte*>(out);
    PutValue(at, m_kMembers.size());
    for (uint i = 0; i < m_kMembers.size(); ++i)
        PutValue(at, m_kMembers[i]);
}

void ModEnum::Deserialize(const void* data)
{
    const byte* at = static_cast<const byte*>(data);
    const uint count = TakeValue<dword>(at);
    m_kMembers.resize(count);
    for (uint i = 0; i < count; ++i)
        m_kMembers[i] = TakeValue<dword>(at);
}

ModType::ModType(ModDataStringBuffer& strings) : m_kStringBuffer(strings) {}

void ModType::Clear()
{
    m_kFields.clear();
    m_kEnums.clear();
}

size_t ModType::GetSerializedSize() const
{
    size_t size = 2 * sizeof(dword) + m_kFields.size() * sizeof(Field);
    for (uint i = 0; i < m_kEnums.size(); ++i)
        size += m_kEnums[i].GetSerializedSize();
    return size;
}

// 1000d240
void ModType::Serialize(void* out) const
{
    byte* at = static_cast<byte*>(out);
    PutValue(at, m_kFields.size());
    PutValue(at, m_kEnums.size());
    for (uint i = 0; i < m_kFields.size(); ++i)
        PutBytes(at, &m_kFields[i], sizeof(Field));
    for (uint i = 0; i < m_kEnums.size(); ++i) {
        m_kEnums[i].Serialize(at);
        at += m_kEnums[i].GetSerializedSize();
    }
}

// 1000d2d0
void ModType::Deserialize(const void* data)
{
    const byte* at = static_cast<const byte*>(data);
    const uint fields = TakeValue<dword>(at);
    const uint enums = TakeValue<dword>(at);
    m_kFields.resize(fields);
    for (uint i = 0; i < fields; ++i)
        m_kFields[i] = TakeValue<Field>(at);
    m_kEnums.clear();
    m_kEnums.push_back_copy(ModEnum(m_kStringBuffer), enums);
    for (uint i = 0; i < enums; ++i) {
        m_kEnums[i].Deserialize(at);
        at += m_kEnums[i].GetSerializedSize();
    }
}

// 1000d0e0 - 1000d210
uint ModType::GetFieldCount() const { return m_kFields.size(); }
const char* ModType::GetFieldName(uint field) const
{
    return field < m_kFields.size() ? m_kStringBuffer.GetString(m_kFields[field].dwFieldName) : nullptr;
}
ModType::FieldType ModType::GetFieldType(uint field) const
{
    if (field >= m_kFields.size())
        return TYPE_INVALID;
    const dword type = m_kFields[field].dwFieldType;
    return type < TYPE_ENUM ? static_cast<FieldType>(type) : TYPE_ENUM;
}
bool ModType::GetFieldDefaultAsBool(uint field) const { return GetFieldDefaultAsInt(field) != 0; }
int ModType::GetFieldDefaultAsInt(uint field) const
{
    return field < m_kFields.size() ? static_cast<int>(m_kFields[field].dwDefault) : 0;
}
static float AsFloat(dword bits)
{
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}
float ModType::GetFieldDefaultAsFloat(uint field) const
{
    return field < m_kFields.size() ? AsFloat(m_kFields[field].dwDefault) : 0;
}
const char* ModType::GetFieldDefaultAsString(uint field) const
{
    return field < m_kFields.size() ? m_kStringBuffer.GetString(m_kFields[field].dwDefault) : "";
}
const ModEnum* ModType::GetFieldEnumType(uint field) const
{
    if (field >= m_kFields.size() || m_kFields[field].dwFieldType < TYPE_ENUM)
        return nullptr;
    const uint index = m_kFields[field].dwFieldType - TYPE_ENUM;
    return index < m_kEnums.size() ? &m_kEnums[index] : nullptr;
}

// 1000d410 - 1000d490
ModDataEntry::ModDataEntry(ModType& type, dword* fields) : m_kModType(type), m_aFields(fields) {}
bool ModDataEntry::GetFieldAsBool(uint field) const { return m_aFields[field] != 0; }
int ModDataEntry::GetFieldAsInt(uint field) const { return static_cast<int>(m_aFields[field]); }
float ModDataEntry::GetFieldAsFloat(uint field) const { return AsFloat(m_aFields[field]); }
const char* ModDataEntry::GetFieldAsString(uint field) const { return m_kModType.m_kStringBuffer.GetString(m_aFields[field]); }
bool ModDataEntry::IsFieldDefaultValue(uint field) const { return m_aFields[field] == m_kModType.m_kFields[field].dwDefault; }

CvWorldBuilderMapModData::CvWorldBuilderMapModData() : m_kMapModData(m_kStringBuffer), m_kPlotModData(m_kStringBuffer) {}

// 1000d5b0
ModDataEntry CvWorldBuilderMapModData::GetMapDataEntry() { return ModDataEntry(m_kMapModData, m_kData.begin()); }
// 1000d5d0
ModDataEntry CvWorldBuilderMapModData::GetPlotDataEntry(uint plot)
{
    const uint first = m_kMapModData.GetFieldCount() + plot * m_kPlotModData.GetFieldCount();
    return ModDataEntry(m_kPlotModData, m_kData.begin() + first);
}

// 1000d540
void CvWorldBuilderMapModData::ResetTypes()
{
    m_kMapModData.Clear();
    m_kPlotModData.Clear();
    m_kStringBuffer.Clear();
    m_kData.clear();
}

// 1000d600
size_t CvWorldBuilderMapModData::GetSerializedSize() const
{
    return m_kMapModData.GetSerializedSize() + m_kPlotModData.GetSerializedSize() + sizeof(dword) * (1 + m_kData.size())
        + m_kStringBuffer.GetSerializedSize();
}

// 1000d690
void CvWorldBuilderMapModData::Serialize(void* out) const
{
    byte* at = static_cast<byte*>(out);
    m_kMapModData.Serialize(at);
    at += m_kMapModData.GetSerializedSize();
    m_kPlotModData.Serialize(at);
    at += m_kPlotModData.GetSerializedSize();
    PutValue(at, m_kData.size());
    PutBytes(at, m_kData.begin(), m_kData.size() * sizeof(dword));
    m_kStringBuffer.Serialize(at);
}

// 1000d760
void CvWorldBuilderMapModData::Deserialize(const void* data)
{
    const byte* at = static_cast<const byte*>(data);
    m_kMapModData.Deserialize(at);
    at += m_kMapModData.GetSerializedSize();
    m_kPlotModData.Deserialize(at);
    at += m_kPlotModData.GetSerializedSize();
    const uint count = TakeValue<dword>(at);
    m_kData.resize(count);
    if (count > 0)
        memcpy(m_kData.begin(), at, count * sizeof(dword));
    at += count * sizeof(dword);
    m_kStringBuffer.Deserialize(at);
}
