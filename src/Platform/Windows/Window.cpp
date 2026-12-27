#include "Platform/Window.h"

#include <stdio.h>

#include "FocusInput.h"
#include "ForceMouse.h"
#include "GamepadInput.h"
#include "Handles.h"
#include "Platform/Notice.h"

namespace platform {

HOMM3_SAME_NUMBER(messageCreate, WM_CREATE);
HOMM3_SAME_NUMBER(messageDestroy, WM_DESTROY);
HOMM3_SAME_NUMBER(messageClose, WM_CLOSE);
HOMM3_SAME_NUMBER(messageQuit, WM_QUIT);
HOMM3_SAME_NUMBER(messageActivateProgram, WM_ACTIVATEAPP);
HOMM3_SAME_NUMBER(messageKeyDown, WM_KEYDOWN);
HOMM3_SAME_NUMBER(messageKeyUp, WM_KEYUP);
HOMM3_SAME_NUMBER(messageCommand, WM_COMMAND);
HOMM3_SAME_NUMBER(messagePointerMove, WM_MOUSEMOVE);
HOMM3_SAME_NUMBER(messageLeftDown, WM_LBUTTONDOWN);
HOMM3_SAME_NUMBER(messageLeftUp, WM_LBUTTONUP);
HOMM3_SAME_NUMBER(messageLeftDoubleClick, WM_LBUTTONDBLCLK);
HOMM3_SAME_NUMBER(messageRightDown, WM_RBUTTONDOWN);
HOMM3_SAME_NUMBER(messageRightUp, WM_RBUTTONUP);
HOMM3_SAME_NUMBER(messageRightDoubleClick, WM_RBUTTONDBLCLK);
HOMM3_SAME_NUMBER(keyShift, VK_SHIFT);
HOMM3_SAME_NUMBER(keyControl, VK_CONTROL);
HOMM3_SAME_NUMBER(keyAlt, VK_MENU);

namespace {

// The game's icon and about box in its resources (heroes3.rc).
const i32 kGameIcon = 0x73;
const i32 kAboutBox = 0x67;

const DWORD kFramedStyle = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
const DWORD kFullScreenStyle = WS_POPUP | WS_VISIBLE;

WindowSetup s_setup;
// Null until openWindow has the window: its first messages come before.
HWND s_window;
void (PLATFORM_CALL* s_aboutIdle)();

void repaint(HWND window)
{
    PAINTSTRUCT paint;
    BeginPaint(window, &paint);
    RECT area = paint.rcPaint;
    if (!area.right || !area.bottom)
        GetClientRect(window, &area);
    if (area.right > area.left && area.bottom > area.top) {
#ifdef _DEBUG
        char line[200];
        sprintf(line, "repaint: left = %d, top = %d, right = %d, bottom = %d.\n",
                static_cast<i32>(area.left), static_cast<i32>(area.top),
                static_cast<i32>(area.right), static_cast<i32>(area.bottom));
        debugOutput(line);
#endif
        s_setup.repaint(&area);
    }
    EndPaint(window, &paint);
}

void moved(HWND window)
{
    if (GetWindowLongA(window, GWL_STYLE) & (WS_MAXIMIZE | WS_MINIMIZE))
        return;
    moveEnclosures();
    RECT frame;
    GetWindowRect(window, &frame);
    s_setup.moved(frame.left, frame.top);
}

// The library answers what only Windows asks of a window, and the game's
// procedure the rest.
LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_CREATE: {
        const LRESULT result = s_setup.procedure(windowHandle(window), message, wParam, lParam);
        // GDI draws at once.
        GdiSetBatchLimit(1);
        return result;
    }
    case WM_ACTIVATE:
        if (window == s_window) {
            const bool minimized = HIWORD(wParam) != 0;
            if ((IsIconic(window) != 0) != minimized)
                s_setup.forgetPointer();
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_MOVE:
        if (window == s_window)
            moved(window);
        return 0;
    case WM_PAINT:
        repaint(window);
        return 0;
    case WM_KILLFOCUS:
        releaseFocusKeys();
        break;
    case WM_KEYDOWN:
    case WM_KEYUP:
        if (takesKey(message, wParam, lParam))
            return 0;
        break;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
        if (mouseRests(message))
            return 0;
        break;
    }
    return s_setup.procedure(windowHandle(window), message, wParam, lParam);
}

intptr_t CALLBACK aboutProcedure(HWND dialog, UINT message, WPARAM wParam, LPARAM)
{
    switch (message) {
    case WM_INITDIALOG:
        return 1;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK)
            EndDialog(dialog, 1);
        return 1;
    }
    s_aboutIdle();
    return 0;
}

}

WindowHandle PLATFORM_CALL openWindow(const WindowSetup& setup)
{
    s_setup = setup;

    WNDCLASSA kind;
    kind.style = CS_BYTEALIGNCLIENT | CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
    kind.lpfnWndProc = windowProcedure;
    kind.cbClsExtra = 0;
    kind.cbWndExtra = 0;
    kind.hInstance = native(setup.program);
    kind.hIcon = LoadIconA(native(setup.program), MAKEINTRESOURCEA(kGameIcon));
    kind.hCursor = NULL;
    kind.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    kind.lpszMenuName = NULL;
    kind.lpszClassName = setup.name;
    if (!RegisterClassA(&kind))
        return NULL;

    const DWORD style = setup.fullScreen ? kFullScreenStyle : kFramedStyle;
    RECT frame = { 0, 0, setup.width, setup.height };
    AdjustWindowRect(&frame, style, !setup.fullScreen);
    s_window = CreateWindowExA(setup.fullScreen ? WS_EX_TOPMOST : 0, setup.name, setup.title,
        style, setup.x, setup.y, frame.right - frame.left, frame.bottom - frame.top,
        NULL, setup.fullScreen ? NULL : native(setup.menu), native(setup.program), NULL);
    SetCursor(LoadCursorA(NULL, IDC_ARROW));
    startFocus(s_window, setup.procedure);
    startGamepads(s_window);
    return windowHandle(s_window);
}

