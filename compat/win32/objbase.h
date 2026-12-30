#pragma once
#include "windows.h"

inline HRESULT CoCreateGuid(GUID* out)
{
    return getentropy(out, sizeof(*out)) == 0 ? S_OK : E_FAIL;
}
