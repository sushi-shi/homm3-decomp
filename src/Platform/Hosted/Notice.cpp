// Notices outside the game's screen (include/Platform/Notice.h).
#include "Platform/Notice.h"

#include "Host.h"
#include "System.h"

#include <cstdio>
#include <cstdlib>

namespace platform {

void showNotice(WindowHandle, const char* text, const char* caption, u32)
{
    host::log("%s: %s", caption, text);
    // A player would have to click it away before the game goes on.
    if (host::unattended()) {
        host::report("notice", "a player would see this box: %s: %s", caption, text);
        return;
    }
    system::showError(caption, text);
}

// F1 opened HEROES3.HLP in Windows' help program.
void openHelp(WindowHandle, const char* file, bool)
{
    host::report("help", "%s needs Windows' help program", file);
}

// The online service's own program.
void openProgram(WindowHandle, const char* file)
{
    host::report("program", "%s is a Windows program", file);
}

void debugOutput(const char* text)
{
    if (std::getenv("HOMM3_DEBUG_OUTPUT"))
        std::fputs(text, stderr);
}

}
