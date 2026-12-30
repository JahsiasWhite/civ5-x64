#include "CvGameCoreDLLPCH.h"
#include "FMemoryStream.h"
#include "FAutoVariable.h"
#include "FTempHeap.h"
#include "FIFile.h"
#include "FILogFile.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

// Memory

void* FireMallocAlignedNoTracking(size_t size, size_t alignment, const char*, int)
{
    if (alignment < sizeof(void*))
        alignment = sizeof(void*);
    // The block's real start is kept just before it.
    void* block = malloc(size + alignment + sizeof(void*));
    if (!block)
        return nullptr;
    uintptr_t start = (reinterpret_cast<uintptr_t>(block) + sizeof(void*) + alignment - 1) & ~uintptr_t(alignment - 1);
    reinterpret_cast<void**>(start)[-1] = block;
    return reinterpret_cast<void*>(start);
}

void FireFreeAlignedNoTracking(void* block)
{
    if (block)
        free(static_cast<void**>(block)[-1]);
}

TempHeap::TempHeap() : m_pMemHead(nullptr), m_uiCurrentOffset(0), m_uiCapacity(0), m_dwFlags(0) {}
TempHeap::~TempHeap() {}
byte* TempHeap::Allocate(const uint bytes) { return static_cast<byte*>(malloc(bytes)); }
void TempHeap::DeAllocate(const byte* bytes) { free(const_cast<byte*>(bytes)); }

TempHeap* GetTempHeap()
{
    static TempHeap heap;
    return &heap;
}

// Locks

#ifdef __wasi__
FCriticalSection::FCriticalSection() {}
FCriticalSection::~FCriticalSection() {}
void FCriticalSection::Enter() {}
void FCriticalSection::Leave() {}
#else
FCriticalSection::FCriticalSection() { InitializeCriticalSection(&m_kCriticalSection); }
FCriticalSection::~FCriticalSection() { DeleteCriticalSection(&m_kCriticalSection); }
void FCriticalSection::Enter() { EnterCriticalSection(&m_kCriticalSection); }
void FCriticalSection::Leave() { LeaveCriticalSection(&m_kCriticalSection); }
#endif

// Time

static double SecondsPerTick()
{
    LARGE_INTEGER rate;
    QueryPerformanceFrequency(&rate);
    return 1.0 / rate.QuadPart;
}

double FTimer::m_fFreq = SecondsPerTick();

double FTimer::Read(__int64 offset)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (now.QuadPart - offset) * m_fFreq;
}

// Checksum

__attribute__((init_priority(200))) FCRC g_CRC32;

FCRC::FCRC(dword polynomial) : m_polynomial(polynomial), m_magic(0) { InitTable(polynomial); }
FCRC::~FCRC() {}

void FCRC::InitTable(dword polynomial)
{
    for (dword i = 0; i < 256; ++i) {
        dword value = i;
        for (int bit = 0; bit < 8; ++bit)
            value = value & 1 ? (value >> 1) ^ polynomial : value >> 1;
        m_table[i] = value;
    }
}

dword FCRC::Calc(const void* data, int length, dword crc) const
{
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    for (int i = 0; i < length; ++i)
        crc = (crc >> 8) ^ m_table[(crc ^ bytes[i]) & 0xff];
    return crc;
}

// Strings: a header, then the text.

template <class Data, class Char>
static Data* EmptyString()
{
    static struct {
        Data data;
        Char text[2];
    } empty = {};
    return &empty.data;
}

FStringA::FStringAData* FStringA_GetStringInitData() { return EmptyString<FStringA::FStringAData, char>(); }
FStringW::FStringWData* FStringW_GetStringInitData() { return EmptyString<FStringW::FStringWData, wchar_t>(); }

// A string with room for `length` characters that starts with the old text.
template <class Data, class Char>
static Char* GrowString(Data* old, const Char* text, size_t length)
{
    byte* block = new byte[sizeof(Data) + (length + 1) * sizeof(Char)];
    Data* data = reinterpret_cast<Data*>(block);
    data->m_iAllocLength = static_cast<int>(length);
    data->m_iDataLength = old->m_iDataLength;
    data->m_bLocked = 0;
    data->m_bFixed = 0;
    Char* newText = reinterpret_cast<Char*>(data + 1);
    memcpy(newText, text, (old->m_iDataLength + 1) * sizeof(Char));
    return newText;
}

