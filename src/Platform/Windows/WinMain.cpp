// The game's entry on Windows. It is a source of the game and not of the
// library, because MFC brings the editors' own.
#include "Platform/Program.h"

#include <crtdbg.h>

int WINAPI WinMain(HINSTANCE program, HINSTANCE, LPSTR commandLine, int)
{
#ifdef _DEBUG
    // Report memory leaks when the game exits.
    _CrtSetDbgFlag(_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) | _CRTDBG_LEAK_CHECK_DF);
#endif
    return AppMain(program, commandLine);
}
