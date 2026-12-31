#include "platform.h"
#include "includes.h"
#include "era.h"
#include "era_restart.h"
#include "kb.h"
#include "Platform/Program.h"

#include <stdlib.h>

namespace Era {
static bool s_again;

void restartGame()
{
    if (!installed())
        return;
    s_again = true;
    ShutDown(NULL);
}

// By now the sound, the pictures and the list of scripts are gone. The window
// and the lock of the profile go with this run of the program.
int startAgain()
{
    if (s_again)
        platform::startAgain();
    return EXIT_SUCCESS;
}
}
