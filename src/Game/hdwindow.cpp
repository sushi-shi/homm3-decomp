#include "platform.h"
#include <stdio.h>
#include <string.h>

// Windows 95 and NT 4 have no monitor functions; the stubs find them at
// run time and fall back to the one screen.
#define COMPILE_MULTIMON_STUBS
#include <multimon.h>

#include "hdwindow.h"

#include "button.h"
#include "hdoptions.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "misc.h"
#include "prefs.h"
#include "presenter.h"
#include "screengeometry.h"
#include "wingraph.h"

namespace {
// The monitor the window was placed on or last moved to.
HMONITOR g_windowMonitor = NULL;

struct TMonitorSearch {
    const char* name;
    HMONITOR found;
};

BOOL CALLBACK FindMonitorByName(HMONITOR monitor, HDC, LPRECT, LPARAM data)
{
    TMonitorSearch* search = reinterpret_cast<TMonitorSearch*>(data);
    MONITORINFOEX info;
    info.cbSize = sizeof(info);
    if (GetMonitorInfo(monitor, &info) && stricmp(info.szDevice, search->name) == 0) {
        search->found = monitor;
        return FALSE;
    }
    return TRUE;
}

// The monitor the window opens on: the one it was last on, else the
// primary one.
HMONITOR OpeningMonitor()
{
    TMonitorSearch search;
    search.name = gHDOptions.windowMonitor.c_str();
    search.found = NULL;
    if (*search.name)
        EnumDisplayMonitors(NULL, NULL, FindMonitorByName, reinterpret_cast<LPARAM>(&search));
    if (!search.found) {
        POINT primary;
        primary.x = 0;
        primary.y = 0;
        search.found = MonitorFromPoint(primary, MONITOR_DEFAULTTOPRIMARY);
    }
    return search.found;
}

// A system metric at the monitor's own DPI where Windows can tell it
// (Windows 10), else at the system's.
i32 MonitorMetric(HMONITOR monitor, i32 metric)
{
    typedef HRESULT(WINAPI * TGetDpiForMonitor)(HMONITOR, int, UINT*, UINT*);
    typedef int(WINAPI * TGetSystemMetricsForDpi)(int, UINT);
    TGetSystemMetricsForDpi metricsForDpi
        = reinterpret_cast<TGetSystemMetricsForDpi>(GetProcAddress(
            GetModuleHandleA("user32.dll"), "GetSystemMetricsForDpi"));
    HMODULE shcore = LoadLibraryA("shcore.dll");
    TGetDpiForMonitor dpiForMonitor = shcore
        ? reinterpret_cast<TGetDpiForMonitor>(GetProcAddress(shcore, "GetDpiForMonitor"))
        : NULL;
    const i32 MDT_EFFECTIVE_DPI = 0;
    UINT dpiX = 0;
    UINT dpiY = 0;
    if (metricsForDpi && dpiForMonitor
        && SUCCEEDED(dpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY)) && dpiX)
        return metricsForDpi(metric, dpiX);
    return GetSystemMetrics(metric);
}

POINT MonitorOrigin(HMONITOR monitor)
{
    MONITORINFO info;
    info.cbSize = sizeof(info);
    POINT origin;
    origin.x = 0;
    origin.y = 0;
    if (GetMonitorInfo(monitor, &info)) {
        origin.x = info.rcMonitor.left;
        origin.y = info.rcMonitor.top;
    }
    return origin;
}

// The whole monitor, and the part the taskbar leaves.
RECT MonitorArea(HMONITOR monitor, bool workArea)
{
    MONITORINFO info;
    info.cbSize = sizeof(info);
    if (GetMonitorInfo(monitor, &info))
        return workArea ? info.rcWork : info.rcMonitor;
    RECT area;
    if (workArea) {
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0);
    } else {
        SetRect(&area, 0, 0, GetSystemMetrics(SM_CXSCREEN),
                GetSystemMetrics(SM_CYSCREEN));
    }
    return area;
}

// The copies of the game Debug.Multi.Count puts in the corners.
//
//     +-----+-----+
//     |  1  |  2  |
//     +-----+-----+
//     |  3  |  4  |
//     +-----+-----+
enum ETestCopy {
    NO_TEST_COPY,
    TEST_COPY_TOP_LEFT,
    TEST_COPY_TOP_RIGHT,
    TEST_COPY_BOTTOM_LEFT,
    TEST_COPY_BOTTOM_RIGHT
};

