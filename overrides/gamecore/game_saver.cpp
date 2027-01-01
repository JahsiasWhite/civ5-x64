// Saving and loading games, read from the original. Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "CvEnumSerialization.h"
#include "CvGameDatabase.h"
#include "CvLocalization.h"
#include "FFileSystem.h"
#include "FMemoryStream.h"
#include "FFileStream.h"
#include "ICvDLLDatabaseUtility.h"
#include "ICvDLLUserInterface.h"
#include "engine_ref.h"
#include "game_core.h"
#include "game_saver.h"
#include "game_starter.h"
#include "game_view.h"
#include "not_ported.h"
#include "save_header.h"
#include "save_stream.h"
#include "turn_state.h"
#include "../include/Engine/LuaHost.h"
#include "../include/Engine/Packages.h"
#include <memory>

namespace Saves {
static Ref<ICvPreGame1> PreGame() { return Own(DllGetGameContext()->GetPreGame()); }
static Ref<ICvGame1> Game() { return Own(DllGetGameContext()->GetGame()); }
static const wchar_t g_extension[] = L".Civ5Save";

static std::wstring Wide(const char* text)
{
    std::vector<wchar_t> wide(strlen(text) + 1); // UTF-8 never gets longer
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wide.data(), static_cast<int>(wide.size()));
    return wide.data();
}
static std::string Narrow(const std::wstring& text)
{
    std::vector<char> narrow(4 * text.length() + 1);
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, narrow.data(), static_cast<int>(narrow.size()), nullptr, nullptr);
    return narrow.data();
}

// 00408ff0: whether an active mod has the property
static bool ModsHave(const char* property)
{
    const Database::Connection* mods = GetGameCoreOwner().m_pModsDatabase;
    Database::Results results;
    return mods && mods->Execute(results, "select 1 from mods inner join ModProperties on Mods.ModID = ModProperties.ModID and "
            "Mods.Version = ModProperties.Version where Mods.Activated = 1 and ModProperties.Name = ? and ModProperties.Value = ? LIMIT 1")
        && results.Bind(1, property) && results.Bind(2, "1") && results.Step();
}
// 00408110
static bool HasMods()
{
    const Database::Connection* mods = GetGameCoreOwner().m_pModsDatabase;
    Database::Results results;
    return mods && mods->Execute(results, "SELECT count(*) from Mods where Activated = 1") && results.Step() && results.GetInt(0) != 0;
}

static std::wstring Folder(const wchar_t* name) { return GetGameCoreOwner().m_sUserFolder + name + L"\\"; }

// 00799e60. The original also hashes the data, but does nothing with the result.
static void WriteGame(FDataStream& stream)
{
    ICvGameContext1* context = DllGetGameContext();
    const Ref<ICvGame1> game = Game();
    stream << 2;
    CompressedStream compressed(stream, false);
    game->Write(compressed);
    Own(context->GetMap())->Write(compressed);
    for (int i = 0; i < MAX_TEAMS; ++i)
        Own(context->GetTeam(static_cast<TeamTypes>(i)))->Write(compressed);
    for (int i = 0; i < MAX_PLAYERS; ++i)
        Own(game->GetPlayer(static_cast<PlayerTypes>(i)))->Write(compressed);
    game->WriteSupportingClassData(compressed);
    compressed.Flush();
}

// 0079a5f0
static void ReadGame(FDataStream& stream)
{
    ICvGameContext1* context = DllGetGameContext();
    const Ref<ICvGame1> game = Game();
    const Ref<ICvMap1> map = Own(context->GetMap());
    int version = 0;
    stream >> version;
    bool all = false;
    {
        CompressedStream compressed(stream, true);
        game->Read(compressed);
        map->Read(compressed);
        for (int i = 0; i < MAX_TEAMS; ++i)
            Own(context->GetTeam(static_cast<TeamTypes>(i)))->Read(compressed);
        for (int i = 0; i < MAX_PLAYERS; ++i)
            Own(game->GetPlayer(static_cast<PlayerTypes>(i)))->Read(compressed);
        map->RecalculateLandmasses();
        if (version >= 2 || (version == 1 && compressed.HasInput())) {
            game->ReadSupportingClassData(compressed);
            all = true;
        }
    }
    map->Validate();
    if (!all)
        game->ReadSupportingClassData(stream);
    game->LogGameState(true);
}

