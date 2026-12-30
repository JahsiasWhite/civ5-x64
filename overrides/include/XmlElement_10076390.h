// A handle on one element of a parsed XML document.
#pragma once
#include <string>
#include "Unk_10078b54.h"
#include "XmlDoc_1000afe0.h"

class XmlElement_10076390 : public Unk_10078b54 {
public:
    bool Matches(const char* szName, const unsigned int& uiLength);
    // These move pOut, which may be this handle; it stays where it is when there is no such element.
    bool FirstChild(XmlElement_10076390* pOut);
    bool NextSibling(XmlElement_10076390* pOut);
    bool Name(const char** pszName, unsigned int* puiLength);
    bool GetAttribute(std::string& strValue, const char* szName, unsigned int uiLength);
    // The element's name, if it is all ASCII.
    bool Text(const char*& szText, unsigned int& uiLength);
};
