#include "prefs.h"

#ifdef _WIN32
#include <crtdbg.h>
#endif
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
#include "Platform/Clock.h"
#include "Platform/Notice.h"
#include "Platform/Random.h"

static bool AppInit();
static long CALLBACK AppWndProc(platform::WindowHandle hwnd, unsigned msg,
    unsigned wParam, long lParam);
static void SetMenus(platform::Menu menu, int enabled);

#ifdef _WIN32
static BOOL CALLBACK appAbout(HWND dialog, UINT message, WPARAM messageParam,
    LPARAM messageData);

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR szCmdLine, int)
{
    return AppMain(hInst, szCmdLine);
}
#endif

int AppMain(platform::ProgramHandle program, const char* commandLine)
{
#if defined(_DEBUG) && defined(_WIN32)
    // Debug only.
    // Report memory leaks when the game exits.
    int tmpFlag = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
    tmpFlag |= _CRTDBG_LEAK_CHECK_DF;
    _CrtSetDbgFlag(tmpFlag);
#endif

    hInstApp = program;
    bool alreadyRunning;
    gEventHandle = platform::claimInstance("Heroes III", &alreadyRunning);
    if (gEventHandle == NULL || alreadyRunning) {
        strcpy(gText, "Heroes of Might and Magic III is already running.");
        platform::showNotice(NULL, gText, "Startup error", platform::noticeError);
        return 0;
    }
    memset(gcCommandLine, 0, sizeof(gcCommandLine));
    strncpy(gcCommandLine, commandLine, sizeof(gcCommandLine) - 1);
    platform::beginFineClock();
    if (!EarlySetup())
        return 0;
    if (!AppInit())
        return 0;
    force_feedback::initialize(hInstApp, hwndApp);
    oldmain();
    return 0;
}

#ifdef _WIN32
// Give the window an 800x600 client area.
static HWND CreateAppWindow()
{
    WNDCLASSA cls;
    cls.hCursor = NULL;
    cls.hIcon = LoadIconA(hInstApp, MAKEINTRESOURCEA(0x73));
    cls.lpszMenuName = NULL;
    cls.lpszClassName = g_windowClassName;
    cls.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    cls.hInstance = hInstApp;
    cls.style = CS_BYTEALIGNCLIENT | CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
    cls.lpfnWndProc = AppWndProc;
    cls.cbWndExtra = 0;
    cls.cbClsExtra = 0;
    if (!RegisterClassA(&cls))
        return NULL;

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
    return CreateWindowExA(windowExStyle, g_windowClassName, g_windowTitle, windowStyle,
        gConfig.wc.winX, gConfig.wc.winY,
        rectWind.right - rectWind.left, rectWind.bottom - rectWind.top,
        NULL, gConfig.wc.bFullScreen ? NULL : gDefaultMenu, hInstApp, NULL);
}
#endif

static bool AppInit()
{
    // Debug only. Append the version and build time to the title.
#ifdef _DEBUG
    strcat(g_windowTitle, "  ");
#ifdef _WIN32
    {
        char path[352];
        GetModuleFileNameA(NULL, path, sizeof(path) - 1);
        TFileVersionInfo versionInfo(path);
        std::string version;
        if (versionInfo.GetProductVersion(&version))
            strcat(g_windowTitle, version.c_str());
    }
#endif
    strcat(g_windowTitle, " " __DATE__ " " __TIME__);
#endif
#ifdef _WIN32
    hwndApp = CreateAppWindow();
#else
    hwndApp = platform::openWindow(AppWndProc, g_windowTitle, gConfig.wc.bFullScreen != 0);
#endif
    if (!hwndApp)
        return false;
    InitGraphics();
#ifdef _WIN32
    SetCursor(LoadCursorA(NULL, IDC_ARROW));
#endif
    return true;
}

