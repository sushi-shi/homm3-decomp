#include "prefs.h"

#include <crtdbg.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"

#include "kbwin.h"

#include "exec.h"
#include "era_profile.h"
#include "era.h"
#include "era_display.h"
#include "era_help.h"
#include "era_input.h"
#include "era_picker.h"
#include "era_window.h"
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

// Visual C++ 6 hides the name unless the target is Windows NT 4.
#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL 0x020A
#endif

// What the program answers when ERA cannot start.
enum { PROFILE_FAILED = 1, SCRIPTS_FAILED = 2 };
// The bit of a key message for a held Alt.
enum { ALT_HELD = KF_ALTDOWN << 16 };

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
    if (!Era::setupProfile()) {
        MessageBoxA(NULL,
            "Cannot open the selected ERA profile. Close any game using this "
            "profile and check the directory permissions and path length "
            "(187 bytes maximum).",
            "ERA startup error", MB_ICONHAND);
        return PROFILE_FAILED;
    }
    gEventHandle = Era::createGameEvent();
    if (!gEventHandle) {
        Era::closeProfile();
        strcpy(gText, "Heroes of Might and Magic III is already running.");
        MessageBoxA(NULL, gText,
            "Startup error",
            MB_ICONHAND);
        return 0;
    }
    if (!Era::preflightProfile()) {
        MessageBoxA(NULL,
            "The selected scripts could not start. Check era.log in the "
            "profile directory or beside the game and verify the game, DLL and "
            "script pack versions.",
            "ERA startup error", MB_ICONHAND);
        return SCRIPTS_FAILED;
    }
    memset(gcCommandLine, 0, sizeof(gcCommandLine));
    strncpy(gcCommandLine, szCmdLine, sizeof(gcCommandLine) - 1);
    timeBeginPeriod(1);
    if (!EarlySetup())
        return 0;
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
    if (gConfig.wc.bFullScreen) {
        windowStyle = WS_POPUP | WS_VISIBLE;
        windowExStyle = WS_EX_TOPMOST;
    } else {
        windowExStyle = 0;
        windowStyle = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    }
    Era::chooseDisplay();
    rectWind.left = 0;
    rectWind.top = 0;
    rectWind.right = Era::displayWidth();
    rectWind.bottom = Era::displayHeight();
    AdjustWindowRect(&rectWind, windowStyle, gConfig.wc.bFullScreen == 0);
    i32 x = gConfig.wc.winX, y = gConfig.wc.winY;
    Era::fitWindow(x, y, rectWind.right - rectWind.left, rectWind.bottom - rectWind.top);
    hwndApp = CreateWindowExA(windowExStyle, szAppName, szTitle, windowStyle,
        x, y,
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
    if (Era::windowInput(hwnd, msg, wParam))
        return 0;
    switch (msg) {
        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        case WM_CREATE:
            GameSrand(GameTime::Get());
            GdiSetBatchLimit(1);
            return 0;
        case WM_SYSKEYDOWN:
            if ((lParam & ALT_HELD) && Era::altShortcut(wParam) &&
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
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
            if (Era::pickerOn() && MouseMessageHandler(hwnd, msg, wParam, lParam) == 0)
                return 0;
            break;
        case WM_MOUSEWHEEL:
            Era::turnWheel(static_cast<i16>(HIWORD(wParam)));
            break;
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
                const bool minimized = HIWORD(wParam) != 0;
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
            // The mods have a help of their own (ERA_HelpDialog.era, 0x4F8751).
            if (Era::installed()) {
                Era::helpWindow();
                break;
            }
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
    SetMenus(hmnuApp, bEnabled);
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
