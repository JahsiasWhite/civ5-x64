// Loads the gameplay DLL and checks the libraries built into it. Starting the DLL needs the engine.
#include "CvGameCoreDLLPCH.h"
#include "CvEnumSerialization.h"
#include "CvGameDatabase.h"
#include "CvLocalization.h"
#include "FAutoVariable.h"
#include "FMemoryStream.h"
#include <cstdio>

extern "C" ICvGameContext1* DllGetGameContext();
BOOL APIENTRY DllMain(HANDLE, DWORD, LPVOID);

extern const size_t port_connection_size;
extern const size_t port_results_size;
extern const size_t port_string_size;
extern const size_t port_argument_size;

static bool g_passed = true;
static void Check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        g_passed = false;
    }
}

static std::string Contents(FMemoryStream& stream)
{
    std::string bytes(stream.GetEOF(), '\0');
    stream.Rewind();
    if (!bytes.empty())
        stream.CopyToMem(&bytes[0]);
    return bytes;
}

static void CheckStreams()
{
    FMemoryStream stream;
    stream << static_cast<GameTypes>(2) << static_cast<PlayerTypes>(3);
    stream << FStringA("ab") << std::string("c");
    const char expected[] = "\2" "\3\0\0\0" "\2\0\0\0ab" "\1\0\0\0c";
    Check(Contents(stream) == std::string(expected, sizeof(expected) - 1), "values are saved as the original saves them");

    GameTypes game;
    PlayerTypes player;
    FStringA first;
    std::string second;
    stream >> game >> player >> first >> second;
    Check(game == 2 && player == 3 && first == "ab" && second == "c" && stream.AtEnd(), "values load again");
}

static void CheckStrings()
{
    FStringA text("Units\\Settler");
    Check(text.Replace('\\', '/') == 1 && text == "Units/Settler", "FStringA::Replace");
    text.SetAt(6, 9, "Artillery");
    Check(text == "Units/Artillery" && text.GetLength() == 15, "FStringA::SetAt");
    FStringA utf8;
    FStringW(L"caf\u00e9").CopyToUTF8(&utf8);
    Check(utf8 == "caf\xc3\xa9", "FStringW::CopyToUTF8");
    Check(g_CRC32.Calc("123456789", 9, 0xffffffff) == ~0xcbf43926u, "the checksum is CRC-32");
}

static void OnLuaError(const char* message) { std::printf("%s\n", message); }
static int Raise(lua_State* L) { return luaL_error(L, "stopped"); }
static int Nothing(lua_State*) { return 0; }

static std::string g_error;
static void KeepError(const char* message) { g_error = message; }

static void CheckLua()
{
    lua_State* L = luaL_newstate();
    {
        lua_pushstring(L, "kept");
        FLua::Value value(L, -1);
        lua_pop(L, 1);
        Check(value.Push() && std::strcmp(lua_tostring(L, -1), "kept") == 0, "FLua::Value keeps a value");
        lua_pop(L, 1);
        value.Clear();
        Check(!value.Push() && lua_gettop(L) == 0, "an empty FLua::Value pushes nothing");
    }
    FLua::SetErrorHandler(&KeepError);
    Check(FLua::Details::CCallWithErrorHandling(L, Nothing, nullptr), "a call that works");
    Check(!FLua::Details::CCallWithErrorHandling(L, Raise, nullptr) && g_error == "Runtime Error: stopped", "a call that fails");
    FLua::SetErrorHandler(&OnLuaError);
    lua_close(L);
}

int main()
{
    Check(sizeof(Database::Connection) == port_connection_size, "Connection is the same size in the SDK and the port");
    Check(sizeof(Database::Results) == port_results_size, "Results is the same size in the SDK and the port");
    Check(sizeof(Localization::String) == port_string_size, "String is the same size in the SDK and the port");
    Check(sizeof(Localization::ParameterArgument) == port_argument_size, "ParameterArgument is the same size in the SDK and the port");

    LOGFILEMGR.DisableLogging(); // as config.ini's default does
    DllMain(nullptr, DLL_PROCESS_ATTACH, nullptr);
    ICvGameContext1* context = DllGetGameContext();
    Check(context != nullptr, "the DLL gives a game context");
    if (context)
        std::printf("Gameplay DLL %s\n", context->GetDLLVersion());
    CheckStreams();
    CheckStrings();
    CheckLua();
    DllMain(nullptr, DLL_PROCESS_DETACH, nullptr);

    if (g_passed)
        std::printf("Gameplay DLL test: passed\n");
    return g_passed ? 0 : 1;
}
