// Database::ResultsCache: prepared statements kept per SQL string, all on one connection.

#pragma once
#include "Database/DatabaseAPI.h"
#include <string>
#include <hash_map>
#include "Database/StringHashCompare_10002420.h"

namespace Database {

class Connection;
class Results;

class ResultsCache {
public:
    CVGAMEDATABASE_API ResultsCache(Database::Connection& db);
    CVGAMEDATABASE_API ~ResultsCache();

    CVGAMEDATABASE_API Database::Connection& Connection();
    CVGAMEDATABASE_API void Clear();
    CVGAMEDATABASE_API void Clear(const std::string& strKey);
    CVGAMEDATABASE_API Results* Get(const std::string& strKey);
    CVGAMEDATABASE_API Results* Prepare(const std::string& strKey, const char* szSQL, int iLength);
    CVGAMEDATABASE_API const char* ErrorMessage() const;

private:
    Database::Connection& m_db;
    stdext::hash_map<std::string, Results*, StringHashCompare_10002420> m_results;
};

}  // namespace Database
