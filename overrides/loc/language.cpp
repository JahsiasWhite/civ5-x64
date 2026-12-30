// The getters of the decomp's Language.cpp.
#include "Localization/Language.h"

namespace Localization {

const char* Language::GetType() const {
    return m_szType;
}

IPluralityRule* Language::GetPluralityRule() const {
    return m_spPluralityRule.get();
}

const ParameterTransforms& Language::GetParameterTransforms() const {
    return m_kTransforms;
}

}  // namespace Localization
