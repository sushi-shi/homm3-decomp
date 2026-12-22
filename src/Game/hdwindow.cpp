#include "platform.h"
#include <string.h>

// Windows 95 and NT 4 have no monitor functions; the stubs find them at
// run time and fall back to the one screen.
#define COMPILE_MULTIMON_STUBS
#include <multimon.h>

#include "hdwindow.h"

#include "hdoptions.h"
#include "prefs.h"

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
}

void HDPlaceWindow()
{
    if (!gHDOptions.active)
        return;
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
    g_windowMonitor = search.found;
    const POINT origin = MonitorOrigin(g_windowMonitor);
    gConfig.wc.winX = origin.x + gHDOptions.windowX;
    gConfig.wc.winY = origin.y + gHDOptions.windowY;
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
