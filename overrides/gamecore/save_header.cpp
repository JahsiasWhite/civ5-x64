// Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "CvGameDatabase.h"
#include "engine_ref.h"
#include "game_core.h"
#include "save_header.h"
#include "../include/Engine/Packages.h"
#include <algorithm>

static const char g_magic[] = "CIV5";
static const GUID g_oldDLL = { 0x478f7a6e, 0x9126, 0x4a1c, { 0x8e, 0xcd, 0x7b, 0x97, 0x1e, 0x99, 0xa2, 0xb1 } }; // 009a6df4
static const GUID g_other = { 0x0d41152c, 0x948e, 0x498f, { 0x8c, 0xdf, 0x69, 0x9d, 0x04, 0xc9, 0x8a, 0x95 } };  // 009a6e0c
static const GUID g_babylon = { 0x7459ba32, 0x5764, 0x44ae, { 0x8e, 0x95, 0x01, 0xad, 0x0e, 0x0e, 0xfd, 0x48 } }; // 009a709c
static_assert(sizeof(GUID) == 16, "as in the file");

static std::string FindType(Database::Results& results, const char* command, int id)
{
    const Database::Connection* database = GetGameCoreOwner().m_pGameDatabase;
    std::string type;
    if (database->Execute(results, command) && results.Bind(1, id) && results.Step()) {
        if (const char* text = results.GetText(0))
            type = text;
    }
    return type;
}

static GUID ParseGuid(const std::string& text)
{
    GUID id;
    id.Data1 = strtoul(text.substr(0, 8).c_str(), nullptr, 16);
    id.Data2 = static_cast<unsigned short>(strtoul(text.substr(8, 4).c_str(), nullptr, 16));
    id.Data3 = static_cast<unsigned short>(strtoul(text.substr(12, 4).c_str(), nullptr, 16));
    for (int i = 0; i < 8; ++i)
        id.Data4[i] = static_cast<unsigned char>(strtoul(text.substr(16 + 2 * i, 2).c_str(), nullptr, 16));
    return id;
}

static void AddPackage(std::vector<SavedPackage>& packages, const std::string& id)
{
    for (const Engine::Package& package : Engine::GetPackages()) {
        if (_stricmp(package.id.c_str(), id.c_str()) == 0) {
            packages.push_back({ ParseGuid(package.id), package.name, package.version });
            return;
        }
    }
}

// The active packages, and the mods that saves depend on
static void AddActive(SaveHeader& header)
{
    for (const std::string& id : Engine::GetActivePackages())
        AddPackage(header.packages, id);

    if (const Database::Connection* database = GetGameCoreOwner().m_pModsDatabase) {
        Database::Results mods, names;
        if (database->Execute(mods, "select Mods.ModID, Mods.Version from mods inner join ModProperties on "
                "Mods.ModID = ModProperties.ModID and Mods.Version = ModProperties.Version where Mods.Activated = 1 and "
                "ModProperties.Name = \"AffectsSavedGames\" and ModProperties.Value = \"1\"")
            && database->Execute(names, "SELECT Value from ModProperties where Name = 'Name' and ModID = ? and Version = ? LIMIT 1")) {
            while (mods.Step()) {
                SavedMod mod = { mods.GetText(0), "", mods.GetInt(1) };
                names.Bind(1, mod.id.c_str());
                names.Bind(2, mod.version);
                if (names.Step())
                    mod.name = names.GetText(0);
                names.Reset();
                header.mods.push_back(mod);
            }
        }
    }
}

void FillSaveHeader(SaveHeader& header)
{
    ICvGameContext1* context = DllGetGameContext();
    const GameCoreOwner& owner = GetGameCoreOwner();
    const Ref<ICvPreGame1> pregame = Own(context->GetPreGame());
    const Ref<ICvGame1> game = Own(context->GetGame());
    const PlayerTypes player = static_cast<PlayerTypes>(0);

    header = SaveHeader();
    header.fileVersion = 8;
    header.appVersion = owner.m_sVersion;
    header.appBuild = owner.m_sBuild;
    header.turn = game->GetGameTurn();
    header.gameType = pregame->gameType();
    {
        const auto find = [](const char* command, int id) {
            Database::Results results;
            return FindType(results, command, id);
        };
        header.civilization = find("SELECT Type from Civilizations where ID = ? LIMIT 1", pregame->civilization(player));
        header.playerColor = find("SELECT Type from PlayerColors where ID = ? LIMIT 1", pregame->playerColor(player));
        header.handicap = find("SELECT Type from HandicapInfos where ID = ? LIMIT 1", pregame->handicap(player));
        const char* const eras = "SELECT Type from Eras where ID = ? LIMIT 1";
        header.startEra = find(eras, pregame->era());
        const TeamTypes team = game->GetActiveTeam();
        if (team != NO_TEAM)
            header.currentEra = find(eras, Own(context->GetTeam(team))->GetCurrentEra());
        header.gameSpeed = find("SELECT Type from GameSpeeds where ID = ? LIMIT 1", pregame->gameSpeed());
        header.worldSize = find("SELECT Type from Worlds where ID = ? LIMIT 1", pregame->worldSize());
    }
    header.mapScript = pregame->mapScriptName();
    AddActive(header);

    header.civilizationName = pregame->civilizationDescription(player);
    header.leaderName = pregame->leaderName(player);
    header.dll = context->GetDLLGUID();
    header.dllVersion = context->GetDLLVersion();
    header.other = g_other;
}

