// Localization::SharedString: a piece of a string buffer that several instances share.
// Sizes are size_t, as in the SDK header.
#pragma once
#include "Localization/LocalizationAPI.h"
#include <cstddef>
#include <memory>

namespace Localization {

class CVLOCALIZATION_API SharedString {
    friend class String;
public:
    SharedString();
    SharedString(const char* szText, size_t uiLength);
    SharedString(const SharedString& copy);
    SharedString& operator=(const SharedString& other);
    ~SharedString();

    const char* GetBuffer(size_t& ruiBufferLength) const;
    const char* GetString(size_t& ruiLength) const;
    size_t GetBufferLength() const;
    size_t GetOffset() const;
    size_t GetLength() const;
    bool SetOffsetAndLength(size_t uiOffset, size_t uiLength);
    bool operator==(const SharedString& kOther) const;

    // Start of the piece; the buffer goes on after its end.
    const char* GetText() const { return m_spBuffer.get() + m_offset; }

private:
    std::tr1::shared_ptr<const char> m_spBuffer;
    size_t m_BufferLength;
    size_t m_offset;
    size_t m_length;
};

}  // namespace Localization