void PLATFORM_CALL destroyWindow(WindowHandle window)
{
    stopGamepads();
    DestroyWindow(native(window));
}

MessageResult PLATFORM_CALL handleByDefault(WindowHandle window, u32 message,
                                            MessageWord wParam, MessageLong lParam)
{
    return DefWindowProcA(native(window), message, wParam, lParam);
}

bool PLATFORM_CALL handleMessage()
{
    // What a key made comes before what the player did after it.
    if (handleFocusMessage())
        return true;
    MSG message;
    if (!PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        readGamepads();
        keepFocusShown();
        return handleFocusMessage();
    }
    TranslateMessage(&message);
    DispatchMessageA(&message);
    return true;
}

void PLATFORM_CALL waitForMessage()
{
    MSG message;
    if (GetMessageA(&message, NULL, 0, 0)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

void PLATFORM_CALL postMessage(WindowHandle window, u32 message)
{
    PostMessageA(native(window), message, 0, 0);
}

void PLATFORM_CALL postQuit()
{
    PostQuitMessage(0);
}

bool PLATFORM_CALL isMinimized(WindowHandle window)
{
    return IsIconic(native(window)) != 0;
}

void PLATFORM_CALL restoreWindow(WindowHandle window)
{
    ShowWindow(native(window), SW_RESTORE);
}

void PLATFORM_CALL raiseWindow(WindowHandle window)
{
    SetForegroundWindow(native(window));
}

bool PLATFORM_CALL onWindowThread(WindowHandle window)
{
    return GetWindowThreadProcessId(native(window), NULL) == GetCurrentThreadId();
}

bool PLATFORM_CALL isKeyDown(i32 key)
{
    return (GetKeyState(key) & 0x8000) != 0;
}

ScreenPoint PLATFORM_CALL windowOrigin(WindowHandle window)
{
    POINT origin = { 0, 0 };
    ClientToScreen(native(window), &origin);
    ScreenPoint point = { origin.x, origin.y };
    return point;
}

void PLATFORM_CALL styleWindow(WindowHandle window, bool fullScreen)
{
    SetWindowLongA(native(window), GWL_STYLE, fullScreen ? kFullScreenStyle : kFramedStyle);
    SetWindowLongA(native(window), GWL_EXSTYLE, fullScreen ? WS_EX_TOPMOST : 0);
}

void PLATFORM_CALL placeWindow(WindowHandle window, i32 x, i32 y, i32 width, i32 height)
{
    RECT frame = { 0, 0, width, height };
    AdjustWindowRectEx(&frame, kFramedStyle, 1, 0);
    MoveWindow(native(window), x, y, frame.right - frame.left, frame.bottom - frame.top, 1);
}

bool PLATFORM_CALL readDesktopMode(DesktopMode* mode)
{
    const HDC desktop = GetDC(NULL);
    if (!desktop)
        return false;
    mode->bitsPerPixel = GetDeviceCaps(desktop, BITSPIXEL);
    mode->width = GetDeviceCaps(desktop, HORZRES);
    mode->height = GetDeviceCaps(desktop, VERTRES);
    ReleaseDC(NULL, desktop);
    return true;
}

ScreenPoint PLATFORM_CALL pointerPosition()
{
    POINT position;
    if (!focusPointer(&position))
        GetCursorPos(&position);
    ScreenPoint point = { position.x, position.y };
    return point;
}

void PLATFORM_CALL showSystemPointer(bool visible)
{
    ShowCursor(visible);
}

void PLATFORM_CALL capturePointer(WindowHandle window)
{
    SetCapture(native(window));
}

void PLATFORM_CALL releasePointer()
{
    ReleaseCapture();
}

Menu PLATFORM_CALL loadMenu(ProgramHandle program, i32 id)
{
    return menuHandle(LoadMenuA(native(program), MAKEINTRESOURCEA(id)));
}

void PLATFORM_CALL destroyMenu(Menu menu)
{
    DestroyMenu(native(menu));
}

void PLATFORM_CALL setMenu(WindowHandle window, Menu menu)
{
    SetMenu(native(window), native(menu));
}

void PLATFORM_CALL redrawMenu(WindowHandle window)
{
    DrawMenuBar(native(window));
}

i32 PLATFORM_CALL menuItemCount(Menu menu)
{
    return GetMenuItemCount(native(menu));
}

u32 PLATFORM_CALL menuItemCommand(Menu menu, i32 index)
{
    return GetMenuItemID(native(menu), index);
}

Menu PLATFORM_CALL subMenu(Menu menu, i32 index)
{
    return menuHandle(GetSubMenu(native(menu), index));
}

void PLATFORM_CALL enableMenuItem(Menu menu, u32 command, bool enabled)
{
    EnableMenuItem(native(menu), command, enabled ? MF_ENABLED : MF_GRAYED);
}

void PLATFORM_CALL checkMenuItem(Menu menu, u32 command, bool checked)
{
    CheckMenuItem(native(menu), command, checked ? MF_CHECKED : MF_UNCHECKED);
}

void PLATFORM_CALL showAbout(ProgramHandle program, WindowHandle owner,
                             void (PLATFORM_CALL* idle)())
{
    s_aboutIdle = idle;
    DialogBoxParamA(native(program), MAKEINTRESOURCEA(kAboutBox), native(owner),
        aboutProcedure, 0);
}

}
