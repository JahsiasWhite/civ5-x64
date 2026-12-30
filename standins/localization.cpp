#include "CvGameCoreDLLPCH.h"
#include <cstring>

namespace Localization {

StringParameter::StringParameter()
    : ArgumentIndex(0), uiTextKeyStart(0), lenTextKey(0), uiParameterStart(0), uiParameterEnd(0),
      uiTransformTagStart(0), uiTransformTagEnd(0)
{
}
StringParameter::StringParameter(const StringParameter&) = default;
ParameterArgument::ParameterArgument(const ParameterArgument&) = default;
SingleFormString::~SingleFormString() {}
SingleFormString& SingleFormString::operator=(const SingleFormString&) = default;

SharedString::SharedString() : m_BufferLength(0), m_offset(0), m_length(0) {}
SharedString::SharedString(const SharedString&) = default;
SharedString& SharedString::operator=(const SharedString&) = default;
SharedString::SharedString(const char* text, size_t length)
    : m_Buffer(new char[length + 1], std::default_delete<char[]>()), m_BufferLength(length), m_offset(0), m_length(length)
{
    memcpy(m_Buffer.get(), text, length);
    m_Buffer.get()[length] = 0;
}
const char* SharedString::GetString(size_t& length) const
{
    length = m_length;
    return m_Buffer ? m_Buffer.get() + m_offset : "";
}

String String::Empty;

String::String() : m_pkLanguage(nullptr) {}
String::String(const char* text) : m_pkLanguage(nullptr) { *this = text; }
String::String(const String&) = default;
String::~String() {}
String& String::operator=(const String&) = default;
String& String::operator=(const char* text)
{
    m_BaseString = text ? SharedString(text, strlen(text)) : SharedString();
    return *this;
}

bool String::IsEmpty() const
{
    size_t length;
    m_BaseString.GetString(length);
    return length == 0;
}
const char* String::toUTF8()
{
    size_t length;
    return m_BaseString.GetString(length);
}
const char* String::toUTF8(size_t& bytes, int) { return m_BaseString.GetString(bytes); }

bool String::PushArgument(const char*) { return true; }
bool String::PushArgument(const char*, size_t) { return true; }
bool String::PushArgument(const int) { return true; }
bool String::PushArgument(const float) { return true; }
bool String::PushArgument(const String&) { return true; }

String Lookup(const char* key) { return String(key); }

}
