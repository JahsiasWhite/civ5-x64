#include "Database/XMLSerializer.h"
#include "Database/Connection.h"
#include <cstdlib>

bool __stdcall ReadFileToBuffer_10071650(const wchar_t* wszPath, void** ppBuffer, unsigned int* pCapacity, unsigned int* pOutSize);
int __stdcall ClassifyNumberString_10071580(const char* szStr, unsigned int uiLen);

struct XMLSerializer_10071ea0 {
    int ClassifyNumberString(const char* szStr, unsigned int uiLen);
};
int XMLSerializer_10071ea0::ClassifyNumberString(const char* szStr, unsigned int uiLen)
{
    return ClassifyNumberString_10071580(szStr, uiLen);
}

namespace Database {

XMLSerializer::XMLSerializer(Connection& kDatabase)
    : m_szCurrentFileName(), m_szErrorMessage(), m_db(kDatabase), m_pkFileBuffer(nullptr), m_lenFileBuffer(0),
      m_bUseTransactions(true)
{
}

XMLSerializer::~XMLSerializer() { free(m_pkFileBuffer); }

bool XMLSerializer::ReadFileToBuffer(const wchar_t* wszPath, void** ppBuffer, unsigned int* pCapacity, unsigned int* pOutSize)
{
    return ReadFileToBuffer_10071650(wszPath, ppBuffer, pCapacity, pOutSize);
}

}  // namespace Database