void FStringA::Reallocate(size_t length)
{
    FStringAData* old = GetData();
    if (length <= static_cast<size_t>(old->m_iAllocLength))
        return;
    char* text = GrowString(old, m_pszString, length);
    Release(old);
    m_pszString = text;
}

void FStringA::SetLength(size_t length)
{
    Reallocate(length);
    if (GetData() == FStringA_GetStringInitData())
        return;
    GetData()->m_iDataLength = static_cast<int>(length);
    m_pszString[length] = 0;
}

void FStringA::Copy(int length, LPCSTR source, int first)
{
    const std::string text = source && length > 0 ? std::string(source + first, length) : std::string();
    SetLength(text.size());
    memcpy(m_pszString, text.data(), text.size());
}

void FStringA::SetAt(int index, int length, LPCSTR source, int first)
{
    if (!source || length <= 0)
        return;
    const std::string text(source + first, length);
    if (index + length > GetLength())
        SetLength(index + length);
    memcpy(m_pszString + index, text.data(), length);
}

int FStringA::Replace(char from, char to)
{
    int count = 0;
    for (char* c = m_pszString; *c; ++c) {
        if (*c == from) {
            *c = to;
            ++count;
        }
    }
    return count;
}

void FStringA::Format(LPCSTR format, ...)
{
    va_list args, again;
    va_start(args, format);
    va_copy(again, args);
    const int length = vsnprintf(nullptr, 0, format, args);
    va_end(args);
    std::string text(length > 0 ? length : 0, '\0');
    vsnprintf(&text[0], text.size() + 1, format, again);
    va_end(again);
    Copy(static_cast<int>(text.size()), text.c_str());
}

void FStringW::Reallocate(size_t length)
{
    FStringWData* old = GetData();
    if (length <= static_cast<size_t>(old->m_iAllocLength))
        return;
    wchar_t* text = GrowString(old, m_pszString, length);
    Release(old);
    m_pszString = text;
}

void FStringW::SetLength(size_t length)
{
    Reallocate(length);
    if (GetData() == FStringW_GetStringInitData())
        return;
    GetData()->m_iDataLength = static_cast<int>(length);
    m_pszString[length] = 0;
}

void FStringW::Copy(int length, LPCWSTR source, int first)
{
    const std::wstring text = source && length > 0 ? std::wstring(source + first, length) : std::wstring();
    SetLength(text.size());
    memcpy(m_pszString, text.data(), text.size() * sizeof(wchar_t));
}

// wchar_t is UTF-16 on Windows and UTF-32 on the web.
static void AppendUTF8(std::string& out, unsigned int code)
{
    if (code < 0x80) {
        out += static_cast<char>(code);
    } else if (code < 0x800) {
        out += static_cast<char>(0xc0 | code >> 6);
        out += static_cast<char>(0x80 | (code & 0x3f));
    } else if (code < 0x10000) {
        out += static_cast<char>(0xe0 | code >> 12);
        out += static_cast<char>(0x80 | (code >> 6 & 0x3f));
        out += static_cast<char>(0x80 | (code & 0x3f));
    } else {
        out += static_cast<char>(0xf0 | code >> 18);
        out += static_cast<char>(0x80 | (code >> 12 & 0x3f));
        out += static_cast<char>(0x80 | (code >> 6 & 0x3f));
        out += static_cast<char>(0x80 | (code & 0x3f));
    }
}

void FStringW::CopyToUTF8(FStringA* output) const
{
    std::string text;
    for (int i = 0; i < GetLength(); ++i) {
        unsigned int code = m_pszString[i];
        if (code >= 0xd800 && code < 0xdc00 && i + 1 < GetLength())
            code = 0x10000 + ((code - 0xd800) << 10) + (m_pszString[++i] - 0xdc00);
        AppendUTF8(text, code);
    }
    *output = text;
}

void FStringW::ExtractFileTitle(FStringW& title, wchar_t delimiter) const
{
    const std::wstring path(m_pszString, GetLength());
    const size_t slash = path.rfind(delimiter);
    const size_t start = slash == std::wstring::npos ? 0 : slash + 1;
    const size_t dot = path.rfind(L'.');
    const size_t end = dot == std::wstring::npos || dot < start ? path.size() : dot;
    title.Copy(static_cast<int>(end - start), path.c_str(), static_cast<int>(start));
}

