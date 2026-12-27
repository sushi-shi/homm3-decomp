#ifndef HOMM3_PLATFORM_PROGRAM_H
#define HOMM3_PLATFORM_PROGRAM_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game after its entry (kbwin.cpp): the platform's entry calls it with
// the arguments alone, without the program's name.
i32 PLATFORM_CALL AppMain(const char* commandLine);

// An editor after its entry: the arguments as the player gave them.
i32 PLATFORM_CALL EditorMain(const std::vector<std::string>& arguments);

#endif
