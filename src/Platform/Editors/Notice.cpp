#include "Platform/Notice.h"

#include <shellapi.h>

#include "Handles.h"

namespace platform {

HOMM3_SAME_NUMBER(noticePlain, MB_OK);
HOMM3_SAME_NUMBER(noticeError, MB_ICONHAND);
HOMM3_SAME_NUMBER(noticeTopmost, MB_TOPMOST);

void PLATFORM_CALL showNotice(WindowHandle owner, const char* text, const char* caption,
                              u32 style)
{
    MessageBoxA(native(owner), text, caption, style);
}

WindowHandle PLATFORM_CALL activeWindow()
{
    return windowHandle(GetForegroundWindow());
}

void PLATFORM_CALL openHelp(WindowHandle window, const char* file, bool fullScreen)
{
    if (fullScreen)
        SetForegroundWindow(GetDesktopWindow());
    WinHelpA(native(window), file, HELP_FINDER, 0);
}

void PLATFORM_CALL openProgram(WindowHandle window, const char* file)
{
    ShellExecuteA(native(window), "open", file, NULL, NULL, SW_SHOWNORMAL);
}

void PLATFORM_CALL beep()
{
    MessageBeep(0);
}

void PLATFORM_CALL debugOutput(const char* text)
{
    OutputDebugStringA(text);
}

}