namespace CvStringUtils {
std::wstring FromUTF8ToUTF16(const std::string& text)
{
    std::wstring out;
    for (size_t i = 0; i < text.size();) {
        const unsigned char lead = text[i++];
        const int more = lead < 0xc0 ? 0 : lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
        unsigned int code = more == 0 ? lead : lead & (0x3f >> more);
        for (int k = 0; k < more && i < text.size(); ++k)
            code = code << 6 | (text[i++] & 0x3f);
        if (sizeof(wchar_t) == 2 && code >= 0x10000) {
            out += static_cast<wchar_t>(0xd800 + ((code - 0x10000) >> 10));
            out += static_cast<wchar_t>(0xdc00 + ((code - 0x10000) & 0x3ff));
        } else {
            out += static_cast<wchar_t>(code);
        }
    }
    return out;
}
}

// Streams

FDataStream::FDataStream()
    : m_bEnableCB(false), m_eEndianness(FEndian::ENDIAN_LITTLE), m_uiBytesRead(0), m_uiPosition(0)
{
}
FDataStream::~FDataStream() {}
unsigned int FDataStream::GetBytesUsed() const { return m_uiBytesRead; }
unsigned int FDataStream::GetPosition() const { return m_uiPosition; }
void FDataStream::SetPosition(unsigned int position)
{
    Rewind();
    Skip(position);
}
void FDataStream::Truncate() {}
void FDataStream::Flush() {}
unsigned int FDataStream::GetEOF() const { return 0; }
unsigned int FDataStream::GetSizeLeft() const { return GetEOF() - GetPosition(); }
void FDataStream::CopyToMem(void*) {}
void FDataStream::RaiseException(std::exception& error) const
{
    fprintf(stderr, "stream error: %s\n", error.what());
    abort();
}

#define STREAM_TYPE(T)                                          \
    void FDataStream::Read(T& value) { ReadIt(sizeof(T), &value); } \
    void FDataStream::Write(const T& value) { WriteIt(sizeof(T), &value); }
STREAM_TYPE(bool)
STREAM_TYPE(char)
STREAM_TYPE(unsigned char)
STREAM_TYPE(INT16)
STREAM_TYPE(UINT16)
STREAM_TYPE(INT32)
STREAM_TYPE(UINT32)
STREAM_TYPE(unsigned long)
STREAM_TYPE(INT64)
STREAM_TYPE(UINT64)
STREAM_TYPE(float)
STREAM_TYPE(double)
#undef STREAM_TYPE

void FDataStream::Write(const std::string& text)
{
    const unsigned int length = static_cast<unsigned int>(text.size());
    WriteIt(sizeof(length), &length);
    WriteIt(length, text.data());
}

void FDataStream::Read(std::string& text)
{
    unsigned int length = 0;
    text.clear();
    ReadIt(sizeof(length), &length);
    char part[256];
    while (length > 0) {
        const unsigned int size = std::min<unsigned int>(length, sizeof(part));
        const unsigned int got = ReadIt(size, part);
        text.append(part, got);
        if (got < size)
            break;
        length -= got;
    }
}

void FDataStream::Write(const FStringA& text) { Write(std::string(text.GetCString(), text.GetLength())); }
void FDataStream::Read(FStringA& text)
{
    std::string value;
    Read(value);
    text = value;
}

FMemoryStream::FMemoryStream()
    : m_pStart(nullptr), m_pData(nullptr), m_pStop(nullptr), m_pEndOfBuffer(nullptr), m_bRealloc(true),
      m_bReallocMin(false), m_uMemoryPool(0), m_uMemoryTag(0)
{
}
FMemoryStream::~FMemoryStream() { FMemoryStream::Uninit(); }

void FMemoryStream::Init(int size, const void* data, bool canGrow) { Init(size, data, canGrow, false); }
void FMemoryStream::Init(int size, const void* data, bool canGrow, bool growMinimum)
{
    FMemoryStream::Uninit();
    m_bRealloc = canGrow;
    m_bReallocMin = growMinimum;
    if (size <= 0)
        return;
    m_pStart = m_pData = static_cast<char*>(malloc(size));
    m_pEndOfBuffer = m_pStart + size;
    m_pStop = data ? m_pEndOfBuffer : m_pStart;
    if (data)
        memcpy(m_pStart, data, size);
}
void FMemoryStream::Uninit()
{
    free(m_pStart);
    m_pStart = m_pData = m_pStop = m_pEndOfBuffer = nullptr;
    m_uiPosition = m_uiBytesRead = 0;
}

