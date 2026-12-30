// The engine's file system: plain files only, not the archives. Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "FIFile.h"
#include "FFileSystem.h"
#include "not_ported.h"
#include <string>

static std::wstring WindowsPath(const wchar_t* path)
{
    std::wstring text(path);
    for (wchar_t& c : text)
        c = c == L'/' ? L'\\' : c;
    return text;
}

// 0048ff40, with the folder part from 0046c8b0
static void MakeFolders(const std::wstring& file)
{
    size_t end = file.rfind(L'\\');
    if (end == std::wstring::npos)
        return;
    const std::wstring folder = file.substr(0, end + 1);
    if (GetFileAttributesW(folder.c_str()) != INVALID_FILE_ATTRIBUTES)
        return;
    size_t start = folder.find(L':') + 1; // 0 if there is no drive
    while (start < folder.size() && folder[start] == L'\\')
        ++start;
    while ((end = folder.find(L'\\', start)) != std::wstring::npos) {
        start = end + 1;
        CreateDirectoryW(folder.substr(0, start).c_str(), nullptr);
    }
}

class FFile : public FIFile {
public:
    FFile() : m_hFile(nullptr), m_eMode(modeRead), m_uiLength(0), m_uiPosition(0) {}
    // 00489780
    ~FFile() override { FFile::Close(); }

    FileErr Open(const char*, OpenMode, dword, uint) override { NotPorted("FFile::Open with a narrow name"); }

