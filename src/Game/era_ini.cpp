#include "platform.h"
#include "era_ini.h"
#include "era_profile.h"
#include "text_compare.h"

#include <stdlib.h>

namespace Era {
namespace {

std::string lowered(std::string text)
{
    for (char& letter : text)
        letter = static_cast<char>(foldCase(letter));
    return text;
}

std::string trimmed(const std::string& text)
{
    static const char blanks[] = " \t\r\n";
    const std::string::size_type first = text.find_first_not_of(blanks);
    return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(blanks) + 1 - first);
}

std::string unquoted(const std::string& text)
{
    const bool quoted = text.size() > 1 && (text[0] == '"' || text[0] == '\'') && text[text.size() - 1] == text[0];
    return quoted ? text.substr(1, text.size() - 2) : text;
}

// One line of a file and what it says.
struct Line {
    enum Kind { Section, Value, Other };
    Kind kind;
    std::string name;       // of the section or the value, in small letters
    std::string value;
    std::string::size_type start;
    std::string::size_type end;     // behind the line break

    // The line that starts at a place of the text.
    Line(const std::string& text, std::string::size_type at) : kind(Other), start(at)
    {
        end = text.find('\n', at);
        end = end == std::string::npos ? text.size() : end + 1;
        const std::string words = trimmed(text.substr(at, end - at));
        const std::string::size_type equals = words.find('=');
        if (words.empty() || words[0] == ';')
            return;
        if (words[0] == '[') {
            kind = Section;
            name = lowered(trimmed(words.substr(1, words.find(']') - 1)));
        } else if (equals != std::string::npos) {
            kind = Value;
            name = lowered(trimmed(words.substr(0, equals)));
            value = unquoted(trimmed(words.substr(equals + 1)));
        }
    }
};

}

IniFile::IniFile(const char* path)
{
    std::string text, section;
    m_found = readFile(path, text);
    std::string::size_type at = text.compare(0, 3, "\xef\xbb\xbf") ? 0 : 3;
    while (at < text.size()) {
        const Line line(text, at);
        if (line.kind == Line::Section)
            section = line.name;
        else if (line.kind == Line::Value)
            m_values.insert(std::make_pair(Name(section, line.name), line.value));
        at = line.end;
    }
}

std::string IniFile::value(const std::string& section, const std::string& key) const
{
    const std::map<Name, std::string>::const_iterator found = m_values.find(Name(lowered(section), lowered(key)));
    return found == m_values.end() ? "" : found->second;
}

int IniFile::number(const std::string& section, const std::string& key, int otherwise) const
{
    const std::string text = value(section, key);
    char* end;
    const int found = static_cast<int>(strtol(text.c_str(), &end, 10));
    return end == text.c_str() ? otherwise : found;
}

std::string iniValue(const char* path, const char* section, const char* key)
{
    return IniFile(path).value(section, key);
}

// The value goes into its own line, else behind the last value of its section,
// else into a new section at the end of the file.
bool setIniValue(const char* path, const char* section, const char* key, const std::string& value)
{
    const std::string wanted = lowered(section), name = lowered(key), entry = std::string(key) + "=" + value + "\n";
    std::string text;
    readFile(path, text);
    std::string::size_type place = std::string::npos;
    bool inside = false;
    for (std::string::size_type at = 0; at < text.size();) {
        const Line line(text, at);
        at = line.end;
        if (line.kind == Line::Section) {
            if (inside)
                break;
            inside = line.name == wanted;
            if (inside)
                place = line.end;
        } else if (inside && line.kind == Line::Value) {
            place = line.end;
            if (line.name == name) {
                text.replace(line.start, line.end - line.start, entry);
                return replaceFile(path, text);
            }
        }
    }
    if (!text.empty() && text[text.size() - 1] != '\n' && (place == std::string::npos || place == text.size())) {
        text += '\n';
        if (place != std::string::npos)
            place = text.size();
    }
    if (place == std::string::npos)
        text += "[" + std::string(section) + "]\n" + entry;
    else
        text.insert(place, entry);
    return replaceFile(path, text);
}

}
