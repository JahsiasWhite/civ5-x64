// Saves a running game and loads it again; it has to go on just as it did without that.
// usage: gamecore_saves <game folder> <databases folder, as a full path> [.Civ5Save files]
// Given saves, from the original too, are loaded and played for three turns instead.
#include "gamecore_play.h"
#include "FFileSystem.h"
#include "FFileStream.h"
#include "game_saver.h"
#include "save_header.h"

int main(int argc, char** argv)
{
    if (argc < 3)
        return std::printf("usage: gamecore_saves <game folder> <databases folder> [saves]\n"), 1;
    LOGFILEMGR.DisableLogging();
    if (!StartEngine(argv[1], argv[2], "gamecore_saves"))
        return 1;
    {
        Engine::LuaHost lua(g_databases->m_kRules, Log);
        ICvGameContext1* context = StartDLL(lua, argv[2], "gamecore_saves");
        if (!context)
            return 1;
        const Ref<ICvGame1> game = Own(context->GetGame());
        Totals totals;
        if (argc > 3) {
            for (int i = 3; i < argc; ++i) {
                const std::wstring path(argv[i], argv[i] + std::strlen(argv[i]));
                std::printf("%s\n", argv[i]);
                SaveHeader header;
                FFileStream file;
                Check(file.Open(path.c_str()) && ReadSaveHeader(file, header), "the save opens");
                Saves::Load(path);
                Check(game->IsFinalInitialized() && game->GetGameTurn() == header.turn, "the save loads");
                EnterGameView();
                g_sum = g_noSum;
                PlayUntil(game->GetGameTurn() + 3, totals);
            }
        } else {
            StartFixedGame(context);
            PlayUntil(30, totals);
            const std::wstring quick = GetGameCoreOwner().m_sUserFolder + L"Saves\\single\\quick\\QuickSave.Civ5Save";
            FFILESYSTEM.Delete(quick.c_str());
            gDLL->QuickSave();
            Check(FFILESYSTEM.GetLength(quick.c_str()) > 0, "the quick save");
            const unsigned int sum = g_sum;
            PlayUntil(40, totals);
            const unsigned int expected = g_sum;

            gDLL->QuickLoad();
            Check(game->GetGameTurn() == 30 && game->IsFinalInitialized(), "the quick save loads");
            EnterGameView();
            g_sum = sum;
            PlayUntil(40, totals);
            Check(g_sum == expected, "the loaded game goes on the same");
        }
        context->Uninit();
    }
    return Finish("Saves");
}
