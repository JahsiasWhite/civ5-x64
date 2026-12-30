// Handles on the parsed XML, under each class name the decomp's files call them by.
#include "XmlElement_10076390.h"
#include "XmlParser_1000b080.h"
#include <cstring>
#include <sstream>
#include <string>

const char* __stdcall SkipProcessingInstruction_1000ac80(const char** cursor);
const char* __stdcall SkipProcessingInstruction_10009970(const char** cursor);
const char* __stdcall SkipComment_100099a0(const char** cursor);
const char* __stdcall SkipCData_100099d0(const char** cursor);
const char* __stdcall SkipDecl_10009a00(const char** cursor);

namespace {

XmlBase_1000b080* Base(const void* handle) { return static_cast<const Unk_10078b54*>(handle)->m_node; }
XmlNode_1000b080* Node(const void* handle) { return static_cast<XmlNode_1000b080*>(Base(handle)); }
XmlAttribute_1000b080* Attribute(const void* handle) { return static_cast<XmlAttribute_1000b080*>(Base(handle)); }

// Points the handle at a node, unless there is none.
bool Move(void* handle, XmlBase_1000b080* node)
{
    if (node == nullptr)
        return false;
    static_cast<Unk_10078b54*>(handle)->m_node = node;
    return true;
}

void GetName(const void* handle, const char*& text, unsigned int& length)
{
    const XmlBase_1000b080* node = Base(handle);
    text = node->m_name ? node->m_name : "";
    length = node->m_name ? node->m_nameSize : 0;
}

void GetValue(const void* handle, const char*& text, unsigned int& length)
{
    const XmlBase_1000b080* node = Base(handle);
    text = node->m_value ? node->m_value : "";
    length = node->m_value ? node->m_valueSize : 0;
}

bool IsAscii(const char* text, unsigned int length)
{
    for (unsigned int i = 0; i < length; ++i)
        if (text[i] & 0x80)
            return false;
    return true;
}

bool Matches(const XmlBase_1000b080* node, const void* name, unsigned int length)
{
    return (node->m_name ? node->m_nameSize : 0) == length && memcmp(node->m_name, name, length) == 0;
}

XmlNode_1000b080* FindFrom(XmlNode_1000b080* node, const void* name, unsigned int length)
{
    while (node && !Matches(node, name, length))
        node = node->m_nextSibling;
    return node;
}

bool FindChild(const void* handle, void* out, const void* name, unsigned int length)
{
    return Node(handle) && Move(out, FindFrom(Node(handle)->m_firstNode, name, length));
}

bool FindSibling(const void* handle, void* out, const void* name, unsigned int length)
{
    return Node(handle) && Move(out, FindFrom(Node(handle)->m_nextSibling, name, length));
}

bool FindAttribute(const void* handle, void* out, const void* name, unsigned int length)
{
    if (!Node(handle))
        return false;
    XmlAttribute_1000b080* attribute = Node(handle)->m_firstAttribute;
    while (attribute && !Matches(attribute, name, length))
        attribute = attribute->m_next;
    return Move(out, attribute);
}

// Only ASCII values can be read this way.
bool GetValueString(const void* handle, std::string& out)
{
    const char* text;
    unsigned int length;
    GetValue(handle, text, length);
    if (!IsAscii(text, length))
        return false;
    out.assign(text, length);
    return true;
}

bool GetValueBool(const void* handle, bool& out)
{
    std::string text;
    if (!GetValueString(handle, text))
        return false;
    const char c = text.at(0);
    if (c == 't' || c == 'T' || c == 'f' || c == 'F') {
        out = c == 't' || c == 'T';
        return true;
    }
    std::stringstream ss;
    ss << text;
    bool value;
    if ((ss >> value).fail())
        return false;
    out = value;
    return true;
}

}  // namespace

XmlDoc_1000afe0::XmlDoc_1000afe0() { m_node = new XmlDocument_1000b080; }
XmlDoc_1000afe0::~XmlDoc_1000afe0() { delete &Document(); }
XmlDocument_1000b080& XmlDoc_1000afe0::Document() const { return *static_cast<XmlDocument_1000b080*>(m_node); }

class XmlReaderOwner_1000b170 {
public:
    bool Read(void* pSource);
};
// A file that can't be parsed to its end still counts as read, as in the original.
bool XmlReaderOwner_1000b170::Read(void* pSource)
{
    reinterpret_cast<XmlDoc_1000afe0*>(this)->Document().Parse((char*)pSource);
    return true;
}

XmlNode_1000b080* XmlDocument_1000b080::SkipXmlDeclaration(char*& text)
{
    SkipProcessingInstruction_1000ac80(const_cast<const char**>(&text));
    return nullptr;
}
XmlNode_1000b080* XmlDocument_1000b080::SkipProcessingInstruction(char*& text)
{
    SkipProcessingInstruction_10009970(const_cast<const char**>(&text));
    return nullptr;
}
XmlNode_1000b080* XmlDocument_1000b080::SkipComment(char*& text)
{
    SkipComment_100099a0(const_cast<const char**>(&text));
    return nullptr;
}
XmlNode_1000b080* XmlDocument_1000b080::SkipCData(char*& text)
{
    SkipCData_100099d0(const_cast<const char**>(&text));
    return nullptr;
}
XmlNode_1000b080* XmlDocument_1000b080::SkipDoctype(char*& text)
{
    SkipDecl_10009a00(const_cast<const char**>(&text));
    return nullptr;
}