    // 00461dd0, then 0046cf80 and 0046d1f0
    FileErr Open(const wchar* name, OpenMode mode, dword flags, uint bufferSize) override
    {
        if (IsOpen())
            Close();
        if (!name)
            return FILE_NOTFOUND;
        if (bufferSize > 0 || (flags & FFILE_FLAG_BIG_ENDIAN))
            NotPorted("FFile::Open with a buffer or big-endian");
        m_uiPosition = 0;
        m_sName = WindowsPath(name);
        if (m_sName.empty())
            return FILE_NOTFOUND;
        m_eMode = mode;
        if (mode == modeWrite)
            MakeFolders(m_sName);

        DWORD access, share, creation;
        switch (mode) {
        case modeRead:
            access = GENERIC_READ;
            share = FILE_SHARE_READ | FILE_SHARE_WRITE;
            creation = OPEN_EXISTING;
            break;
        case modeWrite:
            access = GENERIC_READ | GENERIC_WRITE;
            share = FILE_SHARE_READ;
            creation = CREATE_ALWAYS;
            break;
        case modeEdit:
            access = GENERIC_READ | GENERIC_WRITE;
            share = FILE_SHARE_READ;
            creation = OPEN_ALWAYS;
            break;
        default:
            return FILE_NOTFOUND;
        }
        const DWORD use = flags & 2 ? FILE_FLAG_RANDOM_ACCESS : FILE_FLAG_SEQUENTIAL_SCAN;
        HANDLE file = CreateFileW(m_sName.c_str(), access, share, nullptr, creation, use | FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return FILE_NOTFOUND;
        m_hFile = file;
        m_uiLength = GetFileSize(m_hFile, nullptr);
        return FILE_OK;
    }

    // 00461ba0, 0046cc70
    FileErr Close() override
    {
        if (m_hFile) {
            CloseHandle(m_hFile);
            m_hFile = nullptr;
            m_sName.clear();
        }
        return FILE_OK;
    }

    const wchar_t* GetFileName() override { return m_sName.c_str(); }

    // 0043c900
    byte* GetViewCaret() const override { return nullptr; }
    byte* GetViewEnd() const override { return nullptr; }
    byte* GetViewPtr() const override { return nullptr; }

    uint GetLength() const override { return m_uiLength; }
    // 0046d520
    void SetLength(uint size) override
    {
        if (!m_hFile)
            return;
        Seek(size, begin);
        SetEndOfFile(m_hFile);
        Seek(0, begin);
        m_uiLength = GetFileSize(m_hFile, nullptr);
    }

    bool IsOpen() const override { return m_hFile != nullptr; }
    bool IsMapped() const override { return false; }

    // 0046d460
    uint Seek(long offset, SeekMode origin) override
    {
        if (!m_hFile)
            return 0;
        if (origin == begin && static_cast<uint>(offset) == m_uiPosition)
            return m_uiPosition;
        const DWORD position = SetFilePointer(m_hFile, offset, nullptr, origin);
        m_uiPosition = position != INVALID_SET_FILE_POINTER ? position : GetLength();
        return m_uiPosition;
    }
    uint SeekToBegin() override { return Seek(0, begin); }
    uint SeekToEnd() override { return Seek(0, end); }
    uint GetPosition() override { return Seek(0, current); }
    void Rewind() override { SeekToBegin(); }
    // 004442b0
    bool IsEOF() override { return GetPosition() >= GetLength(); }

    // 00464630, 0046d300
    uint Read(void* data, uint size) override
    {
        if (!m_hFile)
            return 0;
        DWORD done = size;
        const BOOL ok = ReadFile(m_hFile, data, size, &done, nullptr);
        m_uiPosition += done;
        return ok ? done : 0;
    }
    // 0046d380, 0046d3c0
    uint Write(const void* data, uint size) override
    {
        if (!m_hFile)
            return 0;
        DWORD done = size;
        const BOOL ok = WriteFile(m_hFile, data, size, &done, nullptr);
        if (ok)
            m_uiLength = GetFileSize(m_hFile, nullptr);
        m_uiPosition += done;
        return ok ? done : 0;
    }
    // 0046d4d0
    uint Flush() override { return 0; }

private:
    HANDLE m_hFile;
    std::wstring m_sName;
    OpenMode m_eMode;
    uint m_uiLength;
    uint m_uiPosition;
};

FIFile* FFileSystem::Create(const char*, FIFile::OpenMode, dword, uint) { NotPorted("FFileSystem::Create with a narrow name"); }
// 00486a00, 00461b30
FIFile* FFileSystem::Create(const wchar* name, FIFile::OpenMode mode, dword flags, uint bufferSize)
{
    FFile* file = new FFile;
    if (name)
        file->Open(name, mode, flags, bufferSize);
    return file;
}

FileErr FFileSystem::Delete(const char*) { NotPorted("FFileSystem::Delete with a narrow name"); }
// 0046db20
FileErr FFileSystem::Delete(const wchar* name)
{
    return DeleteFileW(WindowsPath(name).c_str()) ? FILE_OK : FILE_NOTFOUND;
}

FileErr FFileSystem::ReadAll(const char*, byte**, size_t*, dword) { NotPorted("FFileSystem::ReadAll"); }
FileErr FFileSystem::ReadAll(const wchar*, byte**, size_t*, dword) { NotPorted("FFileSystem::ReadAll"); }
FileErr FFileSystem::ReadAll(const char*, byte**, size_t*, dword, FIFile::Allocator&) { NotPorted("FFileSystem::ReadAll"); }
FileErr FFileSystem::ReadAll(const wchar*, byte**, size_t*, dword, FIFile::Allocator&) { NotPorted("FFileSystem::ReadAll"); }
bool FFileSystem::Exist(const char*) { NotPorted("FFileSystem::Exist"); }
bool FFileSystem::Exist(const wchar*) { NotPorted("FFileSystem::Exist"); }
uint FFileSystem::GetLength(const char*) { NotPorted("FFileSystem::GetLength"); }
uint FFileSystem::GetLength(const wchar*) { NotPorted("FFileSystem::GetLength"); }
FFileTimestamp FFileSystem::GetLastWriteTime(const char*) { NotPorted("FFileSystem::GetLastWriteTime"); }
FFileErrorHandler* FFileSystem::GetErrorHandler() { NotPorted("FFileSystem::GetErrorHandler"); }
bool FFileSystem::IsFileCatalogEnabled() { NotPorted("FFileSystem::IsFileCatalogEnabled"); }

// 00486920
FFileSystem& FFileSystem::GetInstance()
{
    static FFileSystem files;
    return files;
}
FIFileSystem& FIFileSystem::GetInstance() { return FFileSystem::GetInstance(); }
