// Checks the engine's list of files and its archives. Takes a folder to write to, and optionally the game's folder.
#include "CvGameCoreDLLPCH.h"
#include "FIFile.h"
#include "FILogFile.h"
#include "engine_catalog.h"
#include <algorithm>
#include <cstdio>
#include <set>
#include <unistd.h>

static bool g_passed = true;
static void Check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        g_passed = false;
    }
}

static void Write(const std::string& path, const std::string& text)
{
    FIFile* file = FFILESYSTEM.Create(path.c_str(), FIFile::modeWrite);
    file->Write(text.data(), static_cast<uint>(text.size()));
    delete file;
}

static std::string ReadText(const char* name)
{
    byte* data = nullptr;
    size_t size = 0;
    std::string text;
    if (FFILESYSTEM.ReadAll(name, &data, &size) == FILE_OK && data)
        text.assign(reinterpret_cast<char*>(data), size);
    delete[] data;
    return text;
}

static std::string Number(uint value, bool bigEndian)
{
    std::string bytes;
    for (int i = 0; i < 4; ++i)
        bytes += static_cast<char>(value >> 8 * (bigEndian ? 3 - i : i));
    return bytes;
}

static std::string MakeArchive(const std::vector<std::pair<std::string, std::string>>& files, bool bigEndian)
{
    size_t offset = 14;
    for (const auto& file : files)
        offset += 20 + (file.first.size() + 3) / 4 * 4;
    std::string head = Number(6, false) + "FPK_" + '\0' + (bigEndian ? '\1' : '\0') + Number(static_cast<uint>(files.size()), false);
    std::string data;
    for (const auto& file : files) {
        head += Number(static_cast<uint>(file.first.size()), bigEndian) + file.first + std::string((4 - file.first.size() % 4) % 4, '\0');
        head += std::string(8, '\7') + Number(static_cast<uint>(file.second.size()), bigEndian);
        head += Number(static_cast<uint>(offset + data.size()), bigEndian);
        data += file.second;
    }
    return head + data;
}

static void CheckArchives(const std::string& folder)
{
    const std::string archive = folder + "\\a.FPK";
    Write(archive, MakeArchive({{"One.txt", "first"}, {"two.xml", "second"}, {"shared.txt", "packed"}}, false));
    Write(folder + "\\big.fpk", MakeArchive({{"swapped.bin", "swap"}, {"One.txt", "later"}}, true));
    Write(folder + "\\bad.fpk", "not an archive");
    Write(folder + "\\loose\\shared.txt", "loose");
    Write(folder + "\\loose\\deep\\alone.txt", "alone");
    Write(folder + "\\loose\\skipped\\hidden.txt", "hidden");

    Check(ReadText("one.txt").empty() && !FFILESYSTEM.IsFileCatalogEnabled(), "nothing is found without a list");
    FileList& files = StartFileLists();
    Check(FFILESYSTEM.IsFileCatalogEnabled(), "IsFileCatalogEnabled");
    Check(files.OpenArchive(archive.c_str(), 0) == 3, "OpenArchive");
    Check(files.OpenArchive(archive.c_str(), 0) == 0, "an archive is only opened once");
    Check(files.OpenArchive((folder + "\\bad.fpk").c_str(), 0) == 0 && files.OpenArchive("none.fpk", 0) == 0, "what isn't an archive");
    Check(files.OpenArchive((folder + "\\big.fpk").c_str(), 0) == 1 && ReadText("swapped.bin") == "swap", "big-endian archives");
    Check(ReadText("ONE.TXT") == "first" && ReadText("any/where\\one.txt") == "first", "files are found by name alone");
    Check(FFILESYSTEM.Exist("two.xml") && FFILESYSTEM.GetLength("two.xml") == 6 && !FFILESYSTEM.Exist("three.xml"), "Exist and GetLength");

    FIFile* file = FFILESYSTEM.Create("shared.txt");
    char text[8] = "";
    Check(file->IsOpen() && file->GetLength() == 6 && file->Seek(-3, FIFile::end) == 3 && file->Read(text, 8) == 3 && !strcmp(text, "ked"), "Seek and Read");
    Check(file->IsEOF() && file->Read(text, 1) == 0 && file->Seek(-9, FIFile::current) == 0 && file->Seek(99, FIFile::begin) == 6, "the ends of a file");
    Check(!wcscmp(file->GetFileName(), L"shared.txt") && file->Write("x", 1) == 0, "GetFileName, and no writing");
    delete file;
    FIFile* edit = FFILESYSTEM.Create("one.txt", FIFile::modeWrite);
    Check(!edit->IsOpen(), "files in archives only open to be read");
    delete edit;

    const std::string loose = folder + "\\loose";
    files.AddFolder(loose.c_str(), PRIORITY_OVER_LOOSE, "*\\SKIPPED\\*;*\\none\\*", nullptr);
    Check(ReadText("shared.txt") == "packed" && ReadText("alone.txt") == "alone" && !FFILESYSTEM.Exist("hidden.txt"), "AddFolder");
    Check(files.AddFile((loose + "\\shared.txt").c_str(), PRIORITY_KNOWN_ONLY) == 0, "without a priority the first file stays");
    files.AddFolder(loose.c_str(), PRIORITY_OVER_LOOSE, nullptr, "*.txt;*.xml");
    Check(ReadText("shared.txt") == "loose" && ReadText("hidden.txt") == "hidden", "files that always replace");
    Check(files.AddFile((folder + "\\loose\\s*.txt").c_str(), PRIORITY_OVER_ARCHIVED) == 0, "loose files stay over archived ones");
    Check(files.AddFile((folder + "\\bad.fpk").c_str(), PRIORITY_KNOWN_ONLY) == 0, "names that have to be known");

    FileList* extra = CreateFileList();
    Check(extra->OpenArchive((folder + "\\big.fpk").c_str(), 0) == 2 && ReadText("one.txt") == "later", "the newest list comes first");
    std::vector<std::string> names;
    Check(FindListedFiles(names, "one.*;*.XML") == 3, "FindListedFiles");
    ReleaseFileList(extra);
    Check(ReadText("one.txt") == "first", "ReleaseFileList");
    // Archives are as old as the file here, so the file replaces what is in one.
    Check(files.AddFile((loose + "\\deep\\alone.txt").c_str(), PRIORITY_OVER_ARCHIVED | PRIORITY_OVER_ALL) == 0, "loose files stay if only archives are replaced");
    Write(folder + "\\new\\one.txt", "newer");
    Check(files.AddFile((folder + "\\new\\one.txt").c_str(), PRIORITY_OVER_ARCHIVED | PRIORITY_OVER_ALL) == 1 && ReadText("one.txt") == "newer", "newer files replace archived ones");
    CloseFileLists();
    Check(!FFILESYSTEM.Exist("two.xml"), "CloseFileLists");
}

