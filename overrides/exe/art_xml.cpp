// The engine's XML reader for its art files. It is the same one as the database DLL's.
#include "art_xml.h"
#include "XmlDoc_1000afe0.h"
#include "XmlParser_1000b080.h"
#include "engine_catalog.h"
#include <cstring>

extern const unsigned char g_xmlDigitValue_10079660[256];

template <class T> bool ParseValue(T& out, const char* text, int length);

// The names that the decomp's files declare.
extern const char g_szType_00943044[] = "Type";
extern const char g_szfriendly_0094304c[] = "friendly";
extern const char g_szType_00943058[] = "Type";
extern const char g_szLandmarkArtInfos_00943060[] = "LandmarkArtInfos";
extern const char g_szLandmarkArtInfo_00943074[] = "LandmarkArtInfo";
extern const char g_szEra_00943084[] = "Era";
extern const char g_szImprovementType_00943124[] = "ImprovementType";
extern const char g_szResourceType_00943134[] = "ResourceType";
extern const char g_szState_00943144[] = "State";
extern const char g_szfScale_0094314c[] = "fScale";
extern const char g_szFXSXML_00943154[] = "FXSXML";
extern const char g_szLayoutHandler_0094315c[] = "LayoutHandler";
extern const char g_szbTerrainContour_0094316c[] = "bTerrainContour";
extern const char g_szTech_0094317c[] = "Tech";
extern const char g_szTrue_00943184[] = "True";
extern const char g_szLandmarkArtInfo_0094318c[] = "LandmarkArtInfo";
extern const char g_szImprovementTypes_0094319c[] = "ImprovementTypes";
extern const char g_szLandmarkTypes_00943204[] = "LandmarkTypes";
extern const char g_szImprovement_00943214[] = "Improvement";
extern const char g_szLandmarkTypes_00943220[] = "LandmarkTypes";
extern const char g_szResourceTypes_00943230[] = "ResourceTypes";
extern const char g_szResource_00943240[] = "Resource";
extern const char g_szLandmarkTypes_0094324c[] = "LandmarkTypes";
extern const char g_szLayoutHandlerTypes_0094325c[] = "LayoutHandlerTypes";
extern const char g_szLayoutHandler_00943270[] = "LayoutHandler";
extern const char g_szArtInfo_009432d8[] = "ArtInfo";
extern const char g_szType_009432e0[] = "Type";
extern const char g_szAsset_009432e8[] = "Asset";
extern const char g_szArtInfo_009432f0[] = "ArtInfo";

template <class T> static T* Get(const void* handle)
{
    static_assert(sizeof(T*) <= sizeof(XmlNode_004a5200), "no room for a pointer");
    T* node;
    std::memcpy(&node, handle, sizeof(node));
    return node;
}

template <class T> static bool Move(void* handle, T* node)
{
    if (!node)
        return false;
    std::memcpy(handle, &node, sizeof(node));
    return true;
}

static bool GetValue(const XmlBase_1000b080* node, const char** text, unsigned int* length)
{
    if (!node)
        return false;
    *text = node->m_value ? node->m_value : "";
    *length = node->m_value ? node->m_valueSize : 0;
    return true;
}

static bool Matches(const XmlBase_1000b080* node, const char* name, unsigned int length)
{
    return !name || ((node->m_name ? node->m_nameSize : 0) == length && std::memcmp(node->m_name, name, length) == 0);
}

static XmlNode_1000b080* FindFrom(XmlNode_1000b080* node, const char* name, unsigned int length)
{
    while (node && !Matches(node, name, length))
        node = node->m_nextSibling;
    return node;
}

XmlAttribute_004a4ff0::XmlAttribute_004a4ff0() : m_ai00() {}
XmlAttribute_004a4ff0::~XmlAttribute_004a4ff0() {}

bool XmlAttribute_004a4ff0::GetText(const char** text, unsigned int* length)
{
    return GetValue(Get<XmlAttribute_1000b080>(this), text, length);
}

static bool IsAscii(const char* text, unsigned int length)
{
    for (unsigned int i = 0; i < length; ++i) {
        if (text[i] & 0x80)
            return false;
    }
    return true;
}

static bool ReadBoolText(bool* value, const char* text, unsigned int length)
{
    if (length == 0)
        return false;
    if (std::strchr("tTfF", text[0])) {
        *value = text[0] == 't' || text[0] == 'T';
        return true;
    }
    return ParseValue<bool>(*value, text, length);
}