// SDL's window is not resized, moved or repainted by the game: the
// messages about that come on Windows alone.
static long CALLBACK AppWndProc(platform::WindowHandle hwnd, unsigned msg,
    unsigned wParam, long lParam)
{
    switch (msg) {
        default:
            return platform::handleByDefault(hwnd, msg, wParam, lParam);
        case platform::messageCreate:
            platform::msvcSrand(GameTime::Get());
#ifdef _WIN32
            GdiSetBatchLimit(1);
#endif
            return 0;
        case platform::messageKeyDown:
        case platform::messageKeyUp:
            if (KeyboardMessageHandler(hwnd, msg, wParam, lParam) == 0)
                return 0;
            break;
        case platform::messagePointerMove:
        case platform::messageLeftDown:
        case platform::messageLeftUp:
        case platform::messageLeftDoubleClick:
        case platform::messageRightDown:
        case platform::messageRightUp:
        case platform::messageRightDoubleClick:
            if (MouseMessageHandler(hwnd, msg, wParam, lParam) == 0)
                return 0;
            break;
        case platform::messageActivateProgram:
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
#ifdef _WIN32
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
            if (!(GetWindowLongA(hwndApp, GWL_STYLE) & (WS_MAXIMIZE | WS_MINIMIZE)) && !gbClosingApp) {
                force_feedback::on_window_moved();
                if (!gConfig.wc.bFullScreen) {
                    RECT rcTemp;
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
#endif
        case platform::messageClose:
            if (hwnd == hwndApp && GameUnsaved()) {
                VideoPause();
                NormalDialog((*GameText)[GENERAL_TEXT_QUIT_PROMPT], NORMAL_DIALOG_YESNO);
                VideoResume();
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    platform::destroyWindow(hwnd);
                return 0;
            }
            // fall through
        case platform::messageDestroy:
            gbClosingApp = 1;
            platform::postQuit();
            // fall through
        case platform::messageQuit:
            if (!bInShutDown)
                ShutDown(NULL);
            return 0;
    }
    return platform::handleByDefault(hwnd, msg, wParam, lParam);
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
    insideProcessMessage = true;
    for (;;) {
        while (platform::handleMessage())
            ;
        if (!platform::isMinimized(hwndApp) || gbRemoteOn)
            break;
        do {
            platform::waitForMessage();
        } while (platform::isMinimized(hwndApp) && !gbRemoteOn);
    }
    VideoNextFrame();
    insideProcessMessage = false;
}

// The Chinese build still sends the Help command on F1 but has no
// WinHelp case. The command reaches HandleAppSpecificMenuCommands.
long AppCommand(platform::WindowHandle hwnd, unsigned, unsigned wParam, long)
{
    int command = wParam & 0xffff;
    switch (command) {
#ifdef _WIN32
        // Only the menu bar offers the about box.
        case KBWIN_MENU_ABOUT:
            gpMouseManager->ShowSystemCursor(true);
            DialogBoxParamA(hInstApp, MAKEINTRESOURCEA(0x67), hwnd,
                (DLGPROC)appAbout, 0);
            gpMouseManager->ShowSystemCursor(false);
            break;
#endif
        case KBWIN_MENU_HELP:
            platform::openHelp(hwndApp, ".\\HEROES3.HLP", gConfig.wc.bFullScreen != 0);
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

#ifdef _WIN32
static BOOL CALLBACK appAbout(HWND dialog, UINT message, WPARAM messageParam, LPARAM)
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
#endif

// Never called.
// This menu hook has an empty body.
void UpdateDfltMenu(platform::Menu menu)
{
}

void KBChangeMenu(platform::Menu newMenu)
{
    if (!newMenu)
        newMenu = hmnuCurrent;
    else
        hmnuCurrent = newMenu;
    hmnuApp = newMenu;
    if (!gConfig.wc.bFullScreen) {
        if (newMenu) {
            platform::setMenu(hwndApp, newMenu);
            platform::redrawMenu(hwndApp);
        }
    } else {
        platform::setMenu(hwndApp, NULL);
        platform::redrawMenu(hwndApp);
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

static void SetMenus(platform::Menu menu, int enabled)
{
    int index;
    unsigned int statusIndex;
    unsigned int commandId;
    int count;
    int changeItem;
    unsigned int matchedIndex;

    count = platform::menuItemCount(menu);
    for (index = 0; index < count; index++) {
        commandId = platform::menuItemCommand(menu, index);
        if (commandId == static_cast<unsigned int>(-1)) {
            SetMenus(platform::subMenu(menu, index), enabled);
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
            platform::enableMenuItem(menu, commandId, enabled != 0);
        }
    }
}

unsigned long GameTime::Get()
{
    return platform::milliseconds();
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

platform::WindowHandle hwndApp = NULL;

platform::ProgramHandle hInstApp;

// Never read. The message
// pump sets this flag on entry and clears it on exit.
bool insideProcessMessage;

platform::Menu hmnuCurrent;

platform::Menu hmnuApp = NULL;

// Shared by the window and sound handlers. ShutDown has a separate
// guard against reentry.
bool bInShutDown = false;

bool bWasInactive = false;

// The class and the single-instance event share a name.
char g_windowClassName[] = "Heroes III";

// The title has room for the version and build time in a debug build.
char g_windowTitle[260] = "Heroes of Might and Magic III";

platform::Instance gEventHandle = NULL;

// Unused. The color
// cycling timer stays at zero.
long lLastCycleColorsTickCount = 0;

char gcCommandLine[61];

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
