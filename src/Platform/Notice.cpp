// Notices outside the game's screen (include/Platform/Notice.h).
#include "Platform/Notice.h"

#include "Host.h"

#include <SDL3/SDL.h>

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
    if (!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, caption, text, nullptr))
        host::report("notice", "cannot be shown: %s", SDL_GetError());
}

// The game shows its notices without asking whose window is in front.
WindowHandle activeWindow()
{
    return nullptr;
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
