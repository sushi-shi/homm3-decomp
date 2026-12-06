#include "prefs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"

#include "kbwin.h"

#include "exec.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "misc.h"
#include "mousemgr.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "wingraph.h"
#include "winmgr.h"

// NOTE the timeGetTime import-form split: this TU takes the IAT form
// from mmsystem.h via <windows.h> and must never see winmm_thunks.h's
// plain declaration (see that header).

static int AppInit(HINSTANCE instance, HINSTANCE previousInstance, int sw);
static LRESULT CALLBACK AppWndProc(HWND window, UINT message,
    WPARAM messageParam, LPARAM messageData);
static void SetMenus(HMENU menu, int enabled);

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance, LPSTR cmdLine, int sw)
{
    DWORD lastError;

    hInstApp = instance;
    gEventHandle = CreateEventA(NULL, 0, 0,
        "Heroes III");
    lastError = GetLastError();
    if (gEventHandle == NULL || lastError == ERROR_ALREADY_EXISTS) {
        sprintf(gText,
            "Heroes of Might and Magic III is already running.",
            "Heroes of Might and Magic III");
        MessageBoxA(NULL, gText,
            "Startup error",
            MB_ICONHAND);
        return 0;
    }
    memset(gcCommandLine, 0, sizeof(gcCommandLine));
    strncpy(gcCommandLine, cmdLine, sizeof(gcCommandLine) - 1);
    timeBeginPeriod(1);
    if (!EarlySetup())
        return 0;
    if (!AppInit(instance, previousInstance, sw))
        return 0;
    oldmain();
    return 0;
}

static int AppInit(HINSTANCE instance, HINSTANCE previousInstance, int sw)
{
    WNDCLASSA appClass;
    RECT windowRect;
    DWORD windowStyle;
    DWORD windowExStyle;
    if (!previousInstance) {
        appClass.hCursor = NULL;
        appClass.hIcon = LoadIconA(instance, MAKEINTRESOURCEA(0x73));
        appClass.lpszMenuName = NULL;
        appClass.lpszClassName = g_windowClassName;
        appClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        appClass.hInstance = instance;
        appClass.style = CS_BYTEALIGNCLIENT | CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
        appClass.lpfnWndProc = AppWndProc;
        appClass.cbWndExtra = 0;
        appClass.cbClsExtra = 0;
        if (!RegisterClassA(&appClass))
            return 0;
    }
    if (gConfig.wc.bFullScreen) {
        windowStyle = WS_POPUP | WS_VISIBLE;
        windowExStyle = WS_EX_TOPMOST;
    } else {
        windowExStyle = 0;
        windowStyle = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    }
    windowRect.top = windowRect.left = 0;
    windowRect.right = WINDOW_SCREEN_WIDTH;
    windowRect.bottom = WINDOW_SCREEN_HEIGHT;
    AdjustWindowRect(&windowRect, windowStyle, gConfig.wc.bFullScreen == 0);
    hwndApp = CreateWindowExA(windowExStyle, g_windowClassName, g_windowTitle, windowStyle,
        gConfig.wc.winX, gConfig.wc.winY,
        windowRect.right - windowRect.left, windowRect.bottom - windowRect.top,
        NULL, gConfig.wc.bFullScreen ? NULL : gDefaultMenu, instance, NULL);
    if (!hwndApp)
        return 0;
    InitGraphics();
    SetCursor(LoadCursorA(NULL, IDC_ARROW));
    initImmMouse(hInstApp, hwndApp);
    return 1;
}

