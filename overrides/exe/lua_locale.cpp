// The Locale library: what has no source yet, read from the original, and what the decomp's files link to.
#include <cstring>
#include "Localization/String.h"
#include "Localization/StringDictionary.h"
#include "Engine/Interface.h"
#include "Engine/LuaHost.h"
#include "Database/Results.h"
#include "lua_calls.h"

namespace Localization {
CVLOCALIZATION_API bool SetCurrentLanguage(const char* language);
CVLOCALIZATION_API String ConvertUTCDateTimetoLocalTZDateTime(SYSTEMTIME& time, const char* dateFormat, const char* timeFormat);
}
// As f_00762930 declares it
struct EngineOwner_0076c1c0 {
    char m_pad0000[0x944];
    Database::Connection m_kLocDb;
};
extern EngineOwner_0076c1c0* g_pEngineOwner_0076c1c0;

extern const char g_szBadArgument_00999640[] = "Argument must be [boolean, number, or string].";
extern const char g_szBadArgument_00999670[] = "Argument must be [boolean, number, or string].";
extern const char g_str_CompareError_00a69a70[] = "Could not compare strings.";

// How many bytes follow each first byte of a UTF-8 character.
extern const unsigned char g_aucUtf8TrailingBytes_00999a10[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 0, 0,
};
static unsigned int CharacterSize(char first)
{
    return g_aucUtf8TrailingBytes_00999a10[static_cast<unsigned char>(first)] + 1;
}

unsigned char DecodeUtf8_00762d30(const char* text, int offset, unsigned int* character);
unsigned char DecodeUtf8_0045d550(const char* text, int offset, unsigned int* character)
{
    return DecodeUtf8_00762d30(text, offset, character);
}

static int PushText(lua_State* L, Localization::String& text)
{
    unsigned int length = 0;
    const char* utf8 = text.toUTF8(length, 1);
    lua_pushlstring(L, utf8, length);
    return 1;
}
static int FormatText(lua_State* L, const char* format)
{
    Localization::String text(format, static_cast<unsigned int>(strlen(format)));
    text.PushArgument(lua_tostring(L, 1));
    return PushText(L, text);
}
static int FormatNumber(lua_State* L, const char* format)
{
    Localization::String text(format, static_cast<unsigned int>(strlen(format)));
    text.PushArgument(static_cast<double>(lua_tonumber(L, 1)));
    return PushText(L, text);
}

// 00763360, 007633e0, 00763460, 00763580, 00763600, 00763680, 00763700
static int ToUpper(lua_State* L) { return FormatText(L, "{1: upper}"); }
static int ToLower(lua_State* L) { return FormatText(L, "{1: lower}"); }
static int ToCurrency(lua_State* L) { return FormatNumber(L, "{1: currency}"); }
static int ToPercent(lua_State* L) { return FormatNumber(L, "{1: percent}"); }
static int ToRomanNumeral(lua_State* L) { return FormatNumber(L, "{1: roman}"); }
static int ToSpellout(lua_State* L) { return FormatNumber(L, "{1: spellout}"); }
static int ToOrdinal(lua_State* L) { return FormatNumber(L, "{1: ordinal}"); }

// 007634e0
static int ToNumber(lua_State* L)
{
    char format[128];
    sprintf_s(format, "{1: number \"%s\"}", lua_tostring(L, 2));
    return FormatNumber(L, format);
}

// 00762370
static int HasTextKey(lua_State* L)
{
    unsigned int length = 0;
    const char* key = luaL_checklstring(L, 1, &length);
    const Localization::StringDictionary& dictionary = Localization::GetStringDictionary();
    lua_pushboolean(L, dictionary.HasKey(key, length, dictionary.GetCurrentLanguageIndex()));
    return 1;
}

// 00762570
static int IsNilOrEmpty(lua_State* L)
{
    lua_pushboolean(L, lua_isnoneornil(L, 1) || luaL_checkstring(L, 1)[0] == 0);
    return 1;
}

// 007625d0
static int Length(lua_State* L)
{
    unsigned int size = 0;
    const char* text = luaL_checklstring(L, 1, &size);
    int count = 0;
    for (unsigned int i = 0; i < size; i += CharacterSize(text[i]))
        ++count;
    lua_pushinteger(L, count);
    return 1;
}

