// The engine's logs. Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "FIFile.h"
#include "FILogFile.h"
#include <cstdarg>
#include <string>
#include <vector>

// 00468360. On only if LoggingEnabled is set in config.ini, which isn't read yet.
static bool s_bEnabled = false;
// 06027728. The engine changes it to the player's own folder.
static const wchar_t* const s_szFolder = L"log\\";

class FLogFile : public FILogFile {
public:
    // 00467ac0
    explicit FLogFile(const std::wstring& name) : m_uiFlags(0), m_pFile(nullptr), m_sName(name)
    {
        InitializeCriticalSection(&m_kLock);
        if (s_bEnabled)
            FLogFile::Open();
    }
    // 00467b40
    ~FLogFile() override
    {
        if (s_bEnabled)
            FLogFile::Close();
        DeleteCriticalSection(&m_kLock);
    }

    // 004681a0 - 004682b0
    void Msg(const TCHAR* format, ...) override
    {
        va_list arguments;
        va_start(arguments, format);
        Write("", format, arguments);
        va_end(arguments);
    }
    void DebugMsg(const TCHAR* format, ...) override
    {
        va_list arguments;
        va_start(arguments, format);
        Write("DBG: ", format, arguments);
        va_end(arguments);
    }
    void WarningMsg(const TCHAR* format, ...) override
    {
        va_list arguments;
        va_start(arguments, format);
        Write("WRN: ", format, arguments);
        va_end(arguments);
    }
    void ErrorMsg(const TCHAR* format, ...) override
    {
        va_list arguments;
        va_start(arguments, format);
        Write("ERR: ", format, arguments);
        va_end(arguments);
    }

    void SetFlags(uint flags) override { m_uiFlags = flags; }
    uint GetFlags() const override { return m_uiFlags; }
    // 00468310: only makes room for longer lines
    void SetBufSize(int) override {}
    LPCWSTR GetFileName() const override { return m_sName.c_str(); }

    // 00467d60
    void Close() override
    {
        if (!s_bEnabled)
            return;
        EnterCriticalSection(&m_kLock);
        CloseFile();
        LeaveCriticalSection(&m_kLock);
    }
    // 00467c90
    void Open() override
    {
        if (!s_bEnabled)
            return;
        EnterCriticalSection(&m_kLock);
        if (!m_pFile)
            m_pFile = FFILESYSTEM.Create(m_sName.c_str(), FIFile::modeWrite, 0, 0);
        LeaveCriticalSection(&m_kLock);
    }
    // 00467dc0
    void Archive(LPCWSTR name) override
    {
        if (!s_bEnabled)
            return;
        EnterCriticalSection(&m_kLock);
        if (m_pFile) {
            CloseFile();
            MoveFileW(Path(m_sName).c_str(), Path(name).c_str());
        }
        LeaveCriticalSection(&m_kLock);
        Open();
    }

private:
    static std::wstring Path(std::wstring name)
    {
        for (wchar_t& c : name)
            c = c == L'/' ? L'\\' : c;
        return name;
    }

    void CloseFile()
    {
        if (!m_pFile)
            return;
        if (m_pFile->IsOpen())
            m_pFile->Close();
        delete m_pFile;
        m_pFile = nullptr;
    }

    // 00467e50. Its other output, to a console, does nothing in the game.
    void Write(const char* kind, const char* format, va_list arguments)
    {
        if (!s_bEnabled)
            return;
        EnterCriticalSection(&m_kLock);
        FStringA text;
        text.FormatV(format, arguments);
        std::string line = std::string(kind) + text.c_str();
        if (!(m_uiFlags & kDontTimeStamp)) {
            FStringA time;
            time.Format("[%.3f] ", GetTickCount() * 0.001);
            line.insert(0, time.c_str());
        }
        if (m_pFile && m_pFile->IsOpen())
            WriteLine(line);
        LeaveCriticalSection(&m_kLock);
    }

    // 00484670, 00484770
    void WriteLine(std::string line)
    {
        if (line.empty() || line.back() != '\n')
            line += '\n';
        std::string bytes;
        for (char c : line) {
            if (c == '\n')
                bytes += "\r\n";
            else if (c != '\r')
                bytes += c;
        }
        m_pFile->Write(bytes.data(), static_cast<uint>(bytes.size()));
    }

    uint m_uiFlags;
    FIFile* m_pFile;
    std::wstring m_sName;
    CRITICAL_SECTION m_kLock;
};

class FLogFileMgr : public FILogFileMgr {
public:
    // 00467c30
    ~FLogFileMgr() override
    {
        for (FLogFile* log : m_kLogs)
            delete log;
    }

    // 004683e0
    void EnableLogging() override
    {
        if (s_bEnabled)
            return;
        s_bEnabled = true;
        for (FLogFile* log : m_kLogs)
            log->Open();
    }
    // 00468420
    void DisableLogging() override
    {
        if (!s_bEnabled)
            return;
        for (FLogFile* log : m_kLogs)
            log->Close();
        s_bEnabled = false;
    }

    // 004686c0
    FILogFile* GetLog(LPCWSTR name, uint flags, const TCHAR* title) override
    {
        const std::wstring path = std::wstring(s_szFolder) + name;
        const auto found = Find(path);
        if (found != m_kLogs.end())
            return *found;
        FLogFile* log = new FLogFile(path);
        log->SetFlags(log->GetFlags() | flags);
        m_kLogs.push_back(log);
        if (title)
            log->Msg(title);
        return log;
    }
    // 00468500
    FILogFile* GetLog(LPCSTR name, uint flags, const TCHAR* title) override
    {
        std::wstring wide(std::strlen(name) + 1, L'\0');
        MultiByteToWideChar(CP_ACP, 0, name, -1, &wide[0], static_cast<int>(wide.size()));
        return GetLog(wide.c_str(), flags, title);
    }

    // 00468910
    bool DeleteLog(FILogFile* log) override
    {
        const auto found = std::find(m_kLogs.begin(), m_kLogs.end(), log);
        if (found == m_kLogs.end())
            return false;
        delete *found;
        m_kLogs.erase(found);
        return true;
    }
    // 00468860
    bool DeleteLog(LPCWSTR name) override
    {
        const auto found = Find(std::wstring(s_szFolder) + name);
        return found != m_kLogs.end() && (DeleteLog(*found), true);
    }

    // 00467c80
    bool IsLoggingEnabled() override { return s_bEnabled; }

private:
    // 00468970
    std::vector<FLogFile*>::iterator Find(const std::wstring& path)
    {
        return std::find_if(m_kLogs.begin(), m_kLogs.end(),
            [&](FLogFile* log) { return _wcsicmp(log->GetFileName(), path.c_str()) == 0; });
    }

    std::vector<FLogFile*> m_kLogs;
};

// 00468340
FILogFileMgr& FILogFileMgr::GetInstance()
{
    static FLogFileMgr* const logs = new FLogFileMgr;
    return *logs;
}
