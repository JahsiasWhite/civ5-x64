// Visual C++ 2008's streams leave the number as it was when the text isn't one; newer libraries set it to 0.
#include <sstream>

template <class T> bool ParseValue(T& out, const char* text, int length);

template <> bool ParseValue<unsigned int>(unsigned int& out, const char* text, int length)
{
    std::stringstream stream;
    stream.write(text, length);
    unsigned int value;
    if ((stream >> value).fail())
        return false;
    out = value;
    return true;
}