// Which copy of the game this is while Debug.Multi.Count asks for them;
// NO_TEST_COPY for a further one. Each copy holds a mutex with its number,
// by the names HD's launcher uses.
i32 TestCopyNumber()
{
    const i32 corners = TEST_COPY_BOTTOM_RIGHT;
    char name[32];
    i32 running;
    for (running = corners; running > NO_TEST_COPY; --running) {
        sprintf(name, "HoMM3_HD+ instance %d", running);
        const HANDLE other = OpenMutexA(SYNCHRONIZE, FALSE, name);
        if (other) {
            CloseHandle(other);
            break;
        }
    }
    if (running == corners)
        return NO_TEST_COPY;
    sprintf(name, "HoMM3_HD+ instance %d", running + 1);
    // Held until the game ends.
    CreateMutexA(NULL, FALSE, name);
    return running + 1;
}

// For testing several copies on one screen: each runs in a window in its
// corner of the monitor's work area, and with Sys.AutoLobbyIn starts
// without the films.
void PlaceTestCopy()
{
    if (gHDOptions.autoLobbyIn) {
        giShowIntro = false;
        gbFirstTimeThrough = false;
    }
    const i32 copy = TestCopyNumber();
    if (copy == NO_TEST_COPY)
        return;
    gConfig.wc.bFullScreen = false;
    gHDOptions.maximizedMode = false;
    DWORD style;
    DWORD exStyle;
    RECT window;
    GameWindowShape(false, style, exStyle, window);
    const RECT work = MonitorArea(g_windowMonitor, true);
    const bool right = copy == TEST_COPY_TOP_RIGHT || copy == TEST_COPY_BOTTOM_RIGHT;
    const bool bottom = copy >= TEST_COPY_BOTTOM_LEFT;
    gConfig.wc.winX = right ? work.right - (window.right - window.left) : work.left;
    gConfig.wc.winY = bottom ? work.bottom - (window.bottom - window.top) : work.top;
}
}

void HDPlaceWindow()
{
    if (!gHDOptions.active)
        return;
    g_windowMonitor = OpeningMonitor();
    const POINT origin = MonitorOrigin(g_windowMonitor);
    gConfig.wc.winX = origin.x + gHDOptions.windowX;
    gConfig.wc.winY = origin.y + gHDOptions.windowY;
    if (gHDOptions.debugInstanceCount > 0)
        PlaceTestCopy();
}