void FMemoryStream::Grow(uint needed)
{
    const size_t capacity = m_pEndOfBuffer - m_pStart;
    const size_t wanted = capacity + (m_bReallocMin ? needed : std::max<size_t>(needed, std::max<size_t>(capacity, 256)));
    const size_t used = m_pStop - m_pStart, position = m_pData - m_pStart;
    m_pStart = static_cast<char*>(realloc(m_pStart, wanted));
    m_pData = m_pStart + position;
    m_pStop = m_pStart + used;
    m_pEndOfBuffer = m_pStart + wanted;
}

unsigned int FMemoryStream::ReadIt(unsigned int size, void* buffer)
{
    const unsigned int got = std::min<unsigned int>(size, static_cast<unsigned int>(m_pStop - m_pData));
    if (got)
        memcpy(buffer, m_pData, got);
    m_pData += got;
    m_uiPosition += got;
    m_uiBytesRead += got;
    return got;
}

unsigned int FMemoryStream::WriteIt(unsigned int size, const void* buffer)
{
    const unsigned int room = static_cast<unsigned int>(m_pEndOfBuffer - m_pData);
    if (size > room) {
        if (!m_bRealloc)
            return 0;
        Grow(size - room);
    }
    if (size)
        memcpy(m_pData, buffer, size);
    m_pData += size;
    m_uiPosition += size;
    m_pStop = std::max(m_pStop, m_pData);
    return size;
}

void FMemoryStream::Skip(unsigned int size)
{
    size = std::min<unsigned int>(size, static_cast<unsigned int>(m_pStop - m_pData));
    m_pData += size;
    m_uiPosition += size;
}
void FMemoryStream::Rewind()
{
    m_pData = m_pStart;
    m_uiPosition = 0;
}
bool FMemoryStream::AtEnd() const { return m_pData >= m_pStop; }
void FMemoryStream::FastFwd()
{
    m_pData = m_pStop;
    m_uiPosition = GetEOF();
}
void FMemoryStream::Truncate() { m_pStop = m_pData; }
unsigned int FMemoryStream::GetEOF() const { return static_cast<unsigned int>(m_pStop - m_pStart); }
void FMemoryStream::CopyToMem(void* memory)
{
    if (GetEOF())
        memcpy(memory, m_pStart, GetEOF());
}

// Tracked variables

FAutoArchive::FAutoArchive() {}
FAutoArchive::~FAutoArchive() {}
void FAutoArchive::EnableCallStacks(bool) {}
void FAutoArchive::add(FAutoVariableBase& variable) { m_contents.push_back(&variable); }
void FAutoArchive::remove(FAutoVariableBase& variable)
{
    // Variables are destroyed last to first.
    const auto found = std::find(m_contents.rbegin(), m_contents.rend(), &variable);
    if (found != m_contents.rend())
        m_contents.erase(std::next(found).base());
    m_deltas.erase(&variable);
}
void FAutoArchive::load(FDataStream& stream)
{
    for (FAutoVariableBase* variable : m_contents)
        variable->load(stream);
}
void FAutoArchive::save(FDataStream& stream) const
{
    for (const FAutoVariableBase* variable : m_contents)
        variable->save(stream);
}
void FAutoArchive::reset()
{
    for (FAutoVariableBase* variable : m_contents)
        variable->reset();
}
bool FAutoArchive::hasDeltas() const { return !m_deltas.empty(); }
void FAutoArchive::clearDelta()
{
    for (FAutoVariableBase* variable : m_deltas)
        variable->clearDelta();
    m_deltas.clear();
}
// How many changed, then each one's index and value.
void FAutoArchive::saveDelta(FDataStream& stream, std::vector<std::pair<std::string, std::string> >&) const
{
    stream << static_cast<unsigned int>(m_deltas.size());
    for (unsigned int i = 0; i < m_contents.size(); ++i) {
        if (m_deltas.count(m_contents[i])) {
            stream << i;
            m_contents[i]->saveDelta(stream);
        }
    }
}
void FAutoArchive::loadDelta(FDataStream& stream)
{
    unsigned int count = 0;
    stream >> count;
    while (count-- > 0) {
        unsigned int index = 0;
        stream >> index;
        if (index >= m_contents.size())
            return;
        m_contents[index]->loadDelta(stream);
    }
}

