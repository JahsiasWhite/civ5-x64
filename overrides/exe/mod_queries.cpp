// What mods need and don't go with (f_0040aa50, f_0040b980, f_0040c4e0; 0040abc0, 0040b1b0, 0040b9e0 and 0040be80 were
// read from the original).
#include "Engine/Mods.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>

namespace Engine {

bool ModId::operator==(const ModId& other) const
{
    return version == other.version && _stricmp(id.c_str(), other.id.c_str()) == 0;
}

static bool Same(const std::string& first, const std::string& second) { return _stricmp(first.c_str(), second.c_str()) == 0; }

static std::string TextOf(Database::Results& results, int column)
{
    const char* const text = results.GetText(column);
    return text ? text : "";
}

static void Ask(Database::Results& query, const ModId& mod)
{
    query.Bind(1, mod.id.c_str(), -1, false);
    query.Bind(2, mod.version);
}

// A row that names a mod or a package and its versions
struct Relation {
    std::string id;
    int first, last;
    bool Fits(const ModId& mod) const { return mod.version >= first && mod.version <= last && Same(id, mod.id); }
};

static std::vector<Relation> GetRelations(Database::Results& query, const ModId& mod)
{
    std::vector<Relation> relations;
    Ask(query, mod);
    while (query.Step())
        relations.push_back({TextOf(query, 0), query.GetInt(1), query.GetInt(2)});
    query.Reset();
    return relations;
}

// The game's version, as in Civ5CoreDatabase.db
struct GameVersion {
    unsigned short parts[4];
    bool operator<(const GameVersion& other) const
    {
        return std::lexicographical_compare(parts, parts + 4, other.parts, other.parts + 4);
    }
};
static const GameVersion s_gameVersion = {{1, 0, 3, 279}};

static GameVersion ParseVersion(const std::string& text)
{
    GameVersion version = {};
    size_t start = 0;
    for (unsigned short& part : version.parts) {
        part = (unsigned short)std::atoi(text.c_str() + start);
        const size_t point = text.find('.', start);
        if (point == std::string::npos)
            break;
        start = point + 1;
    }
    return version;
}

// Whether the game is one of the versions of each row, and of any.
static void CompareVersions(Database::Results& query, const ModId& mod, bool& all, bool& any)
{
    all = true;
    any = false;
    Ask(query, mod);
    while (query.Step()) {
        const bool fits = !(s_gameVersion < ParseVersion(TextOf(query, 0))) && !(ParseVersion(TextOf(query, 1)) < s_gameVersion);
        all &= fits;
        any |= fits;
    }
    query.Reset();
}

ModQueries::ModQueries(const Database::Connection& mods, const ModList& installed, const ModList& usual)
    : m_mods(mods), m_installed(installed), m_usual(usual), m_gameBlocks(nullptr), m_packageBlocks(nullptr), m_modBlocks(nullptr),
      m_gameNeeds(nullptr), m_packageNeeds(nullptr), m_modNeeds(nullptr), m_exclusive(nullptr), m_references(nullptr), m_scenario(nullptr)
{
    mods.Execute(m_gameBlocks, "SELECT MinVersion, MaxVersion from GameVersionRelationships where Type = -1 and ModID = ? and Version = ?", -1);
    mods.Execute(m_packageBlocks, "SELECT PackageId, MinVersion, MaxVersion from DlcRelationships where Type = -1 and ModID = ? and Version = ?", -1);
    mods.Execute(m_modBlocks, "SELECT RelModId, MinVersion, MaxVersion from ModRelationships where Type = -1 and ModID = ? and Version = ?", -1);
    mods.Execute(m_gameNeeds, "SELECT MinVersion, MaxVersion from GameVersionRelationships where Type = 2 and ModID = ? and Version = ?", -1);
    mods.Execute(m_packageNeeds, "SELECT PackageId, MinVersion, MaxVersion from DlcRelationships where Type = 2 and ModID = ? and Version = ?", -1);
    mods.Execute(m_modNeeds, "SELECT RelModId, MinVersion, MaxVersion from ModRelationships where Type = 2 and ModID = ? and Version = ?", -1);
    mods.Execute(m_exclusive, "SELECT Value FROM ModProperties where ModID = ? and Version = ? and Name = 'Exclusivity' LIMIT 1", -1);
    mods.Execute(m_references, "SELECT RelModId, MinVersion, MaxVersion from ModRelationships where Type = 1 and ModID = ? and Version = ?", -1);
    mods.Execute(m_scenario, "SELECT 1 FROM ModProperties where ModID = ? and Version = ? and Name = 'FiraxisScenario' and Value = '1' LIMIT 1", -1);
}

int ModQueries::Check(const ModList& mods)
{
    for (size_t i = 0; i < mods.size(); ++i) {
        for (size_t j = i + 1; j < mods.size(); ++j) {
            if (Same(mods[i].id, mods[j].id))
                return 2;
        }
    }
    int error = 0;
    if (HasEverything(mods, error) && !IsBlocked(mods, error))
        IsExclusive(mods, error);
    return error;
}

bool ModQueries::HasEverything(const ModList& mods, int& error)
{
    for (const ModId& mod : mods) {
        bool all, any;
        CompareVersions(m_gameNeeds, mod, all, any);
        if (!all) {
            error = 5;
            return false;
        }
    }
    const auto find = [&](Database::Results& query, const ModList& list) {
        for (const ModId& mod : mods) {
            for (const Relation& needed : GetRelations(query, mod)) {
                if (std::none_of(list.begin(), list.end(), [&](const ModId& other) { return needed.Fits(other); }))
                    return false;
            }
        }
        return true;
    };
    if (find(m_packageNeeds, m_installed) && find(m_modNeeds, mods))
        return true;
    error = 3;
    return false;
}

bool ModQueries::IsBlocked(const ModList& mods, int& error)
{
    for (const ModId& mod : mods) {
        bool all, any;
        CompareVersions(m_gameBlocks, mod, all, any);
        if (any) {
            error = 5;
            return true;
        }
    }
    error = 1;
    for (const ModId& mod : mods) {
        for (const Relation& blocked : GetRelations(m_modBlocks, mod)) {
            if (std::any_of(mods.begin(), mods.end(), [&](const ModId& other) { return blocked.Fits(other); }))
                return true;
        }
    }
    // A blocked package only matters if one of the mods needs it, in any version.
    for (const ModId& mod : mods) {
        for (const Relation& blocked : GetRelations(m_packageBlocks, mod)) {
            for (const ModId& other : mods) {
                for (const Relation& needed : GetRelations(m_packageNeeds, other)) {
                    if (Same(blocked.id, needed.id))
                        return true;
                }
            }
        }
    }
    error = 0;
    return false;
}

static void Remove(ModList& mods, const ModId& mod) { mods.erase(std::remove(mods.begin(), mods.end(), mod), mods.end()); }

// Two of the game's scenarios never go together.
bool ModQueries::IsExclusive(const ModList& mods, int& error)
{
    int scenarios = 0;
    for (const ModId& mod : mods) {
        Ask(m_scenario, mod);
        scenarios += m_scenario.Step();
        m_scenario.Reset();
    }
    if (scenarios > 1) {
        error = 4;
        return true;
    }
    for (const ModId& mod : mods) {
        Ask(m_exclusive, mod);
        const int exclusive = m_exclusive.Step() ? m_exclusive.GetInt(0) : 0;
        m_exclusive.Reset();
        if (exclusive <= 0)
            continue;
        ModList others = mods;
        Remove(others, mod);
        for (const ModId& reference : GetReferences(mod, mods))
            Remove(others, reference);
        // With 1, mods that refer to this one are fine.
        while (exclusive == 1 && !others.empty()) {
            const ModList references = GetReferences(others.front(), mods);
            if (std::find(references.begin(), references.end(), mod) == references.end())
                break;
            others.erase(others.begin());
        }
        if (!others.empty()) {
            error = 4;
            return true;
        }
    }
    return false;
}

// Mods that need each other in a circle never end, as in the original.
ModList ModQueries::Follow(const ModId& mod, const ModList& mods, bool references)
{
    ModList direct;
    const auto add = [&](Database::Results& query) {
        for (const Relation& relation : GetRelations(query, mod))
            std::copy_if(mods.begin(), mods.end(), std::back_inserter(direct), [&](const ModId& other) { return relation.Fits(other); });
    };
    add(m_modNeeds);
    if (references)
        add(m_references);
    ModList found = direct;
    for (const ModId& next : direct) {
        const ModList more = Follow(next, mods, references);
        found.insert(found.end(), more.begin(), more.end());
    }
    // Only neighbours: the same mod can be there again further on.
    found.erase(std::unique(found.begin(), found.end()), found.end());
    return found;
}

// 0040abc0. Counts down what each mod refers to, but by the mods that refer to it, so this isn't always the order of need.
ModList ModQueries::GetOrder(const ModList& mods)
{
    ModList order;
    std::vector<ModList> references;
    std::vector<int> counts;
    for (const ModId& mod : mods) {
        references.push_back(GetReferences(mod, mods));
        counts.push_back((int)references.back().size());
    }
    for (size_t i = 0; i < mods.size(); ++i) {
        if (counts[i] == 0)
            order.push_back(mods[i]);
    }
    for (const ModList& list : references) {
        for (const ModId& mod : list) {
            if (--counts[std::find(mods.begin(), mods.end(), mod) - mods.begin()] == 0)
                order.push_back(mod);
        }
    }
    ModList rest;
    std::copy_if(mods.begin(), mods.end(), std::back_inserter(rest),
        [&](const ModId& mod) { return std::find(order.begin(), order.end(), mod) == order.end(); });
    order.insert(order.end(), rest.begin(), rest.end());
    return order;
}

// 0040b1b0: the usual ones, or if a mod blocks "*", only those the mods refer to; less the blocked, and with the needed.
ModList ModQueries::GetPackages(const ModList& mods)
{
    ModList packages;
    const auto find = [&](const std::string& id) {
        return std::find_if(packages.begin(), packages.end(), [&](const ModId& package) { return Same(package.id, id); });
    };
    const auto add = [&](const std::string& id) {
        if (find(id) != packages.end())
            return;
        std::copy_if(m_installed.begin(), m_installed.end(), std::back_inserter(packages), [&](const ModId& package) { return Same(package.id, id); });
    };
    bool onlyNamed = false;
    for (const ModId& mod : mods) {
        for (const Relation& blocked : GetRelations(m_packageBlocks, mod))
            onlyNamed |= blocked.id == "*";
    }
    if (!onlyNamed) {
        packages = m_usual;
    } else {
        Database::Results named(nullptr);
        if (m_mods.Execute(named, "SELECT PackageId from DlcRelationships where type = 1 and ModID = ? and Version = ?", -1)) {
            for (const ModId& mod : mods) {
                Ask(named, mod);
                while (named.Step())
                    add(TextOf(named, 0));
                named.Reset();
            }
        }
    }
    for (const ModId& mod : mods) {
        for (const Relation& blocked : GetRelations(m_packageBlocks, mod)) {
            const auto package = find(blocked.id);
            if (package != packages.end())
                packages.erase(package);
        }
    }
    for (const ModId& mod : mods) {
        for (const Relation& needed : GetRelations(m_packageNeeds, mod))
            add(needed.id);
    }
    return packages;
}

}
