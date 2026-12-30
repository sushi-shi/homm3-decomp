#ifndef HOMM3_PLATFORM_H
#define HOMM3_PLATFORM_H

#include <windows.h>

#include "byteorder.h"

// Names of the Windows SDK that the one of the original build lacks.
#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFF
#endif
// The wheel arrived with Windows 98 and NT 4.
#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL 0x020a
#endif
#ifndef WHEEL_DELTA
#define WHEEL_DELTA 120
#endif
// The last messages of the keyboard and of the mouse today: the wheel's
// sideways turn and the extra buttons follow WM_MOUSEWHEEL.
#ifndef WM_UNICHAR
#define WM_UNICHAR 0x0109
#endif
#ifndef WM_XBUTTONDBLCLK
#define WM_XBUTTONDBLCLK 0x020d
#endif
#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020e
#endif
// The punctuation keys, by what they type on a US keyboard:
//   1 ;   PLUS =   COMMA ,   MINUS -   PERIOD .   2 /   3 `   4 [   5 \   6 ]   7 '
#ifndef VK_OEM_1
#define VK_OEM_1 0xba
#define VK_OEM_PLUS 0xbb
#define VK_OEM_COMMA 0xbc
#define VK_OEM_MINUS 0xbd
#define VK_OEM_PERIOD 0xbe
#define VK_OEM_2 0xbf
#define VK_OEM_3 0xc0
#define VK_OEM_4 0xdb
#define VK_OEM_5 0xdc
#define VK_OEM_6 0xdd
#define VK_OEM_7 0xde
#endif
#ifndef USER_DEFAULT_SCREEN_DPI
#define USER_DEFAULT_SCREEN_DPI 96
#endif

// Windows gives no thread this id. A macro like the names above: C files
// include this header too, where a const would be defined once in each.
#define NO_THREAD_ID 0
#endif
