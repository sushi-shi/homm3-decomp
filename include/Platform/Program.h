#ifndef HOMM3_PLATFORM_PROGRAM_H
#define HOMM3_PLATFORM_PROGRAM_H

#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"
#include "PlatformTypes.h"

// Each program can describe all its options before opening a window or
// looking for an installation. The result is a standalone TOML file.
std::string DefaultSettings();

// The game after its entry (kbwin.cpp): the platform's entry calls it with
// the arguments alone, without the program's name.
i32 PLATFORM_CALL AppMain(const char* commandLine);

// An editor after its entry, with the arguments that follow the program's
// name. The folders of the installed game and of the player are open
// (File.h).
i32 PLATFORM_CALL EditorMain(const std::vector<utf8::Text>& arguments);

#endif
