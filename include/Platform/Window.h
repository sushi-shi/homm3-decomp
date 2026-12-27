#ifndef HOMM3_PLATFORM_WINDOW_INTERFACE_H
#define HOMM3_PLATFORM_WINDOW_INTERFACE_H

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game's one window, the messages it answers and the state of the
// keys and the pointer. kbwin.cpp keeps the window's procedure and the
// message pump:
//
//     Process1WindowsMessage          AppWndProc
//       handleMessage  ------------->   one message
//       waitForMessage ------------->   one message, while minimized
//
// SDL has the window, and its input comes as Windows' messages with their
// parameters, except that a key brings the character it types (Keyboard.h).
namespace platform {

struct ScreenPoint {
    i32 x;
    i32 y;
};

struct WindowState;
typedef WindowState* WindowHandle;

struct MenuState;
typedef MenuState* Menu;

// The two parameters of a message, which can hold a pointer, and its answer.
typedef uintptr_t MessageWord;
typedef intptr_t MessageLong;
typedef intptr_t MessageResult;
typedef MessageResult (PLATFORM_CALL* WindowProcedure)(WindowHandle, u32, MessageWord,
                                                       MessageLong);

// The numbers are those of Windows' messages and virtual keys.
enum {
    messageCreate = 0x0001,
    messageDestroy = 0x0002,
    messageClose = 0x0010,
    messageQuit = 0x0012,
    messageActivateProgram = 0x001c,
    messageKeyDown = 0x0100,
    messageKeyUp = 0x0101,
    messageCommand = 0x0111,
    messagePointerMove = 0x0200,
    messageLeftDown = 0x0201,
    messageLeftUp = 0x0202,
    messageLeftDoubleClick = 0x0203,
    messageRightDown = 0x0204,
    messageRightUp = 0x0205,
    messageRightDoubleClick = 0x0206
};

enum { keyShift = 0x10, keyControl = 0x11, keyAlt = 0x12 };

struct WindowSetup {
    const char* title;
    bool fullScreen;
    // The menu bar in a window.
    Menu menu;
    WindowProcedure procedure;
};

// Null if there is no window to be had. messageCreate has been handled
// when it returns.
WindowHandle PLATFORM_CALL openWindow(const WindowSetup& setup);
void PLATFORM_CALL destroyWindow(WindowHandle window);

// Has the window's procedure handle the next message; false when there
// is none. The screen is then presented, and the clock and the game's other
// threads move on.
bool PLATFORM_CALL handleMessage();
// The same, waiting for a message first.
void PLATFORM_CALL waitForMessage();
void PLATFORM_CALL postMessage(WindowHandle window, u32 message);
void PLATFORM_CALL postQuit();

bool PLATFORM_CALL isMinimized(WindowHandle window);
void PLATFORM_CALL restoreWindow(WindowHandle window);
void PLATFORM_CALL raiseWindow(WindowHandle window);
void PLATFORM_CALL setFullScreen(WindowHandle window, bool fullScreen);
// Whether the caller runs on the thread the window belongs to.
bool PLATFORM_CALL onWindowThread(WindowHandle window);
// key: keyShift, keyControl or keyAlt.
bool PLATFORM_CALL isKeyDown(i32 key);

// The pointer's place on the game's screen.
ScreenPoint PLATFORM_CALL pointerPosition();
// The window system's own pointer. The calls are counted, and it shows
// while there are no more to hide it than to show it.
void PLATFORM_CALL showSystemPointer(bool visible);

// The game's menu bar. It repeats keys and buttons of the game, and has the
// cheat menus and the about box. The window does not draw one yet: loadMenu
// returns null, and a menu has no items.
Menu PLATFORM_CALL loadMenu(i32 id);
void PLATFORM_CALL destroyMenu(Menu menu);
void PLATFORM_CALL setMenu(WindowHandle window, Menu menu);
void PLATFORM_CALL redrawMenu(WindowHandle window);
i32 PLATFORM_CALL menuItemCount(Menu menu);
// ~0u for a submenu.
u32 PLATFORM_CALL menuItemCommand(Menu menu, i32 index);
Menu PLATFORM_CALL subMenu(Menu menu, i32 index);
void PLATFORM_CALL enableMenuItem(Menu menu, u32 command, bool enabled);
void PLATFORM_CALL checkMenuItem(Menu menu, u32 command, bool checked);

// The about box, until the player closes it. The game's work goes on in
// idle.
void PLATFORM_CALL showAbout(WindowHandle owner, void (PLATFORM_CALL* idle)());

}

#endif
