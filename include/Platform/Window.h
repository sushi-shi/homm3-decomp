#ifndef HOMM3_PLATFORM_WINDOW_INTERFACE_H
#define HOMM3_PLATFORM_WINDOW_INTERFACE_H

#include "fixed_ints.h"
#include "PlatformTypes.h"
#include "Platform/Program.h"

// The game's one window, the messages it answers and the state of the
// keys and the pointer. kbwin.cpp keeps the window's procedure and the
// message pump:
//
//     Process1WindowsMessage          AppWndProc
//       handleMessage  ------------->   one message
//       waitForMessage ------------->   one message, while minimized
//
// Off Windows SDL has the window, and its input comes as the same messages
// with the same parameters, except that a key brings the character it types
// (Keyboard.h).
namespace platform {

struct ScreenPoint {
    i32 x;
    i32 y;
};

struct DesktopMode {
    i32 bitsPerPixel;
    i32 width;
    i32 height;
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
    ProgramHandle program;
    // The name by which other programs find the game's window.
    const char* name;
    const char* title;
    bool fullScreen;
    // In a window: the corner of its frame on the desktop, and its menu.
    i32 x;
    i32 y;
    Menu menu;
    // The size of the inside.
    i32 width;
    i32 height;
    WindowProcedure procedure;

    // Windows leaves these to the program. Elsewhere the window system does
    // them alone, and nobody calls.
    // The player moved the frame's corner to x, y.
    void (PLATFORM_CALL* moved)(i32 x, i32 y);
    // A part of the inside was covered or lost and must be drawn again.
    void (PLATFORM_CALL* repaint)(RECT* area);
    // The window became an icon or came back, and the pointer's old place
    // is no longer true.
    void (PLATFORM_CALL* forgetPointer)();
};

// Null if there is no window to be had. messageCreate has been handled
// when it returns.
WindowHandle PLATFORM_CALL openWindow(const WindowSetup& setup);
void PLATFORM_CALL destroyWindow(WindowHandle window);

MessageResult PLATFORM_CALL handleByDefault(WindowHandle window, u32 message,
                                            MessageWord wParam, MessageLong lParam);

// Has the window's procedure handle the next message; false when there
// is none. Off Windows the screen is then presented, and the clock and the
// game's other threads move on.
bool PLATFORM_CALL handleMessage();
// The same, waiting for a message first.
void PLATFORM_CALL waitForMessage();
void PLATFORM_CALL postMessage(WindowHandle window, u32 message);
void PLATFORM_CALL postQuit();

bool PLATFORM_CALL isMinimized(WindowHandle window);
void PLATFORM_CALL restoreWindow(WindowHandle window);
void PLATFORM_CALL raiseWindow(WindowHandle window);
// Whether the caller runs on the thread the window belongs to.
bool PLATFORM_CALL onWindowThread(WindowHandle window);
// key: keyShift, keyControl or keyAlt.
bool PLATFORM_CALL isKeyDown(i32 key);

// Pixels of the screen on each side of the window's client area, in which
// the game has its 800 x 600. ResourceManager/screen.h says what they show.
// They follow the display's shape in builds with HOMM3_WIDE_SCREEN, of which
// Windows has none. In the others there are no margins.
#if HOMM3_WIDE_SCREEN
i32 windowMargin();
// The display changed its shape. The margins are the old ones until the game
// takes the new ones, which leaves the screen black.
bool windowMarginWaits();
void takeWindowMargin();
#else
inline i32 windowMargin() { return 0; }
#endif

// The window's top left pixel on the display. Off Windows the display is
// the window's inside, with its margins.
ScreenPoint PLATFORM_CALL windowOrigin(WindowHandle window);
// Turns the window's frame off for full screen and on again.
void PLATFORM_CALL styleWindow(WindowHandle window, bool fullScreen);
// Puts a framed window with a menu at x, y, sized for its inside.
void PLATFORM_CALL placeWindow(WindowHandle window, i32 x, i32 y, i32 width, i32 height);
// False if the desktop could not be asked.
bool PLATFORM_CALL readDesktopMode(DesktopMode* mode);

// The pointer's place on the display.
ScreenPoint PLATFORM_CALL pointerPosition();
// The window system's own pointer. The calls are counted, and it shows
// while there are no more to hide it than to show it.
void PLATFORM_CALL showSystemPointer(bool visible);
// The window keeps the pointer's messages while a button is down.
void PLATFORM_CALL capturePointer(WindowHandle window);
void PLATFORM_CALL releasePointer();

// Windows shows the game's menu in a window. It repeats keys and buttons of
// the game, and has the cheat menus and the about box. Elsewhere there is
// none: loadMenu returns null, and a menu has no items.
Menu PLATFORM_CALL loadMenu(ProgramHandle program, i32 id);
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
void PLATFORM_CALL showAbout(ProgramHandle program, WindowHandle owner,
                             void (PLATFORM_CALL* idle)());

}

#endif
