// Database::XMLSerializer: loads the game's XML data files into the SQLite database.
#pragma once
#include "Database/DatabaseAPI.h"
#include <list>
#include <string>
#include <iosfwd>

class XmlElement_10076390;

namespace Database {

class Connection;
class ResultsCache;

class XMLSerializer {
public:
    CVGAMEDATABASE_API XMLSerializer(Connection& kDatabase);
    CVGAMEDATABASE_API ~XMLSerializer();

    CVGAMEDATABASE_API bool Load(const wchar_t* wszFilename);
    // Changes the text while parsing it.
    CVGAMEDATABASE_API bool LoadFromMemory(const wchar_t* wszFilename, char* szMemory, unsigned int uiSize);
    CVGAMEDATABASE_API bool Load(const wchar_t* wszFilename, ResultsCache& kCache);
    CVGAMEDATABASE_API bool LoadFromMemory(const wchar_t* wszFilename, char* szMemory, unsigned int uiSize, ResultsCache& kCache);
    CVGAMEDATABASE_API const char* ErrorMessage() const;

    CVGAMEDATABASE_API bool UseTransactions() const;
    CVGAMEDATABASE_API void UseTransactions(bool bUse);
    // Rows of the listed tables get this tag in a PackageID column.
    CVGAMEDATABASE_API void SetPackageTag(const char* szPackageTag);
    CVGAMEDATABASE_API void AddTableToPackageTagList(const char* szTableName);
    CVGAMEDATABASE_API void RemoveTableFromPackageTagList(const char* szTableName);
    CVGAMEDATABASE_API void ClearPackageTagList();

private:
    bool ReadTable(XmlElement_10076390* pElement);
    bool ReadIndex(XmlElement_10076390* pElement);
    bool ReadDeleteMissingReferences(XmlElement_10076390* pElement);
    bool ReadTableData(XmlElement_10076390* pElement, ResultsCache& kCache);
    bool ReadRow(XmlElement_10076390* pRow, ResultsCache& kCache, const char* szTable, unsigned int uiTableLength, int iConflict);
    bool ReadDelete(XmlElement_10076390* pRow, ResultsCache& kCache, const char* szTable, unsigned int uiTableLength);
    bool ReadUpdate(XmlElement_10076390* pRow, ResultsCache& kCache, const char* szTable, unsigned int uiTableLength);
    bool ReadFileToBuffer(const wchar_t* wszPath, void** ppBuffer, unsigned int* pCapacity, unsigned int* pOutSize);
    void AddPackageTagColumn(std::stringstream* pColumns, std::list<std::string>& values,
        const char* szTableName, unsigned int uiTableNameLength);

    // Other functions see these two as an object of their own, so they stay first.
    char m_szCurrentFileName[256];
    char m_szErrorMessage[512];
    Connection& m_db;
    char* m_pkFileBuffer;
    unsigned int m_lenFileBuffer;
    bool m_bUseTransactions;
    std::list<std::string> m_packageTagList;
    std::string m_strPackageTag;
};

}  // namespace Database
