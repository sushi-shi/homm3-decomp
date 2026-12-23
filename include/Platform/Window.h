#ifndef HOMM3_PLATFORM_WINDOW_INTERFACE_H
#define HOMM3_PLATFORM_WINDOW_INTERFACE_H

#include "fixed_ints.h"

// The game's one window, the messages it answers and the state of the
// keys and the pointer. kbwin.cpp keeps the window's procedure and the
// message pump:
//
//     Process1WindowsMessage          AppWndProc
//       handleMessage  ------------->   one message
//       waitForMessage ------------->   one message, while minimized
//
// On Windows each function is the original user32 call, inline here.
// Elsewhere SDL has the window (src/Platform/Window.cpp), and its input
// comes as the same messages with the same parameters, except that a key
// brings the character it types (Keyboard.h).
#ifdef _WIN32
#include <windows.h>
#endif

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

#ifdef _WIN32

typedef HINSTANCE ProgramHandle;
typedef HWND WindowHandle;
typedef WNDPROC WindowProcedure;
// The two parameters of a message, which can hold a pointer, and its answer.
typedef WPARAM MessageWord;
typedef LPARAM MessageLong;
typedef LRESULT MessageResult;

enum {
    messageCreate = WM_CREATE,
    messageDestroy = WM_DESTROY,
    messageClose = WM_CLOSE,
    messageQuit = WM_QUIT,
    messageActivateProgram = WM_ACTIVATEAPP,
    messageKeyDown = WM_KEYDOWN,
    messageKeyUp = WM_KEYUP,
    messageCommand = WM_COMMAND,
    messagePointerMove = WM_MOUSEMOVE,
    messageLeftDown = WM_LBUTTONDOWN,
    messageLeftUp = WM_LBUTTONUP,
    messageLeftDoubleClick = WM_LBUTTONDBLCLK,
    messageRightDown = WM_RBUTTONDOWN,
    messageRightUp = WM_RBUTTONUP,
    messageRightDoubleClick = WM_RBUTTONDBLCLK
};

enum { keyShift = VK_SHIFT, keyControl = VK_CONTROL, keyAlt = VK_MENU };

inline MessageResult handleByDefault(WindowHandle window, u32 message,
    MessageWord wParam, MessageLong lParam)
{
    return DefWindowProcA(window, message, wParam, lParam);
}

// Has the window's procedure handle the next message; false when there
// is none.
inline bool handleMessage()
{
    MSG message;
    if (!PeekMessageA(&message, NULL, 0, 0, PM_REMOVE))
        return false;
    TranslateMessage(&message);
    DispatchMessageA(&message);
    return true;
}

