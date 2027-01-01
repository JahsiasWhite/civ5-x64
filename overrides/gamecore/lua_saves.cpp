// UI and Modding: saving and loading games and replays. Read from f_0075dbf0, f_0075c6f0, f_0075fc80 and f_00766510.
// Left out: deleting them, Steam's cloud, and ActivateModsAndDLCForReplay, whose 007b5ef0 has no source.
#include "CvGameCoreDLLPCH.h"
#include "CvGameDatabase.h"
#include "FFileStream.h"
#include "engine_ref.h"
#include "engine_settings.h"
#include "game_core.h"
#include "game_saver.h"
#include "save_header.h"
#include "screen_libs.h"
#include "../include/Engine/Packages.h"

static bool ReadHeader(lua_State* L, FFileStream& stream, SaveHeader& header, bool replay)
{
    return stream.Open(Wide(luaL_checkstring(L, 1)).c_str(), FIFile::modeRead)
        && (replay ? ReadReplayHeader(stream, header) : ReadSaveHeader(stream, header));
}
static void SetText(lua_State* L, const char* name, const std::string& text)
{
    lua_pushstring(L, text.c_str());
    lua_setfield(L, -2, name);
}
static void SetNumber(lua_State* L, const char* name, int number)
{
    lua_pushinteger(L, number);
    lua_setfield(L, -2, name);
}

static int LoadSaveFile(lua_State* L) { Saves::Load(Wide(luaL_checkstring(L, 1))); return 0; }
static int SaveGame(lua_State* L) { Saves::SaveNamed(Wide(luaL_checkstring(L, 1))); return 0; }
static int CopyLastAutoSave(lua_State* L)
{
    Saves::CopyLastAutoSave(Wide(luaL_checkstring(L, 1)));
    lua_pushboolean(L, false); // always
    return 1;
}
static int SaveMap(lua_State* L)
{
    const std::wstring path = GetGameCoreOwner().m_sUserFolder + L"Maps\\" + Wide(luaL_checkstring(L, 1)) + L".Civ5Map";
    lua_pushboolean(L, Own(DllGetGameContext()->GetWorldBuilderMapLoader())->Save(path.c_str(), nullptr));
    return 1;
}

static int GetReplayFileHeader(lua_State* L)
{
    FFileStream stream;
    SaveHeader header;
    if (!ReadHeader(L, stream, header, true))
        return 0;
    lua_createtable(L, 0, 8);
    SetText(L, "PlayerCivilization", header.civilization);
    SetText(L, "GameSpeed", header.gameSpeed);
    SetText(L, "StartEra", header.startEra);
    SetText(L, "CurrentEra", header.currentEra);
    SetNumber(L, "TurnNumber", header.turn);
    SetText(L, "Difficulty", header.handicap);
    SetText(L, "WorldSize", header.worldSize);
    SetText(L, "MapScript", header.mapScript);
    SetText(L, "CivilizationName", header.civilizationName);
    SetText(L, "LeaderName", header.leaderName);
    SetText(L, "PlayerColor", header.playerColor);
    lua_createtable(L, static_cast<int>(header.mods.size()), 0);
    int number = 0;
    for (const SavedMod& mod : header.mods) {
        lua_createtable(L, 0, 2);
        SetText(L, "ModID", mod.id);
        SetNumber(L, "Version", mod.version);
        lua_rawseti(L, -2, ++number);
    }
    lua_setfield(L, -2, "ActivatedMods");
    return 1;
}
static int GetReplayInfo(lua_State* L)
{
    FFileStream stream;
    if (!stream.Open(Wide(luaL_checkstring(L, 1)).c_str(), FIFile::modeRead))
        return 0;
    SaveHeader header;
    ReadReplayHeader(stream, header);
    Own(DllGetGameContext()->GetScriptSystemUtility())->PushReplayFromStream(L, stream);
    return lua_isnil(L, -1) ? 0 : 1;
}

