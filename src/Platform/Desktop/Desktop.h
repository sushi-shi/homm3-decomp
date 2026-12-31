// What the parts that Linux and the Mac share need from each.
#ifndef HOMM3_PLATFORM_DESKTOP_H
#define HOMM3_PLATFORM_DESKTOP_H

#include "fixed_ints.h"

#include <filesystem>
#include <vector>

namespace platform::desktop {

// Where the port remembers the installed game's folder.
std::filesystem::path configFolder();

// The folders in which the player may have the game installed, most likely
// first. The first is always the program's own.
std::vector<std::filesystem::path> usualPlaces();

// The file of the running program.
std::filesystem::path programFile();

// Writes how to name the lines of a backtrace's addresses. A signal handler
// calls it, so it uses only calls that are safe there.
void describeAddresses(i32 descriptor);

// The calls describeAddresses may use to write.
void put(i32 descriptor, const char* text);
void putNumber(i32 descriptor, u64 value, u32 base);

}

#endif
