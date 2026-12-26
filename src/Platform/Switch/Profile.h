// Whose saved games and settings the program uses. C++17, platform only.
#ifndef HOMM3_PLATFORM_SWITCH_PROFILE_H
#define HOMM3_PLATFORM_SWITCH_PROFILE_H

#include <optional>
#include <string>

namespace platform::console {

// One of the console's user profiles.
struct Profile {
    // 32 hexadecimal digits. A profile that is deleted and made again gets
    // others.
    std::string id;
    // In UTF-8, for people only. Empty when the console does not tell it.
    std::string nickname;
};

// The first of these that there is:
//
//     the one that the console asked for as it started the program
//     the only one of the console
//     the one that the player chooses in the system's own window
//
// None when the player closes that window.
std::optional<Profile> chooseProfile();

}

#endif
