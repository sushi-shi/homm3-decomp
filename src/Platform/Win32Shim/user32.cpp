// Temporary: the window, message, input and GDI calls of the game over
// the platform's window. The game has one window, whose client area is
// the screen: screen and client coordinates are the same.
#define NOMINMAX
#include <windows.h>

#include "../Audio.h"
#include "../Host.h"
#include "../Window.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <deque>
#include <map>
#include <string>

struct HWND__ {
    WNDPROC procedure = nullptr;
    LONG style = 0;
    LONG exStyle = 0;
};

namespace {

std::map<std::string, WNDPROC> g_classes;
HWND__ g_window;
bool g_created = false;
std::deque<MSG> g_posted;
int g_cursorCount = 0;
HWND g_capture = nullptr;

HWND mainWindow()
{
    return g_created ? &g_window : nullptr;
}

void toMessage(const platform::window::Message& from, MSG& to)
{
    memset(&to, 0, sizeof(to));
    to.hwnd = mainWindow();
    to.message = from.id;
    to.wParam = from.wParam;
    to.lParam = from.lParam;
    to.time = platform::host::ticks();
    int x;
    int y;
    platform::window::cursorPosition(x, y);
    to.pt.x = x;
    to.pt.y = y;
}

bool nextMessage(MSG& message, bool remove)
{
    if (!g_posted.empty()) {
        message = g_posted.front();
        if (remove)
            g_posted.pop_front();
        return true;
    }
    platform::window::Message incoming;
    if (!platform::window::pollMessage(incoming))
        return false;
    toMessage(incoming, message);
    if (!remove) {
        g_posted.push_back(message);
    }
    return true;
}

}

ATOM RegisterClassA(const WNDCLASSA* windowClass)
{
    g_classes[windowClass->lpszClassName] = windowClass->lpfnWndProc;
    return 1;
}

HWND CreateWindowExA(DWORD exStyle, LPCSTR className, LPCSTR title, DWORD style, int, int, int,
                     int, HWND, HMENU, HINSTANCE, LPVOID)
{
    std::map<std::string, WNDPROC>::iterator found = g_classes.find(className);
    if (g_created || found == g_classes.end())
        return nullptr;
    if (!platform::window::open(title, (style & WS_POPUP) != 0))
        return nullptr;
    g_window.procedure = found->second;
    g_window.style = static_cast<LONG>(style);
    g_window.exStyle = static_cast<LONG>(exStyle);
    g_created = true;
    g_window.procedure(&g_window, WM_CREATE, 0, 0);
    return &g_window;
}

BOOL DestroyWindow(HWND window)
{
    if (window != mainWindow())
        return FALSE;
    window->procedure(window, WM_DESTROY, 0, 0);
    return TRUE;
}

LRESULT DefWindowProcA(HWND, UINT, WPARAM, LPARAM)
{
    return 0;
}

// An empty queue is the game's idle moment: the screen is presented and
// the clock and the game's other threads move on.
BOOL PeekMessageA(LPMSG message, HWND, UINT, UINT, UINT remove)
{
    if (nextMessage(*message, (remove & PM_REMOVE) != 0))
        return TRUE;
    platform::window::present();
    platform::audio::service();
    platform::host::idle();
    return FALSE;
}

BOOL GetMessageA(LPMSG message, HWND, UINT, UINT)
{
    while (!nextMessage(*message, true)) {
        platform::window::present();
        platform::host::sleep(10);
    }
    return message->message != WM_QUIT;
}

BOOL TranslateMessage(const MSG*)
{
    return TRUE;
}

LRESULT DispatchMessageA(const MSG* message)
{
    if (!message->hwnd || !message->hwnd->procedure)
        return 0;
    return message->hwnd->procedure(message->hwnd, message->message, message->wParam,
                                    message->lParam);
}

BOOL PostMessageA(HWND window, UINT id, WPARAM wParam, LPARAM lParam)
{
    MSG message;
    memset(&message, 0, sizeof(message));
    message.hwnd = window ? window : mainWindow();
    message.message = id;
    message.wParam = wParam;
    message.lParam = lParam;
    message.time = platform::host::ticks();
    g_posted.push_back(message);
    return TRUE;
}

LRESULT SendMessageA(HWND window, UINT id, WPARAM wParam, LPARAM lParam)
{
    if (!window || !window->procedure)
        return 0;
    return window->procedure(window, id, wParam, lParam);
}

void PostQuitMessage(int exitCode)
{
    PostMessageA(mainWindow(), WM_QUIT, static_cast<WPARAM>(exitCode), 0);
}

BOOL ShowWindow(HWND, int)
{
    return TRUE;
}

BOOL UpdateWindow(HWND)
{
    return TRUE;
}

BOOL MoveWindow(HWND, int, int, int, int, BOOL)
{
    return TRUE;
}

BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT)
{
    return TRUE;
}

BOOL IsIconic(HWND)
{
    return platform::window::minimized();
}

BOOL IsWindowVisible(HWND window)
{
    return window == mainWindow();
}

