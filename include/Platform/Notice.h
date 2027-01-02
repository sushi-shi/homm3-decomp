#ifndef HOMM3_PLATFORM_NOTICE_H
#define HOMM3_PLATFORM_NOTICE_H

#include "Platform/Utf8.h"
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
// fails. The owner is an editor's window; a notice of the game has none.
void PLATFORM_CALL showNotice(WindowHandle owner, utf8::View text, utf8::View caption,
                              u32 style);

// The window that owns a notice of the resource manager. The game's notices
// need none, so it is null.
WindowHandle PLATFORM_CALL activeWindow();

// The system's help program, over a game that may fill the screen.
void PLATFORM_CALL openHelp(utf8::View file, bool fullScreen);

// Starts another program of the current folder.
void PLATFORM_CALL openProgram(utf8::View file);

// A line for the debugger, from the game for the standard error stream if
// HOMM3_DEBUG_OUTPUT is set.
void PLATFORM_CALL debugOutput(utf8::View text);

}

#endif
