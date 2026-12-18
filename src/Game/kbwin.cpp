#include "prefs.h"
#include "va.h"

#include <crtdbg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"

#include "kbwin.h"

#include "exec.h"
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

// Every cross-TU callee and global now comes from its owner's header
// (inputmgr.h message bridges, forcefeedback.h Imm hooks, misc.h WritePrefs,
// kb.h oldmain/GameUnsaved/gText/bForegroundApp,
// wingraph.h AppPaint/InitGraphics, textresource.h's gpGeneralText).
// NOTE the timeGetTime import-form split: this TU takes the
// IAT form from mmsystem.h via <windows.h> and must never see
// winmm_thunks.h's plain declaration (see that header).

static int AppInit(HINSTANCE hInst, HINSTANCE hPrev, int sw, LPSTR szCmdLine);
// DC AppWndProc and SetMenus are (static) procedures of this file.
static LRESULT CALLBACK AppWndProc(HWND hwnd, UINT msg,
    WPARAM wParam, LPARAM lParam);
static void SetMenus(HMENU menu, int enabled);
// SoD 3.1 /Od links the About callback without an incremental jump
// (0x59a760): a procedure of this file, as AppWndProc is.
static BOOL CALLBACK appAbout(HWND dialog, UINT message, WPARAM messageParam,
    LPARAM messageData);

