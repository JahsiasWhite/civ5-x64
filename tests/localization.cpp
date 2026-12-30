// Runs a script of localization calls and prints every result and log message.
// usage: localization <icudt44l.dat> <script> [expected output]
// Also builds as a 32-bit program against the original DLL (ORIGINAL_DLL), which made the expected output.
//
// Fields are separated by tabs; \t, \n, \\ and \xNN are escapes.
//   sql <statement>          run in an empty database
//   open <file>              use this database instead
//   init <language> <0|1>    start the library; 1 turns the fallback to other languages off
//   language <type>          switch language
//   text <text> <form> ...   compose a text. Then its settings and arguments, in any order:
//   key <text key> <form> ... the same for a text of the database
//       P:<plurality> G:<gender>        of the text
//       i:<int> l:<int64> f:<float> d:<double> s:<string>   arguments
//       p:<plurality> g:<gender>        of the last string argument
//       q:<plurality>,<gender>          ask which form matches
//   compare <a> <b>          sort order
#ifdef ORIGINAL_DLL
#include <windows.h>
#include "CvGameDatabase.h"
#include "CvLocalization.h"
typedef unsigned int Size;
typedef __int64 Int64;
#else
#include "Database/Connection.h"
#include "Localization/StringDictionary.h"
typedef unsigned int Size;
typedef long long Int64;
namespace Localization {
class ILocalizationLogger {
public:
    enum LogTypes { TYPE_MESSAGE, TYPE_WARNING, TYPE_ERROR };
    virtual ~ILocalizationLogger() {}
    virtual void Log(const char* text, LogTypes type) = 0;
};
bool Initialize(const wchar_t* icuData, Database::Connection& database, const char* languageTable, const char* language, bool localizedText);
bool SetCurrentLanguage(const char* language);
void SetLogger(ILocalizationLogger* logger);
}
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

static std::string output;

static void Print(const std::string& text) { output += text; }
static void Print(int value)
{
    char buffer[16];
    sprintf(buffer, "%d", value);
    output += buffer;
}

static std::string Escape(const char* text, size_t length)
{
    std::string result;
    for (size_t i = 0; i < length; ++i) {
        const unsigned char c = text[i];
        if (c == '\\')
            result += "\\\\";
        else if (c == '\n')
            result += "\\n";
        else if (c == '\t')
            result += "\\t";
        else if (c < ' ') {
            char buffer[8];
            sprintf(buffer, "\\x%02x", c);
            result += buffer;
        } else
            result += (char)c;
    }
    return result;
}

static std::vector<std::string> Split(const std::string& line)
{
    std::vector<std::string> fields(1);
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\t') {
            fields.push_back("");
        } else if (line[i] == '\\' && i + 1 < line.size()) {
            const char c = line[++i];
            if (c == 'x' && i + 2 < line.size()) {
                fields.back() += (char)strtoul(line.substr(i + 1, 2).c_str(), 0, 16);
                i += 2;
            } else
                fields.back() += c == 'n' ? '\n' : c == 't' ? '\t' : c;
        } else
            fields.back() += line[i];
    }
    return fields;
}

class Logger : public Localization::ILocalizationLogger {
public:
    void Log(const char* text, LogTypes type)
    {
        Print(type == TYPE_ERROR ? "  error: " : type == TYPE_WARNING ? "  warning: " : "  message: ");
        Print(Escape(text, strlen(text)) + "\n");
    }
};

static Database::Connection* database;
static const char* icuData;

static void Compose(Localization::String& text, const std::vector<std::string>& fields)
{
    std::vector<Localization::String> strings(fields.size());
    for (size_t i = 3, last = 0; i < fields.size(); ++i) {
        const char kind = fields[i][0];
        const std::string value = fields[i].substr(2);
        if (kind == 's') {
            last = i;
            strings[i] = Localization::String(value.data(), (unsigned int)value.size());
        } else if (kind == 'p') {
            strings[last].SetPlurality(value.data(), (Size)value.size());
        } else if (kind == 'g') {
            strings[last].SetGender(value.data(), (Size)value.size());
        } else if (kind == 'P') {
            const bool ok = text.SetPlurality(value.data(), (Size)value.size());
            Print(ok ? "  plurality set\n" : "  plurality refused\n");
        } else if (kind == 'G') {
            const bool ok = text.SetGender(value.data(), (Size)value.size());
            Print(ok ? "  gender set\n" : "  gender refused\n");
        } else if (kind == 'n') {
            const bool ok = text.SetPlurality((Size)atoi(value.c_str()));
            Print(ok ? "  plurality set\n" : "  plurality refused\n");
        }
    }
    for (size_t i = 3; i < fields.size(); ++i) {
        const std::string value = fields[i].substr(2);
        switch (fields[i][0]) {
        case 's': text.PushArgument(strings[i]); break;
        case 'i': text.PushArgument(atoi(value.c_str())); break;
        case 'l': text.PushArgument((Int64)atof(value.c_str())); break;
        case 'f': text.PushArgument((float)atof(value.c_str())); break;
        case 'd': text.PushArgument(atof(value.c_str())); break;
        case 'q': {
            const size_t comma = value.find(',');
            const int plurality = atoi(value.c_str());
            const std::string gender = value.substr(comma + 1);
            Print("  matches: ");
            Print((int)text.GetFormByPlurality(plurality, 0));
            Print(" ");
            Print((int)text.GetFormByPlurality(plurality, 1));
            Print(" ");
            Print((int)text.GetFormByGender(gender.data(), (Size)gender.size(), 0));
            Print(" ");
            Print((int)text.GetFormByPluralityAndGender(plurality, gender.data(), (Size)gender.size(), 0));
            Print("\n");
        }
        }
    }
    Size length = 0;
    const char* composed = text.toUTF8(length, atoi(fields[2].c_str()));
    Print("  = " + Escape(composed, length) + "\n");
    if (text.GetNumForms() != 1) {
        Print("  forms:");
        for (Size i = 1; i <= text.GetNumForms(); ++i) {
            Print(" ");
            Print((int)text.GetPlurality(i));
            Print(",");
            Print((int)text.GetGender(i));
        }
        Print("\n");
    }
}

