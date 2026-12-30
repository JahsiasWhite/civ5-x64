// A handle on a whole XML document, which it owns.
#pragma once
#include "Unk_10078b54.h"

struct XmlDocument_1000b080;

struct XmlDoc_1000afe0 : public Unk_10078b54 {
    XmlDoc_1000afe0();
    ~XmlDoc_1000afe0();
    XmlDoc_1000afe0(const XmlDoc_1000afe0&) = delete;
    XmlDoc_1000afe0& operator=(const XmlDoc_1000afe0&) = delete;

    XmlDocument_1000b080& Document() const;
};
