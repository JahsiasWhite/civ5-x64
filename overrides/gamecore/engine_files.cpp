// The engine's file system. Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "FIFile.h"
#include "FFileSystem.h"
#include "FFileStream.h"
#include "engine_catalog.h"
#include "engine_settings.h"
#include "not_ported.h"
#include <cstring>
#include <string>
#include <vector>

// f_0048ff40, with the folder part from 0046c8b0
void MakeFolders(const std::wstring& file)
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

// 06027710
static struct OpenLock {
    OpenLock() { InitializeCriticalSection(&m_kLock); }
    ~OpenLock() { DeleteCriticalSection(&m_kLock); }
    CRITICAL_SECTION m_kLock;
} s_kOpenLock;

class FFile : public FIFile {
public:
    FFile() : m_hFile(nullptr), m_pBuffer(nullptr), m_eMode(modeRead), m_uiLength(0), m_uiPosition(0), m_pArchive(nullptr), m_pEntry(nullptr) {}
    // 00489780
    ~FFile() override { FFile::Close(); }

    // 00461c10: the same as below
    FileErr Open(const char* name, OpenMode mode, dword flags, uint bufferSize) override
    {
        return Open(name ? Wide(name).c_str() : nullptr, mode, flags, bufferSize);
    }

    // 00461dd0
    FileErr Open(const wchar* name, OpenMode mode, dword flags, uint bufferSize) override
    {
        EnterCriticalSection(&s_kOpenLock.m_kLock);
        if (IsOpen())
            Close();
        const FileErr error = name ? Find(name, mode, flags, bufferSize) : FILE_NOTFOUND;
        LeaveCriticalSection(&s_kOpenLock.m_kLock);
        return error;
    }

    // 0046cf80, 0046d1f0: not through the list
    FileErr OpenOnDisk(const wchar* name, OpenMode mode, dword flags, uint bufferSize)
    {
        if ((flags & FFILE_FLAG_BIG_ENDIAN) || (bufferSize > 0 && mode == modeRead && (flags & 1)))
            NotPorted("FFile::Open for big-endian files, or for reading ahead");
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
        if (bufferSize > 0 && mode != modeEdit)
            m_pBuffer = new Buffer(*this, bufferSize);
        return FILE_OK;
    }

