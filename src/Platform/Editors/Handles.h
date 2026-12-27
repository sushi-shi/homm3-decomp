#ifndef HOMM3_WINDOWS_HANDLES_H
#define HOMM3_WINDOWS_HANDLES_H

#include "Platform/Window.h"

// The interface's opaque handles are Windows' own handles here.
namespace platform {

inline HWND native(WindowHandle window)
{
    return reinterpret_cast<HWND>(window);
}

inline WindowHandle windowHandle(HWND window)
{
    return reinterpret_cast<WindowHandle>(window);
}

}

// The interface gives its constants Windows' numbers. A wrong one stops the
// compiler here.
#define HOMM3_SAME_NUMBER(ours, windows) \
    typedef char same_as_##windows[(ours) == static_cast<int>(windows) ? 1 : -1]

#endif