static void Run(const std::vector<std::string>& fields)
{
    const std::string& command = fields[0];
    if (command == "sql") {
        if (!database->Execute(fields[1].c_str(), -1))
            Print(std::string("  ") + database->ErrorMessage() + "\n");
    } else if (command == "open") {
        database->Close();
        if (!database->Open(fields[1].c_str(), 1 /* read only */))
            Print("  can't open it\n");
    } else if (command == "init") {
        Localization::SetLogger(new Logger);
        const std::wstring path(icuData, icuData + strlen(icuData));
        const bool ok = Localization::Initialize(path.c_str(), *database, "Languages", fields[1].c_str(), fields[2] == "1");
        Print(ok ? "  started\n" : "  failed\n");
    } else if (command == "language") {
        const bool ok = Localization::SetCurrentLanguage(fields[1].c_str());
        Print(std::string(ok ? "  now " : "  still ") + Localization::GetCurrentLanguage().GetType() + "\n");
    } else if (command == "text") {
        Localization::String text(fields[1].data(), (unsigned int)fields[1].size());
        Compose(text, fields);
    } else if (command == "key") {
        Localization::String text = Localization::Lookup(fields[1].c_str());
        Compose(text, fields);
    } else if (command == "compare") {
        int order = 9;
        Localization::GetCurrentLanguage().Compare(
            fields[1].data(), (Size)fields[1].size(), fields[2].data(), (Size)fields[2].size(), order);
        Print("  = ");
        Print(order);
        Print("\n");
    } else {
        Print("  unknown command\n");
    }
}

static void PrintCrash() { Print("  crash\n"); }

static void RunSafely(const std::vector<std::string>& fields)
{
#ifdef ORIGINAL_DLL
    __try {
        Run(fields);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        PrintCrash();
    }
#else
    Run(fields);
#endif
}

static bool ReadFile(const char* path, std::string& text)
{
    FILE* file = fopen(path, "rb");
    if (!file)
        return false;
    char buffer[4096];
    while (size_t count = fread(buffer, 1, sizeof(buffer), file))
        text.append(buffer, count);
    fclose(file);
    return true;
}

static std::vector<std::string> Lines(const std::string& text)
{
    std::vector<std::string> lines(1);
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n')
            lines.push_back("");
        else if (text[i] != '\r')
            lines.back() += text[i];
    }
    return lines;
}

#ifdef ORIGINAL_DLL
static void KeepGoing(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t) {}
#endif

int main(int argc, char** argv)
{
#ifdef ORIGINAL_DLL
    // The original stops the program when a message is longer than its buffer. This leaves the message empty instead.
    _set_invalid_parameter_handler(KeepGoing);
#endif
    std::string script, expected;
    if (argc < 3 || !ReadFile(argv[2], script)) {
        printf("usage: localization <icudt44l.dat> <script> [expected output]\n");
        return 2;
    }
    icuData = argv[1];
    // Never freed: the library still holds queries on it when the program exits.
    static double storage[sizeof(Database::Connection) / sizeof(double) + 1];
    database = ::new (storage) Database::Connection;
    database->Open(":memory:", 6 /* read, write, create */);

    const std::vector<std::string> lines = Lines(script);
    for (size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].empty() || lines[i][0] == '#')
            continue;
        Print(lines[i] + "\n");
        RunSafely(Split(lines[i]));
        if (argc < 4) {
            fwrite(output.data(), 1, output.size(), stdout);
            fflush(stdout);
            output.clear();
        }
    }
    if (argc < 4)
        return 0;

    if (!ReadFile(argv[3], expected)) {
        printf("can't open %s\n", argv[3]);
        return 1;
    }
    const std::vector<std::string> got = Lines(output), want = Lines(expected);
    for (size_t i = 0; i < got.size() || i < want.size(); ++i) {
        if (i < got.size() && i < want.size() && got[i] == want[i])
            continue;
        printf("FAILED at line %d\nexpected: %s\ngot:      %s\n", (int)i + 1, i < want.size() ? want[i].c_str() : "(end)",
            i < got.size() ? got[i].c_str() : "(end)");
        return 1;
    }
    printf("Localization: %d lines as expected\n", (int)want.size());
    return 0;
}
