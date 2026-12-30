// Starts the gameplay DLL the way the engine does and asks it a few things.
// usage: gamecore_load [copy of the game's Civ5DebugDatabase.db]
// The DLL writes to the database. Without one, a tiny one in memory is used.
#include "CvGameCoreDLLPCH.h"
#include "CvGameDatabase.h"
#include "CvLocalization.h"
#include "headless_engine.h"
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

int main(int argc, char** argv)
{
    Check(sizeof(Database::Connection) == port_connection_size, "Connection is the same size in the SDK and the port");
    Check(sizeof(Database::Results) == port_results_size, "Results is the same size in the SDK and the port");
    Check(sizeof(Localization::String) == port_string_size, "String is the same size in the SDK and the port");
    Check(sizeof(Localization::ParameterArgument) == port_argument_size, "ParameterArgument is the same size in the SDK and the port");

    const bool real = argc > 1;
    Database::Connection database;
    Check(database.Open(real ? argv[1] : ":memory:", 6 /* read, write, create */), "the database opens");
    if (!real) {
        Check(database.ExecuteMultiple("CREATE TABLE Defines(Name TEXT PRIMARY KEY, Value);"
                                       "CREATE TABLE PostDefines(Name TEXT, Key TEXT, \"Table\" TEXT);"),
            "the small database is made");
    }

    DllMain(nullptr, DLL_PROCESS_ATTACH, nullptr);
    ICvGameContext1* context = DllGetGameContext();
    Check(context != nullptr, "the DLL gives a game context");
    if (context) {
        std::printf("Gameplay DLL %s\n", context->GetDLLVersion());
        static HeadlessEngine engine;
        Check(context->SetDLLIFace(&engine), "the DLL accepts the engine");
        context->SetGameDatabase(&database);
        context->Init();
        std::printf("%d units, %d buildings, %d technologies\n",
            context->GetNumUnitInfos(), context->GetNumBuildingInfos(), context->GetNumTechInfos());
        const int settler = context->GetInfoTypeForString("UNIT_SETTLER", true);
        if (real) {
            Check(context->GetNumUnitInfos() > 0 && context->GetNumTechInfos() > 0, "the rules data loads");
            Check(settler >= 0, "UNIT_SETTLER exists");
        } else {
            Check(context->GetNumUnitInfos() == 0, "an empty database has no units");
            Check(settler == -1, "unknown types are -1");
        }

        Database::SingleResult players;
        Check(database.SelectAt(players, "Defines", "Name", "MAX_PLAYERS") && players.GetInt("Value") == MAX_PLAYERS,
            "the DLL adds its limits");
        context->Uninit();
    }
    DllMain(nullptr, DLL_PROCESS_DETACH, nullptr);

    if (g_passed)
        std::printf("Gameplay DLL test: passed\n");
    return g_passed ? 0 : 1;
}
