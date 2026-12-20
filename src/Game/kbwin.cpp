#include "prefs.h"
#include "va.h"

#include <crtdbg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"

#include "kbwin.h"

#include "exec.h"
#include "era_profile.h"
#include "era_input.h"
#include "forcefeedback.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "misc.h"
#include "mousemgr.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "u2dvers.h"
#include "wingraph.h"
#include "winmgr.h"

static int AppInit(HINSTANCE hInst, HINSTANCE hPrev, int sw, LPSTR szCmdLine);
static LRESULT CALLBACK AppWndProc(HWND hwnd, UINT msg,
    WPARAM wParam, LPARAM lParam);
static void SetMenus(HMENU menu, int enabled);
static BOOL CALLBACK appAbout(HWND dialog, UINT message, WPARAM messageParam,
    LPARAM messageData);

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR szCmdLine, int sw)
{
    // Debug only.
    // Report memory leaks when the game exits.
    int tmpFlag = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
    tmpFlag |= _CRTDBG_LEAK_CHECK_DF;
    _CrtSetDbgFlag(tmpFlag);
    DWORD lastError;
    // Never read.
    // The game ignores the timer request's return value.
    MMRESULT timerResult;

    hInstApp = hInst;
    gEventHandle = CreateEventA(NULL, 0, 0,
        "Heroes III");
    lastError = GetLastError();
    if (gEventHandle == NULL || lastError == ERROR_ALREADY_EXISTS) {
        // The title argument goes unused. The message has no format specifier
        // in either language.
        sprintf(gText,
            "Heroes of Might and Magic III is already running.",
            "Heroes of Might and Magic III");
        MessageBoxA(NULL, gText,
            "Startup error",
            MB_ICONHAND);
        return 0;
    }
    if (!Era::setupProfile()) {
        MessageBoxA(NULL,
            "Cannot open the selected ERA profile. Close any game using this "
            "profile and check the directory permissions and path length "
            "(187 bytes maximum).",
            "ERA startup error", MB_ICONHAND);
        return 1;
    }
    if (!Era::preflightProfile()) {
        MessageBoxA(NULL,
            "The selected scripts could not start. Check era.log in the "
            "profile directory and verify the game, DLL and script pack versions.",
            "ERA startup error", MB_ICONHAND);
        return 2;
    }
    memset(gcCommandLine, 0, sizeof(gcCommandLine));
    strncpy(gcCommandLine, szCmdLine, sizeof(gcCommandLine) - 1);
    timerResult = timeBeginPeriod(1);
    if (!EarlySetup())
        return 0;
    if (!AppInit(hInst, hPrev, sw, szCmdLine))
        return 0;
    force_feedback::initialize(hInstApp, hwndApp);
    oldmain();
    return 0;
}

static int AppInit(HINSTANCE hInst, HINSTANCE hPrev, int sw, LPSTR szCmdLine)
{
    WNDCLASSA cls;
    if (!hPrev) {
        cls.hCursor = NULL;
        cls.hIcon = LoadIconA(hInst, MAKEINTRESOURCEA(0x73));
        cls.lpszMenuName = NULL;
        cls.lpszClassName = g_windowClassName;
        cls.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        cls.hInstance = hInst;
        cls.style = CS_BYTEALIGNCLIENT | CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
        cls.lpfnWndProc = AppWndProc;
        cls.cbWndExtra = 0;
        cls.cbClsExtra = 0;
        if (!RegisterClassA(&cls))
            return 0;
    }
    // Debug only. Append the version and build time to the title.
#ifdef _DEBUG
    strcat(g_windowTitle, "  ");
    {
        char path[352];
        GetModuleFileNameA(NULL, path, sizeof(path) - 1);
        TFileVersionInfo versionInfo(path);
        std::string version;
        if (versionInfo.GetProductVersion(&version))
            strcat(g_windowTitle, version.c_str());
        strcat(g_windowTitle, " " __DATE__ " " __TIME__);
    }
#endif
    DWORD windowStyle;
    DWORD windowExStyle;
    RECT rectWind;
    if (gConfig.wc.bFullScreen) {
        windowStyle = WS_POPUP | WS_VISIBLE;
        windowExStyle = WS_EX_TOPMOST;
    } else {
        windowExStyle = 0;
        windowStyle = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    }
    rectWind.left = 0;
    rectWind.top = 0;
    rectWind.right = SCREEN_WIDTH;
    rectWind.bottom = SCREEN_HEIGHT;
    AdjustWindowRect(&rectWind, windowStyle, gConfig.wc.bFullScreen == 0);
    hwndApp = CreateWindowExA(windowExStyle, g_windowClassName, g_windowTitle, windowStyle,
        gConfig.wc.winX, gConfig.wc.winY,
        rectWind.right - rectWind.left, rectWind.bottom - rectWind.top,
        NULL, gConfig.wc.bFullScreen ? NULL : gDefaultMenu, hInst, NULL);
    if (!hwndApp)
        return 0;
    InitGraphics();
    SetCursor(LoadCursorA(NULL, IDC_ARROW));
    return 1;
}

