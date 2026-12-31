// Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "CvGameDatabase.h"
#include "FFileSystem.h"
#include "engine_ref.h"
#include "game_core.h"
#include "hall_of_fame.h"
#include "save_header.h"
#include <algorithm>

static std::string Narrow(const std::wstring& text)
{
    std::vector<char> narrow(4 * text.length() + 1);
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, narrow.data(), static_cast<int>(narrow.size()), nullptr, nullptr);
    return narrow.data();
}

// 004aca30
static bool CreateTables(Database::Connection& database, const std::wstring& path)
{
    bool done = false;
    byte* script = nullptr;
    size_t size = 0;
    if (FFILESYSTEM.ReadAll(L"Assets/SQL/Civ5HallofFameDatabaseSchema.sql", &script, &size) == FILE_OK && script) {
        database.BeginTransaction();
        done = database.ExecuteMultiple(reinterpret_cast<const char*>(script), static_cast<int>(size));
        database.EndTransaction();
        delete[] script;
    }
    if (!done) {
        database.Close();
        DeleteFileW(path.c_str());
    }
    return done;
}

// 004acae0, 004ac960
static bool Open(Database::Connection& database, const std::wstring& path)
{
    std::string name = Narrow(path);
    std::replace(name.begin(), name.end(), '\\', '/'); // SQLite on the web knows no other
    if (!database.Open(name.c_str(), 0x8002)) { // read and write, no mutex
        return GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES
            && database.Open(name.c_str(), 0x8006) // and create
            && CreateTables(database, path);
    }
    int version;
    {
        Database::Results results;
        if (!database.Execute(results, "pragma user_version;", -1) || !results.Step())
            return false;
        version = results.GetInt(0);
    }
    return version != 0 || CreateTables(database, path);
}

static void BindText(Database::Results& insert, int column, const char* text)
{
    if (text)
        insert.Bind(column, text, -1, false);
    else
        insert.BindNULL(column);
}
static const char* TextOrNull(const CvString& text) { return text.empty() ? nullptr : text.c_str(); }

bool AddToHallOfFame(int score)
{
    ICvGameContext1* context = DllGetGameContext();
    SYSTEMTIME now;
    GetSystemTime(&now);
    FILETIME file;
    SystemTimeToFileTime(&now, &file);
    const __int64 endTime = static_cast<__int64>((static_cast<unsigned __int64>(file.dwHighDateTime) << 32) | file.dwLowDateTime);

    const Ref<ICvPreGame1> pregame = Own(context->GetPreGame());
    const Ref<ICvGame1> game = Own(context->GetGame());
    const PlayerTypes player = game->GetActivePlayer();
    const TeamTypes winner = game->GetWinner();
    const CvString civilizationName = pregame->civilizationDescription(player);
    const CvString leaderName = pregame->leaderName(player);
    const CvString mapScript = pregame->mapScriptName();
    const VictoryTypes victory = game->GetVictory();
    const char *primary = nullptr, *secondary = nullptr, *winnerType = nullptr;
    int turn = game->GetWinningTurn();
    if (winner != NO_TEAM) {
        const PlayerTypes leader = Own(context->GetTeam(winner))->GetLeaderID();
        const Ref<ICvPlayerColorInfo1> colors = Own(context->GetPlayerColorInfo(pregame->playerColor(leader)));
        primary = Own(context->GetColorInfo(colors->GetColorTypePrimary()))->GetType();
        secondary = Own(context->GetColorInfo(colors->GetColorTypeSecondary()))->GetType();
        winnerType = Own(context->GetCivilizationInfo(pregame->civilization(leader)))->GetType();
    } else {
        turn = game->GetGameTurn();
    }

    Database::Connection database;
    if (!Open(database, GetGameCoreOwner().m_sUserFolder + L"Replays\\HallOfFameDatabase.db"))
        return false;
    Database::Results insert;
    if (!database.Execute(insert, "INSERT INTO Victories(VictoryType, Score, WinningTurn, IsMultiplayer, PlayerTeamWon, "
            "PlayerCivilizationType, PlayerHandicapType, GameEndTime, PlayerCivilizationName, PlayerLeaderName, MapName, "
            "WorldSizeType, GameSpeedType, WinningTeamPrimaryColor, WinningTeamSecondaryColor, "
            "WinningTeamLeaderCivilizationType, StartEraType) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)", -1))
        return false;
    BindText(insert, 1, victory != NO_VICTORY ? Own(context->GetVictoryInfo(victory))->GetType() : nullptr);
    insert.Bind(2, score);
    insert.Bind(3, turn);
    insert.Bind(4, game->IsGameMultiPlayer() ? 1 : 0);
    insert.Bind(5, game->GetActiveTeam() == winner ? 1 : 0);
    BindText(insert, 6, Own(context->GetCivilizationInfo(pregame->civilization(player)))->GetType());
    BindText(insert, 7, Own(context->GetHandicapInfo(pregame->handicap(player)))->GetType());
    insert.Bind(8, endTime);
    BindText(insert, 9, TextOrNull(civilizationName));
    BindText(insert, 10, TextOrNull(leaderName));
    BindText(insert, 11, mapScript.c_str());
    BindText(insert, 12, Own(pregame->GetWorldInfo())->GetType());
    BindText(insert, 13, Own(context->GetGameSpeedInfo(pregame->gameSpeed()))->GetType());
    BindText(insert, 14, primary);
    BindText(insert, 15, secondary);
    BindText(insert, 16, winnerType);
    BindText(insert, 17, Own(context->GetEraInfo(pregame->era()))->GetType());
    if (!insert.Execute())
        return false;

    Database::Results last;
    if (!database.Execute(last, "select last_insert_rowid();", -1) || !last.Step())
        return true;
    const int row = last.GetInt(0);
    SaveHeader header;
    FillSaveHeader(header);
    Database::Results package, mod;
    if (!header.packages.empty()
        && database.Execute(package, "INSERT INTO VictoryDLC(VictoryRow, PackageGUID, PackageName, PackageVersion) VALUES (?,?,?,?);", -1)) {
        for (const SavedPackage& saved : header.packages) {
            package.Bind(1, row);
            package.Bind(2, GuidText(saved.id, true).c_str(), true);
            package.Bind(3, saved.name.c_str(), true);
            package.Bind(4, saved.version);
            package.Execute();
            package.Reset();
        }
    }
    if (!header.mods.empty()
        && database.Execute(mod, "INSERT INTO VictoryMods(VictoryRow, ModId, ModName, ModVersion) VALUES (?,?,?,?);", -1)) {
        for (const SavedMod& saved : header.mods) {
            mod.Bind(1, row);
            mod.Bind(2, saved.id.c_str(), true);
            mod.Bind(3, saved.name.c_str(), true);
            mod.Bind(4, saved.version);
            mod.Execute();
            mod.Reset();
        }
    }
    return true;
}
