// As in f_0047b1a0.cpp: text that isn't a bool leaves the value as it was.
#include <sstream>

template <class T> bool ParseValue(T& out, const char* text, int length);

template <> bool ParseValue<bool>(bool& out, const char* text, int length)
{
    std::stringstream stream;
    stream.write(text, length);
    bool value;
    if ((stream >> value).fail())
        return false;
    out = value;
    return true;
}