// The list of low leader textures also takes files from folders that the main list skips.
static void CheckLowTextures(const std::string& folder)
{
    Write(folder + "\\low\\Resource\\DX9_LOW\\MiscTexturesDX9Low.fpk", MakeArchive({{"scene.dds", "low"}}, false));
    Write(folder + "\\low\\Assets\\Scenarios\\scene.dds", "loose");
    Write(folder + "\\low\\Assets\\Scenarios\\other.dds", "other");
    char before[MAX_PATH];
    if (!getcwd(before, sizeof(before)) || chdir((folder + "/low").c_str()) != 0) {
        Check(false, "the folder for low textures");
        return;
    }
    OpenGameFiles(true, true);
    Check(ReadText("scene.dds") == "loose" && ReadText("other.dds").empty(), "low textures in skipped folders");
    CloseFileLists();
    Check(chdir(before) == 0, "the folder from before");
}

// Prints a checksum of the list in its order, so both targets can be compared.
static void CheckGame(const char* game)
{
    if (chdir(game) != 0) {
        Check(false, "the game's folder");
        return;
    }
    std::set<std::pair<std::wstring, uint>> checked;
    for (const bool low : {false, true}) {
        OpenGameFiles(false, low);
        std::vector<const FileEntry*> files;
        const int count = FindListedFiles(files, nullptr);
        uint sum = 0, archived = 0, bad = 0, textures = 0;
        for (const FileEntry* entry : files) {
            const std::wstring path = GetEntryPath(*entry);
            // The web's checksum of a name with other letters differs.
            if (std::all_of(path.begin(), path.end(), [](wchar_t c) { return c < 128; }))
                sum = sum * 31 + entry->m_uiName + entry->m_uiSize * 7 + entry->m_uiOffset;
            archived += entry->m_uiOffset != 0;
        }
        // Disks are faster in this order.
        std::vector<const FileEntry*> sorted(files);
        std::sort(sorted.begin(), sorted.end(), [](const FileEntry* a, const FileEntry* b) {
            return std::make_pair(a->m_uiFolder, a->m_uiOffset) < std::make_pair(b->m_uiFolder, b->m_uiOffset);
        });
        for (const FileEntry* entry : sorted) {
            if (entry->m_uiOffset == 0 || !checked.insert({GetEntryPath(*entry), entry->m_uiOffset}).second)
                continue;
            Archive* archive = FindArchive(*entry);
            if (!archive) {
                ++bad;
                continue;
            }
            // The first and last bytes of every file have to be there.
            char mark[4];
            uint position = 0;
            const bool texture = ReadArchived(*archive, *entry, position, mark, 4) == 4 && !memcmp(mark, "DDS ", 4);
            textures += texture;
            position = entry->m_uiSize - 1;
            bad += ReadArchived(*archive, *entry, position, mark, 4) != 1;
            const std::wstring path = GetEntryPath(*entry);
            bad += !texture && path.size() > 4 && !_wcsicmp(path.c_str() + path.size() - 4, L".dds");
        }
        std::printf("%d files, %u in archives, %u textures, %u bad, %08x\n", count, archived, textures, bad, sum);
        Check(archived > 10000 && bad == 0, "the game's archives");
        std::vector<const FileEntry*> scripts;
        Check(FindListedFiles(scripts, "*.lua") > 100, "the game's scripts");
        for (size_t i = 0; i < 3; ++i)
            std::printf("%ls\n", GetEntryPath(*scripts[i]).c_str());
        Check(ReadText("CIV5Units.xml").find("<GameData>") != std::string::npos, "the game's rules are found by name");
    }
    CloseFileLists();
}

int main(int argc, char** argv)
{
    if (argc < 2)
        return 2;
    LOGFILEMGR.DisableLogging();
    CheckArchives(argv[1]);
    CheckLowTextures(argv[1]);
    if (argc > 2)
        CheckGame(argv[2]);
    if (g_passed)
        std::printf("All checks passed\n");
    return g_passed ? 0 : 1;
}
