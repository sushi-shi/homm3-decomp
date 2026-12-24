// What Linux, a Mac and the web do not have or do by themselves: the parts
// of include/Platform that have nothing to do here. The rest is in the
// other files of src/Platform.
#include "Platform/Clock.h"
#include "Platform/Disc.h"
#include "Platform/ForceFeedback.h"
#include "Platform/Instance.h"
#include "Platform/Notice.h"
#include "Platform/Program.h"
#include "Platform/Sound.h"
#include "Platform/Surface.h"
#include "Platform/Video.h"
#include "Platform/Window.h"

#include "../Host.h"

#ifndef __EMSCRIPTEN__
#include <execinfo.h>
#endif

namespace platform {

// --- The program ---------------------------------------------------------------

// The ProductVersion of heroes3.rc.
std::string productVersion()
{
    return "4.0";
}

// A second copy of the game is not refused.
Instance claimInstance(const char*, bool* alreadyRunning)
{
    static char claimed;
    *alreadyRunning = false;
    return &claimed;
}

void releaseInstance(Instance) {}

// The host's clock is always as fine as the game needs.
void beginFineClock() {}
void endFineClock() {}

// There are no drive letters, and these builds do not ask for the disc.
bool isDiscDrive(i32)
{
    return false;
}

void readDiscIdentity(i32) {}

// --- The window ----------------------------------------------------------------

// Every message of the port has its answer in the game.
MessageResult handleByDefault(WindowHandle, u32, MessageWord, MessageLong)
{
    return 0;
}

// The game shows its notices without asking whose window is in front.
WindowHandle activeWindow()
{
    return nullptr;
}

// The game only beeps before a notice that says what is wrong.
void beep() {}

// The screen the game draws on is the window's inside.
ScreenPoint windowOrigin(WindowHandle)
{
    return { 0, 0 };
}

// The window system frames and places the window, and the game's display
// turns full screen on and off (Surface.h).
void styleWindow(WindowHandle, bool) {}
void placeWindow(WindowHandle, i32, i32, i32, i32) {}

// The 16-bit desktop that the game asks for, whatever the real one is:
// the window converts the game's pixels. The size limits the window's
// saved place, which is not used.
bool readDesktopMode(DesktopMode* mode)
{
    *mode = { 16, 1024, 768 };
    return true;
}

// SDL keeps the pointer's events by itself while a button is down.
void capturePointer(WindowHandle) {}
void releasePointer() {}

// The window has no menu bar. The game's menu repeats keys and buttons of
// the game, and has the cheat menus and the about box, which nothing else
// opens.
Menu loadMenu(ProgramHandle, i32)
{
    return nullptr;
}

void destroyMenu(Menu) {}
void setMenu(WindowHandle, Menu) {}
void redrawMenu(WindowHandle) {}

i32 menuItemCount(Menu)
{
    return 0;
}

u32 menuItemCommand(Menu, i32)
{
    return ~0u;
}

Menu subMenu(Menu, i32)
{
    return nullptr;
}

void enableMenuItem(Menu, u32, bool) {}
void checkMenuItem(Menu, u32, bool) {}
void showAbout(ProgramHandle, WindowHandle, void (*)()) {}

// --- Surfaces, sound and movies ------------------------------------------------

// Surfaces in memory do not fail and are never lost.
const char* surfaceErrorName(i32)
{
    return nullptr;
}

void regainSurfaces(Surface, RECT*, Surface, RECT*) {}

// The desktop keeps its mode under the game's window.
void restoreDesktopMode() {}

void startSoundSystem() {}

// The screen has 5:6:5 pixels only.
void prepareSmacker() {}

u32 smackerFormat(bool)
{
    return 0;
}

i32 binkFormat(Surface)
{
    return 0;
}

// --- Force feedback ------------------------------------------------------------

// Immersion made its mice and their library for Windows alone. The game
// plays here as it does there without one: nothing opens, so there is never
// an enclosure to release, start or stop.
bool openForceFeedback(ProgramHandle, WindowHandle, bool (*)(std::vector<char>*))
{
    return false;
}

bool startForceEffect(const char*, i32)
{
    return false;
}

Enclosure createEnclosure(const RECT&, const EnclosureWalls&)
{
    return nullptr;
}

void releaseEnclosure(Enclosure) {}

bool startEnclosure(Enclosure)
{
    return false;
}

void stopEnclosure(Enclosure) {}

}

namespace platform::host {

void writeBacktrace(std::FILE* file)
{
    std::fflush(file);
#ifndef __EMSCRIPTEN__
    void* calls[16];
    backtrace_symbols_fd(calls, backtrace(calls, 16), fileno(file));
#endif
}

}
