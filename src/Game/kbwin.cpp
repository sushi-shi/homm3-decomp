#include "prefs.h"

#include <crtdbg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"

#include "kbwin.h"

#include "exec.h"
#include "forcefeedback.h"
#include "game.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "hdwindow.h"
#include "inputmgr.h"
#include "kb.h"
#include "misc.h"
#include "mousemgr.h"
#include "presenter.h"
#include "screengeometry.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "testdriver.h"
#include "u2dvers.h"
#include "wingraph.h"
#include "winmgr.h"

static i32 AppInit(HINSTANCE hInst, HINSTANCE hPrev, i32 sw, LPSTR szCmdLine);
static LRESULT CALLBACK AppWndProc(HWND hwnd, UINT msg,
    WPARAM wParam, LPARAM lParam);
static void SetMenus(HMENU menu, i32 enabled);
static BOOL CALLBACK AppAbout(HWND dialog, UINT message, WPARAM messageParam,
    LPARAM messageData);

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR szCmdLine, int sw)
{
#ifdef _DEBUG
    // Debug only.
    // Report memory leaks when the game exits.
    i32 tmpFlag = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
    tmpFlag |= _CRTDBG_LEAK_CHECK_DF;
    _CrtSetDbgFlag(tmpFlag);
#endif

    hInstApp = hInst;
    // The HD settings come first: they decide the rest of the start-up,
    // down to whether a second copy of the game may run.
    gHDOptions.Load();
    CreatePresenter();
    // A window that scales its own picture is aware of each monitor's
    // DPI, before any window exists and before the screen is measured.
    SetDpiAwareness(gpPresenter->Resizable());
    InitScreenGeometry();
    HDStartUp();
    gEventHandle = CreateEventA(NULL, 0, 0,
        "Heroes III");
    const DWORD lastError = GetLastError();
    // The HD edition lets several copies run at once.
    const bool anotherCopyRuns = lastError == ERROR_ALREADY_EXISTS
        && !(gHDOptions.active && kHDMultipleInstances);
    if (gEventHandle == NULL || anotherCopyRuns) {
        strcpy(gText, "Heroes of Might and Magic III is already running.");
        MessageBoxA(NULL, gText,
            "Startup error",
            MB_ICONHAND);
        return 0;
    }
    memset(gcCommandLine, 0, sizeof(gcCommandLine));
    strncpy(gcCommandLine, szCmdLine, sizeof(gcCommandLine) - 1);
    timeBeginPeriod(1);
    if (!EarlySetup())
        return 0;
    if (gScreen.highResolutionLayout && gpPresenter->ChangesDisplayMode())
        CheckFullScreenMode();
    HDPlaceWindow();
    if (!AppInit(hInst, hPrev, sw, szCmdLine))
        return 0;
    force_feedback::initialize(hInstApp, hwndApp);
    oldmain();
    return 0;
}

