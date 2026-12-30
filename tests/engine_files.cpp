// Checks the engine's file system and logs. Takes a folder to write to; logs go to the current one.
#include "CvGameCoreDLLPCH.h"
#include "FIFile.h"
#include "FILogFile.h"
#include <cstdio>

static bool g_passed = true;
static void Check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        g_passed = false;
    }
}

static std::string ReadText(const wchar_t* name)
{
    byte* data = nullptr;
    size_t size = 0;
    std::string text;
    if (FFILESYSTEM.ReadAll(name, &data, &size) == FILE_OK && data)
        text.assign(reinterpret_cast<char*>(data), size);
    delete[] data;
    return text;
}

static void CheckFiles(const std::string& folder)
{
    FIFileSystem& files = FFILESYSTEM;
    const std::string name = folder + "/new/file.txt";
    FIFile* file = files.Create(name.c_str(), FIFile::modeWrite);
    Check(file->IsOpen() && file->Write("12345", 5) == 5, "writes a file in a new folder");
    delete file;

    Check(files.Exist(name.c_str()) && !files.Exist((folder + "/none.txt").c_str()), "Exist");
    Check(files.Exist((folder + "/new").c_str()), "Exist finds folders");
    Check(files.GetLength(name.c_str()) == 5 && files.GetLength((folder + "/none.txt").c_str()) == 0, "GetLength");
#ifdef _WIN32
    const FFileTimestamp none = FILETIME();
    Check(files.GetLastWriteTime(name.c_str()) > none, "GetLastWriteTime");
#endif

    byte* data = nullptr;
    size_t size = 0;
    Check(files.ReadAll(name.c_str(), &data, &size) == FILE_OK && size == 5 && memcmp(data, "12345", 5) == 0, "ReadAll");
    delete[] data;
    Check(files.ReadAll((folder + "/none.txt").c_str(), &data, &size) != FILE_OK && !data && size == 0, "ReadAll without a file");

    struct : FIFile::Allocator {
        byte* Allocate(const uint count) override { return count <= sizeof(bytes) ? bytes : nullptr; }
        void Delete(byte*) override {}
        byte bytes[8];
    } allocator;
    Check(files.ReadAll(name.c_str(), &data, &size, 0, allocator) == FILE_OK && data == allocator.bytes, "ReadAll into given memory");

    Check(files.Delete(name.c_str()) == FILE_OK && !files.Exist(name.c_str()), "Delete");
    Check(files.Delete(name.c_str()) != FILE_OK, "Delete without a file");
}

// Reads and writes in uneven pieces, with and without a buffer.
static void CheckBuffer(const std::string& folder)
{
    FIFileSystem& files = FFILESYSTEM;
    const std::string name = folder + "/buffer.bin";
    std::string bytes;
    for (int i = 0; i < 5000; ++i)
        bytes += static_cast<char>(i * 7 + i / 256);

    for (uint buffer : {0u, 1u, 64u, 1000u, 32768u}) {
        FIFile* file = files.Create(name.c_str(), FIFile::modeWrite, 0, buffer);
        uint written = 0;
        for (uint size = 1; written < bytes.size(); size = size * 3 % 1777 + 1)
            written += file->Write(&bytes[written], std::min<uint>(size, static_cast<uint>(bytes.size()) - written));
        Check(file->GetPosition() == bytes.size(), "position while writing");
        delete file;
        Check(files.GetLength(name.c_str()) == bytes.size(), "everything is written");

        file = files.Create(name.c_str(), FIFile::modeRead, 0, buffer);
        std::string back(bytes.size(), '\0');
        uint read = 0;
        for (uint size = 1; read < back.size() && !file->IsEOF(); size = size * 3 % 1777 + 1)
            read += file->Read(&back[read], std::min<uint>(size, static_cast<uint>(back.size()) - read));
        Check(back == bytes && file->IsEOF(), "everything is read");

        char c = 0;
        Check(file->Seek(-10, FIFile::end) == 4990 && file->Read(&c, 1) == 1 && c == bytes[4990], "Seek from the end");
        Check(file->Seek(5, FIFile::current) == 4996 && file->Read(&c, 1) == 1 && c == bytes[4996], "Seek from here");
        Check(file->Seek(3, FIFile::begin) == 3 && file->Read(&c, 1) == 1 && c == bytes[3], "Seek from the start");
        delete file;
    }
    files.Delete(name.c_str());
}

static void CheckLogs()
{
    FILogFileMgr& logs = LOGFILEMGR;
    FIFileSystem& files = FFILESYSTEM;
    const wchar_t* const path = L"log\\port_test.log";
    const wchar_t* const old = L"log\\port_test_old.log";
    files.Delete(path);
    files.Delete(old);

    Check(!logs.IsLoggingEnabled(), "logging is off at the start");
    FILogFile* log = logs.GetLog("port_test.log", FILogFile::kDontTimeStamp);
    log->Msg("not written");
    Check(!files.Exist(path), "nothing is written while logging is off");

    logs.EnableLogging();
    Check(logs.GetLog(L"PORT_TEST.log", 0) == log, "names match in any case");
    log->Msg("%d %s %.2f", 7, "units", 1.5);
    log->ErrorMsg("two\nlines\r\n");
    log->Archive(old);
    Check(ReadText(old) == "7 units 1.50\r\nERR: two\r\nlines\r\n", "lines are written as the original writes them");
    log->SetFlags(0);
    log->WarningMsg("%s", "late");
    logs.DisableLogging();

    double seconds;
    char rest[16] = "";
    Check(sscanf(ReadText(path).c_str(), "[%lf] WRN: %15s", &seconds, rest) == 2 && !strcmp(rest, "late"), "lines get the time");
    Check(logs.DeleteLog(L"port_test.log") && !logs.DeleteLog(L"port_test.log"), "DeleteLog");
    files.Delete(path);
    files.Delete(old);
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    CheckFiles(argv[1]);
    CheckBuffer(argv[1]);
    CheckLogs();
    FStringA text;
    text.Format("%s-%03d", "a", 5);
    Check(text == "a-005", "FStringA::Format");
    text.Format("%s", "");
    Check(text.IsEmpty(), "FStringA::Format with nothing to write");
    if (g_passed)
        std::printf("All checks passed\n");
    return g_passed ? 0 : 1;
}
