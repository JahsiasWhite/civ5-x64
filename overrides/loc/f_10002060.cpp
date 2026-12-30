#include "Localization/Language.h"

namespace Localization {

bool Language::Compare(const char* szStr1, unsigned int uiLen1, const char* szStr2, unsigned int uiLen2, int& riResult) const
{
    if (m_pkCollator != 0) {
        UErrorCode eStatus = U_ZERO_ERROR;
        int iResult = m_pkCollator->compareUTF8(icu_44::StringPiece(szStr1, uiLen1), icu_44::StringPiece(szStr2, uiLen2), eStatus);
        if (eStatus <= 0) {
            riResult = iResult;
            return true;
        }
    }
    return false;
}

}  // namespace Localization
