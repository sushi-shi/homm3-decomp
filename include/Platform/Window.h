#ifndef HOMM3_PLATFORM_WINDOW_INTERFACE_H
#define HOMM3_PLATFORM_WINDOW_INTERFACE_H

#include "fixed_ints.h"
#include "Call.h"

// The game's one window and its menu. What the player does in it comes
// through Input.h.
namespace platform {

struct MenuState;
typedef MenuState* Menu;

// A window that owns an editor's notice (Notice.h). The game's own window
// needs no handle: there is one.
struct WindowState;
typedef WindowState* WindowHandle;

// The game's screen, whose size and pixels stay the same while it runs.
// The plain game's is the one given here.
struct ScreenFormat {
    i32 width = 800;
    i32 height = 600;
    // Pixels of 32 bits, 0x??RRGGBB, instead of 16, RGB565.
    bool trueColor = false;
};

struct WindowSetup {
    const char* title;
    bool fullScreen;
    // A window that fills what the desktop leaves it.
    bool maximized;
    ScreenFormat screen;
    // The menu bar in a window.
    Menu menu;
};

// False if there is no window to be had.
bool PLATFORM_CALL openWindow(const WindowSetup& setup);
// Closes the window as the player would: the next event is inputClose.
void PLATFORM_CALL closeWindow();

// The room of the display the window will open on: all of it, or with
// maximized the inside of a window that fills what the desktop leaves.
// Zeros if the system does not tell. Can be asked before the window opens.
struct DisplayRoom {
    i32 width;
    i32 height;
};
DisplayRoom PLATFORM_CALL openingDisplayRoom(bool maximized);
// The size the picture of the screen has in the window; the screen's own
// before the window opens.
DisplayRoom PLATFORM_CALL shownPictureSize();

bool PLATFORM_CALL isMinimized();
void PLATFORM_CALL minimizeWindow();
void PLATFORM_CALL restoreWindow();
void PLATFORM_CALL raiseWindow();
void PLATFORM_CALL setFullScreen(bool fullScreen);
// Keeps the pointer in the window, or lets it go.
void PLATFORM_CALL confinePointer(bool confined);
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