LONG GetWindowLongA(HWND window, int index)
{
    if (!window)
        return 0;
    return index == GWL_EXSTYLE ? window->exStyle : index == GWL_STYLE ? window->style : 0;
}

// The full-screen switch changes the style; the platform window follows.
LONG SetWindowLongA(HWND window, int index, LONG value)
{
    if (!window)
        return 0;
    LONG& field = index == GWL_EXSTYLE ? window->exStyle : window->style;
    LONG previous = field;
    field = value;
    return previous;
}

BOOL GetWindowRect(HWND, LPRECT rect)
{
    SetRect(rect, 0, 0, platform::window::kWidth, platform::window::kHeight);
    return TRUE;
}

BOOL GetClientRect(HWND, LPRECT rect)
{
    SetRect(rect, 0, 0, platform::window::kWidth, platform::window::kHeight);
    return TRUE;
}

BOOL AdjustWindowRect(LPRECT, DWORD, BOOL)
{
    return TRUE;
}

BOOL AdjustWindowRectEx(LPRECT, DWORD, BOOL, DWORD)
{
    return TRUE;
}

BOOL ClientToScreen(HWND, LPPOINT)
{
    return TRUE;
}

BOOL ScreenToClient(HWND, LPPOINT)
{
    return TRUE;
}

BOOL InvalidateRect(HWND, const RECT*, BOOL)
{
    platform::window::markDirty();
    return TRUE;
}

BOOL ValidateRect(HWND, const RECT*)
{
    return TRUE;
}

HDC BeginPaint(HWND, LPPAINTSTRUCT paint)
{
    memset(paint, 0, sizeof(*paint));
    paint->hdc = reinterpret_cast<HDC>(1);
    return paint->hdc;
}

BOOL EndPaint(HWND, const PAINTSTRUCT*)
{
    return TRUE;
}

HWND GetForegroundWindow(void)
{
    return mainWindow();
}

BOOL SetForegroundWindow(HWND)
{
    return TRUE;
}

HWND GetDesktopWindow(void)
{
    return nullptr;
}

HWND GetFocus(void)
{
    return mainWindow();
}

HWND SetFocus(HWND)
{
    return mainWindow();
}

HWND GetActiveWindow(void)
{
    return mainWindow();
}

HWND SetCapture(HWND window)
{
    HWND previous = g_capture;
    g_capture = window;
    return previous;
}

BOOL ReleaseCapture(void)
{
    g_capture = nullptr;
    return TRUE;
}

// The window belongs to the main thread.
DWORD GetWindowThreadProcessId(HWND, LPDWORD processId)
{
    if (processId)
        *processId = 1;
    return platform::host::kMainTask;
}

BOOL SetWindowTextA(HWND, LPCSTR text)
{
    platform::window::setTitle(text);
    return TRUE;
}

int GetSystemMetrics(int index)
{
    if (index == SM_CXSCREEN)
        return platform::window::kWidth;
    if (index == SM_CYSCREEN)
        return platform::window::kHeight;
    platform::host::report("GetSystemMetrics", "index %d", index);
    return 0;
}

HICON LoadIconA(HINSTANCE, LPCSTR)
{
    return reinterpret_cast<HICON>(1);
}

HCURSOR LoadCursorA(HINSTANCE, LPCSTR)
{
    return reinterpret_cast<HCURSOR>(1);
}

HCURSOR SetCursor(HCURSOR cursor)
{
    return cursor;
}

// The display counter of Windows: the system pointer shows while it is
// not negative.
int ShowCursor(BOOL show)
{
    g_cursorCount += show ? 1 : -1;
    platform::window::showSystemCursor(g_cursorCount >= 0);
    return g_cursorCount;
}

BOOL GetCursorPos(LPPOINT point)
{
    int x;
    int y;
    platform::window::cursorPosition(x, y);
    point->x = x;
    point->y = y;
    return TRUE;
}

BOOL SetCursorPos(int x, int y)
{
    platform::window::setCursorPosition(x, y);
    return TRUE;
}

BOOL ClipCursor(const RECT*)
{
    return TRUE;
}

// The high bit is the key's state, the low bit the toggle of Caps Lock
// and Num Lock.
SHORT GetKeyState(int key)
{
    SHORT state = 0;
    if (platform::window::keyDown(key))
        state |= static_cast<SHORT>(0x8000);
    if (platform::window::keyToggled(key))
        state |= 1;
    return state;
}

SHORT GetAsyncKeyState(int key)
{
    return platform::window::keyDown(key) ? static_cast<SHORT>(0x8000) : 0;
}

UINT MapVirtualKeyA(UINT code, UINT)
{
    platform::host::report("MapVirtualKey", "code %u", code);
    return 0;
}

BOOL MessageBeep(UINT)
{
    return TRUE;
}

// The text goes to the standard error stream as "caption: text", and to
// a message box when there is a person to read it.
int MessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT)
{
    platform::host::log("%s: %s", caption ? caption : "", text ? text : "");
    if (!platform::host::unattended())
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, caption ? caption : "", text ? text : "",
                                 nullptr);
    return IDOK;
}

