#pragma once
#include "Localization/Language.h"

namespace Localization {

// src: GUESS (confidence: medium)
class IPluralityRule {
public:
    virtual unsigned int GetCount() const = 0;
    virtual unsigned int GetPluralForm(int iNumber) const = 0;
};

}  // namespace Localization
