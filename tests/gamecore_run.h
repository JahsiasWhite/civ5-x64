// What the tests that run the gameplay DLL share: starting the engine's parts and the DLL.
#pragma once
#include "CvGameCoreDLLPCH.h"
#include "CvGameDatabase.h"
#include "CvLocalization.h"
#include "FILogFile.h"
#include "engine_settings.h"
#include "game_core.h"
#include "../overrides/include/Engine/LuaHost.h"
#include "../overrides/include/Engine/Packages.h"
#include <algorithm>
#include <cstdio>
#include <memory>
#include <unistd.h>

BOOL APIENTRY DllMain(HANDLE, DWORD, LPVOID);

static bool g_passed = true;
static void Check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        g_passed = false;
    }
}
static bool Copy(const std::string& from, const std::string& to)
{
    std::FILE* in = std::fopen(from.c_str(), "rb");
    std::FILE* out = std::fopen(to.c_str(), "wb");
    bool ok = in && out;
    static char part[1 << 20];
    for (size_t size; ok && (size = std::fread(part, 1, sizeof(part), in)) > 0;)
        ok = std::fwrite(part, 1, size, out) == size;
    if (in)
        std::fclose(in);
    return out && std::fclose(out) == 0 && ok;
}

struct Databases {
    Database::Connection m_kRules;
    Database::Connection m_kTexts;
    Databases(const std::string& rules, const std::string& texts)
        : m_kRules(rules.c_str(), 2 /* SQLITE_OPEN_READWRITE */), m_kTexts(texts.c_str(), 1 /* SQLITE_OPEN_READONLY */) {}
};
static std::unique_ptr<Databases> g_databases;

static bool StartEngine(const std::string& game, const std::string& databases, const std::string& name)
{
    // The DLL adds to its database.
    const std::string rulesPath = databases + "/" + name + ".db";
    if (!Copy(databases + "/Civ5DebugDatabase.db", rulesPath))
        return std::printf("FAILED: copy the database\n"), false;
    g_databases.reset(new Databases(rulesPath, databases + "/Localization-Merged.db"));
    const std::string icu = game + "/Locale/icudt44l.dat";
    Check(Localization::Initialize(std::wstring(icu.begin(), icu.end()).c_str(), g_databases->m_kTexts, "Languages", "en_US", true),
        "start the localization library");
    if (chdir(game.c_str()) != 0)
        return std::printf("FAILED: the game's folder\n"), false;
    OpenGameFiles(false, false);
    Engine::OpenPackages(true);
    // As for a player who owns everything. The tablet interface is never on.
    std::vector<std::string> active;
    for (const Engine::Package& package : Engine::GetPackages()) {
        if (package.id != "CBE91AF606834326BC7758BB489E509F")
            active.push_back(package.id);
    }
    Engine::SetActivePackages(active);
    DllMain(nullptr, DLL_PROCESS_ATTACH, nullptr);
    return true;
}

// Where the test's saved games go
static std::wstring UserFolder(const std::string& databases, const std::string& name)
{
    std::string folder = databases + "\\" + name + "\\";
    std::replace(folder.begin(), folder.end(), '/', '\\');
    return std::wstring(folder.begin(), folder.end());
}

// With a config.ini that has only defaults
static ICvGameContext1* StartDLL(Engine::LuaHost& lua, const std::string& databases, const std::string& name)
{
    const std::string configPath = databases + "/" + name + ".ini";
    std::remove(configPath.c_str());
    UserConfig config;
    config.Open(std::wstring(configPath.begin(), configPath.end()).c_str());
    GameCoreOwner owner;
    owner.m_pGameDatabase = &g_databases->m_kRules;
    owner.m_pLua = &lua;
    owner.m_bValidateDatabase = ReadValidateDatabase(config);
    owner.m_sUserFolder = UserFolder(databases, name);
    owner.m_sCacheFolder = databases + "/" + name + "/";
    MakeFolders(owner.m_sUserFolder);
    ICvGameContext1* context = StartGameCore(owner, config);
    Check(context != nullptr, "the DLL starts");
    return context;
}

static int Finish(const char* name)
{
    DllMain(nullptr, DLL_PROCESS_DETACH, nullptr);
    g_databases.reset();
    if (g_passed)
        std::printf("%s: passed\n", name);
    return g_passed ? 0 : 1;
}
