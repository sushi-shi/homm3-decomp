#include "platform.h"
#include "includes.h"
#include "era.h"
#include "era_profile.h"
#include "era_restart.h"
#include "kb.h"
#include "kbwin.h"

#include <stdlib.h>
#include <string.h>
#include <string>

namespace Era {
static bool s_again;

void restartGame()
{
    if (!installed())
        return;
    s_again = true;
    ShutDown(NULL);
}

// By now the sound, the pictures and the event that allows only one game are gone. The window,
// the lock of the profile and its list of scripts go here.
//
// The launcher and Wine follow the process that they have started. With a profile that one
// stays, without a window or a file, until the new game ends, and passes its exit code on.
// So the launcher sees one long game and does not start a second one beside it.
int startAgain()
{
    if (!s_again)
        return EXIT_SUCCESS;
    s_again = false;
    if (hwndApp) {
        // Nothing is left that the game's own procedure could tell about it.
        SetWindowLongA(hwndApp, GWL_WNDPROC, reinterpret_cast<LONG>(DefWindowProcA));
        DestroyWindow(hwndApp);
        hwndApp = NULL;
    }
    const bool followed = profileDirectory() != NULL;
    closeProfile();

    char program[MAX_PATH];
    const DWORD size = GetModuleFileNameA(NULL, program, sizeof(program));
    std::string line = GetCommandLineA();
    line += '\0';
    STARTUPINFOA start;
    memset(&start, 0, sizeof(start));
    start.cb = sizeof(start);
    PROCESS_INFORMATION made;
    if (!size || size >= sizeof(program) ||
        !CreateProcessA(program, &line[0], NULL, NULL, FALSE, 0, NULL, NULL, &start, &made)) {
        MessageBoxA(NULL, "The game could not start again. Please start it yourself.", "Heroes III", MB_ICONHAND);
        return EXIT_FAILURE;
    }
    CloseHandle(made.hThread);
    DWORD code = EXIT_SUCCESS;
    if (followed && (WaitForSingleObject(made.hProcess, INFINITE) != WAIT_OBJECT_0 ||
                     !GetExitCodeProcess(made.hProcess, &code)))
        code = EXIT_FAILURE;
    CloseHandle(made.hProcess);
    return static_cast<int>(code);
}
}
