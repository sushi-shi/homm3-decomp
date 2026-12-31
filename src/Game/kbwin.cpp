#include "prefs.h"

#include <stdlib.h>
#include <string.h>
#include "platform.h"

#include "kbwin.h"

#include "era.h"
#include "era_help.h"
#include "era_input.h"
#include "era_picker.h"
#include "era_profile.h"
#include "era_window.h"
#include "exec.h"
#include "game.h"
#include "hdoptions.h"
#include "hdwindow.h"
#include "inputmgr.h"
#include "kb.h"
#include "misc.h"
#include "mousemgr.h"
#include "screengeometry.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "testdriver.h"
#include "truecolor.h"
#include "wingraph.h"
#include "winmgr.h"
#include "messages.h"
#include "Platform/Clock.h"
#include "Platform/Input.h"
#include "Platform/Notice.h"
#include "Platform/Program.h"
#include "Platform/Scaling.h"

// What the program answers when ERA cannot start.
enum { PROFILE_FAILED = 1, SCRIPTS_FAILED = 2 };

static bool AppInit();
static void AppEvent(const platform::InputEvent& event);
static void PLATFORM_CALL KeepSoundPlaying();
static void SetMenus(platform::Menu menu, i32 enabled);

i32 PLATFORM_CALL AppMain(const char* commandLine)
{
    if (!Era::setupProfile()) {
        platform::showNotice(NULL,
            "Cannot open the selected ERA profile. Close any game using this "
            "profile and check the folder's permissions.",
            "ERA startup error", platform::noticeError);
        return PROFILE_FAILED;
    }
    if (!Era::preflightProfile()) {
        platform::showNotice(NULL,
            "The selected scripts could not start. Check era.log in the "
            "profile's folder and verify the versions of the game and the "
            "script pack.",
            "ERA startup error", platform::noticeError);
        return SCRIPTS_FAILED;
    }
    memset(gcCommandLine, 0, sizeof(gcCommandLine));
    strncpy(gcCommandLine, commandLine, sizeof(gcCommandLine) - 1);
    // The HD settings come first: they decide the rest of the start-up.
    gHDOptions.Load(commandLine);
    SetTrueColorScreen(gHDOptions.presentationMode >= GRAPHICS_MODE_DIRECTDRAW_32);
    if (gHDOptions.active)
        platform::setScaling(gHDOptions.scaling);
    InitScreenGeometry();
    HDStartUp();
    if (!EarlySetup())
        return 0;
    if (!AppInit())
        return 0;
    oldmain();
    return 0;
}

static bool AppInit()
{
    // Debug only. Append the version and build time to the title.
#ifdef _DEBUG
    strcat(szTitle, "  ");
    strcat(szTitle, szProductVersion);
    strcat(szTitle, " " __DATE__ " " __TIME__);
#endif
    platform::WindowSetup setup;
    setup.title = szTitle;
    setup.fullScreen = gConfig.wc.bFullScreen != 0;
    setup.maximized = gHDOptions.active && gHDOptions.maximizedMode;
    setup.screen.width = gScreen.width;
    setup.screen.height = gScreen.height;
    setup.screen.trueColor = TrueColorScreen();
    setup.menu = gDefaultMenu;
    if (!platform::openWindow(setup))
        return false;
    GameSrand(GameTime::Get());
    InitGraphics();
    return true;
}

static void PLATFORM_CALL KeepSoundPlaying()
{
    PollSound();
}