static LRESULT CALLBACK AppWndProc(HWND window, UINT message, WPARAM messageParam, LPARAM messageData)
{
    switch (message) {
        case WM_CREATE:
            // GameTime::Get before srand (timeGetTime on Windows).
            srand(GameTime::Get());
            GdiSetBatchLimit(1);
            return 0;
        case WM_ACTIVATE:
            if (window != hwndApp)
                break;
            if (gpMouseManager) {
                bool minimized = HIWORD(messageParam) != 0;
                if ((IsIconic(hwndApp) != 0) != minimized)
                    gpMouseManager->Reset();
            }
            return 0;
        case WM_MOVE:
            if (!hwndApp)
                return 0;
            g_appWindowStyle = GetWindowLongA(hwndApp, GWL_STYLE);
            if (!(g_appWindowStyle & (WS_MINIMIZE | WS_MAXIMIZE)) && !gbClosingApp) {
                immMouseWindowMoved();
                if (!gConfig.wc.bFullScreen) {
                    GetWindowRect(window, &g_appWindowRect);
                    gConfig.wc.winX = g_appWindowRect.left;
                    gConfig.wc.winY = g_appWindowRect.top;
                    WritePrefs();
                }
            }
            return 0;
        case WM_PAINT:
            AppPaint(window, NULL);
            return 0;
        case WM_KEYDOWN:
        case WM_KEYUP:
            if (KeyboardMessageHandler(window, message, messageParam, messageData) == 0)
                return 0;
            break;
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_RBUTTONDBLCLK:
            if (MouseMessageHandler(window, message, messageParam, messageData) == 0)
                return 0;
            break;
        case WM_CLOSE:
            if (window == hwndApp && GameUnsaved()) {
                VideoPause();
                NormalDialog((*GameText)[GENERAL_TEXT_QUIT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                VideoResume();
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    DestroyWindow(window);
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
        case WM_ACTIVATEAPP: {
            if (window != hwndApp)
                break;
            bool active = messageParam != 0;
            gbForegroundApp = active;
            if (active) {
                if (g_appDeactivated) {
                    g_musicWasPlaying = false;
                    gpSoundManager->ResumeStream();
                    gpSoundManager->resumeSamples();
                    if (!gbRemoteOn)
                        VideoResume();
                    gpMouseManager->ShowSystemCursor(false);
                    g_appDeactivated = false;
                }
            } else {
                if (gpSoundManager->MusicPlaying() || gpSoundManager->MP3Playing)
                    g_musicWasPlaying = true;
                gpSoundManager->pauseSamples();
                if (!gbRemoteOn)
                    VideoPause();
                if (!g_appDeactivated)
                    gpMouseManager->ShowSystemCursor(true);
                g_appDeactivated = true;
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_COMMAND:
            return AppCommand(window, message, messageParam, messageData);
        default:
            return DefWindowProcA(window, message, messageParam, messageData);
    }
    return DefWindowProcA(window, message, messageParam, messageData);
}

void AppExit()
{
    CleanUpWinGraphics();
    CleanUpMenus();
}

void Process1WindowsMessage()
{
    MSG winMsg;
    insideProcessMessage = true;
    while (1) {
        if (PeekMessageA(&winMsg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&winMsg);
            DispatchMessageA(&winMsg);
            continue;
        }
        if (IsIconic(hwndApp) && !gbRemoteOn) {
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

// homm2 lineage kept the three non-size menu commands; the About
// template is the ordinal 0x67 (homm2 passed the string "HEROES").
LRESULT AppCommand(HWND window, UINT message, WPARAM messageParam, LPARAM messageData)
{
    int command;

    command = LOWORD(messageParam);
    switch (command) {
        case KBWIN_MENU_ABOUT:
            gpMouseManager->ShowSystemCursor(true);
            DialogBoxParamA(hInstApp, MAKEINTRESOURCEA(0x67), window,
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
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        default:
            return HandleAppSpecificMenuCommands(command);
    }
    return 0;
}

// The released menu-update hook has an empty body; the adjacent procedure
// is the four-argument About callback, not this one-argument hook.
void UpdateDfltMenu(HMENU menu)
{
}

BOOL CALLBACK appAbout(HWND dialog, UINT message, WPARAM messageParam, LPARAM messageData)
{
    unsigned short command;

    switch (message) {
        case WM_INITDIALOG:
            return 1;
        case WM_COMMAND:
            command = LOWORD(messageParam);
            if (command == IDOK)
                EndDialog(dialog, 1);
            return 1;
    }
    PollSound();
    return 0;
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
    int count;
    unsigned int commandId;
    unsigned int scanPosition;
    unsigned int commandPosition;
    int disableFlag;
    int index;

    count = GetMenuItemCount(menu);
    for (index = 0; index < count; index++) {
        commandId = GetMenuItemID(menu, index);
        if (commandId == static_cast<unsigned int>(-1)) {
            SetMenus(GetSubMenu(menu, index), enabled);
            disableFlag = 0;
        } else {
            disableFlag = 0;
            if (enabled) {
                disableFlag = 1;
            } else {
                scanPosition = 0;
                for (commandPosition = 0; commandPosition < KBWIN_MENU_ENTRY_COUNT;
                     commandPosition++) {
                    if (g_menuEnableStatus[commandPosition].m_command == commandId) {
                        scanPosition = commandPosition;
                    }
                }
                if (gbInSetupDialog)
                    disableFlag = 1 - g_menuEnableStatus[scanPosition].m_setupEnabled;
                else
                    disableFlag = 1 - g_menuEnableStatus[scanPosition].m_normalEnabled;
            }
        }
        if (disableFlag != 0) {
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

// Empty hook; heroWindowManager::Open still calls it.
void InitVideo()
{
}

// hwndApp, hmnuApp, bInShutDown, g_appDeactivated, gEventHandle,
// g_musicWasPlaying and gbNoDialogMenusOn are defined with a zero.
HWND hwndApp = NULL;

HINSTANCE hInstApp;

bool insideProcessMessage;

HMENU hmnuCurrent;

HMENU hmnuApp = NULL;

// ShutDown sets its global after testing its private __inside__ latch;
// AppWndProc and the sound routines also inspect this shared flag in both
// versions.
bool bInShutDown = false;

bool g_appDeactivated = false;

char g_windowClassName[] = "Heroes III";

char g_windowTitle[MAX_PATH] = "Heroes of Might and Magic III";

HANDLE gEventHandle = NULL;

char gcCommandLine[61];

LONG g_appWindowStyle;

RECT g_appWindowRect;

bool g_musicWasPlaying = false;

int gbNoDialogMenusOn = 0;

SMenuEnableStatus g_menuEnableStatus[KBWIN_MENU_ENTRY_COUNT] = {
    { 0, 0, 0 },
    { KBWIN_MENU_FULLSCREEN, 1, 1 },
    { KBWIN_MENU_HELP, 1, 1 },
    { KBWIN_MENU_ABOUT, 1, 1 },
    { 0x9ccc, 1, 1 },
};