static LRESULT CALLBACK AppWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // Never read.
    // WM_ACTIVATE supplies an activation code as well as
    // the minimized flag.
    int active;
    bool minimized;

    switch (msg) {
        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        case WM_CREATE:
            srand(GameTime::Get());
            GdiSetBatchLimit(1);
            return 0;
        case WM_SYSKEYDOWN:
            if ((lParam & (1L << 29)) && Era::altShortcut(wParam) &&
                KeyboardMessageHandler(hwnd, WM_KEYDOWN, wParam, lParam) == 0)
                return 0;
            break;
        case WM_KEYDOWN:
        case WM_KEYUP:
            if (KeyboardMessageHandler(hwnd, msg, wParam, lParam) == 0)
                return 0;
            break;
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_RBUTTONDBLCLK:
            if (MouseMessageHandler(hwnd, msg, wParam, lParam) == 0)
                return 0;
            break;
        case WM_ACTIVATEAPP:
            if (hwnd == hwndApp) {
                gbForegroundApp = wParam != 0;
                if (gbForegroundApp) {
                    if (bWasInactive) {
                        g_musicWasPlaying = false;
                        gpSoundManager->ResumeStream();
                        gpSoundManager->ResumeSamples();
                        if (!gbRemoteOn)
                            VideoResume();
                        gpMouseManager->ShowSystemCursor(false);
                        bWasInactive = false;
                    }
                } else {
                    if (gpSoundManager->MusicPlaying() || gpSoundManager->MP3Playing)
                        g_musicWasPlaying = true;
                    gpSoundManager->PauseSamples();
                    if (!gbRemoteOn)
                        VideoPause();
                    if (!bWasInactive)
                        gpMouseManager->ShowSystemCursor(true);
                    bWasInactive = true;
                }
                return 0;
            }
            break;
        case WM_ACTIVATE:
            if (hwnd == hwndApp) {
                active = LOWORD(wParam);
                minimized = (BOOL)HIWORD(wParam);
                if (gpMouseManager && (IsIconic(hwndApp) != 0) != minimized)
                    gpMouseManager->Reset();
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_MOVE:
            if (!hwndApp)
                return 0;
            lTemp = GetWindowLongA(hwndApp, GWL_STYLE);
            if (!(lTemp & WS_MAXIMIZE) && !(lTemp & WS_MINIMIZE) && !gbClosingApp) {
                force_feedback::on_window_moved();
                if (!gConfig.wc.bFullScreen) {
                    GetWindowRect(hwnd, &rcTemp);
                    gConfig.wc.winX = rcTemp.left;
                    gConfig.wc.winY = rcTemp.top;
                    WritePrefs();
                }
            }
            return 0;
        case WM_COMMAND:
            return AppCommand(hwnd, msg, wParam, lParam);
        case WM_PAINT:
            AppPaint(hwnd, NULL);
            return 0;
        case WM_CLOSE:
            if (hwnd == hwndApp && GameUnsaved()) {
                VideoPause();
                NormalDialog((*GameText)[GENERAL_TEXT_QUIT_PROMPT], NORMAL_DIALOG_YESNO);
                VideoResume();
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    DestroyWindow(hwnd);
                return 0;
            }
            // fall through
        case WM_DESTROY:
            gbClosingApp = 1;
            PostQuitMessage(0);
            // fall through
        case WM_QUIT:
            if (!bInShutDown)
                ShutDown(NULL);
            return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

void AppExit()
{
    CleanUpWinGraphics();
    CleanUpMenus();
}

// A minimized local game waits for messages. A network game must
// continue even when minimized.
void Process1WindowsMessage()
{
    MSG winMsg;
    insideProcessMessage = true;
    for (;;) {
        if (PeekMessageA(&winMsg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&winMsg);
            DispatchMessageA(&winMsg);
        } else if (IsIconic(hwndApp) && !gbRemoteOn) {
            do {
                if (GetMessageA(&winMsg, NULL, 0, 0)) {
                    TranslateMessage(&winMsg);
                    DispatchMessageA(&winMsg);
                }
            } while (IsIconic(hwndApp) && !gbRemoteOn);
        } else {
            break;
        }
    }
    VideoNextFrame();
    insideProcessMessage = false;
}

// The Chinese build still sends the Help command on F1 but has no
// WinHelp case. The command reaches HandleAppSpecificMenuCommands.
LRESULT AppCommand(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    int command;

    command = LOWORD(wParam);
    switch (command) {
        case KBWIN_MENU_ABOUT:
            gpMouseManager->ShowSystemCursor(true);
            DialogBoxParamA(hInstApp, MAKEINTRESOURCEA(0x67), hwnd,
                (DLGPROC)appAbout, 0);
            gpMouseManager->ShowSystemCursor(false);
            break;
        case KBWIN_MENU_HELP:
            if (gConfig.wc.bFullScreen)
                SetForegroundWindow(GetDesktopWindow());
            WinHelpA(hwndApp,
                ".\\HEROES3.HLP",
                HELP_FINDER, 0);
            break;
        case KBWIN_MENU_FULLSCREEN:
            if (!SetFullScreenStatus(1 - gConfig.wc.bFullScreen))
                NormalDialog(
                    "This game runs in 65536 color mode. You must switch the desktop to this mode before playing the game.",
                    NORMAL_DIALOG_DEFAULT);
            break;
        default:
            return HandleAppSpecificMenuCommands(command);
    }
    return 0;
}

static BOOL CALLBACK appAbout(HWND dialog, UINT message, WPARAM messageParam, LPARAM messageData)
{
    int command;
    // Never read.
    // WM_COMMAND supplies the sender and notification code.
    // Only the command ID is used.
    HWND control;
    WORD notification;

    switch (message) {
        case WM_INITDIALOG:
            return 1;
        case WM_COMMAND:
            command = LOWORD(messageParam);
            control = (HWND)messageData;
            notification = HIWORD(messageParam);
            if (command == IDOK)
                EndDialog(dialog, 1);
            return 1;
    }
    PollSound();
    return 0;
}

// Never called.
// This menu hook has an empty body.
void UpdateDfltMenu(HMENU menu)
{
}

void KBChangeMenu(HMENU newMenu)
{
    if (!newMenu)
        newMenu = hmnuCurrent;
    else
        hmnuCurrent = newMenu;
    hmnuApp = newMenu;
    if (!gConfig.wc.bFullScreen) {
        if (newMenu) {
            SetMenu(hwndApp, newMenu);
            DrawMenuBar(hwndApp);
        }
    } else {
        SetMenu(hwndApp, NULL);
        DrawMenuBar(hwndApp);
    }
}

void SetNoDialogMenus(int bEnabled)
{
    if (gbNoDialogMenusOn && !bEnabled)
        return;
    if (!gbNoDialogMenusOn && bEnabled)
        return;
    if (!hmnuApp)
        return;
    gbNoDialogMenusOn = 1 - bEnabled;
    SetMenus(hmnuApp, bEnabled);
}

static void SetMenus(HMENU menu, int enabled)
{
    int index;
    unsigned int statusIndex;
    unsigned int commandId;
    int count;
    int changeItem;
    unsigned int matchedIndex;

    count = GetMenuItemCount(menu);
    for (index = 0; index < count; index++) {
        commandId = GetMenuItemID(menu, index);
        if (commandId == static_cast<unsigned int>(-1)) {
            SetMenus(GetSubMenu(menu, index), enabled);
            changeItem = 0;
        } else {
            changeItem = 0;
            if (enabled) {
                changeItem = 1;
            } else {
                matchedIndex = 0;
                for (statusIndex = 0; statusIndex < KBWIN_MENU_ENTRY_COUNT;
                     statusIndex++) {
                    if (g_menuEnableStatus[statusIndex].m_command == commandId) {
                        matchedIndex = statusIndex;
                    }
                }
                if (gbInSetupDialog)
                    changeItem = 1 - g_menuEnableStatus[matchedIndex].m_setupEnabled;
                else
                    changeItem = 1 - g_menuEnableStatus[matchedIndex].m_normalEnabled;
            }
        }
        if (changeItem != 0) {
            EnableMenuItem(menu, commandId, enabled == 0 ? MF_GRAYED : MF_ENABLED);
        }
    }
}

unsigned long GameTime::Get()
{
    return timeGetTime();
}

void GameTime::DelayTil(unsigned long time)
{
    while (!GameTime::IsPast(time)) {
        Process1WindowsMessage();
        PollSound();
    }
}

void GameTime::Delay(int interval)
{
    GameTime::DelayTil(GameTime::Get() + interval);
}

void InitVideo()
{
}

HWND hwndApp = NULL;

HINSTANCE hInstApp;

// Never read. The message
// pump sets this flag on entry and clears it on exit.
bool insideProcessMessage;

HMENU hmnuCurrent;

HMENU hmnuApp = NULL;

// Shared by the window and sound handlers. ShutDown has a separate
// guard against reentry.
bool bInShutDown = false;

bool bWasInactive = false;

// The class and the single-instance event share a name.
char g_windowClassName[] = "Heroes III";

// The title has room for the version and build time in a debug build.
char g_windowTitle[MAX_PATH] = "Heroes of Might and Magic III";

HANDLE gEventHandle = NULL;

// Unused. The color
// cycling timer stays at zero.
long lLastCycleColorsTickCount = 0;

char gcCommandLine[61];

LONG lTemp;

RECT rcTemp;

// Unused. Neither
// temporary coordinate is used.
int iTempX;

int iTempY;

// Never read. Deactivation
// records whether music was playing. Reactivation resumes the
// stream without testing this flag.
bool g_musicWasPlaying = false;

int gbNoDialogMenusOn = 0;

// Unknown commands use the first row.
SMenuEnableStatus g_menuEnableStatus[KBWIN_MENU_ENTRY_COUNT] = {
    { 0, 0, 0 },
    { KBWIN_MENU_FULLSCREEN, 1, 1 },
    { KBWIN_MENU_HELP, 1, 1 },
    { KBWIN_MENU_ABOUT, 1, 1 },
    { APP_MENU_EXIT, 1, 1 },
};
