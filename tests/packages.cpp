// Checks the installed game's packages, and the files they and mods add to the engine's list.
// usage: packages <game folder> <folder to write to>
#include "Engine/Packages.h"
#include "Database/Connection.h"
#include "Database/Results.h"
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <unistd.h>

static bool g_passed = true;
static void Check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        g_passed = false;
    }
}

static std::string PathOf(const char* name)
{
    Archive* archive;
    const FileEntry* entry = FindFileEntry(name, &archive);
    return entry ? Narrow(GetEntryPath(*entry).c_str()) + (archive ? " (archive)" : "") : std::string();
}

static bool IsIn(const char* name, const char* folder)
{
    const std::string path = PathOf(name);
    if (path.find(folder) == 0)
        return true;
    std::printf("%s is %s\n", name, path.c_str());
    return false;
}

// Prints a checksum of the lists in their order, so both targets can be compared.
static void PrintLists(const char* when)
{
    std::vector<const FileEntry*> files;
    FindListedFiles(files, nullptr);
    unsigned int sum = 0, archived = 0;
    for (const FileEntry* entry : files) {
        const std::wstring path = GetEntryPath(*entry);
        // The web's checksum of a name with other letters differs.
        if (std::all_of(path.begin(), path.end(), [](wchar_t c) { return c < 128; }))
            sum = sum * 31 + entry->m_uiName + entry->m_uiSize * 7 + entry->m_uiOffset;
        archived += entry->m_uiOffset != 0;
    }
    std::printf("%s: %d files, %u in archives, %08x\n", when, (int)files.size(), archived, sum);
}

int main(int argc, char** argv)
{
    static const char* const official[] = {
        "293C1EE3117644F6AC1F59663826DE74", "B685D5DE7CCA4E7581B42F60754E6330", "ECF7C605BA114CAC8D80D71306AAC471",
        "B3030D39C0D84BC791B17AD1CAF585AB", "112C22B2530842B6B734171CCAB3037B", "BBB0D085A0B14475B0073E549CF3ADC3",
        "EA67AED558594875BF3A360FE9E55D1B", "7459BA32576444AE8E9501AD0E0EFD48", "3F49DF5468B644D1A930A168628FAA59",
        "46EAEFFC7B1D443DBFC8F825DFEFB094", "4255F5F7D3AB4E55ACEE4670082040ED", "0E3751A1F8404E1B9706519BF484E59D",
        "6DA0763641234018B6436575B4EC336B", "8871E74829A449108C578C99E32D0167", "CBE91AF606834326BC7758BB489E509F",
    };
    static const char expansion2[] = "6DA0763641234018B6436575B4EC336B";
    static const char expansion1[] = "0E3751A1F8404E1B9706519BF484E59D";
    if (argc != 3 || chdir(argv[1]) != 0)
        return 2;
    OpenGameFiles(false, false);
    PrintLists("base game");
    // Which packages pass the engine's check
    Engine::OpenPackages(false);
    for (const Engine::Package& package : Engine::GetPackages()) {
        const bool expected = std::any_of(std::begin(official), std::end(official), [&](const char* id) { return package.id == id; });
        Check(package.IsOfficial() == expected, package.path.c_str());
    }
    // The rest is without mods.
    OpenGameFiles(false, false);
    Engine::OpenPackages(true);
    PrintLists("with packages");
    int passed = 0;
    std::vector<std::string> ids;
    for (const Engine::Package& package : Engine::GetPackages()) {
        Check(!(package.flags & Engine::PACKAGE_BROKEN), package.path.c_str());
        passed += package.IsOfficial();
        ids.push_back(package.id);
    }
    std::printf("%d official packages\n", passed);
    Check(passed > 0, "official packages");

    const auto has = [&](const char* id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    if (has(expansion1) && has(expansion2)) {
        const auto check = [](const char* folder, const char* interface, const char* what) {
            Check(IsIn("CIV5Units.xml", folder), what);
            Check(IsIn("CityView.lua", interface), what);
            PrintLists(what);
        };
        Engine::SetActivePackages({expansion2});
        check("Assets\\DLC\\Expansion2\\Gameplay\\", "Assets\\DLC\\Expansion2\\UI\\", "Brave New World");
        Engine::SetActivePackages({expansion1});
        check("Assets\\DLC\\Expansion\\Gameplay\\", "Assets\\DLC\\Expansion\\UI\\", "Gods and Kings");
        Engine::SetActivePackages({});
        check("Assets\\Gameplay\\", "Assets\\UI\\", "no packages");
        Engine::SetActivePackages(ids);
        PrintLists("all packages");
    }

    Engine::SetSpokenLanguage("English", false);
    PrintLists("English speech");
    Engine::SetSpokenLanguage("French", false);
    PrintLists("French speech");

    const std::string file = std::string(argv[2]) + "\\CIV5Units.xml";
    std::FILE* out = std::fopen((std::string(argv[2]) + "/CIV5Units.xml").c_str(), "wb");
    Check(out && std::fputs("mod", out) >= 0 && std::fclose(out) == 0, "write a mod's file");
    {
        Database::Connection mods;
        Check(mods.Open(":memory:", 0x8006), "open the mods' database");
        mods.ExecuteMultiple("create table Mods(ModID text, Activated integer); create table ModFiles(ModID text, EvaluatedPath text, Import integer);"
            "insert into Mods values('a', 1); insert into Mods values('b', 0);", -1);
        for (const char* values : {"'a', ?, 1", "'a', 'none.xml', 1"}) {
            Database::Results insert;
            mods.Execute(insert, (std::string("insert into ModFiles values(") + values + ")").c_str(), -1);
            insert.Bind(1, file.c_str(), true);
            insert.Execute();
        }
        mods.Execute("insert into ModFiles values('b', 'steam_api.dll', 1)", -1);
        mods.Execute("insert into ModFiles values('a', 'steam_api.dll', 0)", -1);
        Check(Engine::ImportModFiles(mods), "ImportModFiles");
    }
    std::string text;
    Check(ReadGameFile("CIV5Units.xml", text) && text == "mod", "mods come first");
    Check(PathOf("steam_api.dll").empty(), "files that aren't imported");

    Engine::ClosePackages();
    CloseFileLists();
    if (g_passed)
        std::printf("All checks passed\n");
    return g_passed ? 0 : 1;
}
