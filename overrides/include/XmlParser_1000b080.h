// The XML document the serializer parses into: a tree of nodes in 64 KB blocks of memory.
// Names and values point into the parsed text. Parse errors return false or null.
#pragma once
#include <cstdlib>
#include <new>
#include "XmlCharRefs_10009f00.h"

// Whitespace, element-name and attribute-name characters.
extern const unsigned char g_xmlWhitespace_10078c60[256];
extern const unsigned char g_xmlNodeName_10078d60[256];
extern const unsigned char g_xmlAttrName_10078e60[256];
// What an element's text goes on over, and what of that needs no decoding.
extern const unsigned char g_xmlCharClass_10079360[256];
extern const unsigned char g_xmlCharClass_10079560[256];
extern const unsigned char g_empty_1061b6e4[];

// Decode '...' and "..." attribute values in place; they return the value's end.
char* ExpandSingleQuoted_10009aa0(char*& text);
char* ExpandDoubleQuoted_10009cd0(char*& text);

template<const unsigned char* kTable>
inline void SkipChars_1000b080(char*& text)
{
    while (kTable[(unsigned char)*text])
        ++text;
}

struct XmlNode_1000b080;

// What nodes and attributes have in common.
struct XmlBase_1000b080 {
    void SetName(char* name, unsigned int size)
    {
        m_name = name;
        m_nameSize = size;
    }
    void SetValue(char* value, unsigned int size)
    {
        m_value = value;
        m_valueSize = size;
    }

    char* m_name = nullptr;
    char* m_value = nullptr;
    unsigned int m_nameSize = 0;
    unsigned int m_valueSize = 0;
    XmlNode_1000b080* m_parent = nullptr;
};

struct XmlAttribute_1000b080 : public XmlBase_1000b080 {
    XmlAttribute_1000b080* m_prev = nullptr;
    XmlAttribute_1000b080* m_next = nullptr;
};

struct XmlNode_1000b080 : public XmlBase_1000b080 {
    XmlNode_1000b080(int type) : m_type(type) {}

    void AppendNode(XmlNode_1000b080* child)
    {
        child->m_prevSibling = m_firstNode ? m_lastNode : nullptr;
        (m_firstNode ? m_lastNode->m_nextSibling : m_firstNode) = child;
        m_lastNode = child;
        child->m_parent = this;
        child->m_nextSibling = nullptr;
    }
    void AppendAttribute(XmlAttribute_1000b080* attribute)
    {
        attribute->m_prev = m_firstAttribute ? m_lastAttribute : nullptr;
        (m_firstAttribute ? m_lastAttribute->m_next : m_firstAttribute) = attribute;
        m_lastAttribute = attribute;
        attribute->m_parent = this;
        attribute->m_next = nullptr;
    }

    int m_type;
    XmlNode_1000b080* m_firstNode = nullptr;
    XmlNode_1000b080* m_lastNode = nullptr;
    XmlAttribute_1000b080* m_firstAttribute = nullptr;
    XmlAttribute_1000b080* m_lastAttribute = nullptr;
    XmlNode_1000b080* m_prevSibling = nullptr;
    XmlNode_1000b080* m_nextSibling = nullptr;
};

struct XmlPool_1000b080 {
    enum { BLOCK_SIZE = 0x10000 };
    struct Chunk {
        Chunk* next;
        char* cursor;
    };

    XmlPool_1000b080() : m_head(&m_base), m_remaining(BLOCK_SIZE)
    {
        m_base.next = nullptr;
        m_base.cursor = m_buf;
    }
    ~XmlPool_1000b080()
    {
        while (m_head != &m_base) {
            Chunk* next = m_head->next;
            free(m_head);
            m_head = next;
        }
    }
    XmlPool_1000b080(const XmlPool_1000b080&) = delete;
    XmlPool_1000b080& operator=(const XmlPool_1000b080&) = delete;

    void* Alloc(size_t size)
    {
        if ((size_t)(m_head->cursor - (char*)(m_head + 1)) + size > m_remaining) {
            m_remaining = size <= BLOCK_SIZE ? (size_t)BLOCK_SIZE : size;
            Chunk* chunk = (Chunk*)malloc(sizeof(Chunk) + m_remaining);
            if (chunk == nullptr)
                return nullptr;
            chunk->next = m_head;
            chunk->cursor = (char*)(chunk + 1);
            m_head = chunk;
        }
        void* result = m_head->cursor;
        m_head->cursor += size;
        return result;
    }

    Chunk* m_head;
    size_t m_remaining;
    Chunk m_base;  // m_buf is its memory
    char m_buf[BLOCK_SIZE];
};

struct XmlDocument_1000b080 : public XmlNode_1000b080 {
    XmlDocument_1000b080() : XmlNode_1000b080(0) {}

    // Changes the text while decoding it.
    bool Parse(char* text);
    XmlNode_1000b080* ParseNode(char*& text);
    XmlNode_1000b080* ParseElement(char*& text);
    bool ParseAttributes(char*& text, XmlNode_1000b080* node);
    bool ParseContents(char*& text, XmlNode_1000b080* node);

    // The constructs the parser skips. All return null.
    XmlNode_1000b080* SkipXmlDeclaration(char*& text);
    XmlNode_1000b080* SkipProcessingInstruction(char*& text);
    XmlNode_1000b080* SkipComment(char*& text);
    XmlNode_1000b080* SkipCData(char*& text);
    XmlNode_1000b080* SkipDoctype(char*& text);

    XmlPool_1000b080 m_pool;
};