// f_0047a2b0
bool XmlAttribute_004a4ff0::ReadInt(int* value)
{
    const char* text;
    unsigned int length;
    return GetText(&text, &length) && IsAscii(text, length) && ParseValue<int>(*value, text, length);
}

// f_0047a1f0
bool XmlAttribute_004a4ff0::ReadBool(bool* value)
{
    const char* text;
    unsigned int length;
    return GetText(&text, &length) && IsAscii(text, length) && ReadBoolText(value, text, length);
}

XmlNode_004a5200::XmlNode_004a5200() : m_ai00() {}
XmlNode_004a5200::~XmlNode_004a5200() {}

// f_0047a770
bool XmlNode_004a5200::FirstChild(XmlNode_004a5200* child, const char* name, unsigned int length) const
{
    XmlNode_1000b080* const node = Get<XmlNode_1000b080>(this);
    return node && Move(child, FindFrom(node->m_firstNode, name, length));
}

// f_0047a7d0
bool XmlNode_004a5200::NextSibling(XmlNode_004a5200* next, const char* name, unsigned int length) const
{
    XmlNode_1000b080* const node = Get<XmlNode_1000b080>(this);
    return node && Move(next, FindFrom(node->m_nextSibling, name, length));
}

bool XmlNode_004a5200::FirstAttribute(XmlAttribute_004a4ff0* attribute, const char* name, unsigned int length) const
{
    XmlNode_1000b080* const node = Get<XmlNode_1000b080>(this);
    XmlAttribute_1000b080* found = node ? node->m_firstAttribute : nullptr;
    while (found && !Matches(found, name, length))
        found = found->m_next;
    return Move(attribute, found);
}

bool XmlNode_004a5200::GetText(const char** text, unsigned int* length)
{
    return GetValue(Get<XmlNode_1000b080>(this), text, length);
}

// f_004e2b70, f_0047a370
bool XmlNode_004a5200::GetAttribute(std::string* value, const char* name) const
{
    XmlAttribute_004a4ff0 attribute;
    const char* text;
    unsigned int length;
    if (!FirstAttribute(&attribute, name, (unsigned int)std::strlen(name)) || !attribute.GetText(&text, &length) || !IsAscii(text, length))
        return false;
    value->assign(text, length);
    return true;
}

std::string XmlNode_004a5200::GetName() const
{
    const XmlNode_1000b080* const node = Get<XmlNode_1000b080>(this);
    return node && node->m_name ? std::string(node->m_name, node->m_nameSize) : std::string();
}

// f_0047a400
bool XmlNode_004a5200::GetAscii(const char** text, unsigned int* length)
{
    const char* value;
    unsigned int size;
    if (!GetText(&value, &size) || !IsAscii(value, size))
        return false;
    *text = value;
    *length = size;
    return true;
}

// f_0047a270
bool XmlNode_004a5200::ReadFloat(float* value)
{
    const char* text;
    unsigned int length;
    return GetAscii(&text, &length) && ParseValue<float>(*value, text, length);
}

// f_0047a2b0
bool XmlNode_004a5200::ReadInt(int* value)
{
    const char* text;
    unsigned int length;
    return GetAscii(&text, &length) && ParseValue<int>(*value, text, length);
}

// f_0047a1f0
bool XmlNode_004a5200::ReadBool(bool* value)
{
    const char* text;
    unsigned int length;
    return GetAscii(&text, &length) && ReadBoolText(value, text, length);
}

class XmlCursor_004a5200 : public XmlNode_004a5200 {
public:
    XmlCursor_004a5200();
};
XmlCursor_004a5200::XmlCursor_004a5200() {}

struct LoadedXml {
    std::string text;
    XmlDoc_1000afe0 document;
};

// The engine refuses text with mistakes, which the database DLL's copy of the reader passes over. These are the checks of
// f_0047b2f0, in its order.
class XmlCheck {
public:
    explicit XmlCheck(const char* text) : m_at(text) {}
    bool Run()
    {
        if (std::strncmp(m_at, "\xef\xbb\xbf", 3) == 0)
            m_at += 3;
        for (;;) {
            Skip(g_xmlWhitespace_10078c60);
            if (*m_at == 0)
                return true;
            if (*m_at++ != '<' || !Node())
                return false;
        }
    }

private:
    void Skip(const unsigned char (&allowed)[256])
    {
        while (allowed[(unsigned char)*m_at])
            ++m_at;
    }
    bool SkipPast(const char* end)
    {
        const char* const found = std::strstr(m_at, end);
        if (found)
            m_at = found + std::strlen(end);
        return found != nullptr;
    }
    bool Starts(const char* text) const { return std::strncmp(m_at, text, std::strlen(text)) == 0; }

