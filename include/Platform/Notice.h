#ifndef HOMM3_PLATFORM_NOTICE_H
#define HOMM3_PLATFORM_NOTICE_H

#include "fixed_ints.h"
// What the system tells the player or the developer outside the game's
// own screen. On Windows each function is the original user32 or kernel32
// call, inline here (src/Platform/Notice.cpp elsewhere).
#include "Platform/Window.h"

namespace platform {

#ifdef _WIN32

enum { noticePlain = MB_OK, noticeError = MB_ICONHAND, noticeTopmost = MB_TOPMOST };

// Returns when the player has read it.
inline void showNotice(WindowHandle owner, const char* text, const char* caption, u32 style)
{
    MessageBoxA(owner, text, caption, style);
}

// The window the player works in, to own a notice; null if there is none.
inline WindowHandle activeWindow() { return GetForegroundWindow(); }

// The system's help program, over a game that may fill the screen.
inline void openHelp(WindowHandle window, const char* file, bool fullScreen)
{
    if (fullScreen)
        SetForegroundWindow(GetDesktopWindow());
    WinHelpA(window, file, HELP_FINDER, 0);
}

// Starts another program of the current folder.
inline void openProgram(WindowHandle window, const char* file)
{
    ShellExecuteA(window, "open", file, NULL, NULL, SW_SHOWNORMAL);
}

inline void beep() { MessageBeep(0); }

// A line for the debugger.
inline void debugOutput(const char* text) { OutputDebugStringA(text); }

#else

enum { noticePlain = 0, noticeError = 0x10, noticeTopmost = 0x40000 };

// The text goes to the log as well. When nobody is at the controls it goes
// only there, and the run fails.
void showNotice(WindowHandle owner, const char* text, const char* caption, u32 style);
inline WindowHandle activeWindow() { return 0; }
void openHelp(WindowHandle window, const char* file, bool fullScreen);
void openProgram(WindowHandle window, const char* file);

// The game only beeps before a notice that says what is wrong.
inline void beep() {}

// To the standard error stream if HOMM3_DEBUG_OUTPUT is set.
void debugOutput(const char* text);

#endif

}

#endif
