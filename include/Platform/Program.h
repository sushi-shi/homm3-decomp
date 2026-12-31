#ifndef HOMM3_PLATFORM_PROGRAM_H
#define HOMM3_PLATFORM_PROGRAM_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game after its entry (kbwin.cpp): the platform's entry calls it with
// the arguments alone, without the program's name.
i32 PLATFORM_CALL AppMain(const char* commandLine);

// An editor after its entry, with the arguments that follow the program's
// name. The folders of the installed game and of the player are open
// (File.h).
i32 PLATFORM_CALL EditorMain(const std::vector<std::string>& arguments);

namespace platform {

// The value of an environment variable, "" when it is not set.
std::string PLATFORM_CALL environment(const char* name);

// The folder of the program, as a game path (File.h) with a slash at the end.
std::string PLATFORM_CALL programFolder();

// Ends the game and starts it again with the same arguments. Whoever started
// this program, such as the launcher, sees one long run. A replay would
// play its input from the start again, so it ends here instead, and so does
// the page of a browser, which has a button for it.
[[noreturn]] void PLATFORM_CALL startAgain();

}

#endif