// 00762630: TruncateString(text, max characters, add "..."). The last character that fits is dropped too.
static int TruncateString(lua_State* L)
{
    unsigned int size = 0;
    const char* text = luaL_checklstring(L, 1, &size);
    const unsigned int maximum = lua_tointeger(L, 2);
    const bool ellipsis = lua_toboolean(L, 3) != 0;
    if (ellipsis && maximum <= 3)
        luaL_error(L, "Max characters must be larger than 3 if bAddEllipsis is true.");

    // Where the character starts, or false if the text ends first.
    const auto find = [text, size](unsigned int character, unsigned int& position) {
        position = 0;
        for (unsigned int count = 0; position < size;) {
            const unsigned int next = position + CharacterSize(text[position]);
            if (next >= size)
                return false;
            if (++count == character)
                return true;
            position = next;
        }
        return false;
    };
    unsigned int end = 0;
    if (!find(maximum, end)) {
        lua_pushvalue(L, 1);
        return 1;
    }
    if (ellipsis)
        find(maximum - 3, end);
    luaL_Buffer result;
    luaL_buffinit(L, &result);
    luaL_addlstring(&result, text, end);
    if (ellipsis)
        luaL_addstring(&result, "...");
    luaL_pushresult(&result);
    return 1;
}

// 00763830
static int IsASCII(lua_State* L)
{
    bool ascii = true;
    for (const char* text = lua_tostring(L, 1); *text && ascii; ++text)
        ascii = static_cast<unsigned char>(*text) < 0x80;
    lua_pushboolean(L, ascii);
    return 1;
}

// f_00762370
static bool PushConverted(lua_State* L, const char* text, unsigned int from, unsigned int to)
{
    std::wstring wide(std::max(MultiByteToWideChar(from, 0, text, -1, nullptr, 0), 0), 0);
    if (!MultiByteToWideChar(from, 0, text, -1, &wide[0], (int)wide.size()))
        return false;
    std::string result(std::max(WideCharToMultiByte(to, 0, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, nullptr), 0), 0);
    if (!WideCharToMultiByte(to, 0, wide.c_str(), (int)wide.size(), &result[0], (int)result.size(), nullptr, nullptr))
        return false;
    lua_pushstring(L, result.c_str());
    return true;
}
static int LocalSystemCPToUTF8(lua_State* L)
{
    if (!PushConverted(L, luaL_checkstring(L, 1), CP_ACP, CP_UTF8))
        luaL_error(L, "Failed to convert string from Local System Code Page to UTF-8");
    return 1;
}
static int UTF8ToLocalSystemCP(lua_State* L)
{
    if (!PushConverted(L, luaL_checkstring(L, 1), CP_UTF8, CP_ACP))
        luaL_error(L, "Failed to convert string from UTF-8 to Local System Code Page");
    return 1;
}

// f_00762c90: seconds since 1970, as a date and time here
static int ConvertPosixTimeToString(lua_State* L)
{
    const long long time = ((int)luaL_checkinteger(L, 1) + 11644473600LL) * 10000000LL;
    FILETIME file;
    file.dwLowDateTime = (DWORD)time;
    file.dwHighDateTime = (DWORD)(time >> 32);
    SYSTEMTIME parts;
    if (!FileTimeToSystemTime(&file, &parts))
        return 0;
    lua_pushstring(L, Localization::ConvertUTCDateTimetoLocalTZDateTime(parts, nullptr, nullptr).toUTF8());
    return 1;
}

// f_007623d0, which keeps the text in a stand-in class
static int GetHotKeyDescription(lua_State* L)
{
    if (lua_gettop(L) < 1)
        return 0;
    if (strcmp(luaL_checkstring(L, 1), "KB_F10") != 0)
        return 0;
    Localization::String text("F10");
    return PushText(L, text);
}

int l_ConvertTextKey_0070d450(lua_State* L);
int l_Compare_0059f820(lua_State* L);
int l_Lookup_005cc8d0(lua_State* L);
int l_LookupLanguage_00762fe0(lua_State* L);
int LuaStringStartsWith_00762500(lua_State* L);
int lEndsWith_00763180(lua_State* L);
int l_IsNilOrWhitespace_004352a0(lua_State* L);
int l_SubString_00763780(lua_State* L);
int l_GetCurrentLanguage_005e1170(lua_State* L);
int l_GetSupportedLanguages_005c4d50(lua_State* L);
int l_GetSupportedSpokenLanguages_0074b3b0(lua_State* L);

