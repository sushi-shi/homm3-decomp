// The game's menu bar (include/Platform/Window.h). The window does not draw
// one yet, so there is no menu to load and none has items.
#include "Platform/Window.h"

namespace platform {

Menu loadMenu(i32)
{
    return nullptr;
}

void destroyMenu(Menu) {}
void setMenu(WindowHandle, Menu) {}
void redrawMenu(WindowHandle) {}

i32 menuItemCount(Menu)
{
    return 0;
}

u32 menuItemCommand(Menu, i32)
{
    return ~0u;
}

Menu subMenu(Menu, i32)
{
    return nullptr;
}

void enableMenuItem(Menu, u32, bool) {}
void checkMenuItem(Menu, u32, bool) {}
void showAbout(WindowHandle, void (*)()) {}

}