// The about box and help are Windows resources that the port lacks.
INT_PTR DialogBoxParamA(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM)
{
    platform::host::report("about box", "it is a Windows resource");
    return IDOK;
}

BOOL EndDialog(HWND, INT_PTR)
{
    return TRUE;
}

// F1 opened HEROES3.HLP in Windows' help program.
BOOL WinHelpA(HWND, LPCSTR file, UINT, ULONG_PTR)
{
    platform::host::report("help", "%s needs Windows' help program", file ? file : "");
    return FALSE;
}

// The window has no menu bar: in a window Windows showed the game's
// menu, which only repeats keys of the game.
HMENU LoadMenuA(HINSTANCE, LPCSTR)
{
    return nullptr;
}

BOOL SetMenu(HWND, HMENU)
{
    return TRUE;
}

HMENU GetMenu(HWND)
{
    return nullptr;
}

BOOL DrawMenuBar(HWND)
{
    return TRUE;
}

BOOL DestroyMenu(HMENU)
{
    return TRUE;
}

int GetMenuItemCount(HMENU)
{
    return 0;
}

UINT GetMenuItemID(HMENU, int)
{
    return static_cast<UINT>(-1);
}

HMENU GetSubMenu(HMENU, int)
{
    return nullptr;
}

BOOL EnableMenuItem(HMENU, UINT, UINT)
{
    return TRUE;
}

DWORD CheckMenuItem(HMENU, UINT, UINT)
{
    return 0;
}

BOOL SetRect(LPRECT rect, int left, int top, int right, int bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
    return TRUE;
}

BOOL SetRectEmpty(LPRECT rect)
{
    return SetRect(rect, 0, 0, 0, 0);
}

BOOL CopyRect(LPRECT destination, const RECT* source)
{
    *destination = *source;
    return TRUE;
}

BOOL OffsetRect(LPRECT rect, int dx, int dy)
{
    rect->left += dx;
    rect->right += dx;
    rect->top += dy;
    rect->bottom += dy;
    return TRUE;
}

BOOL IsRectEmpty(const RECT* rect)
{
    return rect->right <= rect->left || rect->bottom <= rect->top;
}

// An empty intersection is the empty rectangle at the origin, as Windows
// leaves it.
BOOL IntersectRect(LPRECT destination, const RECT* first, const RECT* second)
{
    RECT result;
    result.left = first->left > second->left ? first->left : second->left;
    result.top = first->top > second->top ? first->top : second->top;
    result.right = first->right < second->right ? first->right : second->right;
    result.bottom = first->bottom < second->bottom ? first->bottom : second->bottom;
    if (IsRectEmpty(&result)) {
        SetRectEmpty(destination);
        return FALSE;
    }
    *destination = result;
    return TRUE;
}

BOOL UnionRect(LPRECT destination, const RECT* first, const RECT* second)
{
    if (IsRectEmpty(first)) {
        if (IsRectEmpty(second)) {
            SetRectEmpty(destination);
            return FALSE;
        }
        *destination = *second;
        return TRUE;
    }
    if (IsRectEmpty(second)) {
        *destination = *first;
        return TRUE;
    }
    destination->left = first->left < second->left ? first->left : second->left;
    destination->top = first->top < second->top ? first->top : second->top;
    destination->right = first->right > second->right ? first->right : second->right;
    destination->bottom = first->bottom > second->bottom ? first->bottom : second->bottom;
    return TRUE;
}

BOOL PtInRect(const RECT* rect, POINT point)
{
    return point.x >= rect->left && point.x < rect->right && point.y >= rect->top
        && point.y < rect->bottom;
}

BOOL EqualRect(const RECT* first, const RECT* second)
{
    return first->left == second->left && first->top == second->top
        && first->right == second->right && first->bottom == second->bottom;
}

// The desktop the game asks about is a 16-bit one, as it requires.
HDC GetDC(HWND)
{
    return reinterpret_cast<HDC>(1);
}

int ReleaseDC(HWND, HDC)
{
    return 1;
}

int GetDeviceCaps(HDC, int index)
{
    switch (index) {
    case BITSPIXEL:
        return 16;
    case PLANES:
        return 1;
    case HORZRES:
        return 1024;
    case VERTRES:
        return 768;
    default:
        platform::host::report("GetDeviceCaps", "index %d", index);
        return 0;
    }
}

DWORD GdiSetBatchLimit(DWORD)
{
    return 1;
}

int FillRect(HDC, const RECT*, HBRUSH)
{
    return 1;
}

int FrameRect(HDC, const RECT*, HBRUSH)
{
    return 1;
}

HBRUSH CreateSolidBrush(COLORREF)
{
    return reinterpret_cast<HBRUSH>(1);
}

BOOL DeleteObject(HGDIOBJ)
{
    return TRUE;
}

HINSTANCE ShellExecuteA(HWND, LPCSTR, LPCSTR file, LPCSTR, LPCSTR, int)
{
    platform::host::report("ShellExecute", "%s", file ? file : "");
    return reinterpret_cast<HINSTANCE>(2);
}