// The same, waiting for a message first.
inline void waitForMessage()
{
    MSG message;
    if (GetMessageA(&message, NULL, 0, 0)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

inline void postMessage(WindowHandle window, u32 message)
{
    PostMessageA(window, message, 0, 0);
}

inline void postQuit() { PostQuitMessage(0); }
inline void destroyWindow(WindowHandle window) { DestroyWindow(window); }

inline bool isMinimized(WindowHandle window) { return IsIconic(window) != 0; }
inline void restoreWindow(WindowHandle window) { ShowWindow(window, SW_RESTORE); }
inline void raiseWindow(WindowHandle window) { SetForegroundWindow(window); }

// Whether the caller runs on the thread the window belongs to.
inline bool onWindowThread(WindowHandle window)
{
    return GetWindowThreadProcessId(window, NULL) == GetCurrentThreadId();
}

// key: keyShift, keyControl or keyAlt.
inline bool isKeyDown(i32 key) { return (GetKeyState(key) & 0x8000) != 0; }

// The window's top left pixel on the screen, and the pointer's place
// there.
inline ScreenPoint windowOrigin(WindowHandle window)
{
    POINT origin = { 0, 0 };
    ClientToScreen(window, &origin);
    ScreenPoint point = { origin.x, origin.y };
    return point;
}

// Turns the window's frame off for full screen and on again.
inline void styleWindow(WindowHandle window, bool fullScreen)
{
    SetWindowLongA(window, GWL_STYLE, fullScreen
        ? WS_POPUP | WS_VISIBLE
        : WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX);
    SetWindowLongA(window, GWL_EXSTYLE, fullScreen ? WS_EX_TOPMOST : 0);
}

// Puts a framed window with a menu at x, y, sized for its inside.
inline void placeWindow(WindowHandle window, i32 x, i32 y, i32 width, i32 height)
{
    RECT frame = { 0, 0, width, height };
    AdjustWindowRectEx(&frame, WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, 1, 0);
    MoveWindow(window, x, y, frame.right - frame.left, frame.bottom - frame.top, 1);
}

// False if the desktop could not be asked.
inline bool readDesktopMode(DesktopMode* mode)
{
    HDC desktop = GetDC(NULL);
    if (!desktop)
        return false;
    mode->bitsPerPixel = GetDeviceCaps(desktop, BITSPIXEL);
    mode->width = GetDeviceCaps(desktop, HORZRES);
    mode->height = GetDeviceCaps(desktop, VERTRES);
    ReleaseDC(NULL, desktop);
    return true;
}

inline ScreenPoint pointerPosition()
{
    POINT position;
    GetCursorPos(&position);
    ScreenPoint point = { position.x, position.y };
    return point;
}

// The window system's own pointer. Windows counts the calls and shows it
// while there are no more to hide it than to show it.
inline void showSystemPointer(bool visible) { ShowCursor(visible); }

// The window keeps the pointer's messages while a button is down.
inline void capturePointer(WindowHandle window) { SetCapture(window); }
inline void releasePointer() { ReleaseCapture(); }

// Null for the resource menu that is not there.
typedef HMENU Menu;

inline Menu loadMenu(ProgramHandle program, i32 id)
{
    return LoadMenuA(program, MAKEINTRESOURCEA(id));
}

inline void destroyMenu(Menu menu) { DestroyMenu(menu); }
inline void setMenu(WindowHandle window, Menu menu) { SetMenu(window, menu); }
inline void redrawMenu(WindowHandle window) { DrawMenuBar(window); }
inline i32 menuItemCount(Menu menu) { return GetMenuItemCount(menu); }
// ~0u for a submenu.
inline u32 menuItemCommand(Menu menu, i32 index) { return GetMenuItemID(menu, index); }
inline Menu subMenu(Menu menu, i32 index) { return GetSubMenu(menu, index); }

inline void enableMenuItem(Menu menu, u32 command, bool enabled)
{
    EnableMenuItem(menu, command, enabled ? MF_ENABLED : MF_GRAYED);
}

inline void checkMenuItem(Menu menu, u32 command, bool checked)
{
    CheckMenuItem(menu, command, checked ? MF_CHECKED : MF_UNCHECKED);
}

#else

typedef void* ProgramHandle;
struct WindowState;
typedef WindowState* WindowHandle;
typedef u32 MessageWord;
typedef i32 MessageLong;
typedef i32 MessageResult;
typedef MessageResult (*WindowProcedure)(WindowHandle, u32, MessageWord, MessageLong);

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

// Null if there is no window to be had. messageCreate has been handled
// when it returns.
WindowHandle openWindow(WindowProcedure procedure, const char* title, bool fullScreen);
void destroyWindow(WindowHandle window);

inline MessageResult handleByDefault(WindowHandle, u32, MessageWord, MessageLong)
{
    return 0;
}
// Without a message the screen is presented, and the clock and the
// game's other threads move on.
bool handleMessage();
void waitForMessage();
void postMessage(WindowHandle window, u32 message);
void postQuit();

bool isMinimized(WindowHandle window);
void restoreWindow(WindowHandle window);
void raiseWindow(WindowHandle window);
bool onWindowThread(WindowHandle window);
bool isKeyDown(i32 key);

// The screen the game draws on is the window's inside.
inline ScreenPoint windowOrigin(WindowHandle)
{
    ScreenPoint point = { 0, 0 };
    return point;
}

// The window system frames and places the window, and the game's display
// turns full screen on and off (Surface.h).
inline void styleWindow(WindowHandle, bool) {}
inline void placeWindow(WindowHandle, i32, i32, i32, i32) {}

// The 16-bit desktop that the game asks for, whatever the real one is:
// the window converts the game's pixels. The size limits the window's
// saved place, which is not used.
inline bool readDesktopMode(DesktopMode* mode)
{
    mode->bitsPerPixel = 16;
    mode->width = 1024;
    mode->height = 768;
    return true;
}

ScreenPoint pointerPosition();
void showSystemPointer(bool visible);

// SDL keeps the pointer's events by itself while a button is down.
inline void capturePointer(WindowHandle) {}
inline void releasePointer() {}

// The window has no menu bar. In a window Windows showed the game's menu,
// which repeats keys and buttons of the game, and the cheat menus.
struct MenuState;
typedef MenuState* Menu;

inline Menu loadMenu(ProgramHandle, i32) { return 0; }
inline void destroyMenu(Menu) {}
inline void setMenu(WindowHandle, Menu) {}
inline void redrawMenu(WindowHandle) {}
inline i32 menuItemCount(Menu) { return 0; }
inline u32 menuItemCommand(Menu, i32) { return ~0u; }
inline Menu subMenu(Menu, i32) { return 0; }
inline void enableMenuItem(Menu, u32, bool) {}
inline void checkMenuItem(Menu, u32, bool) {}

#endif

}

#endif
