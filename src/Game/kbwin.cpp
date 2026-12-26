#include "prefs.h"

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
#include "wingraph.h"
#include "winmgr.h"
#include "messages.h"
#include "Platform/Clock.h"
#include "Platform/Notice.h"
#include "Platform/Program.h"
#include "Platform/Random.h"

static bool AppInit();
static platform::MessageResult PLATFORM_CALL AppWndProc(platform::WindowHandle hwnd,
    u32 msg, platform::MessageWord wParam, platform::MessageLong lParam);
static void PLATFORM_CALL SaveWindowPlace(i32 x, i32 y);
static void PLATFORM_CALL RepaintWindow(RECT* area);
static void PLATFORM_CALL ForgetPointer();
static void PLATFORM_CALL KeepSoundPlaying();
static void SetMenus(platform::Menu menu, i32 enabled);

i32 PLATFORM_CALL AppMain(platform::ProgramHandle program, const char* commandLine)
{
    hInstApp = program;
    bool alreadyRunning;
    gEventHandle = platform::claimInstance("Heroes III", &alreadyRunning);
    if (gEventHandle == NULL || alreadyRunning) {
        strcpy(gText, language::Tr("startup.already_running"));
        platform::showNotice(NULL, gText, language::Tr("startup.error.title"), platform::noticeError);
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

static bool AppInit()
{
    // Debug only. Append the version and build time to the title.
#ifdef _DEBUG
    strcat(szTitle, "  ");
    strcat(szTitle, platform::productVersion().c_str());
    strcat(szTitle, " " __DATE__ " " __TIME__);
#endif
    platform::WindowSetup setup;
    setup.program = hInstApp;
    setup.name = szAppName;
    setup.title = szTitle;
    setup.fullScreen = gConfig.wc.bFullScreen != 0;
    setup.x = gConfig.wc.winX;
    setup.y = gConfig.wc.winY;
    setup.menu = gDefaultMenu;
    setup.width = SCREEN_WIDTH;
    setup.height = SCREEN_HEIGHT;
    setup.procedure = AppWndProc;
    setup.moved = SaveWindowPlace;
    setup.repaint = RepaintWindow;
    setup.forgetPointer = ForgetPointer;
    hwndApp = platform::openWindow(setup);
    if (!hwndApp)
        return false;
    InitGraphics();
    return true;
}

// A window that is closing keeps the place it had.
static void PLATFORM_CALL SaveWindowPlace(i32 x, i32 y)
{
    if (!gbClosingApp && !gConfig.wc.bFullScreen) {
        gConfig.wc.winX = x;
        gConfig.wc.winY = y;
        WritePrefs();
    }
}

static void PLATFORM_CALL RepaintWindow(RECT* area)
{
    RobAppBlit(area);
}

// The window can become an icon before there is a pointer.
static void PLATFORM_CALL ForgetPointer()
{
    if (gpMouseManager)
        gpMouseManager->Reset();
}

static void PLATFORM_CALL KeepSoundPlaying()
{
    PollSound();
}

static platform::MessageResult PLATFORM_CALL AppWndProc(platform::WindowHandle hwnd,
    u32 msg, platform::MessageWord wParam, platform::MessageLong lParam)
{
    switch (msg) {
        default:
            return platform::handleByDefault(hwnd, msg, wParam, lParam);
        case platform::messageCreate:
            platform::msvcSrand(GameTime::Get());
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
        case platform::messageCommand:
            return AppCommand(hwnd, msg, wParam, lParam);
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
i32 AppCommand(platform::WindowHandle hwnd, u32, platform::MessageWord wParam,
               platform::MessageLong)
{
    i32 command = wParam & 0xffff;
    switch (command) {
        case KBWIN_MENU_ABOUT:
            gpMouseManager->ShowSystemCursor(true);
            platform::showAbout(hInstApp, hwnd, KeepSoundPlaying);
            gpMouseManager->ShowSystemCursor(false);
            break;
        case KBWIN_MENU_HELP:
            platform::openHelp(hwndApp, ".\\HEROES3.HLP", gConfig.wc.bFullScreen != 0);
            break;
        case KBWIN_MENU_FULLSCREEN:
            if (!SetFullScreenStatus(1 - gConfig.wc.bFullScreen))
                NormalDialog(
                    language::Tr("video.needs_65536_colors"),
                    NORMAL_DIALOG_DEFAULT);
            break;
        default:
            return HandleAppSpecificMenuCommands(command);
    }
    return 0;
}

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

static void SetMenus(platform::Menu menu, i32 enabled)
{
    i32 index;
    u32 statusIndex;
    u32 commandId;
    i32 count;
    i32 changeItem;
    u32 matchedIndex;

    count = platform::menuItemCount(menu);
    for (index = 0; index < count; index++) {
        commandId = platform::menuItemCommand(menu, index);
        if (commandId == static_cast<u32>(-1)) {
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
            platform::enableMenuItem(menu, commandId, enabled != 0);
        }
    }
}

u32 GameTime::Get()
{
    return platform::milliseconds();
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
char szAppName[] = "Heroes III";

// The title has room for the version and build time in a debug build.
char szTitle[260] = "Heroes of Might and Magic III";

platform::Instance gEventHandle = NULL;

// Unused. The color
// cycling timer stays at zero.
i32 lLastCycleColorsTickCount = 0;

char gcCommandLine[61];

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
