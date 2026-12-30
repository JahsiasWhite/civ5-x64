// The compressed part of a saved game (table 009a75b8): zlib data in blocks of up to 64 KB, each after its size.
#pragma once
#include "FDataStream.h"
#include "zlib.h"

class CompressedStream : public FDataStream {
public:
    CompressedStream(FDataStream& stream, bool read);
    ~CompressedStream() override;

    unsigned int ReadIt(unsigned int size, void* data) override;
    unsigned int WriteIt(unsigned int size, const void* data) override;
    void Skip(unsigned int) override {}
    void Rewind() override {}
    bool AtEnd() const override { return m_kStream.AtEnd(); }
    void FastFwd() override {}
    // Ends the compressed data; what is written afterwards starts a new one.
    void Flush() override;
    unsigned int GetEOF() const override { return 0x7fffffff; }

    bool HasInput() const { return m_kZip.avail_in != 0; }

private:
    void WriteBlock(int size);

    FDataStream& m_kStream;
    z_stream m_kZip;
    unsigned char m_abBlock[0x10000];
    bool m_bStarted;
    bool m_bRead;
};
