#ifndef HOMM3_PLATFORM_PROGRAM_H
#define HOMM3_PLATFORM_PROGRAM_H

#include <string>

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The program itself.
namespace platform {

// The program as the system knows it, for its icon, menus and dialogs.
typedef void* ProgramHandle;

// The version of the game's version resource, "4.0"; empty if the program
// has none.
std::string PLATFORM_CALL productVersion();

}

// The game after its entry (kbwin.cpp): the platform's entry calls it with
// the arguments alone, without the program's name.
i32 PLATFORM_CALL AppMain(platform::ProgramHandle program, const char* commandLine);

#endif
