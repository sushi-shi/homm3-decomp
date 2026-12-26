// The program's entry on POSIX hosts: the platform layer starts, then the
// game's own AppMain runs as on Windows.
#include "../Host.h"
#include "../System.h"

#include <cstdlib>
#include <string>

// kbwin.cpp
i32 AppMain(void* program, const char* commandLine);

i32 main(i32 argc, char** argv)
{
    if (!platform::system::prepare() || !platform::host::startup())
        return 1;
    platform::system::beforeExit(platform::host::shutdown);
    // The game reads its command line as Windows passes it: the arguments
    // after the program's name, separated by spaces.
    std::string commandLine;
    for (i32 i = 1; i < argc; ++i) {
        if (i > 1)
            commandLine += ' ';
        commandLine += argv[i];
    }
    // exit, as returning from main would: in the browser it is the call
    // that runs the atexit functions on the game's stack (Web/Page.cpp).
    std::exit(AppMain(nullptr, commandLine.c_str()));
}
