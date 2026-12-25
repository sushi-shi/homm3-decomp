// The game's window and message pump (include/Platform/Window.h) over the
// host's window (Window.h beside this file). Its client area is the
// screen: screen and window coordinates are the same.
#include "Platform/Window.h"

#include "Audio.h"
#include "Host.h"
#include "Window.h"

#include <deque>

namespace platform {

struct WindowState {
    WindowProcedure procedure = nullptr;
};

namespace {

WindowState g_window;
std::deque<window::Message> g_posted;
i32 g_pointerCount = 0;

// Each message is one reading of the clock, as when it kept its time:
// under the virtual clock the number of readings moves the game's time,
// and a recording repeats only with the same number.
bool nextMessage(window::Message& message)
{
    if (g_posted.empty()) {
        if (!window::pollMessage(message))
            return false;
        host::ticks();
        return true;
    }
    message = g_posted.front();
    g_posted.pop_front();
    return true;
}

void post(u32 id)
{
    host::ticks();
    g_posted.push_back({ id, 0, 0 });
}

void handle(const window::Message& message)
{
    if (g_window.procedure)
        g_window.procedure(&g_window, message.id, message.wParam, message.lParam);
}

}

WindowHandle openWindow(const WindowSetup& setup)
{
    if (!window::open(setup.title, setup.fullScreen))
        return nullptr;
    g_window.procedure = setup.procedure;
    handle({ messageCreate, 0, 0 });
    return &g_window;
}

void destroyWindow(WindowHandle)
{
    handle({ messageDestroy, 0, 0 });
}

bool handleMessage()
{
    window::Message message;
    if (nextMessage(message)) {
        handle(message);
        return true;
    }
    window::present();
    audio::service();
    host::idle();
    return false;
}

void waitForMessage()
{
    window::Message message;
    while (!nextMessage(message)) {
        window::present();
        host::sleep(10);
    }
    if (message.id != messageQuit)
        handle(message);
}

void postMessage(WindowHandle, u32 message)
{
    post(message);
}

#if HOMM3_WIDE_SCREEN
i32 windowMargin()
{
    return window::margin();
}

bool windowMarginWaits()
{
    return window::marginWaits();
}

void takeWindowMargin()
{
    window::takeMargin();
}
#endif

void postQuit()
{
    post(messageQuit);
}

bool isMinimized(WindowHandle)
{
    return window::minimized();
}

void restoreWindow(WindowHandle)
{
    window::restore();
}

void raiseWindow(WindowHandle)
{
    window::raise();
}

bool onWindowThread(WindowHandle)
{
    return host::currentTask() == host::kMainTask;
}

bool isKeyDown(i32 key)
{
    return window::keyDown(key);
}

ScreenPoint pointerPosition()
{
    i32 x;
    i32 y;
    window::cursorPosition(x, y);
    return { x, y };
}

void showSystemPointer(bool visible)
{
    g_pointerCount += visible ? 1 : -1;
    window::showSystemCursor(g_pointerCount >= 0);
}

}