// 0079a4f0
static void Write(FDataStream& stream)
{
    SaveHeader header;
    FillSaveHeader(header);
    WriteSaveHeader(stream, header);
    const Ref<ICvPreGame1> pregame = PreGame();
    pregame->write(stream);
    if (pregame->gameStarted())
        WriteGame(stream);
}

// 0079a8b0
static bool Read(FDataStream& stream)
{
    const Ref<ICvPreGame1> pregame = PreGame();
    pregame->setGameType(pregame->gameType());
    SaveHeader header;
    if (!ReadSaveHeader(stream, header))
        return false;
    pregame->read(stream, header.fileVersion >= 7);
    if (!stream.AtEnd()) {
        ReadGame(stream);
        return true;
    }
    for (int i = 0; i < MAX_CIV_PLAYERS; ++i) {
        const PlayerTypes player = static_cast<PlayerTypes>(i);
        pregame->setCivilization(player, pregame->civilization(player));
        pregame->setLeaderHead(player, pregame->leaderHead(player));
    }
    return true;
}

// 0079bc80
static void ReadAndStart(FDataStream& stream)
{
    if (IsInGameView()) {
        LeaveGameView();
        PreGame()->setGameStarted(true);
    }
    SetLoadedGame(true);
    Own(DllGetGameContext()->GetDatabaseLoadUtility())->CacheGameDatabaseData();
    if (!Read(stream))
        return;
    const Ref<ICvPreGame1> pregame = PreGame();
    if (pregame->isHotSeat() || pregame->gameType() == GAME_SINGLE_PLAYER) {
        pregame->SetGameOption("GAMEOPTION_SIMULTANEOUS_TURNS", 0);
        pregame->SetGameOption("GAMEOPTION_DYNAMIC_TURNS", 0);
        pregame->SetGameOption("GAMEOPTION_PITBOSS", 0);
    }
    if (!pregame->gameStarted())
        return;
    if (pregame->isNetworkMultiplayerGame())
        NotPorted("Loading a network game");
    pregame->setGameStartType(GAME_LOADED);
    Turns::NetworkFrame();
    const Ref<ICvGame1> game = Game();
    game->InitScoreCalculation();
    game->SetFinalInitialized(true);
    BeginLoadedGame();
}

// The original puts this off while a fight is shown, which never happens here.
void Save(const std::wstring& path)
{
    // 0079aaf0
    FFileStream stream;
    if (!stream.Open(path.c_str(), FIFile::modeWrite))
        return;
    Write(stream);
    stream.Close();
}

void Load(const std::wstring& path)
{
    {
        const Ref<ICvPreGame1> pregame = PreGame();
        pregame->resetPlayers();
        pregame->resetSlots();
    }
    ConnectLocalPlayer(0, "");
    // 007cf1d0: the message carries the file.
    const std::shared_ptr<FIFile> file(FFILESYSTEM.Create(path.c_str(), FIFile::modeRead));
    const auto data = std::make_shared<std::vector<char>>(file->GetLength());
    if (data->empty() || file->Read(data->data(), static_cast<uint>(data->size())) != data->size())
        return;
    // 007c51d0
    Turns::Send([data] {
        SetLoadedGame(false);
        FMemoryStream stream;
        stream.Init(static_cast<int>(data->size()), data->data(), false);
        ReadAndStart(stream);
    });
    Turns::NetworkFrame();
    const Ref<ICvPreGame1> pregame = PreGame();
    if (!pregame->isHotSeatGame() && !pregame->gameStarted())
        NotPorted("Loading a setup without a game");
}

// 0075eb10
void SaveNamed(const std::wstring& name)
{
    if (name.empty())
        return;
    const Ref<ICvPreGame1> pregame = PreGame();
    Save(Folder(pregame->isHotSeatGame() ? L"Saves\\hotseat" : pregame->isNetworkMultiplayerGame() ? L"Saves\\multi"
        : ModsHave("AffectsSavedGames") ? L"ModdedSaves\\single" : L"Saves\\single") + name + g_extension);
}

bool CanLoad(const std::wstring& path)
{
    FFileStream stream;
    SaveHeader header;
    if (!stream.Open(path.c_str(), FIFile::modeRead) || !ReadSaveHeader(stream, header))
        return false;
    if (header.gameType == GAME_NETWORK_MULTIPLAYER || !HasActivePackages(header)) {
        MessageNotPorted("LoadNetworkGameOrOtherPackages");
        return false;
    }
    return true;
}

