// Character classes of the XML reader.
#include "XmlAttrValue_10009aa0.h"
#include "XmlParser_1000b080.h"

namespace {

constexpr bool OneOf(int c, const char* set)
{
    for (; *set; ++set)
        if (*set == (char)c)
            return true;
    return c == 0;
}

constexpr unsigned char Digit(int c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0xff;
}

}  // namespace

#define ROW(f, n) f(n), f(n + 1), f(n + 2), f(n + 3), f(n + 4), f(n + 5), f(n + 6), f(n + 7), \
    f(n + 8), f(n + 9), f(n + 10), f(n + 11), f(n + 12), f(n + 13), f(n + 14), f(n + 15)
#define TABLE(f) ROW(f, 0), ROW(f, 16), ROW(f, 32), ROW(f, 48), ROW(f, 64), ROW(f, 80), ROW(f, 96), ROW(f, 112), \
    ROW(f, 128), ROW(f, 144), ROW(f, 160), ROW(f, 176), ROW(f, 192), ROW(f, 208), ROW(f, 224), ROW(f, 240)

#define WHITESPACE(c) ((c) != 0 && OneOf(c, " \t\r\n"))
#define NODE_NAME(c) !OneOf(c, " \t\r\n/>?")
#define ATTRIBUTE_NAME(c) !OneOf(c, " \t\r\n/>?!<=")
#define IN_SINGLE_QUOTES(c) !OneOf(c, "'")
#define IN_DOUBLE_QUOTES(c) !OneOf(c, "\"")
#define PLAIN_IN_SINGLE_QUOTES(c) !OneOf(c, "'&")
#define PLAIN_IN_DOUBLE_QUOTES(c) !OneOf(c, "\"&")
#define IN_TEXT(c) !OneOf(c, "<")
#define PLAIN_IN_TEXT(c) !OneOf(c, "<&")

const unsigned char g_xmlWhitespace_10078c60[256] = {TABLE(WHITESPACE)};
const unsigned char g_xmlNodeName_10078d60[256] = {TABLE(NODE_NAME)};
const unsigned char g_xmlAttrName_10078e60[256] = {TABLE(ATTRIBUTE_NAME)};
const unsigned char g_xmlCharClass_10078f60[256] = {TABLE(IN_SINGLE_QUOTES)};
const unsigned char g_xmlCharClass_10079060[256] = {TABLE(IN_DOUBLE_QUOTES)};
const unsigned char g_xmlCharClass_10079160[256] = {TABLE(PLAIN_IN_SINGLE_QUOTES)};
const unsigned char g_xmlCharClass_10079260[256] = {TABLE(PLAIN_IN_DOUBLE_QUOTES)};
const unsigned char g_xmlCharClass_10079360[256] = {TABLE(IN_TEXT)};
const unsigned char g_xmlCharClass_10079560[256] = {TABLE(PLAIN_IN_TEXT)};
const unsigned char g_xmlDigitValue_10079660[256] = {TABLE(Digit)};
const unsigned char g_empty_1061b6e4[] = {0};

char* ExpandSingleQuoted_10009aa0(char*& text)
{
    return ExpandAttrValue<AttrValuePred<'\''>, AttrValuePurePred<'\''>>(text);
}

char* ExpandDoubleQuoted_10009cd0(char*& text)
{
    return ExpandAttrValue<AttrValuePred<'"'>, AttrValuePurePred<'"'>>(text);
}
