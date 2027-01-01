// The engine's settings files, such as config.ini. Addresses are the DirectX 11 exe's.
#include "CvGameCoreDLLPCH.h"
#include "FIFile.h"
#include "engine_config.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>

// 0045f300, 0045f240
static std::string Trim(const std::string& text)
{
    size_t start = 0, end = text.size();
    while (start < end && isspace(static_cast<unsigned char>(text[start])))
        ++start;
    while (end > start && isspace(static_cast<unsigned char>(text[end - 1])))
        --end;
    return text.substr(start, end - start);
}

// 00460410, with the random numbers from 004603a0. A line that ends in 0x7f is scrambled.
static void Unscramble(std::string& line)
{
    if (line.empty() || line.back() != '\x7f')
        return;
    line.pop_back();
    const uint range = 0xffffcfef;
    const int letters = 95;
    uint seed = static_cast<uint>(line.size()) + 1234;
    for (char& c : line) {
        if (c < ' ' || c > '~')
            continue;
        seed = (seed * 214013 + 2531011) % range;
        const int letter = c - static_cast<int>(seed * (1.0 / range) * letters);
        c = static_cast<char>(letter < ' ' ? letter + letters : letter);
    }
}

// 004616c0
static std::string Narrow(const std::wstring& text)
{
    std::string narrow(WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr), '\0');
    WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, &narrow[0], static_cast<int>(narrow.size()), nullptr, nullptr);
    return narrow.c_str();
}

// 00483960: 00483fc0 for plain text, 00484120 for wide
template <class Char> static std::vector<std::basic_string<Char>> SplitLines(const std::basic_string<Char>& text)
{
    std::vector<std::basic_string<Char>> lines(1);
    for (Char c : text) {
        if (c == '\n')
            lines.emplace_back();
        else if (c != '\r' && c != 0)
            lines.back() += c;
    }
    return lines;
}

// f_004831e0. After any of the marks, even UTF-8's, the text is read as 16-bit characters, low byte first.
static std::vector<std::string> ReadLines(const std::string& bytes)
{
    size_t start = 0;
    if (bytes.compare(0, 3, "\xef\xbb\xbf") == 0)
        start = 3;
    else if (bytes.compare(0, 2, "\xff\xfe") == 0 || bytes.compare(0, 2, "\xfe\xff") == 0)
        start = 2;
    else if (bytes.compare(0, 4, std::string("\0\0\xfe\xff", 4)) == 0)
        start = 4;
    if (start == 0)
        return SplitLines(bytes);

    std::wstring wide;
    for (size_t i = start; i + 1 < bytes.size(); i += 2)
        wide += static_cast<wchar_t>(static_cast<byte>(bytes[i]) | static_cast<byte>(bytes[i + 1]) << 8);
    std::vector<std::string> lines;
    for (const std::wstring& line : SplitLines(wide))
        lines.push_back(Narrow(line));
    return lines;
}

// 0046add0
bool IniFile::Load(const wchar_t* path)
{
    m_pSection = nullptr;
    m_kSections.clear();
    m_kHeader.clear();
    m_bChanged = true;
    if (!FFILESYSTEM.Exist(path))
        return false;
    const std::unique_ptr<FIFile> file(FFILESYSTEM.Create(path, FIFile::modeRead, 0, 0));
    if (!file->IsOpen())
        return false;
    std::string bytes(file->GetLength(), '\0');
    if (!bytes.empty())
        bytes.resize(file->Read(&bytes[0], static_cast<uint>(bytes.size())));
    Read(ReadLines(bytes));
    return true;
}

// 0046af00
void IniFile::Read(const std::vector<std::string>& lines)
{
    std::string comment;
    for (std::string line : lines) {
        Unscramble(line);
        line = Trim(line);
        if (line.empty())
            continue;
        if (line[0] == ';') {
            line = Trim(line.substr(1));
            if (m_pSection)
                comment = line;
            else
                m_kHeader.push_back(line);
        } else if (line[0] == '[' && line.back() == ']') {
            line.erase(0, line.find_first_not_of('['));
            line.erase(line.find_last_not_of(']') + 1);
            m_kSections.emplace_back(new Section{line, {}});
            m_pSection = m_kSections.back().get();
            comment.clear();
        } else if (m_pSection) {
            const size_t equals = line.find('=');
            if (equals == std::string::npos || equals == 0)
                continue;
            const std::string text = Trim(line.substr(equals + 1));
            m_pSection->m_kSettings.push_back({comment, Trim(line.substr(0, equals)), text,
                static_cast<int>(strtol(text.c_str(), nullptr, 10)), static_cast<float>(atof(text.c_str()))});
            comment.clear();
        }
    }
    m_pSection = nullptr;
    m_bChanged = false;
}

