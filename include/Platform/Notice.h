#ifndef HOMM3_PLATFORM_NOTICE_H
#define HOMM3_PLATFORM_NOTICE_H

#include "fixed_ints.h"
#include "PlatformTypes.h"
#include "Platform/Window.h"

// What the system tells the player or the developer outside the game's
// own screen.
namespace platform {

// The numbers are those of Windows' message boxes.
enum { noticePlain = 0, noticeError = 0x10, noticeTopmost = 0x40000 };

// Returns when the player has read it. The game's text goes to the log as
// well. When nobody is at the controls it goes only there, and the run
// fails.
void PLATFORM_CALL showNotice(WindowHandle owner, const char* text, const char* caption,
                              u32 style);

// The window the player works in, to own an editor's notice; the game's
// notices need none, and there it is null.
WindowHandle PLATFORM_CALL activeWindow();

// The system's help program, over a game that may fill the screen.
void PLATFORM_CALL openHelp(WindowHandle window, const char* file, bool fullScreen);

// Starts another program of the current folder.
void PLATFORM_CALL openProgram(WindowHandle window, const char* file);

// A line for the debugger, from the game for the standard error stream if
// HOMM3_DEBUG_OUTPUT is set.
void PLATFORM_CALL debugOutput(const char* text);

}

#endif
