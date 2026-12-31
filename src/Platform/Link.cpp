// Pages, files and folders in the programs of the player's system
// (include/Platform/Link.h).
#include "Platform/Link.h"

#include "Platform/File.h"

#include "Host.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>

namespace {

bool openAddress(const std::string& address, std::string& problem)
{
    problem.clear();
    if (platform::host::unattended()) {
        platform::host::log("a player would see %s in another program", address.c_str());
        return true;
    }
    if (SDL_OpenURL(address.c_str()))
        return true;
    problem = SDL_GetError();
    return false;
}

// "/home/gem/My Maps" is file:///home/gem/My%20Maps, and "C:/Maps" file:///C:/Maps.
std::string fileAddress(const std::string& path)
{
    std::string address = path.compare(0, 1, "/") == 0 ? "file://" : "file:///";
    for (const char c : path) {
        const u8 byte = static_cast<u8>(c);
        if (SDL_isalnum(byte) || (byte && std::strchr("/:-._~", byte))) {
            address += c;
        } else {
            char escape[4];
            std::snprintf(escape, sizeof(escape), "%%%02X", byte);
            address += escape;
        }
    }
    return address;
}

}

bool platform::openPage(const std::string& address, std::string& problem)
{
    return openAddress(address, problem);
}

bool platform::openDocument(const std::string& path, std::string& problem)
{
    return openAddress(fileAddress(systemPathOf(path)), problem);
}
