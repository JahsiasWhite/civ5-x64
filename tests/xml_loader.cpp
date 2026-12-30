// Runs a script of XML loading and prints every result, log message and table.
// usage: xml_loader <script> [expected output]
// Also builds as a 32-bit program against the original DLL (ORIGINAL_DLL), which made the expected output.
//
// The script's sections start with a line "=== <command>"; the lines after it are the command's text.
//   new                    start again with an empty database
//   sql                    run the text as SQL
//   sqlfile <path>         run a file as SQL
//   xml                    load the text as XML
//   file <path>            load an XML file
//   tag <tag> <table> ...  package tag, and the tables that get it
//   transactions <0|1>     whether each load is a transaction
//   dump                   print the whole database
#ifdef ORIGINAL_DLL
#include <windows.h>
#include "CvGameDatabase.h"
#else
#include "Database/Connection.h"
#include "Database/Results.h"
#include "Database/XMLSerializer.h"
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

static std::string g_output;
static bool g_compare;

static void Print(const std::string& text)
{
    if (g_compare) {
        g_output += text + '\n';
    } else {
        printf("%s\n", text.c_str());
        fflush(stdout);
    }
}

class Logger : public Database::IDatabaseLogger {
public:
#ifdef ORIGINAL_DLL
    virtual void Log(const char* message, LogTypes level)
#else
    virtual void LogMessage(const char* message, int level)
#endif
    {
        char prefix[16];
        sprintf(prefix, "  log %d: ", (int)level);
        Print(prefix + std::string(message));
    }
};

static bool ReadFile(const std::string& path, std::string& text)
{
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in)
        return false;
    std::stringstream all;
    all << in.rdbuf();
    text = all.str();
    return true;
}

static std::string Quoted(const std::string& name)
{
    return "\"" + name + "\"";
}

// Text as an SQL literal; a real number with its exact bits.
static std::string Value(Database::Results& rows, int column)
{
    const std::string literal = rows.GetText(column);
    if (std::string(rows.GetText(column + 1)) != "real")
        return literal;
    const double number = rows.GetDouble(column + 2);
    unsigned int bits[2];
    memcpy(bits, &number, sizeof(bits));
    char text[64];
    sprintf(text, "%s [%08x%08x]", rows.GetText(column + 2), bits[1], bits[0]);
    return text;
}

static void Dump(Database::Connection& database)
{
    std::vector<std::string> tables;
    {
        Database::Results master;
        database.Execute(master, "SELECT type, name, sql FROM sqlite_master ORDER BY rowid", -1);
        while (master.Step()) {
            const char* sql = master.GetText(2);
            Print(std::string(master.GetText(0)) + ": " + (sql ? sql : "(automatic)"));
            if (std::string(master.GetText(0)) == "table")
                tables.push_back(master.GetText(1));
        }
    }
    for (size_t i = 0; i < tables.size(); ++i) {
        std::string columns;
        int count = 0;
        {
            Database::Results info;
            database.Execute(info, ("PRAGMA table_info(" + Quoted(tables[i]) + ")").c_str(), -1);
            for (; info.Step(); ++count) {
                const std::string name = Quoted(info.GetText(1));
                columns += (count ? ", quote(" : "quote(") + name + "), typeof(" + name + "), " + name;
            }
        }
        Print("rows of " + tables[i]);
        Database::Results rows;
        if (!database.Execute(rows, ("SELECT " + columns + " FROM " + Quoted(tables[i]) + " ORDER BY rowid").c_str(), -1))
            continue;
        while (rows.Step()) {
            std::string line;
            for (int column = 0; column < count; ++column)
                line += (column ? "|" : "") + Value(rows, column * 3);
            Print(line);
        }
    }
}

struct Session {
    Database::Connection database;
    Database::XMLSerializer serializer;

    Session() : serializer(database)
    {
        database.Open(":memory:", 0x8006);
        database.SetLogger(new Logger);  // the connection deletes it
    }

    void Finish(bool ok)
    {
        Print(ok ? "  ok" : std::string("  failed: ") + serializer.ErrorMessage());
    }

    void Run(const std::string& command, std::string text)
    {
        std::istringstream words(command);
        std::string verb, argument;
        words >> verb;
        std::getline(words >> std::ws, argument);
        if (verb == "sql") {
            Print(database.ExecuteMultiple(text.c_str(), (int)text.size()) ? "  ok" : "  failed");
        } else if (verb == "sqlfile") {
            Print(ReadFile(argument, text) && database.ExecuteMultiple(text.c_str(), (int)text.size()) ? "  ok" : "  failed");
        } else if (verb == "xml") {
            std::vector<char> copy(text.c_str(), text.c_str() + text.size() + 1);
            Finish(serializer.LoadFromMemory(L"script.xml", &copy[0], (unsigned int)copy.size()));
        } else if (verb == "file") {
            Finish(serializer.Load(std::wstring(argument.begin(), argument.end()).c_str()));
        } else if (verb == "tag") {
            std::istringstream names(argument);
            std::string name;
            names >> name;
            serializer.SetPackageTag(name.c_str());
            serializer.ClearPackageTagList();
            while (names >> name)
                serializer.AddTableToPackageTagList(name.c_str());
        } else if (verb == "transactions") {
            serializer.UseTransactions(argument == "1");
        } else if (verb == "dump") {
            Dump(database);
        } else {
            Print("  unknown command");
        }
    }
};

int main(int argc, char** argv)
{
    std::string script, expected;
    if (argc < 2 || !ReadFile(argv[1], script) || (argc > 2 && !ReadFile(argv[2], expected))) {
        printf("usage: xml_loader <script> [expected output]\n");
        return 2;
    }

    g_compare = argc > 2;

    Session* session = new Session;
    size_t at = 0;
    while (at < script.size()) {
        const size_t line = script.find('\n', at);
        const size_t next = script.find("\n=== ", at);
        std::string command = script.substr(at + 4, line - at - 4);
        if (!command.empty() && command[command.size() - 1] == '\r')
            command.erase(command.size() - 1);
        const std::string text = line < next ? script.substr(line + 1, next == std::string::npos ? next : next - line) : "";
        Print("=== " + command);
        if (command == "new") {
            delete session;
            session = new Session;
        } else {
            session->Run(command, text);
        }
        at = next == std::string::npos ? script.size() : next + 1;
    }
    delete session;

    if (!g_compare)
        return 0;
    if (g_output == expected) {
        printf("%d bytes of output as expected\n", (int)g_output.size());
        return 0;
    }
    std::istringstream ours(g_output), theirs(expected);
    std::string a, b;
    int number = 0, shown = 0;
    while (shown < 10) {
        const bool more = (bool)std::getline(ours, a), wanted = (bool)std::getline(theirs, b);
        if (!more && !wanted)
            break;
        ++number;
        if (!more || !wanted || a != b) {
            printf("line %d\n  expected: %s\n  got:      %s\n", number, wanted ? b.c_str() : "(end)", more ? a.c_str() : "(end)");
            ++shown;
        }
        a.clear();
        b.clear();
    }
    return 1;
}