// 0046c060, 0046c150
bool IniFile::Save(const wchar_t* path)
{
    std::string text;
    for (const std::string& line : m_kHeader)
        text += "; " + line + "\r\n";
    if (!m_kHeader.empty())
        text += "\r\n";
    for (const auto& section : m_kSections) {
        text += "[" + section->m_sName + "]\r\n";
        for (const Setting& setting : section->m_kSettings) {
            text += "\r\n";
            if (!setting.m_sComment.empty())
                text += "; " + setting.m_sComment + "\r\n";
            text += setting.m_sKey + " = " + setting.m_sText + "\r\n";
        }
        text += "\r\n";
    }

    const std::unique_ptr<FIFile> file(FFILESYSTEM.Create(path, FIFile::modeWrite, 0, 0));
    if (!file->IsOpen())
        return false;
    m_bChanged = !text.empty() && file->Write(text.data(), static_cast<uint>(text.size())) != text.size();
    return !m_bChanged;
}

// f_0046b580, 0046b4f0
void IniFile::SetSection(const char* name)
{
    for (const auto& section : m_kSections) {
        if (_stricmp(section->m_sName.c_str(), name) == 0) {
            m_pSection = section.get();
            return;
        }
    }
    m_kSections.emplace_back(new Section{name, {}});
    m_pSection = m_kSections.back().get();
    m_bChanged = true;
}

const IniFile::Setting* IniFile::Find(const char* key) const
{
    if (m_pSection) {
        for (const Setting& setting : m_pSection->m_kSettings) {
            if (_stricmp(setting.m_sKey.c_str(), key) == 0)
                return &setting;
        }
    }
    return nullptr;
}

void IniFile::Add(const char* key, const char* text, int number, float decimal, const char* comment)
{
    if (!m_pSection)
        return;
    m_pSection->m_kSettings.push_back({comment ? comment : "", key, text, number, decimal});
    m_bChanged = true;
}

// 0046b640, 0046bd80
bool IniFile::GetInt(const char* key, int* value, int fallback, const char* comment)
{
    if (const Setting* setting = Find(key)) {
        *value = setting->m_iValue;
        return true;
    }
    Add(key, std::to_string(fallback).c_str(), fallback, static_cast<float>(fallback), comment);
    *value = fallback;
    return false;
}

// 0046b780, 0046be70
bool IniFile::GetFloat(const char* key, float* value, float fallback, const char* comment)
{
    if (const Setting* setting = Find(key)) {
        *value = setting->m_fValue;
        return true;
    }
    char text[64];
    snprintf(text, sizeof(text), "%f", fallback);
    Add(key, text, static_cast<int>(fallback), fallback, comment);
    *value = fallback;
    return false;
}

// 0046b930, 0046b820, 0046bf70
bool IniFile::GetString(const char* key, std::string* value, const char* fallback, const char* comment)
{
    if (const Setting* setting = Find(key)) {
        *value = setting->m_sText;
        return true;
    }
    if (!fallback)
        fallback = "";
    Add(key, fallback, static_cast<int>(strtol(fallback, nullptr, 10)), static_cast<float>(atof(fallback)), comment);
    *value = fallback;
    return false;
}

// 004764a0
bool UserConfig::Open(const wchar_t* path)
{
    m_sPath = path;
    return m_kFile.Load(path);
}

bool UserConfig::Done(bool found)
{
    if (m_kFile.IsChanged() && m_bAutoSave)
        Save();
    return found;
}

// 00476650
bool UserConfig::GetFloat(const char* section, const char* key, float* value, const char* comment, float fallback)
{
    m_kFile.SetSection(section);
    return Done(m_kFile.GetFloat(key, value, fallback, comment));
}
// 004765e0
bool UserConfig::GetUInt(const char* section, const char* key, unsigned int* value, const char* comment, unsigned int fallback)
{
    return GetInt(section, key, reinterpret_cast<int*>(value), comment, static_cast<int>(fallback));
}
// 00476570
bool UserConfig::GetInt(const char* section, const char* key, int* value, const char* comment, int fallback)
{
    m_kFile.SetSection(section);
    return Done(m_kFile.GetInt(key, value, fallback, comment));
}
// 0046b8d0
bool UserConfig::GetBool(const char* section, const char* key, bool* value, const char* comment, bool fallback)
{
    int number;
    const bool found = GetInt(section, key, &number, comment, fallback);
    *value = number != 0;
    return found;
}
// 00476500
bool UserConfig::GetString(const char* section, const char* key, std::string* value, const char* comment, const char* fallback)
{
    m_kFile.SetSection(section);
    return Done(m_kFile.GetString(key, value, fallback, comment));
}
