// How the interface reads its attributes, with the engine's string functions.
#pragma once
#include <cctype>
#include <cstring>
#include <string>

// 0045f300, 0045f240
inline std::string Trim(const std::string& text)
{
    size_t begin = 0, end = text.size();
    while (begin < end && std::isspace((unsigned char)text[begin]))
        ++begin;
    while (end > begin && std::isspace((unsigned char)text[end - 1]))
        --end;
    return text.substr(begin, end - begin);
}

// 0045ea70, with 0045e910. `at` moves past the separator, or becomes -1 at the end; from -1, it gives the whole text.
inline std::string CutToken(const std::string& text, int* at)
{
    const int start = *at < 0 ? 0 : *at;
    const size_t end = *at < 0 ? std::string::npos : text.find_first_of(" .,x*|", start);
    *at = end == std::string::npos ? -1 : (int)end + 1;
    return text.substr(start, end == std::string::npos ? end : end - start);
}

// _strnicmp with a length of 1
inline bool StartsWith(const std::string& text, char upper)
{
    return !text.empty() && std::toupper((unsigned char)text[0]) == upper;
}

inline bool SameText(const std::string& a, const char* b)
{
    if (a.size() != std::strlen(b))
        return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i]))
            return false;
    }
    return true;
}

inline bool IsTrueText(const std::string& text) { return StartsWith(text, 'T') || (!text.empty() && text[0] == '1'); }

// 00460160
inline int ToInt(const std::string& value)
{
    const char* text = value.c_str();
    while (*text && std::isspace((unsigned char)*text))
        ++text;
    const bool negative = *text == '-';
    if (*text == '-' || *text == '+')
        ++text;
    unsigned int base = 10, result = 0;
    if (text[0] == '0' && text[1] == 'x') {
        base = 16;
        text += 2;
    }
    for (; *text; ++text) {
        unsigned int digit = base;
        if (*text >= '0' && *text <= '9')
            digit = *text - '0';
        else if (std::isalpha((unsigned char)*text))
            digit = std::toupper((unsigned char)*text) - ('A' - 10);
        if (digit >= base)
            break;
        result = result * base + digit;
    }
    return negative ? -(int)result : (int)result;
}

// 00460270. "-0.5" gives 0.5, as in the original.
inline float ToFloat(const std::string& value)
{
    float result = (float)ToInt(value);
    const size_t point = value.find('.');
    if (point == std::string::npos)
        return result;
    int divisor = 10;
    for (const char* text = value.c_str() + point + 1; std::isdigit((unsigned char)*text); ++text) {
        const int digit = *text - '0';
        if (result < 0)
            result -= (float)digit / divisor;
        else
            result += (float)digit / divisor;
        divisor = (int)((unsigned int)divisor * 10);
    }
    return result;
}
