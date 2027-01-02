// The program's entry: the platform layer starts, then the game's own
// AppMain runs.
#include "Platform/Program.h"

#include "../Host.h"

#include <cstdlib>
#include <string>

i32 main(i32 argc, char** argv)
{
    if (auto status = platform::host::settingsCommand(argc, argv, DefaultSettings))
        return *status;
    if (!platform::host::startup())
        return 1;
    std::atexit(platform::host::shutdown);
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
    std::exit(AppMain(utf8::Text::fromBytes(std::move(commandLine))));
}
