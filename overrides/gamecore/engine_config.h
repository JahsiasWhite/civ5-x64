// The engine's settings files, such as config.ini.
#pragma once
#include <memory>
#include <string>
#include <vector>

class IniFile {
public:
    bool Load(const wchar_t* path);
    bool Save(const wchar_t* path);
    void SetSection(const char* name);

    // A missing setting is added with its default, and gives false.
    bool GetInt(const char* key, int* value, int fallback, const char* comment);
    bool GetFloat(const char* key, float* value, float fallback, const char* comment);
    bool GetString(const char* key, std::string* value, const char* fallback, const char* comment);

    bool IsChanged() const { return m_bChanged; }

private:
    struct Setting {
        std::string m_sComment, m_sKey, m_sText;
        int m_iValue;
        float m_fValue;
    };
    struct Section {
        std::string m_sName;
        std::vector<Setting> m_kSettings;
    };

    void Read(const std::vector<std::string>& lines);
    const Setting* Find(const char* key) const;
    void Add(const char* key, const char* text, int number, float decimal, const char* comment);

    std::vector<std::unique_ptr<Section>> m_kSections;
    std::vector<std::string> m_kHeader;
    Section* m_pSection = nullptr;
    bool m_bChanged = true;
};

class UserConfig {
public:
    bool Open(const wchar_t* path);
    bool Save() { return m_kFile.Save(m_sPath.c_str()); }
    void SetAutoSave(bool on) { m_bAutoSave = on; }

    bool GetFloat(const char* section, const char* key, float* value, const char* comment, float fallback);
    bool GetUInt(const char* section, const char* key, unsigned int* value, const char* comment, unsigned int fallback);
    bool GetInt(const char* section, const char* key, int* value, const char* comment, int fallback);
    bool GetBool(const char* section, const char* key, bool* value, const char* comment, bool fallback);
    bool GetString(const char* section, const char* key, std::string* value, const char* comment, const char* fallback);

private:
    bool Done(bool found);

    std::wstring m_sPath;
    IniFile m_kFile;
    bool m_bAutoSave = false;
};