    // 00461ba0, 0046cc70
    FileErr Close() override
    {
        if (m_pEntry) {
            m_pEntry = nullptr;
            m_pArchive = nullptr;
            m_uiPosition = 0;
            m_sName.clear();
            return FILE_OK;
        }
        delete m_pBuffer;
        m_pBuffer = nullptr;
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

    // 00482880
    uint GetLength() const override { return m_pEntry ? m_pEntry->m_uiSize : m_uiLength; }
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

    // 00482860
    bool IsOpen() const override { return m_pEntry || m_hFile; }
    bool IsMapped() const override { return false; }

    // 004828a0, 0046d460
    uint Seek(long offset, SeekMode origin) override
    {
        if (m_pEntry)
            return SeekEntry(offset, origin);
        if (!m_hFile)
            return 0;
        if (m_pBuffer)
            return m_pBuffer->Seek(offset, origin);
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

    // 00464630, 0046d2c0
    uint Read(void* data, uint size) override
    {
        if (m_pEntry)
            return ReadArchived(*m_pArchive, *m_pEntry, m_uiPosition, data, size);
        if (!m_hFile)
            return 0;
        return m_pBuffer ? m_pBuffer->Read(static_cast<byte*>(data), size) : ReadNow(data, size);
    }
    // 0046d380
    uint Write(const void* data, uint size) override
    {
        if (!m_hFile)
            return 0;
        return m_pBuffer ? m_pBuffer->Write(static_cast<const byte*>(data), size) : WriteNow(data, size);
    }
    // 0046d4d0
    uint Flush() override { return m_eMode == modeWrite && m_pBuffer ? m_pBuffer->Flush() : 0; }

    FILETIME WriteTime() const
    {
        FILETIME time = {};
        GetFileTime(m_hFile, nullptr, nullptr, &time);
        return time;
    }

private:
    // The middle of 00461dd0: folders the list doesn't cover are tried first, then the list, by the name alone.
    FileErr Find(const wchar* name, OpenMode mode, dword flags, uint bufferSize)
    {
        const std::string path = Narrow(name);
        const bool folder = HasFolder(path.c_str());
        const bool listed = folder && IsListedFolder(path.c_str());
        if (folder && !listed) {
            const FileErr error = OpenOnDisk(name, mode, flags | 4, bufferSize);
            if (error == FILE_OK || !GetMainFileList())
                return error;
        }
        Archive* archive;
        const FileEntry* entry = FindFileEntry(path.c_str(), &archive);
        if (!entry)
            return OpenOnDisk(name, mode, flags, bufferSize);
        const FileErr error = OpenEntry(*entry, archive, mode, flags, bufferSize);
        if (m_pArchive)
            m_sName = WindowsPath(name);
        return error;
    }

    // 00461f80
    FileErr OpenEntry(const FileEntry& entry, Archive* archive, OpenMode mode, dword flags, uint bufferSize)
    {
        m_pArchive = archive ? archive : FindArchive(entry);
        if (!m_pArchive)
            return OpenOnDisk(GetEntryPath(entry).c_str(), mode, flags, bufferSize);
        if (mode != modeRead)
            return FILE_BADMODE;
        m_eMode = mode;
        m_pEntry = &entry;
        m_uiPosition = 0;
        return FILE_OK;
    }

    // 00482d80
    uint SeekEntry(long offset, SeekMode origin)
    {
        const uint length = m_pEntry->m_uiSize;
        const uint back = 0u - static_cast<uint>(offset);
        switch (origin) {
        case begin:
            m_uiPosition = offset <= 0 ? 0 : std::min(static_cast<uint>(offset), length);
            break;
        case current:
            if (offset < 0)
                m_uiPosition = back >= m_uiPosition ? 0 : m_uiPosition - back;
            else
                m_uiPosition = std::min<uint>(m_uiPosition + offset, length);
            break;
        case end:
            m_uiPosition = offset >= 0 ? length : back > length ? 0 : length - back;
            break;
        }
        return m_uiPosition;
    }

    // 0046d300
    uint ReadNow(void* data, uint size)
    {
        DWORD done = size;
        const BOOL ok = ReadFile(m_hFile, data, size, &done, nullptr);
        m_uiPosition += done;
        return ok ? done : 0;
    }
    // 0046d3c0
    uint WriteNow(const void* data, uint size)
    {
        DWORD done = size;
        const BOOL ok = WriteFile(m_hFile, data, size, &done, nullptr);
        if (ok)
            m_uiLength = GetFileSize(m_hFile, nullptr);
        m_uiPosition += done;
        return ok ? done : 0;
    }

    // Bytes waiting to be read or written. 0046c9c0
    class Buffer {
    public:
        Buffer(FFile& file, uint size) : m_kFile(file), m_kBytes(size), m_uiFilled(0), m_uiAt(0) {}
        // 0046c950
        ~Buffer()
        {
            if (m_kFile.m_eMode == modeWrite)
                Flush();
        }

        // 00490670
        uint Read(byte* out, uint size)
        {
            uint done = 0;
            const uint waiting = m_uiFilled > m_uiAt ? m_uiFilled - m_uiAt : 0;
            if (size > waiting) {
                if (waiting > 0) {
                    memcpy(out, &m_kBytes[m_uiAt], waiting);
                    out += waiting;
                    done = waiting;
                    size -= waiting;
                    Flush();
                }
                if (m_uiAt != 0 && m_uiFilled >= m_uiAt)
                    Flush();
                if (m_uiFilled == 0) {
                    if (size > m_kBytes.size()) {
                        const uint count = m_kFile.ReadNow(out, size);
                        out += count;
                        done += count;
                        size -= count;
                    }
                    if (size == 0)
                        return done;
                    m_uiFilled = m_kFile.ReadNow(&m_kBytes[0], static_cast<uint>(m_kBytes.size()));
                    size = std::min(size, m_uiFilled);
                }
            }
            if (size > 0) {
                memcpy(out, &m_kBytes[m_uiAt], size);
                m_uiAt += size;
            }
            return done + size;
        }

        // 00490750
        uint Write(const byte* data, uint size)
        {
            uint done = 0;
            const uint capacity = static_cast<uint>(m_kBytes.size());
            const uint room = capacity - m_uiAt;
            if (size > room) {
                if (room > 0) {
                    memcpy(&m_kBytes[m_uiAt], data, room);
                    data += room;
                    size -= room;
                    done = room;
                    m_uiAt = capacity;
                }
                if (Flush() != capacity)
                    return 0;
                if (size >= capacity)
                    return m_kFile.WriteNow(data, size) + done;
            }
            if (size > 0) {
                memcpy(&m_kBytes[m_uiAt], data, size);
                m_uiAt += size;
            }
            return done + size;
        }

        // 00490630
        uint Flush()
        {
            uint done = 0;
            if (m_kFile.m_eMode == modeRead)
                m_uiFilled = 0;
            else if (m_uiAt > 0)
                done = m_kFile.WriteNow(&m_kBytes[0], m_uiAt);
            m_uiAt = 0;
            return done;
        }

        // 00490810
        uint Seek(long offset, SeekMode origin)
        {
            const uint now = m_kFile.m_uiPosition - m_uiFilled + m_uiAt;
            if (origin == current && offset == 0)
                return now;
            const uint target = Target(offset, origin, now);
            if (target == now)
                return target;
            const int at = static_cast<int>(m_uiAt - now + target);
            if (at >= 0 && static_cast<uint>(at) < m_uiFilled) {
                m_uiAt = at;
                return target;
            }
            Flush();
            const DWORD position = SetFilePointer(m_kFile.m_hFile, target, nullptr, begin);
            m_kFile.m_uiPosition = position != INVALID_SET_FILE_POINTER ? position : m_kFile.GetLength();
            return target;
        }

    private:
        // 004904d0
        uint Target(long offset, SeekMode origin, uint now) const
        {
            const bool reading = m_kFile.m_eMode == modeRead;
            uint last = m_kFile.GetLength();
            if (!reading && now > last)
                last = now;
            const uint back = 0u - static_cast<uint>(offset);
            switch (origin) {
            case begin:
                return offset <= 0 ? 0 : reading && static_cast<uint>(offset) > last ? last : offset;
            case current:
                if (offset > 0)
                    return reading && now + offset > last ? last : now + offset;
                return back > now ? 0 : now - back;
            case end:
                if (offset >= 0)
                    return last;
                return reading && back > last ? 0 : last - back;
            }
            return now;
        }

        FFile& m_kFile;
        std::vector<byte> m_kBytes;
        uint m_uiFilled;
        uint m_uiAt;
    };

    HANDLE m_hFile;
    Buffer* m_pBuffer;
    std::wstring m_sName;
    OpenMode m_eMode;
    uint m_uiLength;
    uint m_uiPosition;
    Archive* m_pArchive;
    const FileEntry* m_pEntry;
};

// 004869a0, 0045a220
FIFile* FFileSystem::Create(const char* name, FIFile::OpenMode mode, dword flags, uint bufferSize)
{
    FFile* file = new FFile;
    if (name)
        file->Open(name, mode, flags, bufferSize);
    return file;
}
// 00486a00, 00461b30
FIFile* FFileSystem::Create(const wchar* name, FIFile::OpenMode mode, dword flags, uint bufferSize)
{
    FFile* file = new FFile;
    if (name)
        file->Open(name, mode, flags, bufferSize);
    return file;
}

// 0046d990
FileErr FFileSystem::Delete(const char* name) { return Delete(Wide(name).c_str()); }
// 0046db20
FileErr FFileSystem::Delete(const wchar* name)
{
    return DeleteFileW(WindowsPath(name).c_str()) ? FILE_OK : FILE_NOTFOUND;
}

// 00486d50, 00486e50
template <class Char>
static FileErr ReadFileInto(const Char* name, byte** data, size_t* size, dword flags, FIFile::Allocator& allocator)
{
    FFile file;
    const FileErr error = file.Open(name, FIFile::modeRead, flags, 0);
    byte* bytes = nullptr;
    uint length = 0;
    if (error == FILE_OK) {
        length = file.GetLength();
        if (length) {
            bytes = allocator.Allocate(length);
            if (bytes && file.Read(bytes, length) == 0)
                allocator.Delete(bytes);
            file.Close();
        }
    }
    if (data)
        *data = bytes;
    if (size)
        *size = length;
    return error;
}

// 00486a90, 00486bf0: the same with the engine's own memory, and nothing handed out if the reading fails
template <class Char> static FileErr ReadFileInto(const Char* name, byte** data, size_t* size, dword flags)
{
    struct : FIFile::Allocator {
        byte* Allocate(const uint length) override { return m_pBytes = new byte[length]; }
        void Delete(byte* bytes) override
        {
            delete[] bytes;
            m_pBytes = nullptr;
        }
        byte* m_pBytes = nullptr;
    } allocator;
    const FileErr error = ReadFileInto(name, nullptr, size, flags, allocator);
    if (data)
        *data = allocator.m_pBytes;
    return error;
}

FileErr FFileSystem::ReadAll(const char* name, byte** data, size_t* size, dword flags) { return ReadFileInto(name, data, size, flags); }
FileErr FFileSystem::ReadAll(const wchar* name, byte** data, size_t* size, dword flags) { return ReadFileInto(name, data, size, flags); }
FileErr FFileSystem::ReadAll(const char* name, byte** data, size_t* size, dword flags, FIFile::Allocator& allocator)
{
    return ReadFileInto(name, data, size, flags, allocator);
}
FileErr FFileSystem::ReadAll(const wchar* name, byte** data, size_t* size, dword flags, FIFile::Allocator& allocator)
{
    return ReadFileInto(name, data, size, flags, allocator);
}

// 004620b0
bool FFileSystem::Exist(const char* name) { return Exist(Wide(name).c_str()); }
// 00462190, 0046d6d0
bool FFileSystem::Exist(const wchar* name)
{
    if (GetFileAttributesW(WindowsPath(name).c_str()) != INVALID_FILE_ATTRIBUTES)
        return true;
    Archive* archive;
    return FindFileEntry(Narrow(name).c_str(), &archive) != nullptr;
}

// 00462260, 0046d770
uint FFileSystem::GetLength(const char* name) { return GetLength(Wide(name).c_str()); }
// 004622c0, 0046d850
uint FFileSystem::GetLength(const wchar* name)
{
    const std::string path = Narrow(name);
    Archive* archive;
    if (!HasFolder(path.c_str()) || IsListedFolder(path.c_str())) {
        if (const FileEntry* entry = FindFileEntry(path.c_str(), &archive))
            return entry->m_uiSize;
    }
    WIN32_FILE_ATTRIBUTE_DATA data;
    return GetFileAttributesExW(WindowsPath(name).c_str(), GetFileExInfoStandard, &data) ? data.nFileSizeLow : 0;
}

// 00462920
FFileTimestamp FFileSystem::GetLastWriteTime(const char* name)
{
    FFile file;
    file.Open(name, FIFile::modeRead, 0, 0);
    return file.WriteTime();
}

// 00486fb0: nothing sets one yet
FFileErrorHandler* FFileSystem::GetErrorHandler() { return nullptr; }
// 00486fc0
bool FFileSystem::IsFileCatalogEnabled() { return GetMainFileList() != nullptr; }

// 00486920
FFileSystem& FFileSystem::GetInstance()
{
    static FFileSystem files;
    return files;
}
FIFileSystem& FIFileSystem::GetInstance() { return FFileSystem::GetInstance(); }

// FFileStream, table 00a1b510

FFileStream::FFileStream() : m_pRef(nullptr) {}
// 00484fa0
FFileStream::~FFileStream()
{
    if (m_pRef)
        m_pRef->Close();
    delete m_pRef;
}

// 00484cb0
bool FFileStream::Open(const char* name, FIFile::OpenMode mode, dword flags, uint bufferSize)
{
    return Open(Wide(name).c_str(), mode, flags, bufferSize);
}
// 00484d40
bool FFileStream::Open(const wchar_t* name, FIFile::OpenMode mode, dword flags, uint bufferSize)
{
    Close();
    FIFile* file = FFILESYSTEM.Create();
    if (bufferSize == 0 && mode == FIFile::modeWrite)
        bufferSize = 0x8000;
    if (file->Open(name, mode, flags, bufferSize) != FILE_OK) {
        delete file;
        return m_pRef != nullptr;
    }
    m_pRef = file;
    m_uiPosition = 0;
    return true;
}
// 00484dd0
bool FFileStream::Close()
{
    const bool ok = !m_pRef || m_pRef->Close() == FILE_OK;
    delete m_pRef;
    m_pRef = nullptr;
    return ok;
}

// 00484e10
unsigned int FFileStream::ReadIt(unsigned int size, void* data)
{
    if (!m_pRef || !size || !data)
        return 0;
    const uint done = m_pRef->Read(data, size);
    m_uiBytesRead += done;
    m_uiPosition += done;
    return done;
}
// 00484e60
unsigned int FFileStream::WriteIt(unsigned int size, const void* data)
{
    if (!m_pRef || !size || !data)
        return 0;
    const uint done = m_pRef->Write(data, size);
    m_uiPosition += done;
    return done;
}
// 00484ea0
void FFileStream::Skip(unsigned int size)
{
    if (!m_pRef)
        return;
    m_uiBytesRead += size;
    m_uiPosition += size;
    m_pRef->Seek(size, FIFile::current);
}
// 00484fe0
bool FFileStream::AtEnd() const { return !m_pRef || m_pRef->IsEOF(); }
// 00484ec0
void FFileStream::Rewind()
{
    if (!m_pRef)
        return;
    m_uiBytesRead = m_uiPosition = 0;
    m_pRef->SeekToBegin();
}
// 00485000
void FFileStream::FastFwd()
{
    if (m_pRef)
        m_uiBytesRead = m_uiPosition = m_pRef->SeekToEnd();
}
// 00485020
void FFileStream::Truncate()
{
    if (m_pRef)
        m_pRef->SetLength(m_pRef->GetPosition());
}
// 00485050
void FFileStream::Flush()
{
    if (m_pRef)
        m_pRef->Flush();
}
// 00484ee0
unsigned int FFileStream::GetEOF() const
{
    if (!m_pRef)
        return 0;
    const uint position = m_pRef->GetPosition();
    const uint length = m_pRef->SeekToEnd();
    m_pRef->Seek(position, FIFile::begin);
    return length;
}
// 00485070
void FFileStream::RaiseException(std::exception& error) const
{
    if (!FFILESYSTEM.GetErrorHandler())
        FDataStream::RaiseException(error);
}
