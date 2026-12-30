// FireWorks, ported from the copy inside the original gameplay DLL. Addresses are that DLL's.
#include "CvGameCoreDLLPCH.h"
#include "FMemoryStream.h"
#include "FAutoVariable.h"
#include "FTempHeap.h"
#include "FIFile.h"
#include "FILogFile.h"
#include "not_ported.h"
#include <algorithm>
#include <cstdarg>
#include <stdexcept>

// Memory. The original first asks the engine's small-block allocator, then does this.

// 1000fd80
void* FireMallocAlignedNoTracking(size_t size, size_t alignment, const char*, int)
{
    return _aligned_malloc(size, alignment);
}
// 1000fdf0
void FireFreeAlignedNoTracking(void* block) { _aligned_free(block); }

// 10012030
TempHeap::HeapLock::ReadLock_Infinite::ReadLock_Infinite(volatile LONG& lock) : m_uiLock(lock)
{
    for (;;) {
        const LONG current = lock;
        if (static_cast<DWORD>(current) >= (1 << eWriteShift))
            continue;
        if (InterlockedCompareExchange(&lock, current + 1, current) == current)
            break;
    }
}

// 10012070
byte* TempHeap::Allocate(const uint bytes)
{
    const uint size = (bytes + 15) & ~15u;
    HeapLock::ReadLock_Infinite lock(m_Lock.Acquire());
    LONG offset;
    do {
        offset = m_uiCurrentOffset;
        if (offset + size <= m_uiCapacity
            && InterlockedCompareExchange(&m_uiCurrentOffset, static_cast<LONG>(offset + size), offset) == offset)
            return m_pMemHead + offset;
    } while (offset + size <= m_uiCapacity);
    InterlockedDecrement(&m_Lock.Acquire());
    return nullptr;
}

// 100120f0
void TempHeap::DeAllocate(const byte* bytes)
{
    if (!bytes)
        return;
    volatile LONG& lock = m_Lock.Acquire();
    InterlockedDecrement(&lock);
    const LONG writing = 1 << HeapLock::eWriteShift;
    InterlockedCompareExchange(&lock, writing, static_cast<LONG>(0));
    if (lock & writing) {
        InterlockedCompareExchange(&m_uiCurrentOffset, static_cast<LONG>(0), static_cast<LONG>(m_uiCurrentOffset));
        InterlockedCompareExchange(&lock, static_cast<LONG>(0), static_cast<LONG>(lock));
    }
}

// Locks: 100122f0 - 10012320

FCriticalSection::FCriticalSection() { InitializeCriticalSection(&m_kCriticalSection); }
FCriticalSection::~FCriticalSection() { DeleteCriticalSection(&m_kCriticalSection); }
void FCriticalSection::Enter() { EnterCriticalSection(&m_kCriticalSection); }
void FCriticalSection::Leave() { LeaveCriticalSection(&m_kCriticalSection); }

// Time

__int64 FTimer::m_qMark = 0;
__int64 FTimer::m_qRate = 0;
double FTimer::m_fFreq = 0;