// f_006c8560
static void EmptyGame()
{
    ICvGameContext1* context = DllGetGameContext();
    Game()->Uninit();
    Own(context->GetMap())->Uninit();
    for (int i = 0; i < MAX_PLAYERS; ++i)
        Own(Game()->GetPlayer(static_cast<PlayerTypes>(i)))->Uninit();
    for (int i = 0; i < MAX_TEAMS; ++i)
        Own(context->GetTeam(static_cast<TeamTypes>(i)))->Uninit();
    const Ref<ICvNetworkSyncronization1> changes = Own(context->GetNetworkSyncronizer());
    changes->ClearPlotDeltas();
    changes->ClearCityDeltas();
    changes->ClearUnitDeltas();
    changes->ClearPlayerDeltas();
}

// 0066afb0 in f_0066adf0, without 007b58f0, which switches packages and mods
bool LoadOver(const std::wstring& path)
{
    if (IsInGameView())
        LeaveGameView();
    EmptyGame();
    Load(path);
    return PreGame()->gameStarted();
}

void QuickSave()
{
    if (ModsHave("DisableQuickSave"))
        return;
    const Ref<ICvGame1> game = Game();
    if (game->IsNetworkMultiPlayer())
        return;
    char name[0x200] = "";
    DllGetGameContext()->GetDefineSTRING(name, sizeof(name), "QUICKSAVE", true);
    Save(Folder(HasMods() ? L"ModdedSaves\\single\\quick" : L"Saves\\single\\quick") + Wide(name) + g_extension);
    Localization::String text = Localization::Lookup("TXT_KEY_QUICKSAVING");
    CreateEngineInterface()->AddMessage(0, game->GetActivePlayer(), false, 3, text.toUTF8());
}

// 0079a150. The folder doesn't depend on the same thing as QuickSave's.
void QuickLoad()
{
    if (ModsHave("DisableQuickLoad") || Game()->IsNetworkMultiPlayer())
        return;
    char name[0x200] = "";
    DllGetGameContext()->GetDefineSTRING(name, sizeof(name), "QUICKSAVE", true);
    const std::wstring path = Folder(ModsHave("AffectsSavedGames") ? L"ModdedSaves\\single\\quick" : L"Saves\\single\\quick")
        + Wide(name) + g_extension;
    if (!FFILESYSTEM.Exist(path.c_str()))
        return;
    {
        FFileStream stream;
        SaveHeader header;
        if (!stream.Open(path.c_str(), FIFile::modeRead) || !ReadSaveHeader(stream, header))
            return;
    }
    Load(path);
}

static std::wstring FileName(const std::wstring& path) { return path.substr(path.rfind(L'\\') + 1); }

static std::vector<std::wstring> FindFiles(const std::wstring& folder, const char* pattern)
{
    std::vector<std::wstring> files;
    for (const std::string& file : Engine::ListFolder(Narrow(folder.substr(0, folder.length() - 1)), pattern))
        files.push_back(Wide(file.c_str()));
    return files;
}

// 004626c0: doesn't replace a file.
static void Copy(const std::wstring& from, const std::wstring& to)
{
    if (FFILESYSTEM.Exist(to.c_str()))
        return;
    byte* data = nullptr;
    size_t size = 0;
    if (FFILESYSTEM.ReadAll(from.c_str(), &data, &size) != FILE_OK)
        return;
    const std::unique_ptr<FIFile> file(FFILESYSTEM.Create(to.c_str(), FIFile::modeWrite));
    file->Write(data, static_cast<uint>(size));
    delete[] data;
}

// f_0079bf00 and f_0079c100
static std::wstring FindNewestSave(const std::wstring& folder)
{
    std::wstring newest;
    FILETIME newestTime = {};
    for (const std::wstring& file : FindFiles(folder, "*.Civ5Save")) {
        WIN32_FILE_ATTRIBUTE_DATA data;
        if (file.rfind(L'\\') != folder.length() - 1 || !GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &data))
            continue;
        if (newest.empty() || CompareFileTime(&data.ftLastWriteTime, &newestTime) == 1) {
            newest = file;
            newestTime = data.ftLastWriteTime;
        }
    }
    return newest;
}
// 0075ec90
void CopyLastAutoSave(const std::wstring& name)
{
    const Ref<ICvPreGame1> pregame = PreGame();
    std::wstring from, to;
    if (pregame->isNetworkMultiplayerGame()) {
        from = FindNewestSave(Folder(L"Saves\\multi\\auto"));
        to = Folder(L"Saves\\multi");
    } else if (!pregame->isHotSeat()) {
        from = FindNewestSave(Folder(ModsHave("AffectsSavedGames") ? L"ModdedSaves\\single\\auto" : L"Saves\\single\\auto"));
        to = Folder(L"Saves\\single");
    }
    if (!from.empty())
        Copy(from, to + name + g_extension);
}

