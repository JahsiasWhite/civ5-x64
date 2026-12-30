// The engine's temporary heap, which the gameplay DLL borrows. Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "FTempHeap.h"
#include "engine_settings.h"

// 00a25034, 00a2509c
unsigned int g_uiMinTempHeap = 32 << 20;
unsigned int g_uiMaxTempHeap = 68 << 20;

TempHeap::TempHeap() : m_pMemHead(nullptr), m_uiCurrentOffset(0), m_uiCapacity(0), m_dwFlags(0) {}
TempHeap::~TempHeap() { Shutdown(); }

// 00481490
TempHeap::HeapLock::WriteLock_Infinite::WriteLock_Infinite(volatile LONG& lock) : m_uiLock(lock)
{
    for (;;) {
        const LONG current = lock;
        if (current == 0 && InterlockedCompareExchange(&lock, current + (1 << eWriteShift), current) == current)
            break;
    }
}

// 004769d0
uint TempHeap::Startup(const uint bytes, byte* memory)
{
    HeapLock::WriteLock_Infinite lock(m_Lock.Acquire());
    if (memory) {
        m_pMemHead = memory;
        m_uiCapacity = bytes;
        return bytes;
    }
    m_pMemHead = static_cast<byte*>(_aligned_malloc((bytes + 0xfff) & ~0xfffu, 0x1000));
    if (!m_pMemHead)
        return 0;
    m_dwFlags |= eOwnsMemory;
    m_uiCapacity = bytes;
    return bytes;
}

void TempHeap::Shutdown()
{
    HeapLock::WriteLock_Infinite lock(m_Lock.Acquire());
    if (m_dwFlags & eOwnsMemory)
        _aligned_free(m_pMemHead);
    m_pMemHead = nullptr;
    m_uiCurrentOffset = 0;
    m_uiCapacity = 0;
    m_dwFlags = 0;
}

// 1000cd10 in the gameplay DLL
BOOL TempHeap::OwnsAllocation(const byte* bytes) const
{
    return m_pMemHead && bytes >= m_pMemHead && bytes < m_pMemHead + m_uiCapacity;
}

// Part of 0049e690, for full-size leader textures
static bool Start(TempHeap& heap)
{
    const uint step = 0x100000;
    uint size = g_uiMaxTempHeap;
    while (heap.Startup(size, nullptr) == 0 && size >= step)
        size -= step;
    return true;
}

// 004769c0
TempHeap* GetTempHeap()
{
    static TempHeap heap;
    static const bool started = Start(heap);
    (void)started;
    return &heap;
}