VA(0x004f7a30, 0x1CF)
DC_ADDRESS(0x0e7c90, 0x8e)
DC_LOC(102, 58)
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR szCmdLine, int sw)
{
    // The debug CRT's leak report at exit; the release macros compile to
    // nothing.
    int tmpFlag = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
    tmpFlag |= _CRTDBG_LEAK_CHECK_DF;
    _CrtSetDbgFlag(tmpFlag);
    DWORD lastError;
    MMRESULT timerResult;

    hInstApp = hInst;
    gEventHandle = CreateEventA(NULL, 0, 0,
        DATA_COMPGEN(0x0067f9ac, winMainEventName, "\xc4\xa7\xb7\xa8\xc3\xc5\xd6\xae\xd3\xa2\xd0\xdb\xce\xde\xb5\xd0III"));
    lastError = GetLastError();
    if (gEventHandle == NULL || lastError == ERROR_ALREADY_EXISTS) {
        sprintf(gText,
            DATA_COMPGEN(0x0067f958, winMainAlreadyRunning,
                "\xc4\xa7\xb7\xa8\xc3\xc5\xd6\xae\xd3\xa2\xd0\xdb\xce\xde\xb5\xd0III\xd2\xd1\xbe\xad\xd4\xda\xd4\xcb\xd0\xd0\xa1\xa3"),
            DATA_COMPGEN(0x0067f98c, winMainTitleArg,
                "\xc4\xa7\xb7\xa8\xc3\xc5\xd6\xae\xd3\xa2\xd0\xdb\xce\xde\xb5\xd0III"));
        MessageBoxA(NULL, gText,
            DATA_COMPGEN(0x0067f728, winMainStartupError, "\xc6\xf4\xb6\xaf\xb3\xf6\xb4\xed"),
            MB_ICONHAND);
        return 0;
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

// Complete uses ANSI window APIs and initializes the desktop Imm mouse;
// DC uses wide WinCE APIs and its own DirectInput/sound initialization.
// Inlined into WinMain.
DC_ADDRESS(0x0e7d20, 0x118)
DC_LOC(166, 126)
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
    // Dead in retail (debug build only; SoD 3.1 /Od 0x599d30, unconfirmed
    // in Complete): the title gets the product version and the build time;
    // English SoD 3.1's release WinMain (0x4f85a4) goes from RegisterClassA
    // straight to the window style.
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
    rectWind.right = WINDOW_SCREEN_WIDTH;
    rectWind.bottom = WINDOW_SCREEN_HEIGHT;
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

// AppWndProc retains its AppCommand call at +0x359 without an inline fence.
VA(0x004f7c00, 0x394)
DC_ADDRESS(0x0e7e38, 0x180)
DC_LOC(335, 152)
static LRESULT CALLBACK AppWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // WM_ACTIVATE's two flags, as SoD 3.1 /Od (0x59a060) keeps them; the
    // game reads only the minimized one.
    int active;
    bool minimized;

    switch (msg) {
        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        case WM_CREATE:
            // GameTime::Get before srand (timeGetTime on Windows).
            srand(GameTime::Get());
            GdiSetBatchLimit(1);
            return 0;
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
                NormalDialog((*GameText)[GENERAL_TEXT_QUIT_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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

VA(0x004f7fa0, 0xA)
DC_ADDRESS(0x0e7fb8, 0x18)
OD_ADDRESS(0x59a570, 0x1a)
DC_LOC(567, 5)
void AppExit()
{
    CleanUpWinGraphics();
    CleanUpMenus();
}

// Mac retains the shared event pump with Mac OS polling; this Windows body
// pumps native window messages.
VA(0x004f7fb0, 0xAA)
DC_ADDRESS(0x0e7fd0, 0x42)
MAC_ADDRESS(0x20f90c, 0x350)
DC_LOC(585, 51)
void Process1WindowsMessage()
{
    MSG winMsg;
    insideProcessMessage = true;
    for (;;) {
        if (PeekMessageA(&winMsg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&winMsg);
            DispatchMessageA(&winMsg);
        } else if (IsIconic(hwndApp) && !gbRemoteOn) {
            // Evidence: SoD 3.1 /Od (0x59a590) has this do-while after the
            // if; a top-tested while measures 78.69%.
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
// template is the ordinal 0x67 (homm2 passed the string "HEROES"). The
// Chinese build handles only About and Full Screen: it has no help
// command or help file.
VA(0x004f8060, 0xD4)
DC_ADDRESS(0x0e8014, 0x4)
DC_LOC(648, 29)  // DC stub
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
        case KBWIN_MENU_FULLSCREEN:
            if (!SetFullScreenStatus(1 - gConfig.wc.bFullScreen))
                NormalDialog(
                    DATA_COMPGEN(0x0067f9b8, appCommandColorModeText,
                        "\xb4\xcb\xd3\xce\xcf\xb7\xd0\xeb\xd4\xcb\xd0\xd0\xd4\xda"
                        "65536\xc9\xab\xc4\xa3\xca\xbd. "
                        "\xd4\xda\xcd\xe6\xd5\xe2\xb8\xf6\xd3\xce\xcf\xb7\xd6\xae\xc7\xb0"
                        "\xd7\xc0\xc3\xe6\xb1\xd8\xd0\xeb\xc7\xd0\xbb\xbb\xb5\xbd\xb4\xcb\xc4\xa3\xca\xbd\xa1\xa3"),
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        default:
            return HandleAppSpecificMenuCommands(command);
    }
    return 0;
}

VA(0x004f8140, 0x37)  // address-taken DialogBoxParamA callback, retail-only
static BOOL CALLBACK appAbout(HWND dialog, UINT message, WPARAM messageParam, LPARAM messageData)
{
    int command;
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

// Dead in retail (never called; SoD 3.1 /Od 0x59a800, unconfirmed in
// Complete): the released menu-update hook has an empty body and no caller.
//
// Evidence: SoD emits it between appAbout (0x59a760) and KBChangeMenu
// (0x59a820); Dreamcast has no About callback.
DC_ADDRESS(0x0e8018, 0x4)
OD_ADDRESS(0x59a800, 0x10)
DC_LOC(680, 38)  // DC stub
void UpdateDfltMenu(HMENU menu)
{
}

VA(0x004f8180, 0x5C)
DC_ADDRESS(0x0e801c, 0x4)
OD_ADDRESS(0x59a820, 0x7c)
DC_LOC(721, 27)  // DC stub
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

VA(0x004f81e0, 0x31)
DC_ADDRESS(0x0e8020, 0x34)
MAC_ADDRESS(0x20ff48, 0x38)
OD_ADDRESS(0x59a8c0, 0x5d)
DC_LOC(752, 13)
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

VA(0x004f8220, 0xB2)
DC_ADDRESS(0x0e8054, 0x4)
DC_LOC(779, 40)  // DC stub
static void SetMenus(HMENU menu, int enabled)
{
    int index;
    unsigned int commandPosition;
    unsigned int commandId;
    int count;
    int changeItem;
    unsigned int scanPosition;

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
                scanPosition = 0;
                for (commandPosition = 0; commandPosition < KBWIN_MENU_ENTRY_COUNT;
                     commandPosition++) {
                    if (g_menuEnableStatus[commandPosition].m_command == commandId) {
                        scanPosition = commandPosition;
                    }
                }
                if (gbInSetupDialog)
                    changeItem = 1 - g_menuEnableStatus[scanPosition].m_setupEnabled;
                else
                    changeItem = 1 - g_menuEnableStatus[scanPosition].m_normalEnabled;
            }
        }
        if (changeItem != 0) {
            EnableMenuItem(menu, commandId, enabled == 0 ? MF_GRAYED : MF_ENABLED);
        }
    }
}

VA(0x004f82e0, 0x6)
DC_ADDRESS(0x0e8058, 0x12)
MAC_ADDRESS(0x20fc5c, 0xc)
OD_ADDRESS(0x59aab0, 0x16)
DC_LOC(823, 4)
unsigned long GameTime::Get()
{
    return timeGetTime();
}

VA(0x004f82f0, 0xCD)
DC_ADDRESS(0x0e806c, 0x2c)
MAC_ADDRESS(0x20fc68, 0x40)
OD_ADDRESS(0x59aad0, 0x31)
DC_LOC(830, 6)
void GameTime::DelayTil(unsigned long time)
{
    while (!GameTime::IsPast(time)) {
        Process1WindowsMessage();
        PollSound();
    }
}

VA(0x004f83c0, 0xD0)
DC_ADDRESS(0x0e8098, 0x1a)
MAC_ADDRESS(0x20fca8, 0x34)
OD_ADDRESS(0x59ab10, 0x21)
DC_LOC(839, 3)
void GameTime::Delay(int interval)
{
    GameTime::DelayTil(GameTime::Get() + interval);
}

// Empty hook; heroWindowManager::Open still calls it.
DC_ADDRESS(0x0e80b4, 0x30)
MAC_ADDRESS(0x20fcdc, 0x4)
DC_LOC(851, 1)
void InitVideo()
{
}

// hwndApp, hmnuApp, bInShutDown, bWasInactive, gEventHandle,
// lLastCycleColorsTickCount, g_musicWasPlaying and gbNoDialogMenusOn are
// defined with a zero: retail lays them out behind kbwin's walk-ordered .bss
// in this order (0x699600..0x69961b, docs/vc6/data-layout.md), and
// Dreamcast's kbwin.cpp keeps all of them but g_musicWasPlaying in its .data
// in the same order.
DATA(0x00699600)
HWND hwndApp = NULL;

DATA(0x006995b4)
HINSTANCE hInstApp;

DATA(0x006995b8)
bool insideProcessMessage;

DATA(0x006995bc)
HMENU hmnuCurrent;

DATA(0x00699604)
HMENU hmnuApp = NULL;

// ShutDown sets its global after testing its private __inside__ latch;
// AppWndProc and the sound routines also inspect this shared flag in both
// versions.
DATA(0x00699608)
bool bInShutDown = false;

// Dreamcast's bWasInactive, at the same place in its .data: AppWndProc sets
// it on deactivation and restores the cursor when it is set on activation.
DATA(0x00699609)
bool bWasInactive = false;

// The Chinese class and title both start with the event name used by WinMain.
DATA(0x0067f820)
char g_windowClassName[] = "\xc4\xa7\xb7\xa8\xc3\xc5\xd6\xae\xd3\xa2\xd0\xdb\xce\xde\xb5\xd0III";

// A MAX_PATH buffer: retail's next object, g_menuEnableStatus, starts
// 0x104 bytes after it. kbwin's .data section holds exactly g_windowClassName,
// g_windowTitle and g_menuEnableStatus, and only the 260-byte buffer places the
// third at retail's +0x110 from the first (a 30-byte title placed it at
// +0x30). The Chinese class name occupies 20 bytes (12 in Complete).
DATA(0x0067f82c)
char g_windowTitle[MAX_PATH] = "\xc4\xa7\xb7\xa8\xc3\xc5\xd6\xae\xd3\xa2\xd0\xdb\xce\xde\xb5\xd0III";

DATA(0x0069960c)
HANDLE gEventHandle = NULL;

// Dead in retail (never used; confirmed in Complete): retail keeps the zero
// cell, and no code reads or writes it.
// Dreamcast's kbwin.obj global; no retail code reads it, and retail keeps an
// unreferenced zero cell between gEventHandle and g_musicWasPlaying.
DATA(0x00699610)
long lLastCycleColorsTickCount = 0;

DATA(0x006995c0)
char gcCommandLine[61];



// Dreamcast's kbwin.obj temporaries, in its .bss order: AppWndProc's
// WM_MOVE style snapshot (lTemp) and GetWindowRect output (rcTemp); no
// Windows code reads iTempX or iTempY, and retail keeps their two
// unreferenced cells between lTemp and hInstApp.
DATA(0x006995a8)
LONG lTemp;

DATA(0x00699598)
RECT rcTemp;

// Dead in retail (never used; confirmed in Complete): iTempX and iTempY;
// retail keeps their cells, and no code reads or writes them.
DATA(0x006995ac)
int iTempX;

DATA(0x006995b0)
int iTempY;

DATA(0x00699614)
bool g_musicWasPlaying = false;

DATA(0x00699618)
int gbNoDialogMenusOn = 0;

// Values read from the retail image (.data 0x67f930, stride 8): a
// zero sentinel row - the scan's scanPosition=0 default - then the
// three surviving menu commands and 0x9ccc, an app-specific command
// (AppCommand's default arm forwards it to kb.cpp's
// HandleAppSpecificMenuCommands; unnamed until kb.cpp lands).
DATA(0x0067f930)
SMenuEnableStatus g_menuEnableStatus[KBWIN_MENU_ENTRY_COUNT] = {
    { 0, 0, 0 },
    { KBWIN_MENU_FULLSCREEN, 1, 1 },
    { KBWIN_MENU_HELP, 1, 1 },
    { KBWIN_MENU_ABOUT, 1, 1 },
    { 0x9ccc, 1, 1 },
};