static void Write(FDataStream& stream, const GUID& id) { stream.WriteIt(sizeof(id), &id); }
static void Read(FDataStream& stream, GUID& id) { stream.ReadIt(sizeof(id), &id); }

static void WriteStart(FDataStream& stream, const SaveHeader& header, int version, char type)
{
    for (int i = 0; i < 4; ++i)
        stream << g_magic[i];
    stream << version << header.appVersion << header.appBuild << header.turn << type;
    stream << header.civilization << header.handicap << header.startEra << header.currentEra << header.gameSpeed
        << header.worldSize << header.mapScript;
    stream << static_cast<unsigned int>(header.packages.size());
    for (const SavedPackage& package : header.packages) {
        Write(stream, package.id);
        stream << package.version << package.name;
    }
    stream << static_cast<unsigned int>(header.mods.size());
    for (const SavedMod& mod : header.mods)
        stream << mod.id << mod.version << mod.name;
    stream << header.civilizationName << header.leaderName << header.playerColor;
}

// 007978b0
void WriteSaveHeader(FDataStream& stream, const SaveHeader& header)
{
    WriteStart(stream, header, header.fileVersion, static_cast<char>(header.gameType));
    Write(stream, header.dll);
    stream << header.dllVersion;
    Write(stream, header.other);
    stream << header.last;
}

// 007965e0 and 00795e10
void WriteReplayHeader(FDataStream& stream)
{
    SaveHeader header;
    FillSaveHeader(header);
    const Ref<ICvPreGame1> pregame = Own(DllGetGameContext()->GetPreGame());
    header.turn = pregame->gameTurn();
    WriteStart(stream, header, 1, !pregame->isNetworkMultiplayerGame());
}

static bool ReadMagic(FDataStream& stream)
{
    for (int i = 0; i < 4; ++i) {
        char letter = 0;
        stream >> letter;
        if (letter != g_magic[i])
            return false;
    }
    return true;
}
static void ReadPackages(FDataStream& stream, std::vector<SavedPackage>& packages)
{
    unsigned int count = 0;
    stream >> count;
    for (unsigned int i = 0; i < count; ++i) {
        SavedPackage package;
        Read(stream, package.id);
        stream >> package.version >> package.name;
        packages.push_back(package);
    }
}
static void ReadMods(FDataStream& stream, std::vector<SavedMod>& mods)
{
    unsigned int count = 0;
    stream >> count;
    for (unsigned int i = 0; i < count; ++i) {
        SavedMod mod;
        stream >> mod.id >> mod.version >> mod.name;
        mods.push_back(mod);
    }
}

// f_00796f20
bool ReadReplayHeader(FDataStream& stream, SaveHeader& header)
{
    header = SaveHeader();
    if (!ReadMagic(stream))
        return false;
    char single = 0;
    stream >> header.fileVersion >> header.appVersion >> header.appBuild >> header.turn >> single;
    header.gameType = single == 0;
    stream >> header.civilization >> header.handicap >> header.startEra >> header.currentEra >> header.gameSpeed >> header.worldSize
        >> header.mapScript;
    ReadPackages(stream, header.packages);
    ReadMods(stream, header.mods);
    stream >> header.civilizationName >> header.leaderName >> header.playerColor;
    return true;
}

bool HasActivePackages(const SaveHeader& header)
{
    // 007b58f0 adds packages to those of saves from older versions (007b10f0).
    const int version = atoi(header.appVersion.c_str());
    if (version > 0 && version <= 0x401df)
        return false;
    SaveHeader active = SaveHeader();
    AddActive(active);
    if (header.packages.size() != active.packages.size() || header.mods.size() != active.mods.size())
        return false;
    for (const SavedPackage& package : header.packages) {
        if (std::none_of(active.packages.begin(), active.packages.end(), [&](const SavedPackage& other) { return other.id == package.id; }))
            return false;
    }
    for (const SavedMod& mod : header.mods) {
        if (std::none_of(active.mods.begin(), active.mods.end(),
                [&](const SavedMod& other) { return other.id == mod.id && other.version == mod.version; }))
            return false;
    }
    return true;
}

// 007992e0
bool ReadSaveHeader(FDataStream& stream, SaveHeader& header)
{
    header = SaveHeader();
    if (!ReadMagic(stream))
        return false;
    stream >> header.fileVersion;
    if (header.fileVersion >= 6)
        stream >> header.appVersion >> header.appBuild;
    stream >> header.turn;
    char type = 0;
    stream >> type;
    header.gameType = header.fileVersion >= 7 ? type : type == 0;
    stream >> header.civilization >> header.handicap >> header.startEra;
    if (header.fileVersion >= 3)
        stream >> header.currentEra;
    stream >> header.gameSpeed >> header.worldSize >> header.mapScript;
    if (header.fileVersion >= 4) {
        ReadPackages(stream, header.packages);
        if (header.fileVersion == 4)
            AddPackage(header.packages, GuidText(g_babylon, false));
    }
    ReadMods(stream, header.mods);
    if (header.fileVersion >= 2)
        stream >> header.civilizationName >> header.leaderName >> header.playerColor;
    if (header.fileVersion < 8) {
        header.dll = g_oldDLL;
        header.dllVersion = "1.0.0";
        header.other = g_other;
        header.last = 0;
        return true;
    }
    Read(stream, header.dll);
    stream >> header.dllVersion;
    Read(stream, header.other);
    stream >> header.last;
    return true;
}