// What the game does with one event of the window.
static void AppEvent(const platform::InputEvent& event)
{
    Era::windowInput(event);
    if (HandleWindowRules(event))
        return;
    switch (event.kind) {
        case platform::inputKeyDown:
            KeyboardMessageHandler(MESSAGE_KEY_DOWN, event);
            break;
        case platform::inputKeyUp:
            KeyboardMessageHandler(MESSAGE_KEY_UP, event);
            break;
        case platform::inputPointerMove:
            MouseMessageHandler(MESSAGE_MOUSE_MOVE, event);
            break;
        case platform::inputLeftDown:
            // In a choice box of the HD edition a double click confirms.
            if (event.doubleClick && DoubleClickConfirmsDialog())
                HDPushKeyPress(KEYCODE_ENTER);
            else
                MouseMessageHandler(MESSAGE_LEFT_BUTTON_DOWN, event);
            break;
        case platform::inputLeftUp:
            MouseMessageHandler(MESSAGE_LEFT_BUTTON_UP, event);
            break;
        case platform::inputRightDown:
            MouseMessageHandler(MESSAGE_RIGHT_BUTTON_DOWN, event);
            break;
        case platform::inputRightUp:
            MouseMessageHandler(MESSAGE_RIGHT_BUTTON_UP, event);
            break;
        // With the HD data the game gets both as messages. Without it the
        // middle button opens ERA's artifact picker, and ERA's windows ask
        // for the turns of the wheel.
        case platform::inputMiddleDown:
            if (gHDOptions.active)
                HDMouseMessageHandler(event);
            else if (Era::pickerOn())
                MouseMessageHandler(MESSAGE_MIDDLE_BUTTON_DOWN, event);
            break;
        case platform::inputMiddleUp:
            if (gHDOptions.active)
                HDMouseMessageHandler(event);
            else if (Era::pickerOn())
                MouseMessageHandler(MESSAGE_MIDDLE_BUTTON_UP, event);
            break;
        case platform::inputWheel:
            if (gHDOptions.active)
                HDMouseMessageHandler(event);
            else
                Era::turnWheel(event.notches);
            break;
        case platform::inputText:
            if (Era::textFieldTakes(event.typed))
                KeyboardMessageHandler(MESSAGE_KEY_DOWN, event);
            break;
        case platform::inputFocusGained:
            gbForegroundApp = true;
            UpdatePointerConfinement();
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
            break;
        case platform::inputFocusLost:
            gbForegroundApp = false;
            UpdatePointerConfinement();
            if (gpSoundManager->MusicPlaying() || gpSoundManager->MP3Playing)
                g_musicWasPlaying = true;
            gpSoundManager->PauseSamples();
            if (!gbRemoteOn)
                VideoPause();
            if (!bWasInactive)
                gpMouseManager->ShowSystemCursor(true);
            bWasInactive = true;
            break;
        case platform::inputMenuCommand:
            AppCommand(event.command);
            break;
        case platform::inputClose:
            if (GameUnsaved()) {
                VideoPause();
                NormalDialog((*GameText)[GENERAL_TEXT_QUIT_PROMPT], NORMAL_DIALOG_YESNO);
                VideoResume();
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                    break;
            }
            gbClosingApp = 1;
            if (!bInShutDown)
                ShutDown(NULL);
            break;
    }
}

void AppExit()
{
    CleanUpWinGraphics();
    CleanUpMenus();
}

i32 TNoIdleWait::s_count = 0;

// A minimized local game waits for events. A network game must
// continue even when minimized.
void Process1WindowsMessage()
{
    platform::InputEvent event;

    insideProcessMessage = true;
    Era::followTextField();
    for (;;) {
        while (platform::nextInput(event))
            AppEvent(event);
        if (!platform::isMinimized() || gbRemoteOn || TNoIdleWait::Any())
            break;
        do {
            platform::waitForInput(event);
            AppEvent(event);
        } while (platform::isMinimized() && !gbRemoteOn);
    }
#if HOMM3_TEST_DRIVER
    // What the script does now is handled in the same frame.
    TestDriverFrame();
    if (TestDriverActive())
        while (platform::nextInput(event))
            AppEvent(event);
#endif
    VideoNextFrame();
    insideProcessMessage = false;
}

// The Chinese build still sends the Help command on F1 but has no
// WinHelp case. The command reaches HandleAppSpecificMenuCommands.
void AppCommand(i32 command)
{
    switch (command) {
        case KBWIN_MENU_ABOUT:
            gpMouseManager->ShowSystemCursor(true);
            platform::showAbout(KeepSoundPlaying);
            gpMouseManager->ShowSystemCursor(false);
            break;
        case KBWIN_MENU_HELP:
            // The mods have a help of their own.
            if (Era::installed())
                Era::helpWindow();
            else
                platform::openHelp(".\\HEROES3.HLP", gConfig.wc.bFullScreen != 0);
            break;
        case KBWIN_MENU_FULLSCREEN:
            SetFullScreenStatus(1 - gConfig.wc.bFullScreen);
            break;
        default:
            HandleAppSpecificMenuCommands(command);
            break;
    }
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
            platform::setMenu(newMenu);
            platform::redrawMenu();
        }
    } else {
        platform::setMenu(NULL);
        platform::redrawMenu();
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
#if HOMM3_TEST_DRIVER
    if (TestDriverActive())
        return TestDriverTime();
#endif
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

// Never read. The message
// pump sets this flag on entry and clears it on exit.
bool insideProcessMessage;

platform::Menu hmnuCurrent;

platform::Menu hmnuApp = NULL;

// Shared by the window and sound handlers. ShutDown has a separate
// guard against reentry.
bool bInShutDown = false;

bool bWasInactive = false;

// The version in the resources of the original program. The players of a
// network game must have the same one.
const char szProductVersion[] = "4.0";

// The title has room for the version and build time in a debug build.
char szTitle[260] = "Heroes of Might and Magic III";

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
