#ifndef HOMM3_PLATFORM_LINK_H
#define HOMM3_PLATFORM_LINK_H

#include "PlatformTypes.h"

#include <string>

// What the player's system shows in a program of its own, beside the game.
namespace platform {

// A page of the Internet, such as "https://example.org/". False, with the
// system's reason in problem, if it does not open.
bool PLATFORM_CALL openPage(const std::string& address, std::string& problem);

// The same for a file or a folder, by its game path (File.h).
bool PLATFORM_CALL openDocument(const std::string& path, std::string& problem);

}

#endif
