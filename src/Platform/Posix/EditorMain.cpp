// An editor's entry, as Main.cpp is the game's.
#include "Platform/Program.h"

#include "../Host.h"

#include <cstdlib>

i32 main(i32 argc, char** argv)
{
    if (auto status = platform::host::settingsCommand(argc, argv, DefaultSettings))
        return *status;
    if (!platform::host::startup(platform::host::Program::Editor))
        return 1;
    std::atexit(platform::host::shutdown);
    // As in Main.cpp, exit is the end that the browser has too.
    std::vector<utf8::Text> arguments;
    for (i32 i = 1; i < argc; ++i)
        arguments.push_back(utf8::Text::fromBytes(argv[i]));
    std::exit(EditorMain(arguments));
}