bool XmlElement_10076390::Matches(const char* szName, const unsigned int& uiLength)
{
    return ::Matches(m_node, szName, uiLength);
}
bool XmlElement_10076390::FirstChild(XmlElement_10076390* pOut)
{
    return m_node && Move(pOut, Node(this)->m_firstNode);
}
bool XmlElement_10076390::NextSibling(XmlElement_10076390* pOut)
{
    return m_node && Move(pOut, Node(this)->m_nextSibling);
}
bool XmlElement_10076390::Name(const char** pszName, unsigned int* puiLength)
{
    GetName(this, *pszName, *puiLength);
    return true;
}
bool XmlElement_10076390::GetAttribute(std::string& strValue, const char* szName, unsigned int uiLength)
{
    Unk_10078b54 attribute;
    return FindAttribute(this, &attribute, szName, uiLength) && GetValueString(&attribute, strValue);
}
bool XmlElement_10076390::Text(const char*& szText, unsigned int& uiLength)
{
    const char* text;
    unsigned int length;
    GetName(this, text, length);
    if (!IsAscii(text, length))
        return false;
    szText = text;
    uiLength = length;
    return true;
}

class Host_100084d0 {
public:
    bool CallSlot1(void* a, void* b);
};
bool Host_100084d0::CallSlot1(void* a, void* b)
{
    GetValue(this, *(const char**)a, *(unsigned int*)b);
    return true;
}

struct Handle_1000a970;
class Cursor_1000a970 {
public:
    bool Step18(Handle_1000a970* out);
};
bool Cursor_1000a970::Step18(Handle_1000a970* out) { return Move(out, Node(this)->m_firstNode); }

struct Handle_1000a4a0;
class Cursor_1000a4a0 {
public:
    bool Step20(Handle_1000a4a0* out);
};
bool Cursor_1000a4a0::Step20(Handle_1000a4a0* out) { return Node(this) && Move(out, Node(this)->m_firstAttribute); }

struct Handle_1000a410;
class Cursor_1000a410 {
public:
    bool NextWithParent(Handle_1000a410* out);
};
bool Cursor_1000a410::NextWithParent(Handle_1000a410* out)
{
    return Attribute(this)->m_parent && Move(out, Attribute(this)->m_next);
}

class Tree_1000ad40 {
public:
    int CountNodes(int depth) const;
};
// Only asked for direct children.
int Tree_1000ad40::CountNodes(int) const
{
    if (!Node(this))
        return -1;
    int count = 0;
    for (const XmlNode_1000b080* child = Node(this)->m_firstNode; child; child = child->m_nextSibling)
        ++count;
    return count;
}

struct XmlDoc_1000a470 {
    int CountNodes();
};
int XmlDoc_1000a470::CountNodes()
{
    if (!Node(this))
        return -1;
    int count = 0;
    for (const XmlAttribute_1000b080* attribute = Node(this)->m_firstAttribute; attribute; attribute = attribute->m_next)
        ++count;
    return count;
}

struct XmlHandle_1000a9b0 {
    bool GetFirstChild(XmlHandle_1000a9b0& out, const unsigned char* name, unsigned int len);
};
bool XmlHandle_1000a9b0::GetFirstChild(XmlHandle_1000a9b0& out, const unsigned char* name, unsigned int len)
{
    return FindChild(this, &out, name, len);
}

struct XmlHandle_1000a570 {
    bool GetChild(XmlHandle_1000a570& out, const unsigned char* name, unsigned int len);
};
bool XmlHandle_1000a570::GetChild(XmlHandle_1000a570& out, const unsigned char* name, unsigned int len)
{
    return FindSibling(this, &out, name, len);
}

struct XmlHandle_100730c0 {
    bool GetAttribute(XmlHandle_100730c0& out, const unsigned char* name, unsigned int len);
    bool GetChild(XmlHandle_100730c0& out, const unsigned char* name, unsigned int len);
    bool GetFirstChild(XmlHandle_100730c0& out, const unsigned char* name, unsigned int len);
};
bool XmlHandle_100730c0::GetAttribute(XmlHandle_100730c0& out, const unsigned char* name, unsigned int len)
{
    return FindAttribute(this, &out, name, len);
}
bool XmlHandle_100730c0::GetChild(XmlHandle_100730c0& out, const unsigned char* name, unsigned int len)
{
    return FindSibling(this, &out, name, len);
}
bool XmlHandle_100730c0::GetFirstChild(XmlHandle_100730c0& out, const unsigned char* name, unsigned int len)
{
    return FindChild(this, &out, name, len);
}

struct TextObj_100730c0 {
    bool GetAsciiString(std::string& out);
};
bool TextObj_100730c0::GetAsciiString(std::string& out) { return GetValueString(this, out); }

struct XmlHandle_10072900 {
    bool GetAttribute(XmlHandle_10072900& out, const unsigned char* name, unsigned int len);
};
bool XmlHandle_10072900::GetAttribute(XmlHandle_10072900& out, const unsigned char* name, unsigned int len)
{
    return FindAttribute(this, &out, name, len);
}

struct TextObj_10072900 {
    bool GetAsciiString(std::string& out);
    bool GetBool(bool& out);
};
bool TextObj_10072900::GetAsciiString(std::string& out) { return GetValueString(this, out); }
bool TextObj_10072900::GetBool(bool& out) { return GetValueBool(this, out); }
