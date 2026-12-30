#include "headless_engine.h"

template <class... Interfaces>
static bool IsOneOf(const GUID& id)
{
    const GUID known[] = {Interfaces::GetInterfaceId()...};
    for (const GUID& each : known) {
        if (memcmp(&each, &id, sizeof(GUID)) == 0)
            return true;
    }
    return false;
}

void* HeadlessUserInterface::QueryInterface(GUID id)
{
    if (IsOneOf<ICvUnknown, ICvUserInterface1, ICvUserInterface2>(id))
        return static_cast<ICvUserInterface2*>(this);
    return nullptr;
}

void* HeadlessEngine::QueryInterface(GUID id)
{
    if (IsOneOf<ICvUnknown, ICvEngineUtility1, ICvEngineUtility2, ICvEngineUtility3, ICvEngineUtility4>(id))
        return static_cast<ICvEngineUtility4*>(this);
    return nullptr;
}