// 10011e90
double FTimer::Read(__int64 offset)
{
    if (m_fFreq == 0) {
        QueryPerformanceFrequency(reinterpret_cast<LARGE_INTEGER*>(&m_qRate));
        QueryPerformanceCounter(reinterpret_cast<LARGE_INTEGER*>(&m_qMark));
        m_fFreq = m_qRate ? 1.0 / m_qRate : 1.0;
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (now.QuadPart - (offset ? offset : m_qMark)) * m_fFreq;
}

// Checksum

// Other files use it in their own start-up code.
__attribute__((init_priority(200))) FCRC g_CRC32;

FCRC::FCRC(dword polynomial) { InitTable(polynomial); }
FCRC::~FCRC() {}

// 1000fec0
void FCRC::InitTable(dword polynomial)
{
    m_polynomial = polynomial;
    for (dword i = 0; i < 256; ++i) {
        dword value = i;
        for (int bit = 0; bit < 8; ++bit)
            value = value & 1 ? (value >> 1) ^ polynomial : value >> 1;
        m_table[i] = value;
    }
    const byte zeros[4] = {};
    m_magic = Calc(zeros, sizeof(zeros), 0xffffffff);
}

// 1000ffa0
dword FCRC::Calc(const void* data, int length, dword crc) const
{
    const byte* bytes = static_cast<const byte*>(data);
    for (; length > 0; --length)
        crc = (crc >> 8) ^ m_table[(*bytes++ ^ crc) & 0xff];
    return crc;
}

// Strings

template <class Data, class Char> static Data* EmptyString()
{
    static struct {
        Data data;
        Char text[2];
    } empty = {};
    return &empty.data;
}
FStringA::FStringAData* FStringA_GetStringInitData() { return EmptyString<FStringA::FStringAData, char>(); }
FStringW::FStringWData* FStringW_GetStringInitData() { return EmptyString<FStringW::FStringWData, wchar_t>(); }

// 10010410, 100109f0
template <class Data, class Char> static Char* NewString(size_t length)
{
    if (length == 0)
        return nullptr;
    Data* data = reinterpret_cast<Data*>(new byte[sizeof(Data) + (length + 1) * sizeof(Char)]);
    data->m_iAllocLength = static_cast<int>(length);
    data->m_iDataLength = 0;
    data->m_bLocked = 0;
    data->m_bFixed = 0;
    return reinterpret_cast<Char*>(data + 1);
}
void FStringA::AllocBuffer(size_t length)
{
    if (char* text = NewString<FStringAData, char>(length))
        m_pszString = text;
}
void FStringW::AllocBuffer(size_t length)
{
    if (wchar_t* text = NewString<FStringWData, wchar_t>(length))
        m_pszString = text;
}

// 10010250
LPSTR FStringA::GetBuffer(int length)
{
    if (GetData()->m_bLocked)
        return nullptr;
    if (length > GetData()->m_iAllocLength) {
        const int old = GetLength();
        SetLength(length);
        GetData()->m_iDataLength = old;
    }
    GetData()->m_bLocked = 1;
    return m_pszString;
}

// 10010300
void FStringA::ReleaseBuffer(size_t length)
{
    if (!GetData()->m_bLocked)
        return;
    GetData()->m_bLocked = 0;
    if (static_cast<int>(length) == -1) {
        GetData()->m_iDataLength = static_cast<int>(strlen(m_pszString));
    } else {
        GetData()->m_iDataLength = static_cast<int>(length);
        m_pszString[static_cast<int>(length)] = 0;
    }
}

// 10010460
void FStringA::Reallocate(size_t length)
{
    if (length == 0 || length == static_cast<size_t>(GetData()->m_iAllocLength))
        return;
    FStringAData* old = GetData();
    AllocBuffer(length);
    GetData()->m_iDataLength = old->m_iDataLength;
    if (old->m_iDataLength > 0)
        memcpy(m_pszString, old + 1, old->m_iDataLength + 1);
    else
        m_pszString[0] = 0;
    Release(old);
}

// 10010510
void FStringA::SetLength(size_t length)
{
    if (length == 0) {
        Empty();
        return;
    }
    if (static_cast<int>(length) > GetData()->m_iAllocLength)
        Reallocate(((length + 0x20) & ~size_t(0x1f)) - 1);
    GetData()->m_iDataLength = static_cast<int>(length);
    m_pszString[length] = 0;
}

// 100103b0
void FStringA::Copy(int length, LPCSTR source, int first)
{
    if (length < 0 || first < 0 || source == m_pszString)
        return;
    if (length == 0 || !source) {
        Empty();
        return;
    }
    SetLength(length);
    memmove(m_pszString, source + first, length);
    m_pszString[GetLength()] = 0;
}

// 10010190
void FStringA::SetAt(int index, int length, LPCSTR source, int first)
{
    if (length <= 0 || first < 0 || static_cast<uint>(index) > static_cast<uint>(GetLength()) || !source)
        return;
    if (index + length > GetLength()) {
        SetLength(index + length);
        m_pszString[GetLength()] = 0;
    }
    memmove(m_pszString + index, source + first, length);
}

// 10010200
int FStringA::Replace(char from, char to)
{
    int count = 0;
    if (from != to) {
        const char* end = m_pszString + GetLength();
        for (char* at = m_pszString; at < end; ++at) {
            if (*at == from) {
                *at = to;
                ++count;
            }
        }
    }
    return count;
}

// The engine's 0045f8e0, which works out how long the text can get before writing it
void FStringA::FormatV(LPCSTR format, va_list arguments)
{
    va_list again;
    va_copy(again, arguments);
    const int length = vsnprintf(nullptr, 0, format, again);
    va_end(again);
    SetLength(length > 0 ? length : 0);
    if (length > 0)
        vsnprintf(m_pszString, length + 1, format, arguments);
}
void FStringA::Format(LPCSTR format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    FormatV(format, arguments);
    va_end(arguments);
}

// 10010a50
void FStringW::Reallocate(size_t length)
{
    if (length == 0 || length == static_cast<size_t>(GetData()->m_iAllocLength))
        return;
    FStringWData* old = GetData();
    AllocBuffer(length);
    GetData()->m_iDataLength = old->m_iDataLength;
    if (old->m_iDataLength > 0)
        memcpy(m_pszString, old + 1, (old->m_iDataLength + 1) * sizeof(wchar_t));
    else
        m_pszString[0] = 0;
    Release(old);
}

// 10010ac0
void FStringW::SetLength(size_t length)
{
    if (length == 0) {
        if (GetData()->m_iDataLength != 0) {
            m_pszString[0] = 0;
            GetData()->m_iDataLength = 0;
        }
        return;
    }
    if (static_cast<int>(length) > GetData()->m_iAllocLength)
        Reallocate((((2 * length + 0x21) >> 1) & 0x7ffffff0) - 1);
    GetData()->m_iDataLength = static_cast<int>(length);
    m_pszString[length] = 0;
}

// 10010880
void FStringW::Copy(int length, LPCWSTR source, int first)
{
    if (length < 0 || first < 0 || source == m_pszString)
        return;
    if (length == 0 || !source) {
        SetLength(0);
        return;
    }
    SetLength(length);
    memmove(m_pszString, source + first, length * sizeof(wchar_t));
    m_pszString[GetLength()] = 0;
}

// 100108f0, 10010950
void FStringW::CopyToUTF8(FStringA* output) const
{
    if (!output)
        return;
    if (GetLength() > 0) {
        const int size = WideCharToMultiByte(CP_UTF8, 0, m_pszString, -1, nullptr, 0, nullptr, nullptr);
        if (size > 1) {
            output->SetLength(size - 1);
            WideCharToMultiByte(CP_UTF8, 0, m_pszString, -1, output->m_pszString, size, nullptr, nullptr);
            return;
        }
    }
    output->Empty();
}

// 100107c0, with the file name part from 100106c0
void FStringW::ExtractFileTitle(FStringW& title, wchar_t delimiter) const
{
    const wchar_t* cut = GetLength() > 0 ? wcsrchr(m_pszString, delimiter) : nullptr;
    if (!cut && GetLength() > 0)
        cut = wcschr(m_pszString, L':');
    const int first = cut ? static_cast<int>(cut - m_pszString) + 1 : 0;
    FStringW name;
    name.Copy(GetLength() - first, m_pszString, first);
    title.Copy(name.GetLength(), name.m_pszString);

    const wchar_t* dot = wcsrchr(title.m_pszString, L'.');
    // The original copies the title onto itself, which does nothing: the extension stays.
    if (dot)
        title.Copy(static_cast<int>(dot - title.m_pszString), title.m_pszString);
}

// Streams

FDataStream::FDataStream()
    : m_bEnableCB(true), m_eEndianness(FEndian::ENDIAN_LITTLE), m_uiBytesRead(0), m_uiPosition(0)
{
}
FDataStream::~FDataStream() {}
unsigned int FDataStream::GetBytesUsed() const { return m_uiBytesRead; }
unsigned int FDataStream::GetPosition() const { return m_uiPosition; }
// 1000f490
void FDataStream::SetPosition(unsigned int position)
{
    Rewind();
    Skip(position);
}
void FDataStream::Truncate() {}
void FDataStream::Flush() {}
unsigned int FDataStream::GetEOF() const { return 0; }
// 1000f510
unsigned int FDataStream::GetSizeLeft() const { return GetEOF() - GetPosition(); }
void FDataStream::CopyToMem(void*) {}
// 1000f4e0
void FDataStream::RaiseException(std::exception& error) const
{
#ifdef __cpp_exceptions
    throw std::exception(error);
#else
    fprintf(stderr, "%s\n", error.what());
    abort();
#endif
}

static void Raise(const FDataStream& stream, const char* text)
{
    std::runtime_error error(text);
    stream.RaiseException(error);
}

// Every machine this runs on is little-endian, as the files are.
#define STREAM_TYPE(T) \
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
STREAM_TYPE(float)
STREAM_TYPE(double)
#undef STREAM_TYPE
// The DLL has no 64-bit numbers in its streams. On x64 its sizes come here, and the files have 32 bits for them.
void FDataStream::Read(UINT64& value)
{
    UINT32 size = 0;
    Read(size);
    value = size;
}
void FDataStream::Write(const UINT64& value) { Write(static_cast<UINT32>(value)); }

// 1000f560
void FDataStream::Write(const std::string& text)
{
    const int length = static_cast<int>(text.size());
    Write(length);
    if (length > 0)
        WriteIt(length, text.data());
}

// 1000f700
void FDataStream::Read(std::string& text)
{
    int length;
    Read(length);
    text.clear();
    if (length > 0 && length <= static_cast<int>(GetSizeLeft())) {
        char* buffer = static_cast<char*>(malloc(length));
        ReadIt(length, buffer);
        text.assign(buffer, length);
        free(buffer);
    } else if (length < 0 || length > static_cast<int>(GetSizeLeft())) {
        Raise(*this, "FDataStream ReadString error");
    }
}

// 1000f5b0
void FDataStream::Write(const FStringA& text)
{
    const int length = text.GetLength();
    Write(length);
    if (length > 0)
        WriteIt(length, text.GetCString());
}

// 1000f630
void FDataStream::Read(FStringA& text)
{
    int length;
    Read(length);
    text = "";
    if (length > 0 && length <= static_cast<int>(GetSizeLeft())) {
        struct Buffer : FStringA {
            using FStringA::GetBuffer;
            using FStringA::ReleaseBuffer;
        };
        Buffer& buffer = static_cast<Buffer&>(text);
        ReadIt(length, buffer.GetBuffer(length));
        buffer.ReleaseBuffer(length);
    } else if (length < 0 || length > static_cast<int>(GetSizeLeft())) {
        Raise(*this, "FDataStream ReadString error");
    }
}

// 10011f30
FDataStream& operator<<(FDataStream& stream, const std::string& text)
{
    stream << static_cast<unsigned int>(text.size());
    for (unsigned int i = 0; i < text.size(); ++i)
        stream << text[i];
    return stream;
}
// 10011fa0
FDataStream& operator>>(FDataStream& stream, std::string& text)
{
    unsigned int length;
    stream >> length;
    text.clear();
    for (unsigned int i = 0; i < length; ++i) {
        char c;
        stream >> c;
        text.push_back(c);
    }
    return stream;
}

// 10011a00
FMemoryStream::FMemoryStream()
    : m_pStart(nullptr), m_pData(nullptr), m_pStop(nullptr), m_pEndOfBuffer(nullptr), m_bRealloc(true),
      m_bReallocMin(false), m_uMemoryPool(2), m_uMemoryTag(0)
{
}
FMemoryStream::~FMemoryStream() { FMemoryStream::Uninit(); }

// 10011d20
void FMemoryStream::Init(int size, const void* data, bool canGrow)
{
    Uninit();
    m_bRealloc = canGrow;
    if (!canGrow || data)
        m_pStart = static_cast<char*>(const_cast<void*>(data));
    else
        m_pStart = size > 0 ? static_cast<char*>(malloc(size)) : nullptr;
    m_pData = m_pStart;
    m_pStop = m_pEndOfBuffer = m_pStart + size;
}

// 10011da0
void FMemoryStream::Uninit()
{
    if (m_bRealloc) {
        free(m_pStart);
        m_pStart = nullptr;
    }
}

// 10011c70
void FMemoryStream::Grow(uint needed)
{
    if (!m_bRealloc)
        return;
    const uint capacity = static_cast<uint>(m_pEndOfBuffer - m_pStart);
    uint size = needed && m_bReallocMin ? capacity + needed : 2 * capacity;
    size = std::max(size, capacity + needed);
    if (static_cast<int>(size) <= 0)
        return;
    char* block = static_cast<char*>(malloc(size));
    const uint used = GetEOF();
    if (used)
        memcpy(block, m_pStart, used);
    Init(size, block, m_bRealloc);
    m_pStop = m_pStart + used;
    m_pData = m_pStart + GetPosition();
}

// 10011a90
unsigned int FMemoryStream::ReadIt(unsigned int size, void* buffer)
{
    if (m_pData + size > m_pStop)
        Raise(*this, "FMemoryStream Attempting to read past end of stream");
    memcpy(buffer, m_pData, size);
    m_pData += size;
    m_uiBytesRead += size;
    m_uiPosition += size;
    return size;
}

// 10011b30
unsigned int FMemoryStream::WriteIt(unsigned int size, const void* buffer)
{
    if (m_pData + size > m_pEndOfBuffer) {
        if (!m_bRealloc)
            Raise(*this, "FMemoryStream Attempting to write past end of stream");
        else
            Grow(static_cast<uint>(m_pData - m_pEndOfBuffer + size));
    }
    memcpy(m_pData, buffer, size);
    m_pData += size;
    m_uiBytesRead += size;
    m_uiPosition += size;
    if (m_pData > m_pStop)
        m_pStop = m_pData;
    return size;
}

// 10011bf0
void FMemoryStream::Skip(unsigned int size)
{
    m_uiBytesRead += size;
    m_uiPosition += size;
    m_pData += size;
    if (m_pData > m_pStop)
        Raise(*this, "FMemoryStream Skip went past end of stream");
}

// 10011e20
void FMemoryStream::Rewind()
{
    m_uiBytesRead = m_uiPosition = 0;
    m_pData = m_pStart;
}
bool FMemoryStream::AtEnd() const { return m_pData >= m_pStop; }
// 10011df0
void FMemoryStream::FastFwd()
{
    m_uiBytesRead = GetEOF();
    m_uiPosition = GetEOF();
    m_pData = m_pStop;
}
// 10011e30
void FMemoryStream::Truncate()
{
    m_pStop = m_pData = m_pStart;
    m_uiBytesRead = m_uiPosition = 0;
}
unsigned int FMemoryStream::GetEOF() const { return static_cast<unsigned int>(m_pStop - m_pStart); }
// 10011e60
void FMemoryStream::CopyToMem(void* memory) { memcpy(memory, m_pData, m_pStop - m_pData); }

// Tracked variables

static bool s_callStacks = false;

FAutoArchive::FAutoArchive() {}
FAutoArchive::~FAutoArchive() {}
void FAutoArchive::EnableCallStacks(bool enabled) { s_callStacks = enabled; }
void FAutoArchive::add(FAutoVariableBase& variable) { m_contents.push_back(&variable); }
// 10010bc0
void FAutoArchive::remove(FAutoVariableBase& variable)
{
    const auto found = std::find(m_contents.begin(), m_contents.end(), &variable);
    if (found != m_contents.end())
        m_contents.erase(found);
}
// 10010c40
void FAutoArchive::load(FDataStream& stream)
{
    for (FAutoVariableBase* variable : m_contents)
        variable->load(stream);
}
// 10010c10
void FAutoArchive::save(FDataStream& stream) const
{
    for (const FAutoVariableBase* variable : m_contents)
        variable->save(stream);
}
// 10010c70. In address order, as the original does.
void FAutoArchive::saveDelta(FDataStream& stream, std::vector<std::pair<std::string, std::string> >&) const
{
    stream << static_cast<unsigned int>(m_deltas.size());
    for (FAutoVariableBase* variable : m_deltas) {
        const auto found = std::find(m_contents.begin(), m_contents.end(), variable);
        if (found != m_contents.end()) {
            stream << static_cast<unsigned int>(found - m_contents.begin());
            variable->saveDelta(stream);
        }
    }
    m_deltas.clear();
}
// 10010d60
void FAutoArchive::clearDelta()
{
    for (FAutoVariableBase* variable : m_deltas)
        variable->clearDelta();
    m_deltas.clear();
}
// 10010df0
void FAutoArchive::reset()
{
    for (FAutoVariableBase* variable : m_contents)
        variable->reset();
}
bool FAutoArchive::hasDeltas() const { return m_deltas.size() != 0; }

// 100116e0
FAutoVariableBase::FAutoVariableBase(const std::string& name, FAutoArchive& owner)
{
    owner.add(*this);
    owner.setVariableName(*this, name);
}
FAutoVariableBase::FAutoVariableBase(const std::string& name, FAutoArchive& owner, bool)
{
    owner.add(*this);
    owner.setVariableName(*this, name);
}
FAutoVariableBase::~FAutoVariableBase() {}
std::string FAutoVariableBase::getStackTrace() const { return "Stack Trace unavailable"; }
// 10011780
std::string FAutoVariableBase::debugDump(const std::vector<std::pair<std::string, std::string> >&) const
{
    return "Variable Out Of Sync : " + name();
}

namespace FSerialization {
template <class T> static std::string Print(const char* format, T value)
{
    char text[0x200];
    snprintf(text, sizeof(text), format, value);
    return text;
}
std::string toString(const bool& value) { return value ? "true" : "false"; }
// The original's format is an unfinished "%hh", which prints nothing.
std::string toString(const char&) { return std::string(); }
std::string toString(const unsigned int& value) { return Print("%ud", value); }
std::string toString(const int& value) { return Print("%d", value); }
std::string toString(const float& value) { return Print("%f", value); }
std::string toString(const std::string& value) { return value; }
std::string toString(const FAutoVariableBase& value) { return value.toString(); }
}
