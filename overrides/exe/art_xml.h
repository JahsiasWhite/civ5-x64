// The engine's handles on XML documents, as the decomp's files declare them.
#pragma once
#include <string>

struct XmlNode_1000b080;

class XmlAttribute_004a4ff0 {
public:
    XmlAttribute_004a4ff0();
    ~XmlAttribute_004a4ff0();
    bool GetText(const char** text, unsigned int* length);
    // The value stays as it was when these fail.
    bool ReadInt(int* value);
    bool ReadBool(bool* value);
    int m_ai00[2];
};

class XmlNode_004a5200 {
public:
    XmlNode_004a5200();
    ~XmlNode_004a5200();
    // These move the other handle, which may be this one; it stays where it is when there is no such element.
    bool FirstChild(XmlNode_004a5200* child, const char* name, unsigned int length) const;
    bool NextSibling(XmlNode_004a5200* next, const char* name, unsigned int length) const;
    bool FirstAttribute(XmlAttribute_004a4ff0* attribute, const char* name, unsigned int length) const;
    // False if there is no such attribute or it isn't all ASCII; the value stays as it was.
    bool GetAttribute(std::string* value, const char* name) const;
    std::string GetName() const;
    bool GetText(const char** text, unsigned int* length);
    // Only text that is all ASCII.
    bool GetAscii(const char** text, unsigned int* length);
    bool ReadFloat(float* value);
    bool ReadInt(int* value);
    bool ReadBool(bool* value);
    int m_ai00[2]; // room for a pointer
};

class XmlDocument_004fed30 {
public:
    XmlDocument_004fed30();
    XmlDocument_004fed30(const XmlDocument_004fed30&) = delete;
    ~XmlDocument_004fed30();
    // Finds the file as the engine does.
    bool Load(const char* file);
    bool Parse(const std::string& text);
    bool FindRoot(XmlNode_004a5200* root) const;
    void* m_ap[3];
};

// f_00626710: right under the root, or else under the parent with that name.
bool FindElement_00626710(XmlNode_004a5200* node, const XmlDocument_004fed30* document, const char* name, const char* parent);