FAutoVariableBase::FAutoVariableBase(const std::string& name, FAutoArchive& owner)
{
    owner.add(*this);
    owner.setVariableName(*this, name);
}
FAutoVariableBase::FAutoVariableBase(const std::string& name, FAutoArchive& owner, bool)
    : FAutoVariableBase(name, owner)
{
}
FAutoVariableBase::~FAutoVariableBase() {}
std::string FAutoVariableBase::getStackTrace() const { return std::string(); }
std::string FAutoVariableBase::getStackTraceRemark() const { return std::string(); }
std::string FAutoVariableBase::debugDump(const std::vector<std::pair<std::string, std::string> >&) const
{
    return toString();
}

namespace FSerialization {
std::string toString(const bool& value) { return value ? "true" : "false"; }
std::string toString(const char& value) { return std::to_string(static_cast<int>(value)); }
std::string toString(const unsigned char& value) { return std::to_string(static_cast<int>(value)); }
std::string toString(const short& value) { return std::to_string(value); }
std::string toString(const unsigned short& value) { return std::to_string(value); }
std::string toString(const int& value) { return std::to_string(value); }
std::string toString(const unsigned int& value) { return std::to_string(value); }
std::string toString(const float& value) { return std::to_string(value); }
std::string toString(const double& value) { return std::to_string(value); }
std::string toString(const std::string& value) { return value; }
std::string toString(const FAutoVariableBase& value) { return value.toString(); }
std::string toString(const DirectionTypes& value) { return std::to_string(static_cast<int>(value)); }
std::string toString(const ActivityTypes& value) { return std::to_string(static_cast<int>(value)); }
}

// Logs: accepted and dropped.

namespace {
class NoLog : public FILogFile {
public:
    void Msg(const TCHAR*, ...) override {}
    void DebugMsg(const TCHAR*, ...) override {}
    void WarningMsg(const TCHAR*, ...) override {}
    void ErrorMsg(const TCHAR*, ...) override {}
    void SetFlags(uint) override {}
    uint GetFlags() const override { return 0; }
    void SetBufSize(int) override {}
    LPCWSTR GetFileName() const override { return L""; }
    void Close() override {}
    void Open() override {}
    void Archive(LPCWSTR) override {}
};

class NoLogs : public FILogFileMgr {
public:
    void EnableLogging() override {}
    void DisableLogging() override {}
    FILogFile* GetLog(LPCWSTR, uint, const TCHAR*) override { return &m_log; }
    FILogFile* GetLog(LPCSTR, uint, const TCHAR*) override { return &m_log; }
    bool DeleteLog(FILogFile*) override { return true; }
    bool DeleteLog(LPCWSTR) override { return true; }
    bool IsLoggingEnabled() override { return false; }

private:
    NoLog m_log;
};

// Files: none exist.
class NoFiles : public FIFileSystem {
public:
    FIFile* Create(const char*, FIFile::OpenMode, dword, uint) override { return nullptr; }
    FIFile* Create(const wchar*, FIFile::OpenMode, dword, uint) override { return nullptr; }
    FileErr Delete(const char*) override { return FILE_NOTFOUND; }
    FileErr Delete(const wchar*) override { return FILE_NOTFOUND; }
    FileErr ReadAll(const char*, byte**, size_t*, dword) override { return FILE_NOTFOUND; }
    FileErr ReadAll(const wchar*, byte**, size_t*, dword) override { return FILE_NOTFOUND; }
    FileErr ReadAll(const char*, byte**, size_t*, dword, FIFile::Allocator&) override { return FILE_NOTFOUND; }
    FileErr ReadAll(const wchar*, byte**, size_t*, dword, FIFile::Allocator&) override { return FILE_NOTFOUND; }
    bool Exist(const char*) override { return false; }
    bool Exist(const wchar*) override { return false; }
    uint GetLength(const char*) override { return 0; }
    uint GetLength(const wchar*) override { return 0; }
    FFileTimestamp GetLastWriteTime(const char*) override { return FFileTimestamp(); }
    bool IsFileCatalogEnabled() override { return false; }
    FFileErrorHandler* GetErrorHandler() override { return nullptr; }
};
}

FILogFileMgr& FILogFileMgr::GetInstance()
{
    static NoLogs logs;
    return logs;
}

FIFileSystem& FIFileSystem::GetInstance()
{
    static NoFiles files;
    return files;
}

FDataStream& operator<<(FDataStream& stream, const std::string& text)
{
    const unsigned int length = static_cast<unsigned int>(text.size());
    stream << length;
    stream.WriteIt(length, text.data());
    return stream;
}
FDataStream& operator>>(FDataStream& stream, std::string& text)
{
    return stream.operator>> <std::string>(text);
}
