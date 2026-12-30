#include "Localization/ChoiceSelector.h"
#include "Localization/String.h"

namespace Localization {

// Not in the decomp yet; read from the original.
bool GenderChoiceSelector::Matches(const char* szKey, unsigned int uiLength) const
{
    return m_pkArg->m_spString->GetFormByGender(szKey, uiLength, 0) == 1;
}

}  // namespace Localization
