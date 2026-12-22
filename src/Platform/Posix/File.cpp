#include "Platform/File.h"

#include <dirent.h>
#include <sys/stat.h>

#include <string>
#include <vector>

namespace {

// The game's names are ASCII, and its own comparisons (stricmp in the
// C locale) fold only A to Z. Other bytes must match exactly.
char foldAscii(char value)
{
    return value >= 'A' && value <= 'Z' ? static_cast<char>(value - 'A' + 'a') : value;
}

bool equalIgnoringAsciiCase(const std::string& left, const char* right)
{
    std::string::size_type i = 0;
    for (; i < left.size() && right[i]; ++i) {
        if (foldAscii(left[i]) != foldAscii(right[i]))
            return false;
    }
    return i == left.size() && !right[i];
}

bool exists(const std::string& path)
{
    struct stat status;
    return stat(path.c_str(), &status) == 0;
}

std::string join(const std::string& directory, const std::string& name)
{
    if (directory.empty())
        return name;
    if (directory.back() == '/')
        return directory + name;
    return directory + "/" + name;
}

enum class Match { Found, Missing, Ambiguous };

// Names the entry of directory that is spelled like name. The exact
// spelling wins; otherwise exactly one entry may differ in case.
Match findEntry(const std::string& directory, const std::string& name, std::string& entry)
{
    if (exists(join(directory, name))) {
        entry = name;
        return Match::Found;
    }

    DIR* listing = opendir(directory.empty() ? "." : directory.c_str());
    if (!listing)
        return Match::Missing;
    int matches = 0;
    std::string match;
    while (const dirent* item = readdir(listing)) {
        if (equalIgnoringAsciiCase(name, item->d_name)) {
            match = item->d_name;
            ++matches;
        }
    }
    closedir(listing);
    if (matches > 1)
        return Match::Ambiguous;
    if (matches == 0)
        return Match::Missing;
    entry = match;
    return Match::Found;
}

// The resolved host path and whether every component exists.
//
//     "\a\\b\c\"   ->   "/" a "/" b "/" c "/"
//     leading separator: from the root; trailing one: kept
bool resolve(const char* path, std::string& result)
{
    std::string converted(path);
    for (char& value : converted) {
        if (value == '\\')
            value = '/';
    }

    std::vector<std::string> components;
    std::string::size_type start = 0;
    while (start <= converted.size()) {
        std::string::size_type end = converted.find('/', start);
        if (end == std::string::npos)
            end = converted.size();
        if (end > start)
            components.push_back(converted.substr(start, end - start));
        start = end + 1;
    }

    const bool absolute = !converted.empty() && converted[0] == '/';
    const bool trailing = !converted.empty() && converted.back() == '/';
    result = absolute ? "/" : "";
    bool found = true;
    for (const std::string& component : components) {
        std::string entry = component;
        if (found && findEntry(result, component, entry) != Match::Found)
            found = false;
        result = join(result, entry);
    }
    if (trailing && !result.empty() && result.back() != '/')
        result += '/';
    return found;
}

}

bool platform::resolvePath(const char* path, char* buffer, size_t size)
{
    std::string result;
    const bool found = resolve(path, result);
    if (result.size() >= size)
        return false;
    result.copy(buffer, result.size());
    buffer[result.size()] = 0;
    return found;
}

FILE* platform::openFile(const char* path, const char* mode)
{
    std::string result;
    resolve(path, result);
    return fopen(result.c_str(), mode);
}