static i32 AppInit(HINSTANCE hInst, HINSTANCE hPrev, i32 sw, LPSTR szCmdLine)
{
    WNDCLASSA cls;
    if (!hPrev) {
        cls.hCursor = NULL;
        cls.hIcon = LoadIconA(hInst, MAKEINTRESOURCEA(0x73));
        cls.lpszMenuName = NULL;
        cls.lpszClassName = szAppName;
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
    strcat(szTitle, "  ");
    {
        char path[352];
        GetModuleFileNameA(NULL, path, sizeof(path) - 1);
        TFileVersionInfo versionInfo(path);
        std::string version;
        if (versionInfo.GetProductVersion(&version))
            strcat(szTitle, version.c_str());
        strcat(szTitle, " " __DATE__ " " __TIME__);
    }
#endif
    DWORD windowStyle;
    DWORD windowExStyle;
    RECT rectWind;
    if (gpPresenter->Resizable()) {
        GameWindowShape(gConfig.wc.bFullScreen != 0, windowStyle,
                        windowExStyle, rectWind);
        if (!gConfig.wc.bFullScreen && gHDOptions.maximizedMode)
            windowStyle |= WS_MAXIMIZE;
    } else {
        if (gConfig.wc.bFullScreen) {
            windowStyle = WS_POPUP | WS_VISIBLE;
            windowExStyle = WS_EX_TOPMOST;
        } else {
            windowExStyle = 0;
            windowStyle = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        }
        rectWind.left = 0;
        rectWind.top = 0;
        rectWind.right = gScreen.width;
        rectWind.bottom = gScreen.height;
        AdjustWindowRect(&rectWind, windowStyle, gConfig.wc.bFullScreen == 0);
        OffsetRect(&rectWind, gConfig.wc.winX - rectWind.left,
                   gConfig.wc.winY - rectWind.top);
    }
    hwndApp = CreateWindowExA(windowExStyle, szAppName, szTitle, windowStyle,
        rectWind.left, rectWind.top,
        rectWind.right - rectWind.left, rectWind.bottom - rectWind.top,
        NULL, gConfig.wc.bFullScreen ? NULL : gDefaultMenu, hInst, NULL);
    if (!hwndApp)
        return 0;
    if (gpPresenter->Resizable() && !gConfig.wc.bFullScreen
        && gHDOptions.maximizedMode)
        ShowWindow(hwndApp, SW_MAXIMIZE);
    InitGraphics();
    SetCursor(LoadCursorA(NULL, IDC_ARROW));
    return 1;
}

static LRESULT CALLBACK AppWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    LRESULT answer = 0;
    if (hwnd == hwndApp && gpPresenter
        && gpPresenter->WindowMessage(msg, wParam, lParam, answer))
        return answer;
    // A system cursor is set again before Windows sets the frame's
    // sizing cursors.
    if (msg == WM_SETCURSOR && hwnd == hwndApp && gpMouseManager)
        gpMouseManager->RestoreSystemCursor();
    if (HandleWindowRules(hwnd, msg, wParam, lParam))
        return 0;
    switch (msg) {
        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        case WM_CREATE:
            srand(GameTime::Get());
            GdiSetBatchLimit(1);
            return 0;
        case WM_KEYDOWN:
        case WM_KEYUP:
            if (HDKeyboardMessageHandler(msg, wParam, lParam) == 0)
                return 0;
            if (KeyboardMessageHandler(hwnd, msg, wParam, lParam) == 0)
                return 0;
            break;
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
            if (HDKeyboardMessageHandler(msg, wParam, lParam) == 0)
                return 0;
            break;
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_RBUTTONDBLCLK: {
            // In a choice box of the HD edition a double click confirms.
            if (msg == WM_LBUTTONDBLCLK && DoubleClickConfirmsDialog()) {
                HDPushKeyPress(KEYCODE_ENTER);
                return 0;
            }
            // The game reads the screen pixel under the pointer.
            POINT client;
            client.x = static_cast<i16>(LOWORD(lParam));
            client.y = static_cast<i16>(HIWORD(lParam));
            const POINT pixel = gpPresenter->ClientToGame(client);
            const LPARAM position = MAKELPARAM(pixel.x, pixel.y);
            if (MouseMessageHandler(hwnd, msg, wParam, position) == 0)
                return 0;
            break;
        }
        case WM_MBUTTONDOWN:
        case WM_MBUTTONDBLCLK:
        case WM_MBUTTONUP:
        case WM_MOUSEWHEEL: {
            // The wheel reports the pointer on the desktop.
            POINT client;
            client.x = static_cast<i16>(LOWORD(lParam));
            client.y = static_cast<i16>(HIWORD(lParam));
            if (msg == WM_MOUSEWHEEL)
                ScreenToClient(hwnd, &client);
            const POINT pixel = gpPresenter->ClientToGame(client);
            if (HDMouseMessageHandler(msg, wParam, pixel.x, pixel.y) == 0)
                return 0;
            break;
        }
        case WM_ACTIVATEAPP:
            if (hwnd == hwndApp) {
                gbForegroundApp = wParam != 0;
                if (gbForegroundApp) {
                    if (bWasInactive) {
                        g_musicWasPlaying = false;
                        // Retail bug: this plays the last track even if the
                        // game had stopped the music before the player
                        // switched away. g_musicWasPlaying is not used.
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
                HDGameWindowActivated(LOWORD(wParam) != WA_INACTIVE);
                const bool minimized = HIWORD(wParam) != 0;
                if (gpMouseManager && (IsIconic(hwndApp) != 0) != minimized)
                    gpMouseManager->Reset();
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_WINDOWPOSCHANGED:
            HDWindowPositionChanged(hwnd, *reinterpret_cast<const WINDOWPOS*>(lParam));
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        case WM_SIZE:
            if (hwnd == hwndApp && gpPresenter)
                gpPresenter->Resize();
            break;
        case WM_MOVE:
            if (!hwndApp)
                return 0;
            lTemp = GetWindowLongA(hwndApp, GWL_STYLE);
            if (!(lTemp & WS_MAXIMIZE) && !(lTemp & WS_MINIMIZE) && !gbClosingApp) {
                force_feedback::on_window_moved();
                if (!gConfig.wc.bFullScreen) {
                    GetWindowRect(hwnd, &rcTemp);
                    HDWindowMoved(hwnd, rcTemp);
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

i32 TNoIdleWait::s_count = 0;

// When the last key or mouse message came.
static u32 g_lastInputTime = 0;

static void DispatchQueuedMessage(const MSG& queued)
{
    TranslateMessage(&queued);
    DispatchMessageA(&queued);
    if (gHDOptions.cpuIdleMode == CPU_IDLE_NEVER)
        return;
    // WM_UNICHAR and WM_MOUSEHWHEEL, which the SDK of the original build
    // does not name.
    const u32 lastKeyMessage = 0x0109;
    const u32 lastMouseMessage = 0x020e;
    if ((queued.message >= WM_KEYFIRST && queued.message <= lastKeyMessage)
        || (queued.message >= WM_MOUSEFIRST && queued.message <= lastMouseMessage))
        g_lastInputTime = GameTime::Get();
}

// HD (Sys.CPU.SmartReduceUsage): the game waits by pumping messages over
// and over, which kept a processor busy. An idle pump now gives it away
// until a message comes, for a millisecond at most.
//
//   1  waits, unless a key or the mouse was used in the last 10 ms
//   2  always waits; in a network game as 1
static void WaitWhenIdle()
{
    const u32 idleAfterMs = 10;
    const i32 mode = gHDOptions.cpuIdleMode;
    if ((mode != CPU_IDLE_UNLESS_INPUT && mode != CPU_IDLE_ALWAYS) || TNoIdleWait::Any())
        return;
#if HOMM3_TEST_DRIVER
    // The script's clock counts passes of the pump: a wait would only
    // make the run longer.
    if (TestDriverActive())
        return;
#endif
    if ((mode == CPU_IDLE_ALWAYS && !gbRemoteOn) || IsIconic(hwndApp)
        || GameTime::Get() - g_lastInputTime > idleAfterMs)
        MsgWaitForMultipleObjects(0, NULL, FALSE, 1, QS_ALLINPUT);
}

// A minimized local game waits for messages. A network game must
// continue even when minimized.
void Process1WindowsMessage()
{
    MSG winMsg;
    insideProcessMessage = true;
    for (;;) {
        WaitWhenIdle();
        if (PeekMessageA(&winMsg, NULL, 0, 0, PM_REMOVE)) {
            DispatchQueuedMessage(winMsg);
        } else if (IsIconic(hwndApp) && !gbRemoteOn && !TNoIdleWait::Any()) {
            do {
                if (GetMessageA(&winMsg, NULL, 0, 0))
                    DispatchQueuedMessage(winMsg);
            } while (IsIconic(hwndApp) && !gbRemoteOn);
        } else {
            break;
        }
    }
#if HOMM3_TEST_DRIVER
    TestDriverFrame();
#endif
    VideoNextFrame();
    insideProcessMessage = false;
}

// The Chinese build still sends the Help command on F1 but has no
// WinHelp case. The command reaches HandleAppSpecificMenuCommands.
LRESULT AppCommand(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    i32 command;

    command = LOWORD(wParam);
    switch (command) {
        case KBWIN_MENU_ABOUT:
            gpMouseManager->ShowSystemCursor(true);
            DialogBoxParamA(hInstApp, MAKEINTRESOURCEA(0x67), hwnd,
                (DLGPROC)AppAbout, 0);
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
            if (gScreen.highResolutionLayout && !gConfig.wc.bFullScreen
                && gpPresenter->ChangesDisplayMode()
                && !FullScreenModeAvailable()) {
                sprintf(gText,
                        HDText("FSModeNotAvailable",
                               "Full-screen mode is not available at resolution %dx%d"
                               " in the current color mode.\n\n"
                               "Try one of the standard resolutions, or use a"
                               " {stretchable} color mode."),
                        gScreen.width, gScreen.height);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            } else if (!SetFullScreenStatus(1 - gConfig.wc.bFullScreen))
                NormalDialog(
                    "This game runs in 65536 color mode. You must switch the desktop to this mode before playing the game.",
                    NORMAL_DIALOG_DEFAULT);
            break;
        default:
            return HandleAppSpecificMenuCommands(command);
    }
    return 0;
}

static BOOL CALLBACK AppAbout(HWND dialog, UINT message, WPARAM messageParam, LPARAM)
{
    switch (message) {
        case WM_INITDIALOG:
            return 1;
        case WM_COMMAND:
            if (LOWORD(messageParam) == IDOK)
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
    if (newMenu)
        gpPresenter->PrepareMenu(newMenu);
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

void SetNoDialogMenus(i32 bEnabled)
{
    if (gbNoDialogMenusOn && !bEnabled)
        return;
    if (!gbNoDialogMenusOn && bEnabled)
        return;
    if (!hmnuApp)
        return;
    gbNoDialogMenusOn = 1 - bEnabled;
    SetMenus(gpPresenter->AddsMenus() ? GetSubMenu(hmnuApp, 0) : hmnuApp, bEnabled);
}

static void SetMenus(HMENU menu, i32 enabled)
{
    i32 index;
    u32 statusIndex;
    u32 commandId;
    i32 count;
    i32 changeItem;
    u32 matchedIndex;

    count = GetMenuItemCount(menu);
    for (index = 0; index < count; index++) {
        commandId = GetMenuItemID(menu, index);
        if (commandId == static_cast<u32>(-1)) {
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
                    if (gsMenuEnableStatus[statusIndex].m_command == commandId) {
                        matchedIndex = statusIndex;
                    }
                }
                if (gbInSetupDialog)
                    changeItem = 1 - gsMenuEnableStatus[matchedIndex].m_setupEnabled;
                else
                    changeItem = 1 - gsMenuEnableStatus[matchedIndex].m_normalEnabled;
            }
        }
        if (changeItem != 0) {
            EnableMenuItem(menu, commandId, enabled == 0 ? MF_GRAYED : MF_ENABLED);
        }
    }
}

u32 GameTime::Get()
{
#if HOMM3_TEST_DRIVER
    if (TestDriverActive())
        return TestDriverTime();
#endif
    return timeGetTime();
}

void GameTime::DelayTil(u32 time)
{
    while (!GameTime::IsPast(time)) {
        Process1WindowsMessage();
        PollSound();
    }
}

void GameTime::Delay(i32 interval)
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
char szAppName[] = "Heroes III";

// The title has room for the version and build time in a debug build.
char szTitle[MAX_PATH] = "Heroes of Might and Magic III";

HANDLE gEventHandle = NULL;

// Unused. The color
// cycling timer stays at zero.
i32 lLastCycleColorsTickCount = 0;

char gcCommandLine[61];

LONG lTemp;

RECT rcTemp;

// Unused. Neither
// temporary coordinate is used.
i32 iTempX;

i32 iTempY;

// Never read. Deactivation
// records whether music was playing. Reactivation resumes the
// stream without testing this flag.
bool g_musicWasPlaying = false;

i32 gbNoDialogMenusOn = 0;

// Unknown commands use the first row.
SMenuEnableStatus gsMenuEnableStatus[KBWIN_MENU_ENTRY_COUNT] = {
    { 0, 0, 0 },
    { KBWIN_MENU_FULLSCREEN, 1, 1 },
    { KBWIN_MENU_HELP, 1, 1 },
    { KBWIN_MENU_ABOUT, 1, 1 },
    { APP_MENU_EXIT, 1, 1 },
};
