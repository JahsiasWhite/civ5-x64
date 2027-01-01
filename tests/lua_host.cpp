// Runs scripts in the engine's Lua with the game's rules, texts and Lua files.
// usage: lua_host <game folder> <databases folder, as a full path>
#include <cstdio>
#include <unistd.h>
#include <string>
#include <vector>
#include "Database/Connection.h"
#include "Engine/Interface.h"
#include "Engine/LuaHost.h"
#include "Engine/Packages.h"
#include "sqlite3.h"
extern "C" {
#include "lua.h"
#include "lauxlib.h"
}

namespace Localization {
bool Initialize(const wchar_t* icuData, Database::Connection& database, const char* languageTable, const char* language, bool localizedText);
}

static std::vector<std::string> g_log;
static void Log(const char* text) { g_log.push_back(text); }

static const char* const script = R"(
print("a", 1, nil)
assert(GameInfo.Units[0].Type == GameInfo.Units["UNIT_SETTLER"].Type)
assert(GameInfo.Units.UNIT_SETTLER.ID == 0 and GameInfo.Units[-5] == nil and GameInfo.NoSuchTable == nil)
local count = 0
for row in GameInfo.Units() do count = count + 1 end
assert(count == #GameInfo.Units and count > 100)
for row in GameInfo.Units("Type = 'UNIT_WORKER'") do assert(row.Type == "UNIT_WORKER") end
for row in GameInfo.Units{Type = "UNIT_WORKER"} do count = -1 assert(row == GameInfo.Units.UNIT_WORKER) end
assert(count == -1)
assert(GameInfo.Units[0].NoSuchColumn == nil)
assert(not pcall(function() GameInfo.Units[0] = 1 end) and not pcall(function() GameInfo.X = 1 end))
assert(GameDefines.MAX_CITY_HIT_POINTS == 200 and GameDefines.NO_SUCH_DEFINE == nil)
for row in DB.Query("select count(*) as N from Units where ID < ? and Type != ?", 5, "x") do assert(row.N == 5) end
local query = DB.CreateQuery("select Type from Units where ID = ?")
for i = 0, 1 do for row in query(i) do assert(row.Type == GameInfo.Units[i].Type) end end
assert(Locale.ConvertTextKey("TXT_KEY_UNIT_SETTLER") == "Settler" and Locale.HasTextKey("TXT_KEY_UNIT_SETTLER"))
assert(Locale.LookupLanguage("en_US", "TXT_KEY_UNIT_SETTLER") == "Settler")
assert(Locale.ToUpper("abc") == "ABC" and Locale.ToRomanNumeral(14) == "XIV" and Locale.ToNumber(1234.5, "#,###.#") == "1,234.5")
assert(Locale.Length("\195\169a") == 2 and Locale.Substring("\195\169ab", 2, 1) == "a")
assert(Locale.TruncateString("abcdefgh", 6, true) == "ab..." and Locale.TruncateString("abc", 6, true) == "abc")
assert(Locale.IsNilOrEmpty() and Locale.IsNilOrWhitespace(" \t") and Locale.EndsWith("abc", "bc") and Locale.Compare("a", "b") < 0)
assert(Locale.LocalSystemCPToUTF8("abc") == "abc" and Locale.UTF8ToLocalSystemCP(Locale.LocalSystemCPToUTF8("x y")) == "x y")
assert(type(Locale.ConvertPosixTimeToString(0)) == "string")
)"
#ifdef _WIN32 // browsers' windows.h formats no dates
R"(
assert(#Locale.ConvertPosixTimeToString(1293840000) > 8 and Locale.ConvertPosixTimeToString(0) ~= Locale.ConvertPosixTimeToString(1293840000))
)"
#endif
R"(
assert(Locale.GetCurrentLanguage().Type == "en_US" and #Locale.GetSupportedLanguages() > 0)
assert(table.count({a = 1, b = 2}) == 2 and #table.fill(0, 3) == 3 and math.clamp(5, 1, 3) == 3)
local first
for i in ipairs({[0] = "x", "y"}) do first = first or i end
assert(first == 0)
assert(io == nil and loadstring == nil and os.execute == nil)
assert(#include("NoSuchFile") == 0 and #include("MapGenerator") == 1)
scripts = include("MapGenerator")
assert(#include("GameplayUtilities", true) % 2 == 0)
done = true
)";

static bool Write(const std::string& path, const char* text)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    return file && std::fputs(text, file) >= 0 && std::fclose(file) == 0;
}

static int Fail(const char* what)
{
    std::printf("FAILED: %s\n", what);
    for (const std::string& line : g_log)
        std::printf("  %s\n", line.c_str());
    return 1;
}

// A screen in a box on another screen
static const char* CheckScreens(Engine::LuaHost& host, Database::Connection& rules, const std::string& folder)
{
    using namespace Engine::UI;
    const std::string outer = folder + "/outer", inner = folder + "/inner";
    const std::string xml = "<Context Name=\"Outer\"><Box ID=\"Near\" Size=\"10,10\"><LuaContext ID=\"Inner\" FileName=\"" + inner + "\" /></Box></Context>";
    if (!Write(outer + ".xml", xml.c_str()) || !Write(inner + ".xml", "<Context Name=\"Inner\"></Context>")
        || !Write(outer + ".lua", "ContextPtr:SetShowHideHandler(function() print(UIManager:SetUICursor(5)) end)")
        || !Write(inner + ".lua", "print(ContextPtr:LookUpControl('..'):GetID(), ContextPtr:LookUpControl('../Near'):GetID(), "
            "ContextPtr:LookUpControl('/Outer/Near') ~= nil, Controls['..'], select('#', UIManager:GetResInfo(0)))"))
        return "write the screens";
    Manager manager(1024, 768, &rules, Log);
    manager.scripts = &host;
    Context* const screen = new Context;
    manager.AddScreen(screen);
    screen->SetFile(outer.c_str());
    if (g_log.size() != 2 || g_log[0] != "inner: Outer\tNear\ttrue\tnil\t6")
        return "a screen's paths";
    // The cursor is as it was before the handler runs, and stays as the handler sets it.
    if (g_log[1] != "outer: 0" || manager.SetCursor(0) != 5)
        return "the cursor";
    g_log.clear();
    return nullptr;
}

// What scripts are told, the order of equal controls, and reading a screen again when its file changes
static const char* CheckCallbacks(Engine::LuaHost& host, Database::Connection& rules, const std::string& folder)
{
    using namespace Engine::UI;
    const std::string file = folder + "/callbacks", xml = file + ".xml";
    const auto write = [&](const char* name) {
        return Write(xml, (std::string("<Context Name=\"") + name + "\"><AlphaAnim ID=\"Fade\" Speed=\"1\" Cycle=\"Once\" Size=\"5,5\" />"
            "<ScrollPanel ID=\"Panel\" Size=\"10,10\" Vertical=\"1\"><Box Size=\"10,40\" /></ScrollPanel><Stack ID=\"Stack\" />"
            "<Instance Name=\"Entry\"><Box ID=\"Entry\" Size=\"1,1\" /></Instance></Context>").c_str());
    };
    if (!write("Callbacks") || !Write(file + ".lua", R"(
        Controls.Fade:RegisterAnimCallback(function(control, progress) print("end", control:GetID(), progress) end)
        Controls.Panel:RegisterUpEndCallback(function(control) print("up", control:GetID()) end)
        Controls.Panel:RegisterDownEndCallback(function(control) print("down", control:GetID(), control:GetScrollValue()) end)
        for _, value in ipairs{1, 1.5, 0, -1} do Controls.Panel:SetScrollValue(value) end
        for i = 1, 100 do
            local entry = {}
            ContextPtr:BuildInstanceForControl("Entry", entry, Controls.Stack)
            entry.Entry:SetOffsetX(i)
        end
        Controls.Stack:SortChildren(function(a, b) return a:GetOffsetX() % 7 < b:GetOffsetX() % 7 end)
        print(Path.NormalizePath("a/b\\c"), select("#", Path.NormalizePath("")), Path.GetDirectorySeparatorChar(), Path.GetVolumeSeparatorChar())
        )"))
        return "write the screen";
    Manager manager(1024, 768, &rules, Log);
    manager.scripts = &host;
    manager.watchesFiles = true;
    Context* const screen = new Context;
    manager.AddScreen(screen);
    screen->SetFile(file.c_str());
    if (g_log != std::vector<std::string>{"callbacks: down\tPanel\t1", "callbacks: up\tPanel", "callbacks: a\\b\\c\t0\t\\\t:"})
        return "the ends of a scroll panel, or Path";
    g_log.clear();
    // As the original's code sorts them
    unsigned int order = 0;
    const Control* const stack = screen->LookUpControl("Stack");
    for (const Control* child : stack->children)
        order = order * 31 + (unsigned int)child->position.x;
    if (stack->children.size() != 100 || order != 2154979194u)
        return "the order of equal controls";
    manager.Update(0.5f);
    if (!g_log.empty())
        return "an animation that runs";
    manager.Update(0.6f);
    if (g_log != std::vector<std::string>{"callbacks: end\tFade\t1"})
        return "the end of an animation";
    g_log.clear();
    manager.Update(1.1f);
    if (!g_log.empty() || manager.hotLoad)
        return "a screen that didn't change";
    for (int i = 0; i < 20 && !manager.hotLoad; ++i) { // the disk may count in whole seconds
        usleep(100000);
        if (!write("Changed"))
            return "write the screen again";
        manager.Update(1.1f);
    }
    if (!manager.hotLoad || g_log.size() != 4 || // the animation ends again
        screen->children.size() != 3)
        return "read a changed screen again";
    g_log.clear();
    return nullptr;
}

int main(int argc, char** argv)
{
    if (argc != 3)
        return Fail("usage: lua_host <game folder> <databases folder>");
    const std::string game = argv[1];
    const std::string databases = argv[2];
    Database::Connection rules((databases + "/Civ5DebugDatabase.db").c_str(), SQLITE_OPEN_READONLY);
    Database::Connection texts((databases + "/Localization-Merged.db").c_str(), SQLITE_OPEN_READONLY);
    const std::string icu = game + "/Locale/icudt44l.dat";
    if (!Localization::Initialize(std::wstring(icu.begin(), icu.end()).c_str(), texts, "Languages", "en_US", true))
        return Fail("start the localization library");

    if (chdir(game.c_str()) != 0)
        return Fail("the game's folder");
    OpenGameFiles(false, false);
    Engine::OpenPackages(true);
    const std::string test = databases + "/test.lua", error = databases + "/error.lua";
    if (!Write(test, script) || !Write(error, "local x = nil\nx.y = 1"))
        return Fail("write the scripts");
    Engine::LuaHost host(rules, Log);
    lua_State* L = host.CreateThread("Test");
    if (!L || !host.RunFile(L, test.c_str()))
        return Fail("test script");
    // include() and the list agree on which file comes first.
    Archive* archive;
    const FileEntry* generator = FindFileEntry("MapGenerator.lua", &archive);
    lua_getglobal(L, "scripts");
    lua_rawgeti(L, -1, 1);
    if (!generator || Narrow(GetEntryPath(*generator).c_str()) != "Assets\\DLC\\Expansion2\\Gameplay\\Lua\\MapGenerator.lua" || !lua_isstring(L, -1) || Narrow(GetEntryPath(*generator).c_str()) != lua_tostring(L, -1))
        return Fail("the first MapGenerator");
    lua_pop(L, 2);
    if (g_log.size() != 2 || g_log[0] != "Test: a\t1\tnil" || g_log[1].find("Cannot find key - NoSuchColumn") == std::string::npos)
        return Fail("messages");
    g_log.clear();
    if (host.RunFile(L, error.c_str()) || g_log.size() != 1 || g_log[0].find("Runtime Error: ") != 0
        || g_log[0].find(":2: ") == std::string::npos)
        return Fail("a script with an error");
    if (host.RunFile(L, "missing.lua") || g_log.size() != 2 || g_log[1] != "File Error: missing.lua")
        return Fail("a missing script");
    g_log.clear();

    // Each thread has its own globals.
    lua_State* map = host.CreateThread("Map");
    lua_getglobal(map, "done");
    if (!lua_isnil(map, -1))
        return Fail("separate globals");
    lua_pop(map, 1);
    if (!host.RunFile(map, "Assets/Maps/Pangaea.lua"))
        return Fail("map script");
    lua_getglobal(map, "GetMapScriptInfo");
    if (!host.Call(map, 0, 1) || !lua_istable(map, -1))
        return Fail("GetMapScriptInfo");
    lua_getfield(map, -1, "Name");
    if (std::string(lua_tostring(map, -1)) != "TXT_KEY_MAP_PANGAEA")
        return Fail("the map's name");
    lua_pop(map, 2);
    host.DestroyThread(map);
    if (!host.RunFile(L, test.c_str()))
        return Fail("the first thread after the second is gone");
    g_log.clear();
    if (const char* const wrong = CheckCallbacks(host, rules, databases))
        return Fail(wrong);
    if (const char* const wrong = CheckScreens(host, rules, databases))
        return Fail(wrong);
    std::printf("Lua host test: passed\n");
    return 0;
}
