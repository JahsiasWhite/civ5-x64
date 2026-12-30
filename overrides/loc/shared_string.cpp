#include "Localization/SharedString.h"
#include <cstring>

namespace Localization {

SharedString::SharedString(const char* szText, size_t uiLength)
    : m_BufferLength(uiLength + 1), m_offset(0), m_length(uiLength)
{
    char* szBuffer = new char[uiLength + 1]();
    if (uiLength != 0)
        memcpy(szBuffer, szText, uiLength);
    m_spBuffer.reset(szBuffer, std::default_delete<char[]>());
}

SharedString::SharedString(const SharedString& copy) = default;
SharedString& SharedString::operator=(const SharedString& other) = default;

const char* SharedString::GetBuffer(size_t& ruiBufferLength) const
{
    ruiBufferLength = m_BufferLength;
    return m_spBuffer.get();
}

const char* SharedString::GetString(size_t& ruiLength) const
{
    ruiLength = m_length;
    return GetText();
}

size_t SharedString::GetBufferLength() const { return m_BufferLength; }
size_t SharedString::GetOffset() const { return m_offset; }
size_t SharedString::GetLength() const { return m_length; }

bool SharedString::SetOffsetAndLength(size_t uiOffset, size_t uiLength)
{
    if (uiOffset + uiLength > m_BufferLength)
        return false;
    m_offset = uiOffset;
    m_length = uiLength;
    return true;
}

bool SharedString::operator==(const SharedString& kOther) const
{
    return m_length == kOther.m_length && strncmp(GetText(), kOther.GetText(), m_length) == 0;
}

}  // namespace Localization
