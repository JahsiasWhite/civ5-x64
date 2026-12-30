// Loads every map in the player's own copy of the game, saves it and compares the files.
#include "CvGameCoreDLLPCH.h"
#define CV_WORLD_BUILDER_MAP_IN_GAME
#include "CvWorldBuilderMap.h"
#include "CvWorldBuilderMapTypeDesc.h"
#include "FIFile.h"
#include <cstdio>
#include <map>
#include <memory>

typedef CvWorldBuilderMap Map;
typedef CvWorldBuilderMapTypeDesc Types;

static std::string g_file;
static int g_failures = 0;
static bool Check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAILED: %s: %s\n", g_file.c_str(), what);
        ++g_failures;
    }
    return ok;
}

static std::wstring Wide(const std::string& text)
{
    std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], static_cast<int>(wide.size()));
    wide.pop_back();
    return wide;
}

static std::string Contents(const std::wstring& name)
{
    FIFile* file = FIFileSystem::GetInstance().Create(name.c_str(), FIFile::modeRead, 0, 0);
    std::string bytes(file->GetLength(), '\0');
    if (!bytes.empty())
        bytes.resize(file->Read(&bytes[0], static_cast<uint>(bytes.size())));
    delete file;
    return bytes;
}

static void FindMaps(const std::string& folder, std::vector<std::string>& maps)
{
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA((folder + "\\*").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE)
        return;
    do {
        const std::string name = found.cFileName;
        const std::string ending = ".Civ5Map";
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (name != "." && name != "..")
                FindMaps(folder + "\\" + name, maps);
        } else if (name.size() > ending.size() && _stricmp(name.c_str() + name.size() - ending.size(), ending.c_str()) == 0) {
            maps.push_back(folder + "\\" + name);
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

static dword Number(const std::string& bytes, size_t at)
{
    dword value = 0;
    if (at + sizeof(value) <= bytes.size())
        memcpy(&value, bytes.data() + at, sizeof(value));
    return value;
}

// The types the file itself uses, read without the code under test.
struct FileTypes {
    std::vector<std::string> lists[10]; // in the order of a TypeDesc
    Types types;

    explicit FileTypes(const std::string& bytes)
    {
        const uint version = bytes[0] & 0x7f;
        const uint plots = Number(bytes, 1) * Number(bytes, 5);
        const uint sizes = version == 6 ? 7 : 8;
        size_t at = 10 + sizes * 4;
        for (uint i = 0; i < sizes - 1; ++i) {
            const dword size = Number(bytes, 14 + i * 4);
            if (i < 4)
                Split(bytes, at, size, lists[i]);
            at += size;
        }
        if (version >= 11)
            at += 4 + 64;
        at += plots * 8 + 0x54;
        const int older[] = {4, 5, 7, 8, 6}, newer[] = {4, 5, 7, 8, 6, 9};
        const uint count = version < 8 ? 5 : 6;
        size_t list = at + (version < 8 ? 9 : 11) * 4;
        for (uint i = 0; i < count; ++i) {
            const dword size = Number(bytes, at + i * 4);
            Split(bytes, list, size, lists[(version < 8 ? older : newer)[i]]);
            list += size;
        }
        for (uint i = 0; i < 10; ++i)
            for (const std::string& name : lists[i])
                List(types, i).Add(name.c_str());
    }

    static void Split(const std::string& bytes, size_t at, size_t size, std::vector<std::string>& out)
    {
        for (const size_t end = at + size; at < end; at += out.back().size() + 1)
            out.push_back(bytes.c_str() + at);
    }
    static Types::TypeMap& List(Types& types, uint i)
    {
        Types::TypeMap* const all[] = {&types.m_kTerrainTypes, &types.m_kFeatures, &types.m_kNaturalWonders, &types.m_kResources,
                                       &types.m_kImprovements, &types.m_kUnits, &types.m_kBuildingTypes, &types.m_kTechs,
                                       &types.m_kPolicies, &types.m_kUnitPromotions};
        return *all[i];
    }
};

static std::string Name(const std::vector<std::string>& names, uint type) { return type < names.size() ? names[type] : ""; }

// Loads the map with the types in another order, and checks that everything keeps its name.
static void CheckOtherOrder(const std::wstring& path, Map& map, const FileTypes& file)
{
    std::vector<std::string> names[10];
    Types types;
    for (uint i = 0; i < 10; ++i) {
        names[i].assign(file.lists[i].rbegin(), file.lists[i].rend());
        for (const std::string& name : names[i])
            FileTypes::List(types, i).Add(name.c_str());
    }
    std::unique_ptr<Map> other(new Map);
    if (!Check(other->Load(path.c_str(), types, true), "loads with other types"))
        return;
    bool terrain = true, improvements = true, units = true, buildings = true, techs = true;
    for (uint i = 0; i < map.GetPlotCount(); ++i) {
        const Map::PlotMapData &a = map.GetPlotData(i), &b = other->GetPlotData(i);
        terrain &= Name(file.lists[0], a.GetTerrainType()) == Name(names[0], b.GetTerrainType())
            && Name(file.lists[1], a.GetFeatureType()) == Name(names[1], b.GetFeatureType())
            && Name(file.lists[2], a.GetNaturalWonderType()) == Name(names[2], b.GetNaturalWonderType())
            && Name(file.lists[3], a.GetResourceType()) == Name(names[3], b.GetResourceType());
        const Map::PlotScenarioData &c = map.GetPlotScenarioData(i), &d = other->GetPlotScenarioData(i);
        improvements &= Name(file.lists[4], c.m_byImprovement) == Name(names[4], d.m_byImprovement);
        const Map::Unit *u = map.m_kUnits[c.m_hUnitStack], *v = other->m_kUnits[d.m_hUnitStack];
        for (; u && v; u = map.m_kUnits[u->m_hStackedUnit], v = other->m_kUnits[v->m_hStackedUnit]) {
            units &= Name(file.lists[5], u->m_byUnitType) == Name(names[5], v->m_byUnitType);
            for (uint bit = 0; bit < names[9].size(); ++bit)
                units &= u->m_kPromotions[bit] == v->m_kPromotions[names[9].size() - 1 - bit];
        }
        units &= !u && !v;
        const Map::City *e = map.m_kCities[c.m_hCity], *f = other->m_kCities[d.m_hCity];
        buildings &= !e == !f;
        for (uint bit = 0; e && f && bit < names[6].size(); ++bit)
            buildings &= e->m_kBuildings[bit] == f->m_kBuildings[names[6].size() - 1 - bit];
    }
    for (byte i = 0; i < map.GetTeamCount(); ++i)
        for (uint bit = 0; bit < names[7].size(); ++bit)
            techs &= map.GetTeam(i).m_kTechs[bit] == other->GetTeam(i).m_kTechs[names[7].size() - 1 - bit];
    Check(terrain, "terrain keeps its name");
    Check(improvements, "improvements keep their names");
    Check(units, "units and promotions keep their names");
    Check(buildings, "buildings keep their names");
    Check(techs, "techs keep their names");
}

static void CheckMap(const std::string& path, const std::wstring& saved)
{
    const std::wstring name = Wide(path);
    const std::string bytes = Contents(name);
    if (!Check(bytes.size() > 10, "can be read"))
        return;
    const uint version = bytes[0] & 0x7f;
    const FileTypes file(bytes);
    std::unique_ptr<Map> map(new Map);
    if (!Check(map->Load(name.c_str(), file.types, true), "loads"))
        return;
    Check(map->GetWidth() == Number(bytes, 1) && map->GetHeight() == Number(bytes, 5), "has the size in the file");

    uint playable = 0;
    bool civs = true;
    for (byte i = 0; i < map->GetPlayerCount(); ++i) {
        playable += map->GetPlayer(i).m_bPlayable;
        civs &= !*map->GetPlayer(i).m_szCivType || strncmp(map->GetPlayer(i).m_szCivType, "CIVILIZATION_", 13) == 0;
    }
    for (byte i = 0; i < map->GetCityStateCount(); ++i)
        // Not MINOR_CIV_: one scenario has a MINOR_TYRE.
        civs &= !*map->GetCityState(i).m_szCivType || strncmp(map->GetCityState(i).m_szCivType, "MINOR_", 6) == 0;
    Check(civs, "has players with a civilization");
    Check(Map::PreviewPlayableCivCount(name.c_str()) == static_cast<byte>(bytes[9]), "previews the count in the file");
    Check(playable == static_cast<byte>(bytes[9]), "has the players the file counts");

    if (!Check(map->Save(saved.c_str(), file.types, true), "saves"))
        return;
    const std::string first = Contents(saved);
    if (version == Map::FileVersion) {
        size_t at = 0;
        while (at < first.size() && at < bytes.size() && first[at] == bytes[at])
            ++at;
        if (!Check(first == bytes, "is the same after saving"))
            std::printf("  sizes %u and %u, first difference at %u\n", (uint)bytes.size(), (uint)first.size(), (uint)at);
    } else {
        std::unique_ptr<Map> again(new Map);
        Check(again->Load(saved.c_str(), file.types, true) && again->Save(saved.c_str(), file.types, true)
                  && Contents(saved) == first, "is the same after saving twice");
    }
    CheckOtherOrder(name, *map, file);

    if (map->GetPlayerCount() > 1) {
        const std::string leader = map->GetPlayer(0).m_szCivType;
        map->SwapPlayers(0, 1);
        Check(leader == map->GetPlayer(1).m_szCivType, "swaps players");
        map->SwapPlayers(0, 1);
        Check(map->Save(saved.c_str(), file.types, true) && Contents(saved) == first, "is the same after swapping players twice");
    }
    map->ClearScenarioData(false);
    Check(map->GetPlayerCount() == 0 && map->m_kUnits.GetSerializedSize() == 0, "clears the scenario");
}

// No map in the game has mod data, so this makes a block of it.
static void CheckModData()
{
    g_file = "mod data";
    const char strings[] = "Name\0Kind\0Red\0Blue";
    const dword block[] = {
        2, 1, // the map has two fields and a list of choices
        ModType::TYPE_FLOAT, 0, 0x3f800000, ModType::TYPE_ENUM, 5, 1, 2, 10, 14,
        1, 0, // each plot has one field
        ModType::TYPE_BOOL, 0, 0,
        4, 0x40000000, 1, 0, 1, // the values: two for the map, then one for each of two plots
        sizeof(strings),
    };
    std::string bytes(reinterpret_cast<const char*>(block), sizeof(block));
    bytes.append(strings, sizeof(strings));
    CvWorldBuilderMapModData data;
    data.Deserialize(bytes.data());
    Check(data.m_kMapModData.GetFieldCount() == 2 && data.m_kPlotModData.GetFieldCount() == 1, "has its fields");
    Check(strcmp(data.m_kMapModData.GetFieldName(1), "Kind") == 0, "has names");
    Check(data.m_kMapModData.GetFieldType(1) == ModType::TYPE_ENUM, "has types");
    Check(data.GetMapDataEntry().GetFieldAsFloat(0) == 2 && data.m_kMapModData.GetFieldDefaultAsFloat(0) == 1, "has values");
    Check(data.GetMapDataEntry().IsFieldDefaultValue(1) && !data.GetMapDataEntry().IsFieldDefaultValue(0), "knows defaults");
    const ModEnum* kind = data.m_kMapModData.GetFieldEnumType(1);
    Check(kind && kind->GetMember(1) && strcmp(kind->GetMember(1), "Blue") == 0 && !kind->GetMember(2), "has choices");
    Check(!data.GetPlotDataEntry(0).GetFieldAsBool(0) && data.GetPlotDataEntry(1).GetFieldAsBool(0), "has plot values");
    std::string out(data.GetSerializedSize(), '\0');
    data.Serialize(&out[0]);
    Check(out == bytes, "is the same after saving");
}

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::printf("map_files <file to save to> <folder>...\n");
        return 1;
    }
    LOGFILEMGR.DisableLogging(); // as config.ini's default does
    CheckModData();
    std::vector<std::string> maps;
    for (int i = 2; i < argc; ++i)
        FindMaps(argv[i], maps);
    std::map<uint, int> versions;
    for (const std::string& path : maps) {
        g_file = path.substr(path.find_last_of("\\/") + 1);
        CheckMap(path, Wide(argv[1]));
        const std::string bytes = Contents(Wide(path));
        ++versions[bytes.empty() ? 0 : bytes[0] & 0x7f];
    }
    g_file = "saved map";
    Check(FIFileSystem::GetInstance().Delete(Wide(argv[1]).c_str()) == FILE_OK, "is deleted");
    for (const auto& version : versions)
        std::printf("version %u: %d maps\n", version.first, version.second);
    Check(!maps.empty(), "maps are found");
    std::printf("%d maps, %d failures\n", (int)maps.size(), g_failures);
    return g_failures ? 1 : 0;
}
