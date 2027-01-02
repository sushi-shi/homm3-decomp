#ifndef HOMM3_PLATFORM_WINDOW_INTERFACE_H
#define HOMM3_PLATFORM_WINDOW_INTERFACE_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game's one window and its menu. What the player does in it comes
// through Input.h.
namespace platform {

struct MenuState;
typedef MenuState* Menu;

// A window that owns an editor's notice (Notice.h). The game's own window
// needs no handle: there is one.
struct WindowState;
typedef WindowState* WindowHandle;

struct WindowSetup {
    utf8::View title;
    bool fullScreen;
    // The menu bar in a window.
    Menu menu;
};

// False if there is no window to be had.
bool PLATFORM_CALL openWindow(const WindowSetup& setup);
// Closes the window as the player would: the next event is inputClose.
void PLATFORM_CALL closeWindow();

bool PLATFORM_CALL isMinimized();
void PLATFORM_CALL restoreWindow();
void PLATFORM_CALL raiseWindow();
void PLATFORM_CALL setFullScreen(bool fullScreen);
// Whether the caller runs on the thread that opened the window.
bool PLATFORM_CALL onWindowThread();

// The window system's own pointer. The calls are counted, and it shows
// while there are no more to hide it than to show it.
void PLATFORM_CALL showSystemPointer(bool visible);

// The game's menu bar. It repeats keys and buttons of the game, and has the
// cheat menus and the about box. The player's choice comes as
// inputMenuCommand. The window does not draw a menu yet: loadMenu returns
// null, and a menu has no items.
Menu PLATFORM_CALL loadMenu(i32 id);
void PLATFORM_CALL destroyMenu(Menu menu);
void PLATFORM_CALL setMenu(Menu menu);
void PLATFORM_CALL redrawMenu();
i32 PLATFORM_CALL menuItemCount(Menu menu);
// ~0u for a submenu.
u32 PLATFORM_CALL menuItemCommand(Menu menu, i32 index);
Menu PLATFORM_CALL subMenu(Menu menu, i32 index);
void PLATFORM_CALL enableMenuItem(Menu menu, u32 command, bool enabled);
void PLATFORM_CALL checkMenuItem(Menu menu, u32 command, bool checked);

// The about box, until the player closes it. The game's work goes on in
// idle.
void PLATFORM_CALL showAbout(void (PLATFORM_CALL* idle)());

}

#endif
