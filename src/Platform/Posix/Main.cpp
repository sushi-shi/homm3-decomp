// The program's entry on POSIX hosts: the platform layer starts, then the
// game's own WinMain runs as on Windows.
#include <windows.h>

#include "../Host.h"

#include <cstdlib>
#include <string>

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show);

int main(int argc, char** argv)
{
    if (!platform::host::startup(argc, argv))
        return 1;
    std::atexit(platform::host::shutdown);
    // The game reads its command line as Windows passes it: the arguments
    // after the program's name, separated by spaces.
    std::string commandLine;
    for (int i = 1; i < argc; ++i) {
        if (i > 1)
            commandLine += ' ';
        commandLine += argv[i];
    }
    // exit, as returning from main would: in the browser it is the call
    // that runs the atexit functions on the game's stack (Web/Page.cpp).
    std::exit(WinMain(reinterpret_cast<HINSTANCE>(0x00400000), nullptr, &commandLine[0],
                      SW_SHOWNORMAL));
}