    bool Node()
    {
        if (*m_at == '?')
            return ++m_at, SkipPast("?>");
        if (*m_at != '!')
            return Element();
        if (Starts("!--"))
            return m_at += 3, SkipPast("-->");
        if (Starts("![CDATA["))
            return m_at += 8, SkipPast("]]>");
        if (Starts("!DOCTYPE") && g_xmlWhitespace_10078c60[(unsigned char)m_at[8]])
            return m_at += 9, Doctype();
        return SkipPast(">");
    }

    bool Doctype()
    {
        int depth = 0;
        for (; *m_at; ++m_at) {
            if (*m_at == '>' && depth == 0)
                return ++m_at, true;
            if (*m_at == '[')
                ++depth;
            else if (*m_at == ']' && depth > 0)
                --depth;
        }
        return false;
    }

    bool Element()
    {
        const char* const name = m_at;
        Skip(g_xmlNodeName_10078d60);
        if (m_at == name)
            return false;
        Skip(g_xmlWhitespace_10078c60);
        if (!Attributes())
            return false;
        if (*m_at == '>')
            return ++m_at, Contents();
        return *m_at++ == '/' && *m_at++ == '>';
    }

    bool Attributes()
    {
        while (g_xmlAttrName_10078e60[(unsigned char)*m_at]) {
            const char* const name = m_at++;
            Skip(g_xmlAttrName_10078e60);
            if (m_at == name)
                return false;
            Skip(g_xmlWhitespace_10078c60);
            if (*m_at++ != '=')
                return false;
            Skip(g_xmlWhitespace_10078c60);
            const char quote = *m_at++;
            if ((quote != '\'' && quote != '"') || !Text(quote) || *m_at++ != quote)
                return false;
            Skip(g_xmlWhitespace_10078c60);
        }
        return true;
    }

    bool Contents()
    {
        for (;;) {
            Skip(g_xmlWhitespace_10078c60);
            if (!Text('<') || *m_at == 0)
                return false;
            ++m_at;
            if (*m_at != '/') {
                if (!Node())
                    return false;
                continue;
            }
            ++m_at;
            Skip(g_xmlNodeName_10078d60);
            Skip(g_xmlWhitespace_10078c60);
            return *m_at++ == '>';
        }
    }

    // Up to `end` or the text's end. Only characters given by number can be wrong.
    bool Text(char end)
    {
        while (*m_at && *m_at != end) {
            if (*m_at++ != '&' || *m_at != '#')
                continue;
            ++m_at;
            const bool hex = *m_at == 'x';
            m_at += hex;
            unsigned int code = 0;
            for (; g_xmlDigitValue_10079660[(unsigned char)*m_at] != 0xff; ++m_at)
                code = code * (hex ? 16 : 10) + g_xmlDigitValue_10079660[(unsigned char)*m_at];
            if (code >= 0x110000 || *m_at++ != ';')
                return false;
        }
        return true;
    }

    const char* m_at;
};

// 00479720, 004798e0
XmlDocument_004fed30::XmlDocument_004fed30() : m_ap{new LoadedXml} {}
XmlDocument_004fed30::~XmlDocument_004fed30() { delete static_cast<LoadedXml*>(m_ap[0]); }

// 00479980
bool XmlDocument_004fed30::Load(const char* file)
{
    std::string text;
    return ReadGameFile(file, text) && Parse(text);
}

// 00479bf0
bool XmlDocument_004fed30::Parse(const std::string& text)
{
    if (!XmlCheck(text.c_str()).Run())
        return false;
    LoadedXml& xml = *static_cast<LoadedXml*>(m_ap[0]);
    xml.text = text;
    return xml.document.Document().Parse(&xml.text[0]);
}

// 00479c50: the first element
bool XmlDocument_004fed30::FindRoot(XmlNode_004a5200* root) const
{
    XmlNode_1000b080* node = static_cast<LoadedXml*>(m_ap[0])->document.Document().m_firstNode;
    while (node && node->m_type != 1)
        node = node->m_nextSibling;
    return Move(root, node);
}

bool FindElement_00626710(XmlNode_004a5200* node, const XmlDocument_004fed30* document, const char* name, const char* parent)
{
    const unsigned int length = (unsigned int)std::strlen(name);
    XmlNode_004a5200 root;
    document->FindRoot(&root);
    return root.FirstChild(node, name, length)
        || (parent && root.FirstChild(node, parent, (unsigned int)std::strlen(parent)) && node->FirstChild(node, name, length));
}
