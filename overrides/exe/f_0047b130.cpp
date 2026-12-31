// The game's files have numbers like "0.5f" and "0.75.f". Visual C++'s streams stop at the first character that doesn't
// fit; the web's fail.
#include <cctype>
#include <cstdlib>
#include <string>

template <class T> bool ParseValue(T& out, const char* text, int length);

template <> bool ParseValue<float>(float& out, const char* text, int length)
{
    const std::string all(text, length);
    size_t at = 0;
    while (at < all.size() && std::isspace((unsigned char)all[at]))
        ++at;
    const size_t start = at;
    const auto skipDigits = [&] {
        const size_t first = at;
        while (at < all.size() && std::isdigit((unsigned char)all[at]))
            ++at;
        return at - first;
    };
    const auto skipSign = [&] { at += at < all.size() && (all[at] == '+' || all[at] == '-'); };
    skipSign();
    size_t digits = skipDigits();
    if (at < all.size() && all[at] == '.') {
        ++at;
        digits += skipDigits();
    }
    if (digits == 0)
        return false;
    if (at < all.size() && (all[at] == 'e' || all[at] == 'E')) {
        ++at;
        skipSign();
        if (skipDigits() == 0)
            return false;
    }
    out = std::strtof(all.substr(start, at - start).c_str(), nullptr);
    return true;
}
