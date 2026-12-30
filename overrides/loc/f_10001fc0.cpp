#include "Localization/LanguageImpl.h"

namespace Localization {

unsigned int Language::GetPluralForm(int iNumber) const {
    if (m_spPluralityRule) {
        return m_spPluralityRule->GetPluralForm(iNumber);
    }
    return 0;
}

}  // namespace Localization