// 006cbbf0 and 0079b010
void AutoSave(bool initial, bool post)
{
    if (ModsHave("DisableAutoSave"))
        return;
    const Ref<ICvGame1> game = Game();
    const int turn = game->GetGameTurn();
    char time[256] = "";
    game->SetTimeStr(time, turn, true);
    const wchar_t *name, *before;
    if (game->IsHotSeat()) {
        name = L"Saves\\hotseat\\auto";
        before = L"Saves\\hotseat\\auto\\prev";
    } else if (game->IsPbem()) {
        name = L"Saves\\pbem\\auto";
        before = L"Saves\\pbem\\auto\\prev";
    } else if (game->IsNetworkMultiPlayer()) {
        name = L"Saves\\multi\\auto";
        before = L"Saves\\multi\\auto\\prev";
    } else if (ModsHave("AffectsSavedGames")) {
        name = L"ModdedSaves\\single\\auto";
        before = L"ModdedSaves\\single\\auto\\prev";
    } else {
        name = L"Saves\\single\\auto";
        before = L"Saves\\single\\auto\\prev";
    }
    const std::wstring folder = Folder(name);

    if (initial) {
        // The last game's saves are kept once.
        const std::wstring previous = Folder(before);
        for (const std::wstring& file : FindFiles(previous, "0ldAutoSave*"))
            FFILESYSTEM.Delete(file.c_str());
        for (const std::wstring& file : FindFiles(folder, "AutoSave*"))
            Copy(file, previous + L"0ld" + FileName(file));
        for (const std::wstring& file : FindFiles(folder, "AutoSave*"))
            FFILESYSTEM.Delete(file.c_str());
        Save(folder + L"AutoSave_Initial_" + Wide(time) + g_extension);
        return;
    }

    const int between = GetGameCoreOwner().m_iTurnsBetweenAutosave;
    if (!PreGame()->isNetworkMultiplayerGame() && (between == 0 || game->IsPbem() || static_cast<unsigned int>(turn) % between != 0))
        return;
    const std::wstring start = folder + (post ? L"AutoSave_Post_" : L"AutoSave_");
    const int old = turn - between * GetGameCoreOwner().m_iNumAutosavesKept;
    if (old > 0) {
        char oldTime[256] = "";
        game->SetTimeStr(oldTime, old, true);
        FFILESYSTEM.Delete((start + Wide(oldTime) + g_extension).c_str());
    }
    Save(start + Wide(time) + g_extension);
}

bool SaveReplay()
{
    static const wchar_t s_extension[] = L".Civ5Replay"; // 004a4a60
    const std::wstring folder = Folder(L"Replays");
    const size_t count = FindFiles(folder, "*.Civ5Replay").size();
    const Ref<ICvGame1> game = Game();
    char time[256] = "";
    game->SetTimeStr(time, game->GetGameTurn(), true);
    const std::string name = std::string(Own(game->GetPlayer(game->GetActivePlayer()))->GetName()) + "_" + time;

    FFileStream stream;
    if (!stream.Open((folder + Wide(name.c_str()) + L"_" + std::to_wstring(count) + s_extension).c_str(), FIFile::modeWrite))
        return false;
    WriteReplayHeader(stream);
    const bool onGameThread = gDLL->IsGameCoreThread();
    if (onGameThread)
        gDLL->ReleaseGameCoreLock();
    game->WriteReplay(stream);
    if (onGameThread)
        gDLL->GetGameCoreLock();
    stream.Close();
    return true;
}

// f_006c8c10, f_006c8c60
static void QueuePopup(const char* path, unsigned int priority)
{
    if (const auto queue = Engine::GetScreenState().queuePopup)
        queue(path, priority);
}
void OpenSaveMenu()
{
    if (!ModsHave("DisableSaveGameOption"))
        QueuePopup("InGame/GameMenu/SaveMenu", 0x38);
}
void OpenLoadMenu()
{
    if (!ModsHave("DisableLoadGameOption"))
        QueuePopup("InGame/GameMenu/LoadMenu", 0x39);
}
}