// f_00763930. What is chosen isn't saved: the player's settings are only read.
static int GetCurrentSpokenLanguage(lua_State* L)
{
    Database::Results results(nullptr);
    if (!g_pEngineOwner_0076c1c0->m_kLocDb.Execute(results, "Select Type, DisplayName, Path from Localization.SpokenLanguages where Type = ? LIMIT 1", -1))
        return 0;
    results.Bind(1, Engine::GetScreenState().spokenLanguage.c_str(), true);
    if (!results.Step())
        return 0;
    lua_createtable(L, 0, 3);
    int place = 0;
    for (const char* name : {"Type", "DisplayName", "Path"}) {
        lua_pushstring(L, results.GetText(place++));
        lua_setfield(L, -2, name);
    }
    return 1;
}
static int SetCurrentSpokenLanguage(lua_State* L)
{
    const char* const language = luaL_checkstring(L, 1);
    Database::Results results(nullptr);
    bool changed = false;
    if (g_pEngineOwner_0076c1c0->m_kLocDb.Execute(results, "Select count(*) from Localization.SpokenLanguages where Type = ?", -1)) {
        results.Bind(1, language, true);
        changed = results.Step() && results.GetInt(0) > 0;
    }
    if (changed)
        Engine::GetScreenState().spokenLanguage = language;
    lua_pushboolean(L, changed);
    return 1;
}
// The end of f_00763930
static int SetCurrentLanguage(lua_State* L)
{
    const bool changed = Localization::SetCurrentLanguage(luaL_checkstring(L, 1));
    if (Engine::UI::Manager::Exists())
        Engine::UI::Manager::Get().ReadExtendedFont(g_pEngineOwner_0076c1c0->m_kLocDb);
    lua_pushboolean(L, changed);
    return 1;
}

// f_00763ec0 without IsUTF8 (f_007638a0), which never ends for a text that isn't refused.
int RegisterLocaleLib_00731960(lua_State* L)
{
    static const luaL_Reg functions[] = {
        {"ConvertTextKey", l_ConvertTextKey_0070d450},
        {"HasTextKey", HasTextKey},
        {"GetHotKeyDescription", GetHotKeyDescription},
        {"Lookup", l_Lookup_005cc8d0},
        {"LookupLanguage", l_LookupLanguage_00762fe0},
        {"StartsWith", LuaStringStartsWith_00762500},
        {"EndsWith", lEndsWith_00763180},
        {"IsNilOrEmpty", IsNilOrEmpty},
        {"IsNilOrWhitespace", l_IsNilOrWhitespace_004352a0},
        {"Length", Length},
        {"ToUpper", ToUpper},
        {"ToLower", ToLower},
        {"ToCurrency", ToCurrency},
        {"ToNumber", ToNumber},
        {"ToPercent", ToPercent},
        {"ToRomanNumeral", ToRomanNumeral},
        {"ToSpellout", ToSpellout},
        {"ToOrdinal", ToOrdinal},
        {"TruncateString", TruncateString},
        {"Substring", l_SubString_00763780},
        {"Compare", l_Compare_0059f820},
        {"GetCurrentLanguage", l_GetCurrentLanguage_005e1170},
        {"GetSupportedLanguages", l_GetSupportedLanguages_005c4d50},
        {"GetSupportedSpokenLanguages", l_GetSupportedSpokenLanguages_0074b3b0},
        {"SetCurrentLanguage", SetCurrentLanguage},
        {"GetCurrentSpokenLanguage", GetCurrentSpokenLanguage},
        {"SetCurrentSpokenLanguage", SetCurrentSpokenLanguage},
        {"IsASCII", IsASCII},
        {"LocalSystemCPToUTF8", LocalSystemCPToUTF8},
        {"UTF8ToLocalSystemCP", UTF8ToLocalSystemCP},
        {"ConvertPosixTimeToString", ConvertPosixTimeToString},
    };
    lua_newtable(L);
    for (const luaL_Reg& function : functions) {
        lua_pushcfunction(L, function.func);
        lua_setfield(L, -2, function.name);
    }
    return 1;
}
