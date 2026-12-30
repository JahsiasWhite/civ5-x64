#include "Localization/Language.h"

namespace Localization {

extern int g_CurrentLangIdx_10009880;
extern std::vector<Language> g_kLanguages_100c5ba0;

const Language& GetCurrentLanguage() {
    return g_kLanguages_100c5ba0[g_CurrentLangIdx_10009880];
}

}  // namespace Localization
