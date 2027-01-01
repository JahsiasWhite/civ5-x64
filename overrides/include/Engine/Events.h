// An argument of the Events that the engine and the interface's scripts send each other
#pragma once
#include <string>
#include <utility>
#include <vector>

// i number, b boolean, f fraction, s text, 0 nil, T table, L list
struct EventValue {
    EventValue(char type, int number, const std::string& text, float fraction = 0) : type(type), number(number), text(text), fraction(fraction) {}
    EventValue(int number) : EventValue('i', number, "") {}
    EventValue(bool value) : EventValue('b', value, "") {}
    EventValue(float value) : EventValue('f', 0, "", value) {}
    EventValue(const char* text) : EventValue(text ? 's' : '0', 0, text ? text : "") {}
    static EventValue Table(const std::vector<std::pair<std::string, EventValue>>& fields)
    {
        EventValue value = {'T', 0, ""};
        value.fields = fields;
        return value;
    }
    static EventValue Hex(int x, int y) { return Table({{"x", x}, {"y", y}, {"z", -(x + y)}}); }

    char type;
    int number;
    std::string text;
    float fraction;
    std::vector<std::pair<std::string, EventValue>> fields;
};
