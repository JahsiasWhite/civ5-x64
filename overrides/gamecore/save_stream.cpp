// Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "save_stream.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

[[noreturn]] static void Fail(const char* text)
{
#ifdef __cpp_exceptions
    throw std::runtime_error(text);
#else
    std::fprintf(stderr, "%s\n", text);
    std::abort();
#endif
}

// 00799570. The original can also hash the data, but does nothing with the result.
CompressedStream::CompressedStream(FDataStream& stream, bool read)
    : m_kStream(stream), m_kZip(), m_bStarted(false), m_bRead(read)
{
}
CompressedStream::~CompressedStream()
{
    if (m_bStarted)
        m_bRead ? inflateEnd(&m_kZip) : deflateEnd(&m_kZip);
}

// 00799630
unsigned int CompressedStream::ReadIt(unsigned int size, void* data)
{
    if (!m_bRead)
        Fail("Not a readable stream");
    if (!m_bStarted) {
        std::memset(&m_kZip, 0, sizeof(m_kZip));
        inflateInit(&m_kZip);
        m_bStarted = true;
    }
    m_kZip.next_out = static_cast<Bytef*>(data);
    m_kZip.avail_out = size;
    while (m_kZip.avail_out > 0) {
        if (m_kZip.avail_in == 0) {
            int block;
            if (m_kStream.ReadIt(sizeof(block), &block) != sizeof(block))
                Fail("Not enough data");
            if (block > static_cast<int>(sizeof(m_abBlock)))
                Fail("bytesInBuffer too big");
            if (block < 0)
                Fail("bytesInBuffer too small");
            if (m_kStream.ReadIt(block, m_abBlock) != static_cast<unsigned int>(block))
                Fail("Not enough data");
            m_kZip.avail_in = block;
            m_kZip.next_in = m_abBlock;
        }
        const int result = inflate(&m_kZip, Z_SYNC_FLUSH);
        if (result == Z_STREAM_END) {
            inflateEnd(&m_kZip);
            m_bStarted = false;
            break;
        }
        if (result != Z_OK)
            Fail("Error during inflate");
    }
    return size - m_kZip.avail_out;
}

void CompressedStream::WriteBlock(int size)
{
    m_kStream.WriteIt(sizeof(size), &size);
    m_kStream.WriteIt(size, m_abBlock);
    m_kZip.avail_out = sizeof(m_abBlock);
    m_kZip.next_out = m_abBlock;
}

// 00799900
unsigned int CompressedStream::WriteIt(unsigned int size, const void* data)
{
    if (m_bRead)
        Fail("Not a writable stream");
    if (!m_bStarted) {
        std::memset(&m_kZip, 0, sizeof(m_kZip));
        m_kZip.next_out = m_abBlock;
        m_kZip.avail_out = sizeof(m_abBlock);
        deflateInit(&m_kZip, Z_DEFAULT_COMPRESSION);
        m_bStarted = true;
    }
    m_kZip.next_in = static_cast<Bytef*>(const_cast<void*>(data));
    m_kZip.avail_in = size;
    deflate(&m_kZip, Z_NO_FLUSH);
    while (m_kZip.avail_in > 0) {
        WriteBlock(sizeof(m_abBlock));
        deflate(&m_kZip, Z_NO_FLUSH);
    }
    return size;
}

// 00799a40
void CompressedStream::Flush()
{
    if (m_bRead || !m_bStarted)
        return;
    deflate(&m_kZip, Z_SYNC_FLUSH);
    while (m_kZip.avail_out == 0) {
        WriteBlock(sizeof(m_abBlock));
        deflate(&m_kZip, Z_SYNC_FLUSH);
    }
    deflateEnd(&m_kZip);
    WriteBlock(sizeof(m_abBlock) - m_kZip.avail_out);
    m_kStream.Flush();
    m_bStarted = false;
}
