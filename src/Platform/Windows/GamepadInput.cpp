#include "GamepadInput.h"

#include "../Hosted/Controls.h"
#include "../Hosted/Focus.h"
#include "../Hosted/Host.h"
#include "../Hosted/InputReplay.h"
#include "FocusInput.h"
#include "Handles.h"
#include "Platform/Clock.h"
#include "Platform/Notice.h"

#include <SDL3/SDL.h>

#include <cstdarg>
#include <cstdio>
#include <string>

namespace platform {
namespace {

HWND s_window;
bool s_started = false;

}

void startGamepads(HWND window)
{
    s_window = window;
    if (!window || !loadSdl())
        return;
    // The window is not SDL's, so SDL cannot tell whether the player is in it.
    SDL_SetHint("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS", "1");
    // The game sets the clock's resolution itself.
    SDL_SetHint("SDL_TIMER_RESOLUTION", "0");
    s_started = controls::startDevices();
    if (s_started)
        controls::start();
}

void stopGamepads()
{
    if (s_started)
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    s_started = false;
}

void readGamepads()
{
    if (!s_started || !onWindowThread(windowHandle(s_window)) || GetForegroundWindow() != s_window)
        return;
    // The game asks for messages every millisecond while it waits.
    const u32 kInterval = 4;  // milliseconds
    static u32 s_readAt = 0;
    const u32 now = milliseconds();
    if (now - s_readAt < kInterval)
        return;
    s_readAt = now;
    controls::poll(takeMouseUse(), [](const ReplayAction& action) { focus::take(action, true, giveGame); });
}

// --- For Hosted/Controls.cpp and Hosted/Gamepad.cpp -------------------------------

void host::log(const char* format, ...)
{
    char line[256];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    debugOutput((std::string("[homm3] ") + line + "\n").c_str());
}

}
