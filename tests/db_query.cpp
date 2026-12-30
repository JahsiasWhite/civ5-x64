#include "Database/Connection.h"
#include "Database/Results.h"
#include "sqlite3.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int g_failures = 0;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            std::printf("FAILED line %d: %s\n", __LINE__, #cond); \
            ++g_failures; \
        } \
    } while (0)

struct TestLogger : Database::IDatabaseLogger {
    explicit TestLogger(std::vector<std::string>& out, int level = 2) : errors(out), wanted(level) {}
    void LogMessage(const char* message, int level) override
    {
        if (level == wanted)
            errors.push_back(message ? message : "");
    }
    std::vector<std::string>& errors;
    int wanted;
};

// A locked database is retried, with a warning each time, then gives up.
static void TestBusy()
{
    const char* path = "db_query_busy.tmp";
    std::remove(path);
    std::vector<std::string> warnings;
    {
        const int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
        Database::Connection first(path, flags);
        Database::Connection second(path, flags);
        second.SetLogger(new TestLogger(warnings, 1));
        CHECK(first.Execute("begin exclusive", -1));
        CHECK(!second.Execute("create table T (ID integer)", -1));
        CHECK(warnings.size() == 31 && warnings[0].find("Database is busy") == 0);
        CHECK(first.Execute("commit", -1));
        CHECK(second.Execute("create table T (ID integer)", -1));
    }
    std::remove(path);
}

int main() {
#ifdef _WIN32
    static_assert(sizeof(void*) == 8, "x64 only");
#endif
    std::vector<std::string> errors;
    {
        Database::Connection db(":memory:", SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
        db.SetLogger(new TestLogger(errors));  // the connection deletes it

        CHECK(db.ExecuteMultiple(
            "create table Units (ID integer primary key, Type text, Combat integer);"
            "insert into Units values (0, 'UNIT_SETTLER', 0);"
            "insert into Units values (1, 'UNIT_WARRIOR', 8);", -1));
        CHECK(errors.empty());

        Database::Results units;
        CHECK(db.Execute(units, "select * from Units order by ID", -1));
        CHECK(units.ColumnCount() == 3);
        CHECK(units.Step());
        CHECK(std::strcmp(units.GetText("Type"), "UNIT_SETTLER") == 0);
        CHECK(units.GetInt("Combat") == 0);
        CHECK(units.Step());
        CHECK(std::strcmp(units.GetText("Type"), "UNIT_WARRIOR") == 0);
        CHECK(units.GetInt("Combat") == 8);
        CHECK(units.ColumnPosition("Missing") == -1);
        CHECK(!units.Step());
        CHECK(errors.empty());

        Database::Results bad;
        CHECK(!db.Execute(bad, "select * from Missing", -1));
        CHECK(errors.size() == 1 && errors[0].find("no such table") != std::string::npos);
    }
    TestBusy();
    std::printf(g_failures ? "%d failed\n" : "ok\n", g_failures);
    return g_failures != 0;
}
