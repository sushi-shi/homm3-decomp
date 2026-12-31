// The game's window and its input (include/Platform/Window.h and Input.h)
// over the host's window (Window.h beside this file).
#include "Platform/Input.h"
#include "Platform/Window.h"

#include "Audio.h"
#include "Host.h"
#include "Window.h"

namespace platform {
namespace {

i32 g_pointerCount = 0;

}

bool openWindow(const WindowSetup& setup)
{
    return window::open(setup);
}

void closeWindow()
{
    window::requestClose();
}

// Each event is one reading of the clock: under the virtual clock the number
// of readings moves the game's time, and a recording repeats only with the
// same number.
bool nextInput(InputEvent& event)
{
    if (window::pollInput(event)) {
        host::ticks();
        return true;
    }
    window::present();
    audio::service();
    host::idle();
    return false;
}

void waitForInput(InputEvent& event)
{
    while (!window::pollInput(event)) {
        window::present();
        host::sleep(10);
    }
    host::ticks();
}

DisplayRoom openingDisplayRoom(bool maximized)
{
    return window::openingRoom(maximized);
}

DisplayRoom shownPictureSize()
{
    return window::shownSize();
}

bool isMinimized()
{
    return window::minimized();
}

void minimizeWindow()
{
    window::minimize();
}

void restoreWindow()
{
    window::restore();
}

void raiseWindow()
{
    window::raise();
}

void setFullScreen(bool fullScreen)
{
    window::setFullscreen(fullScreen);
}

void confinePointer(bool confined)
{
    window::confinePointer(confined);
}

bool onWindowThread()
{
    return host::currentTask() == host::kMainTask;
}

void showSystemPointer(bool visible)
{
    g_pointerCount += visible ? 1 : -1;
    window::showSystemCursor(g_pointerCount >= 0);
}

}
