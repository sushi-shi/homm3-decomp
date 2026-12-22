// Temporary: see include/Platform/Win32Shim/msvcrt.h.
#include "Platform/Win32Shim/msvcrt.h"

#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

namespace {

int foldAscii(int value)
{
    return value >= 'A' && value <= 'Z' ? value - 'A' + 'a' : value;
}

}

// The runtime's C-locale loop: the difference of the first pair of
// folded bytes that differ, or of the terminators.
int _stricmp(const char* left, const char* right)
{
    int l;
    int r;
    do {
        l = foldAscii(static_cast<unsigned char>(*left++));
        r = foldAscii(static_cast<unsigned char>(*right++));
    } while (l && l == r);
    return l - r;
}

int stricmp(const char* left, const char* right)
{
    return _stricmp(left, right);
}

int _strcmpi(const char* left, const char* right)
{
    return _stricmp(left, right);
}

//     ".\DATA\"  in /games/h3   ->   "/games/h3/DATA/"
char* _fullpath(char* buffer, const char* path, size_t size)
{
    std::string text(path ? path : "");
    for (char& value : text) {
        if (value == '\\')
            value = '/';
    }
    if (text.empty() || text[0] != '/') {
        std::vector<char> directory(4096);
        if (!getcwd(directory.data(), directory.size()))
            return nullptr;
        text = std::string(directory.data()) + "/" + text;
    }

    const bool trailing = text.back() == '/';
    std::vector<std::string> components;
    std::string::size_type start = 0;
    while (start < text.size()) {
        std::string::size_type end = text.find('/', start);
        if (end == std::string::npos)
            end = text.size();
        const std::string component = text.substr(start, end - start);
        if (component == "..") {
            if (!components.empty())
                components.pop_back();
        } else if (!component.empty() && component != ".") {
            components.push_back(component);
        }
        start = end + 1;
    }

    std::string result;
    for (const std::string& component : components)
        result += "/" + component;
    if (result.empty() || trailing)
        result += "/";
    if (result.size() >= size)
        return nullptr;
    memcpy(buffer, result.c_str(), result.size() + 1);
    return buffer;
}