// f_007b0d00 and f_007b0a10. 0: it can be loaded; 2: a package isn't installed, 3: or is off; 4: a mod is missing.
static int CheckNeeds(const SaveHeader& header)
{
    for (const SavedPackage& needed : header.packages) {
        const std::string id = GuidText(needed.id, false);
        bool installed = false, on = false;
        for (const Engine::Package& package : Engine::GetPackages()) {
            if (_stricmp(package.id.c_str(), id.c_str()) != 0)
                continue;
            installed = installed || package.IsOfficial();
            on = on || ((package.flags & Engine::PACKAGE_ENABLED) && !(package.flags & Engine::PACKAGE_BROKEN)); // f_006218c0
        }
        if (!installed)
            return 2;
        if (!on)
            return 3;
    }
    if (header.mods.empty())
        return 0;
    Database::Results versions;
    const Database::Connection* const mods = GetGameCoreOwner().m_pModsDatabase;
    if (!mods || !mods->Execute(versions, "SELECT ModProperties.ModID, ModProperties.Version from ModProperties inner join Mods on "
            "ModProperties.ModID = Mods.ModID and ModProperties.Version = Mods.Version where ModProperties.ModID = ? and "
            "ModProperties.Version >= ? and ModProperties.Name = 'MinCompatibleSaveVersion' and Value <= ? "
            "ORDER BY ModProperties.Version desc LIMIT 1"))
        return 4;
    for (const SavedMod& mod : header.mods) {
        versions.Bind(1, mod.id.c_str());
        versions.Bind(2, mod.version);
        versions.Bind(3, mod.version);
        if (!versions.Step())
            return 4; // 5 would be another version, but the original steps results that have no query
        versions.Reset();
    }
    return 0;
}
static int PushCheck(lua_State* L, bool replay)
{
    FFileStream stream;
    SaveHeader header;
    lua_pushinteger(L, ReadHeader(L, stream, header, replay) ? CheckNeeds(header) : 1);
    return 1;
}
static int CanLoadSavedGame(lua_State* L) { return PushCheck(L, false); }
static int CanLoadReplay(lua_State* L) { return PushCheck(L, true); }

static int PushNeeds(lua_State* L, bool replay)
{
    FFileStream stream;
    SaveHeader header;
    if (!ReadHeader(L, stream, header, replay))
        header = SaveHeader();
    lua_newtable(L);
    int number = 0;
    for (const SavedPackage& package : header.packages) {
        lua_createtable(L, 0, 3);
        SetNumber(L, "Version", package.version);
        SetText(L, "Title", package.name);
        SetText(L, "DescriptionKey", "TXT_KEY_" + GuidText(package.id, false) + "_DESCRIPTION");
        lua_rawseti(L, -2, ++number);
    }
    lua_newtable(L);
    number = 0;
    for (const SavedMod& mod : header.mods) {
        lua_createtable(L, 0, 3);
        SetText(L, "ID", mod.id);
        SetNumber(L, "Version", mod.version);
        SetText(L, "Title", mod.name);
        lua_rawseti(L, -2, ++number);
    }
    return 2;
}
static int GetSavedGameRequirements(lua_State* L) { return PushNeeds(L, false); }
static int GetReplayRequirements(lua_State* L) { return PushNeeds(L, true); }

static void Add(lua_State* L, const luaL_Reg* function)
{
    for (; function->name; ++function) {
        lua_pushstring(L, function->name);
        lua_pushcfunction(L, function->func);
        lua_rawset(L, -3); // Modding is read-only by now
    }
}

#define FUNCTION(name) {#name, name}
void AddSavesUI(lua_State* L)
{
    static const luaL_Reg functions[] = {FUNCTION(LoadSaveFile), FUNCTION(SaveGame), FUNCTION(CopyLastAutoSave), FUNCTION(SaveMap),
        FUNCTION(GetReplayFileHeader), FUNCTION(GetReplayInfo), {nullptr, nullptr}};
    Add(L, functions);
}
void AddSavesModding(lua_State* L)
{
    static const luaL_Reg functions[] = {FUNCTION(CanLoadSavedGame), FUNCTION(CanLoadReplay), FUNCTION(GetSavedGameRequirements),
        FUNCTION(GetReplayRequirements), {nullptr, nullptr}};
    Add(L, functions);
}
