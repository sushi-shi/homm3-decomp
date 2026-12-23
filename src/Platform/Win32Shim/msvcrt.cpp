// Temporary: see include/Platform/Win32Shim/msvcrt.h.
#include "Platform/Win32Shim/msvcrt.h"

#include "../Files.h"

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

//     "/games/h3/./DATA\"            ->   "/games/h3/DATA/"
//     ".\DATA\" in the game's Maps   ->   "C:/HEROES3/Maps/DATA/"
//
// A host path stays one. Any other path is a game path, relative to the
// game's current folder (src/Platform/Files.h).
char* _fullpath(char* buffer, const char* path, size_t size)
{
    std::string text(path ? path : "");
    std::string drive;
    if (text.empty() || (text[0] != '/' && text[0] != '\\')) {
        std::string folder = platform::files::currentFolder();
        drive = folder.substr(0, 2);
        if (text.size() >= 2 && text[1] == ':') {
            drive = text.substr(0, 2);
            text = text.substr(2);
        } else {
            text = folder.substr(2) + "/" + text;
        }
    }
    // Not the second byte of a double-byte character (Posix/File.cpp).
    for (std::string::size_type i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && (i == 0 || static_cast<unsigned char>(text[i - 1]) <= 0x80))
            text[i] = '/';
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

    std::string result = drive;
    for (const std::string& component : components)
        result += "/" + component;
    if (result.empty() || trailing)
        result += "/";
    if (result.size() >= size)
        return nullptr;
    memcpy(buffer, result.c_str(), result.size() + 1);
    return buffer;
}

int strcmpi(const char* left, const char* right)
{
    return _stricmp(left, right);
}

char* _strrev(char* text)
{
    std::size_t length = strlen(text);
    for (std::size_t i = 0; i < length / 2; ++i) {
        char swapped = text[i];
        text[i] = text[length - 1 - i];
        text[length - 1 - i] = swapped;
    }
    return text;
}

char* strrev(char* text)
{
    return _strrev(text);
}

char* _strupr(char* text)
{
    for (char* at = text; *at; ++at) {
        if (*at >= 'a' && *at <= 'z')
            *at = static_cast<char>(*at - 'a' + 'A');
    }
    return text;
}

char* strupr(char* text)
{
    return _strupr(text);
}

char* _strlwr(char* text)
{
    for (char* at = text; *at; ++at)
        *at = static_cast<char>(foldAscii(static_cast<unsigned char>(*at)));
    return text;
}

char* strlwr(char* text)
{
    return _strlwr(text);
}

int _strnicmp(const char* left, const char* right, size_t count)
{
    int l = 0;
    int r = 0;
    for (; count > 0; --count) {
        l = foldAscii(static_cast<unsigned char>(*left++));
        r = foldAscii(static_cast<unsigned char>(*right++));
        if (!l || l != r)
            break;
    }
    return count ? l - r : 0;
}

int strnicmp(const char* left, const char* right, size_t count)
{
    return _strnicmp(left, right, count);
}
