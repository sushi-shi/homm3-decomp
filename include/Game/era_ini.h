#ifndef HOMM3_ERA_INI_H
#define HOMM3_ERA_INI_H

#include <map>
#include <string>
#include <utility>

namespace Era {

// The settings files of the mods, read by Windows' rules:
//
//     [Era]                      a section
//     ; a comment
//     Language = "en"            the value is en
//
// The letter case of the names does not matter, blanks around names and values
// do not count, and one pair of quotation marks around a value is not part of
// it. The first of two equal names counts.
class IniFile {
public:
    explicit IniFile(const char* path);
    bool found() const { return m_found; }
    // "" where the file has no such value.
    std::string value(const std::string& section, const std::string& key) const;
    int number(const std::string& section, const std::string& key, int otherwise) const;

private:
    typedef std::pair<std::string, std::string> Name;
    std::map<Name, std::string> m_values;
    bool m_found;
};

std::string iniValue(const char* path, const char* section, const char* key);
// Changes or adds one value; the rest of the file stays. False if it cannot be written.
bool setIniValue(const char* path, const char* section, const char* key, const std::string& value);

}

#endif