void HDWindowMoved(HWND window, const RECT& frame)
{
    if (!gHDOptions.active)
        return;
    const POINT origin = MonitorOrigin(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
    gHDOptions.SetWindowPlace(frame.left - origin.x, frame.top - origin.y, NULL);
}

// The full-screen game too: its window can reach another monitor.
void HDWindowPositionChanged(HWND window, const WINDOWPOS& position)
{
    if (!gHDOptions.active || (position.flags & SWP_NOMOVE))
        return;
    const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    if (monitor == g_windowMonitor)
        return;
    g_windowMonitor = monitor;
    MONITORINFOEX info;
    info.cbSize = sizeof(info);
    if (!GetMonitorInfo(monitor, &info))
        return;
    gConfig.wc.winX = position.x;
    gConfig.wc.winY = position.y;
    gHDOptions.SetWindowPlace(position.x - info.rcMonitor.left,
                              position.y - info.rcMonitor.top, info.szDevice);
}

namespace {
// Ctrl+Enter's choice with CLIP_CURSOR_TOGGLED, and the keys and window
// states the confinement depends on.
bool g_confinementToggled = false;
bool g_ctrlHeld = false;
bool g_enterHeld = false;
bool g_sizingOrMoving = false;
}

// Windows 8.1 and 10 have the per-monitor calls; on older systems the
// window stays unaware, as before.
void SetDpiAwareness(bool scalesItself)
{
    if (!gHDOptions.active || !scalesItself)
        return;
    typedef HRESULT(WINAPI * TSetProcessDpiAwareness)(int);
    typedef HANDLE(WINAPI * TSetThreadDpiAwarenessContext)(HANDLE);
    const i32 PROCESS_PER_MONITOR_DPI_AWARE = 2;
    // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    const HANDLE PER_MONITOR_AWARE_V2 = reinterpret_cast<HANDLE>(-4);
    HMODULE shcore = LoadLibraryA("shcore.dll");
    if (shcore) {
        TSetProcessDpiAwareness setProcess = reinterpret_cast<TSetProcessDpiAwareness>(
            GetProcAddress(shcore, "SetProcessDpiAwareness"));
        if (setProcess)
            setProcess(PROCESS_PER_MONITOR_DPI_AWARE);
    }
    TSetThreadDpiAwarenessContext setThread
        = reinterpret_cast<TSetThreadDpiAwarenessContext>(GetProcAddress(
            GetModuleHandleA("user32.dll"), "SetThreadDpiAwarenessContext"));
    if (setThread)
        setThread(PER_MONITOR_AWARE_V2);
}

SIZE OpeningMonitorRoom(bool maximized)
{
    const HMONITOR monitor = OpeningMonitor();
    const RECT area = MonitorArea(monitor, maximized);
    SIZE room;
    room.cx = area.right - area.left;
    room.cy = area.bottom - area.top;
    if (maximized) {
        room.cx -= 2 * MonitorMetric(monitor, SM_CXSIZEFRAME);
        room.cy -= 2 * MonitorMetric(monitor, SM_CYSIZEFRAME)
            + MonitorMetric(monitor, SM_CYMENU)
            + MonitorMetric(monitor, SM_CYCAPTION);
    }
    return room;
}

i32 PointerDpi()
{
    if (!gHDOptions.active || gpPresenter->Resizable())
        return USER_DEFAULT_SCREEN_DPI;
    i32 dpi = USER_DEFAULT_SCREEN_DPI;
    HDC screen = GetDC(NULL);
    if (screen) {
        dpi = GetDeviceCaps(screen, LOGPIXELSX);
        ReleaseDC(NULL, screen);
    }
    return dpi;
}

void GameWindowShape(bool fullScreen, DWORD& style, DWORD& exStyle,
                     RECT& window)
{
    const bool resizable = gpPresenter->Resizable();
    HMONITOR monitor = g_windowMonitor;
    if (hwndApp)
        monitor = MonitorFromWindow(hwndApp, MONITOR_DEFAULTTONEAREST);
    if (!monitor) {
        POINT primary = {0, 0};
        monitor = MonitorFromPoint(primary, MONITOR_DEFAULTTOPRIMARY);
    }
    exStyle = 0;
    if (fullScreen) {
        style = WS_POPUP | WS_VISIBLE;
        if (resizable) {
            window = MonitorArea(monitor, false);
            window.bottom += gpPresenter->FullScreenExtraRows();
        } else {
            exStyle = WS_EX_TOPMOST;
            SetRect(&window, 0, 0, gScreen.width, gScreen.height);
        }
        return;
    }
    style = resizable ? WS_OVERLAPPEDWINDOW | WS_VISIBLE : WINDOWED_WINDOW_STYLE;
    SetRect(&window, 0, 0, gScreen.width, gScreen.height);
    AdjustWindowRectEx(&window, style, TRUE, exStyle);
    i32 width = window.right - window.left;
    i32 height = window.bottom - window.top;
    if (resizable) {
        const RECT work = MonitorArea(monitor, true);
        if (width > work.right - work.left)
            width = work.right - work.left;
        if (height > work.bottom - work.top)
            height = work.bottom - work.top;
    }
    SetRect(&window, gConfig.wc.winX, gConfig.wc.winY,
            gConfig.wc.winX + width, gConfig.wc.winY + height);
}

RECT WindowMonitorArea()
{
    return MonitorArea(MonitorFromWindow(hwndApp, MONITOR_DEFAULTTONEAREST), false);
}

void SwitchGameWindow(bool fullScreen)
{
    DWORD style;
    DWORD exStyle;
    RECT window;
    GameWindowShape(fullScreen, style, exStyle, window);
    if (fullScreen)
        ShowWindow(hwndApp, SW_SHOWNORMAL);
    SetWindowLongA(hwndApp, GWL_STYLE, style);
    SetWindowLongA(hwndApp, GWL_EXSTYLE, exStyle);
    KBChangeMenu(NULL);
    SetWindowPos(hwndApp, exStyle & WS_EX_TOPMOST ? HWND_TOPMOST : HWND_NOTOPMOST,
                 window.left, window.top, window.right - window.left,
                 window.bottom - window.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
}

bool WindowsVistaOrLater()
{
    const i32 vista = 6;
    return LOBYTE(LOWORD(GetVersion())) >= vista;
}

bool UnderWine()
{
    const HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    return ntdll && GetProcAddress(ntdll, "wine_get_version");
}

bool UnderWineOnMac()
{
    typedef void(__cdecl * TWineGetHostVersion)(const char** system, const char** release);
    if (!UnderWine())
        return false;
    const TWineGetHostVersion getHostVersion = reinterpret_cast<TWineGetHostVersion>(
        GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_host_version"));
    const char* system = NULL;
    const char* release = NULL;
    if (getHostVersion)
        getHostVersion(&system, &release);
    return system && strstr(system, "Darwin");
}

// The pointer stays on the picture in full screen while the game is in
// front, unless the map does not scroll at the screen edge. In a window
// it is free, unless Ctrl+Enter confined it. Holding Ctrl confines it
// (CLIP_CURSOR_WHILE_CTRL) or turns Ctrl+Enter's choice round
// (CLIP_CURSOR_TOGGLED).
void UpdatePointerConfinement()
{
    if (!gHDOptions.active || !hwndApp)
        return;
    bool confine;
    if (GetForegroundWindow() != hwndApp || IsIconic(hwndApp)
        || g_sizingOrMoving) {
        confine = false;
    } else {
        if (gConfig.wc.bFullScreen)
            confine = gHDOptions.dragMap != DRAG_MAP_NO_EDGE_SCROLL;
        else
            confine = gHDOptions.clipCursor == CLIP_CURSOR_TOGGLED
                      && g_confinementToggled;
        if (g_ctrlHeld) {
            if (gHDOptions.clipCursor == CLIP_CURSOR_WHILE_CTRL)
                confine = true;
            else if (gHDOptions.clipCursor == CLIP_CURSOR_TOGGLED)
                confine = !g_confinementToggled;
        }
    }
    if (!confine) {
        ClipCursor(NULL);
        return;
    }
    RECT picture = gpPresenter->PictureRect();
    POINT origin = {0, 0};
    ClientToScreen(hwndApp, &origin);
    OffsetRect(&picture, origin.x, origin.y);
    ClipCursor(&picture);
}

bool HandleWindowRules(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (!gHDOptions.active || hwnd != hwndApp)
        return false;
    // In the lParam of the key messages: the key was down before.
    const LPARAM keyWasDown = 1 << 30;
    const bool repeated = (lParam & keyWasDown) != 0;
    switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (wParam == VK_ESCAPE && KeyHeld(VK_SHIFT) && gConfig.wc.bFullScreen
            && !gHDOptions.fullscreenMinimize) {
            // Shift+Esc leaves a full-screen game for the desktop.
            button::PlayClickSound();
            ShowWindow(hwnd, SW_MINIMIZE);
            return true;
        }
        if (wParam == VK_RETURN && KeyHeld(VK_CONTROL)
            && gHDOptions.clipCursor == CLIP_CURSOR_TOGGLED) {
            if (!g_enterHeld) {
                g_enterHeld = true;
                g_confinementToggled = !g_confinementToggled;
                UpdatePointerConfinement();
            }
            return true;
        }
        if (wParam == VK_CONTROL && !repeated) {
            g_ctrlHeld = true;
            UpdatePointerConfinement();
        }
        break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wParam == VK_RETURN && g_enterHeld) {
            g_enterHeld = false;
            return true;
        }
        if (wParam == VK_CONTROL) {
            g_ctrlHeld = false;
            UpdatePointerConfinement();
        } else if (wParam == VK_F4) {
            UpdatePointerConfinement();
        }
        break;
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE)
            g_ctrlHeld = false;
        UpdatePointerConfinement();
        break;
    case WM_ENTERSIZEMOVE:
        g_sizingOrMoving = true;
        UpdatePointerConfinement();
        break;
    case WM_EXITSIZEMOVE:
        g_sizingOrMoving = false;
        UpdatePointerConfinement();
        break;
    }
    return false;
}
