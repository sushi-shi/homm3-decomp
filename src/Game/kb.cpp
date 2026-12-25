#include "va.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"

#include "kb.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "ai_player.h"
#include "artifact.h"
#include "binkmanager.h"
#include "bitmap16.h"
#include "border.h"
#include "button.h"
#include "campaign.h"
#include "campaignbrief.h"
#include "campaignmap.h"
#include "campaignmusic.h"
#include "campaignwindow.h"
#include "castle.h"
#include "cmbtmgr.h"
#include "command.h"
#include "creaturetype.h"
#include "csprite.h"
#include "cursor.h"
#include "customcampaign.h"
#include "customcampaignwindow.h"
#include "dialogbox.h"
#include "events.h"
#include "exec.h"
#include "findpath.h"
#include "font.h"
#include "difficulty.h"
#include "game.h"
#include "gametypewindow.h"
#include "global.h"
#include "herotraits.h"
#include "hiscore.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "gamecontext.h"
#include "mainmenu.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "multiplayerwindow.h"
#include "newgame.h"
#include "objnames.h"
#include "palette.h"
#include "philai.h"
#include "prefs.h"
#include "remote.h"
#include "netmsg.h"
#include "resourcemanager.h"
#include "sample.h"
#include "savegame.h"
#include "seerhut.h"
#include "singleselectionwindow.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "sskilltraits.h"
#include "terrain.h"
#include "text.h"
#include "textresource.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "timer.h"
#include "townmgr.h"
#include "wingraph.h"
#include "winmgr.h"

TDialogBox* GetCurrentNormalDialog();

float diffPercent[GAME_DIFFICULTY_COUNT] = { 0.8f, 1.0f, 1.3f, 1.6f, 2.0f };
// Unused. The memory
// check flag remains set. Neither Windows build reads it.
int gbDoMemCheck = 1;
int giHighMemBuffer = 5;
bool ColorCyclingEnabled = true;
// The town manager and normal dialogs use the same hall icons.
const char* townBuildingSpriteNames[kNumTownTypes] = {
    "HALLCSTL.def", "HALLRAMP.def", "HALLtowr.def", "HALLINFR.def",
    "HALLNECR.def", "HALLDUNG.def", "HALLSTRN.def", "HALLFORT.def",
    "HALLelem.def"
};

// InterpretCommandLine initializes the AI player filter.
int giLimitPlayer;

// CheckMem sets this alongside giHighMemBuffer.
int giTotalHighMem;

int gLowPageScreenSelector;

// InitMainClasses allocates the managers. DeleteMainClasses releases
// them in reverse order.
executive* gpExec;
inputManager* gpInputManager;
mouseManager* gpMouseManager;
heroWindowManager* gpWindowManager;
soundManager* gpSoundManager;
game* gpGame;
advManager* gpAdvManager;
combatManager* gpCombatManager;
townManager* gpTownManager;
searchArray* gpSearchArray;
philAI* gpPhilAI;

SAMPLE2 NULL_SAMPLE2;
int giNumHumanPlayers;
// All three host paths set the connection type before creating a session.
int iMPExtendedType;
// The host and join paths set this while waiting for remote setup.
int gbWaitForRemoteReceive;
int gbNoSound;
int giShowIntro;
highScoreManager* gpHighScoreManager;
// Command-line initialization and hotseat handoff.
int gbBlackoutPlayer;
char gMapName[255];
// Both new and saved games start with the same connection type.
int iMPBaseType;
int iWhichPlayerFoundGrail;
// CheckEndGame records which ending the main loop should show.
int giEndSequence;

// The game selection screen has its own backdrop alongside mainBack.
Bitmap16Bit* mainBack = NULL;
Bitmap16Bit* g_gameSelectBack = NULL;
bool bDefeatedAllPlayers = false;
int giNormalDialogMBType = 0;
int gbFirstTimeThrough = 0;
int giTestDecomp = 0;
int giTestRead = 0;
int giTestBlit = 0;
// Unused. The intro flag stays clear.
int gbSkipIntro = 0;
// The map, radar and locator drawing paths all check gbAllBlack.
int gbAllBlack = 0;
// Both setup paths clear the direct connection flag.
int gbDirectConnect = 0;
int gbInCombat = 0;
// StartLocalPlayerTurn timestamps the music switch.
unsigned long giForceSwitchMusic = 0;
int gAdvDisposeLevel = ADV_RELEASE_GRAPHICS;
// Keep a network game running while its window is inactive.
int gbRemoteOn = 0;
// The lobby launch code distinguishes a network game from its host.
bool gbMPlayer = false;
bool gbMPlayerHost = false;
int giThisGamePos = 0;
// oldmain sets it before entering the adventure loop.
int gbGameInitialized = 0;
int gbShowHighScore = 0;
// ProcessDeselect drops/restores environment sounds around overview.
int gbLowMemory = 0;
// Unused. The low-memory
// page pointer and its acquisition flag stay clear.
void* gLowPage = NULL;
int gbLowPageGrabbed = 0;
// The loading screen draws up to twenty segments over loadbar.pcx.
Bitmap16Bit* loadBar = NULL;
CSprite* progDots = NULL;
int progressCount = 0;

static const int g_progressSegments = 20;
// Prevent nested sound polling.
int gbInPollSound = 0;
// SetupCDRom and the main menu use the result of SetupCDDrive.
int iCDRomErr = 0;
// EarlySetup initializes the managers and game data once.
int bEarlySetupDone = 0;
static int bForceCheckTimeEvent = 0;
int giNormalDialogStart = 0;

static const int g_dialogIconMaxTextWidth = 110;

// CalculateNormalDialogSize lays out at most two rows of four icons.
static const int g_dialogIconsPerRow = 4;
static const int g_dialogIconMaxRows =
    TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT / g_dialogIconsPerRow;

void openCampaignVideo()
{
    const int x = 0;
    const int y = 0;
    VideoOpen(VIDEO_ID_CREDITS, x, y, SCREEN_WIDTH, SCREEN_HEIGHT,
              1, false, true);
}

void DrawProgressCount()
{
    if (!progDots)
        return;
    for (int i = 0; i < progressCount; i++) {
        progDots->Draw(0, i, 0, 0,
                         progDots->GetWidth(),
                         progDots->GetHeight(),
                         gpWindowManager->screenBitmap,
                         395 + i * 18, 548, false, false);
    }
}

void IncProgressBar(bool bUpdate)
{
    if (!progDots)
        return;
    progressCount++;
    if (progressCount > g_progressSegments)
        progressCount = g_progressSegments;
    DrawProgressCount();
    if (bUpdate)
        gpWindowManager->UpdateScreen(395, 548, 358, 16);
}

void ShowProgressBar()
{
    if (!loadBar) {
        loadBar = ResourceManager::GetBitmap16(
            "loadbar.pcx");
        progDots = ResourceManager::GetSprite(
            "loadprog.def");
        progressCount = 0;
    }
    if (loadBar) {
        loadBar->Draw(0, 0, loadBar->GetWidth(),
                        loadBar->GetHeight(),
                        gpWindowManager->screenBitmap, 0, 0, false);
        DrawProgressCount();
        gpWindowManager->UpdateScreen();
    }
}

void UnloadProgressBar()
{
    if (loadBar)
        ResourceManager::Dispose(loadBar);
    if (progDots)
        ResourceManager::Dispose(progDots);
    progressCount = 0;
    progDots = NULL;
    loadBar = NULL;
}

// Never read.
// The third delay is initialized to 300 ms and never used.
void PollSound()
{
    const int slowCycleDelay = 200;
    const int fastCycleDelay = 110;
    const int unusedDelay = 300;
    const int remotePollDelay = 60;
    if (gbInPollSound)
        return;
    gbInPollSound = 1;
    gpMouseManager->CheckUpdate();
    if (GameTime::IsPast(glTimers[GLOBAL_COLOR_CYCLE_TIMER_SLOT])) {
        if (giCycleType == COLOR_CYCLE_COMBAT || giCycleType == COLOR_CYCLE_FAST)
            glTimers[GLOBAL_COLOR_CYCLE_TIMER_SLOT] = GameTime::Get() + fastCycleDelay;
        else
            glTimers[GLOBAL_COLOR_CYCLE_TIMER_SLOT] = GameTime::Get() + slowCycleDelay;
        if (ColorCyclingEnabled) {
            if (gpAdvManager->groundTileset[eTerrainWater]) {
                gpAdvManager->groundTileset[eTerrainWater]->ColorCycle(0xe5, 0xf0, -1);
                gpAdvManager->groundTileset[eTerrainWater]->ColorCycle(0xf2, 0xfd, -1);
            }
            if (gpAdvManager->groundTileset[eTerrainLava])
                gpAdvManager->groundTileset[eTerrainLava]->ColorCycle(0xf6, 0xfe, -1);
            if (gpAdvManager->riverTileset[eRiverClear]) {
                gpAdvManager->riverTileset[eRiverClear]->ColorCycle(0xb7, 0xc2, -1);
                gpAdvManager->riverTileset[eRiverClear]->ColorCycle(0xc3, 0xc8, -1);
            }
            if (gpAdvManager->riverTileset[eRiverMuddy]) {
                gpAdvManager->riverTileset[eRiverMuddy]->ColorCycle(0xe4, 0xef, -1);
                gpAdvManager->riverTileset[eRiverMuddy]->ColorCycle(0xb7, 0xbc, -1);
                gpAdvManager->riverTileset[eRiverMuddy]->ColorCycle(0xf0, 0xf5, -1);
            }
            if (gpAdvManager->riverTileset[eRiverLava])
                gpAdvManager->riverTileset[eRiverLava]->ColorCycle(0xf0, 0xf8, -1);
        }
    }
    if (GameTime::IsPast(glTimers[GLOBAL_REMOTE_POLL_TIMER_SLOT])) {
        glTimers[GLOBAL_REMOTE_POLL_TIMER_SLOT] = GameTime::Get() + remotePollDelay;
        PollRemote();
        g_turnDuration.CheckForWarning();
    }
    gbInPollSound = 0;
}

// Startup routines without a shared declaration.
bool initialize_creature_bank_traits();
static int InterpretCommandLine();
static void InitMainClasses();
bool InitializeCreatureAnimationTraitsTable();

static bool LoadGameData();
static void InitVars();
static int CheckMem();

static void InitMainClasses()
{
    gpExec = new executive;
    gpInputManager = new inputManager;
    gpMouseManager = new mouseManager;
    gpWindowManager = new heroWindowManager;
    gpSoundManager = new soundManager;
    gpHighScoreManager = new highScoreManager;
    gpGame = new game;
    gpAdvManager = new advManager;
    gpCombatManager = new combatManager;
    gpTownManager = new townManager;
    gpSearchArray = new searchArray;
    gpPhilAI = new philAI;
}

static void DeleteMainClasses()
{
    if (gpPhilAI)
        delete gpPhilAI;
    gpPhilAI = NULL;
    if (gpSearchArray)
        delete gpSearchArray;
    gpSearchArray = NULL;
    if (gpTownManager)
        delete gpTownManager;
    gpTownManager = NULL;
    if (gpCombatManager)
        delete gpCombatManager;
    gpCombatManager = NULL;
    if (gpAdvManager)
        delete gpAdvManager;
    gpAdvManager = NULL;
    if (gpGame)
        delete gpGame;
    gpGame = NULL;
    if (gpHighScoreManager)
        delete gpHighScoreManager;
    gpHighScoreManager = NULL;
    if (gpSoundManager)
        delete gpSoundManager;
    gpSoundManager = NULL;
    if (gpWindowManager)
        delete gpWindowManager;
    gpWindowManager = NULL;
    if (gpMouseManager)
        delete gpMouseManager;
    gpMouseManager = NULL;
    if (gpInputManager)
        delete gpInputManager;
    gpInputManager = NULL;
    if (gpExec)
        delete gpExec;
    gpExec = NULL;
}

// The Windows startup path shows the error before exiting.
static void EarlyShutdown(const char* cTitle, const char* cBody)
{
    MessageBoxA(hwndApp, cBody, cTitle, MB_ICONHAND);
    exit(0);
}

// A missing disc lets startup continue without CD access. Missing
// installation files stop the game.
static void SetupCDRom()
{
    int oldNoSound = gbNoSound;

    switch (iCDRomErr) {
    case CD_ROM_DRIVE_UNAVAILABLE:
        gpMouseManager->ShowPointer(false);
        gbNoSound = 1;
        if (giTCPHostStatus)
            NormalDialog((*GameText)[GENERAL_TEXT_CDROM_UNAVAILABLE], NORMAL_DIALOG_DEFAULT);
        gbNoCDRom = 1;
        break;

    case CD_ROM_DISC_MISSING:
    case CD_ROM_RESTORATION_OF_ERATHIA_DISC:
    case CD_ROM_ARMAGEDDONS_BLADE_DISC:
        gpMouseManager->ShowPointer(false);
        gbNoSound = 1;
        gbNoCDRom = 1;
        break;

    case CD_ROM_GAME_DIRECTORY_MISSING:
        EarlyShutdown(
            "Startup error",
            (*GameText)[GENERAL_TEXT_GAME_DIRECTORY_CHANGE_ERROR]);
        exit(0);
        // fall through

    case CD_ROM_DATA_FILES_MISSING:
        EarlyShutdown(
            "Startup error",
            (*GameText)[GENERAL_TEXT_GAME_DATA_NOT_FOUND]);
        exit(0);
    }

    gbNoSound = oldNoSound;
}

// Initialize enough of the game to interpret the command line before
// checking the disc and opening the video and sound archives.
int EarlySetup()
{
    bool desktopOk;
    ResourceManager::t_open_errors openResult;
    int i;

    logFile.InitLogFile();
    if (bEarlySetupDone)
        return 0;
    detect_current_install_level(".\\");
    InitMainClasses();
    desktopOk = GetDesktopInfo();
    ReadPrefs();
    if (!gConfig.wc.bFullScreen && !desktopOk) {
        gConfig.wc.bFullScreen = 1;
        WritePrefs();
    }
    ResourceManager::SetPath(
        ".\\DATA\\");
    if (!ResourceManager::Open(true, true, &openResult)) {
        if (openResult == ResourceManager::openErrorRequiredArchive)
            ShutDown("Files from Heroes III are missing.   " "Please reinstall Heroes III.");
        else
            ShutDown("Unable to initialize resources - possible disk problem.");
    }
    if (!LoadGameData())
        ShutDown("Initialization failed!");
    gpGame->worldMap.read_base_types();
    AI_initialize();
    if (!InterpretCommandLine())
        return 1;
    iCDRomErr = SetupCDDrive();
    if (!LoadAnimHeaders())
        ShutDown("Unable to initialize resources - possible disk problem.");
    if (!LoadSoundHeaders())
        ShutDown("Unable to initialize resources - possible disk problem.");
    if (!iCDRomErr) {
        for (i = 0; 1; i++) {
            if (i >= numAnim) {
                for (i = 0; 1; i++) {
                    if (i >= numAnim) {
                        iCDRomErr = CD_ROM_RESTORATION_OF_ERATHIA_DISC;
                        break;
                    }
                    if (!stricmp(AnimHeader[i].filename,
                                 "h3abab1.smk")) {
                        iCDRomErr = CD_ROM_ARMAGEDDONS_BLADE_DISC;
                        break;
                    }
                }
                break;
            }
            if (!stricmp(AnimHeader[i].filename,
                         "h3x2_rne1.smk"))
                break;
        }
    }

    button::click_sample = ResourceManager::GetSample(
        "button.wav");
    InitVars();
    bEarlySetupDone = 1;
    return 1;
}

void CreditsWait()
{
    // Never read. A sixth constant, a zeroed counter and a flag set
    // once.
    const int speed = 2;
    const int panelX = 460;
    const int panelY = 10;
    const int panelWidth = 328;
    const int panelHeight = 580;
    const int unused60 = 60;
    message msg;
    font* CreditsFont = ResourceManager::GetFont("Credits.fnt");
    int done = 0;
    int textHeight = CreditsFont->LineLength(Credits[0], panelWidth)
        * CreditsFont->fs.height;
    Bitmap16Bit* credits;
    Bitmap16Bit* background;
    int yOffset = 0;
    int startOffset = panelHeight;
    int endOffset = 0;
    int unusedCount = 0;
    bool unusedFlag = true;
    background = new Bitmap16Bit(panelWidth, panelHeight);
    if (!background)
        MemError();
    gpWindowManager->screenBitmap->Draw(
        panelX, panelY, gpWindowManager->screenBitmap->GetWidth(),
        gpWindowManager->screenBitmap->GetHeight(), background->GetMap(),
        0, 0, background->GetWidth(), background->GetHeight(),
        background->GetPitch(), true);
    credits = new Bitmap16Bit(panelWidth, textHeight + CreditsFont->fs.height);
    if (!credits)
        MemError();
    credits->FillRect(0, 0, credits->GetWidth(), credits->GetHeight(), 1);
    CreditsFont->DrawBoundedString(Credits[0], credits, 0, 0,
                                   credits->GetWidth(), credits->GetHeight(),
                                   font::TColor(font::CUSTOM_COLOR | 28),
                                   font::CENTER_JUSTIFIED
                                       | font::VERT_CENTER_JUSTIFIED);
    gpInputManager->Flush();
    if (VideoNeedsUpdate())
        VideoDrawRects();
    while (!done && VideoPlaying()) {
        PollSound();
        Process1WindowsMessage();
        msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            if (msg.codeX == KEYCODE_F4)
                break;
            // fall through
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            done = 1;
            break;
        }
        if (!done && VideoNeedsUpdate()) {
            background->Draw(0, 0, background->GetWidth(),
                             background->GetHeight(),
                             gpWindowManager->screenBitmap->GetMap(),
                             panelX, panelY, gpWindowManager->screenBitmap->GetWidth(),
                             gpWindowManager->screenBitmap->GetHeight(),
                             gpWindowManager->screenBitmap->GetPitch(), false);
            if (startOffset) {
                startOffset -= speed;
                int top = startOffset + panelY;
                credits->Draw(0, 0, panelWidth, panelHeight - startOffset,
                              gpWindowManager->screenBitmap->GetMap(), panelX,
                              top, gpWindowManager->screenBitmap->GetWidth(),
                              gpWindowManager->screenBitmap->GetHeight(),
                              gpWindowManager->screenBitmap->GetPitch(), true);
            } else if (yOffset < textHeight - panelHeight) {
                yOffset += speed;
                credits->Draw(0, yOffset, panelWidth, panelHeight,
                              gpWindowManager->screenBitmap->GetMap(),
                              panelX, panelY, gpWindowManager->screenBitmap->GetWidth(),
                              gpWindowManager->screenBitmap->GetHeight(),
                              gpWindowManager->screenBitmap->GetPitch(), true);
            } else if (endOffset <= panelHeight) {
                yOffset += speed;
                credits->Draw(0, yOffset, panelWidth,
                              panelHeight - (endOffset += speed),
                              gpWindowManager->screenBitmap->GetMap(),
                              panelX, panelY, gpWindowManager->screenBitmap->GetWidth(),
                              gpWindowManager->screenBitmap->GetHeight(),
                              gpWindowManager->screenBitmap->GetPitch(), true);
                if (endOffset > panelHeight / 4)
                    smallFont->DrawBoundedString(
                        Credits[1], gpWindowManager->screenBitmap, panelX, panelY,
                        panelWidth, panelHeight, font::CHAT, font::BOTTOM_JUSTIFIED);
            } else {
                done = 1;
            }
            gpWindowManager->UpdateScreen(panelX, panelY, panelWidth, panelHeight);
            VideoDrawRects();
        }
    }

    delete credits;
    delete background;
    ResourceManager::Dispose(CreditsFont);
}

// Repaint the menu background before and after the credits scroll.
void ShowCredits()
{
    VideoDrawCurrentFrame();
    mainBack->Draw(0, 0, mainBack->GetWidth(), mainBack->GetHeight(),
                   gpWindowManager->screenBitmap, 460, 0, false);
    CreditsWait();
    VideoDrawCurrentFrame();
    mainBack->Draw(0, 0, mainBack->GetWidth(), mainBack->GetHeight(),
                   gpWindowManager->screenBitmap, 460, 0, false);
}

// Draw the named frame around the movie.
void ShowBorderedMovie(int videoId, const char* frameName)
{
    bool done = false;
    message msg;
    Bitmap16Bit* frame = ResourceManager::GetBitmap16(frameName);

    VideoOpen(videoId, 80, 187, 0, 0, 0, false, true);
    frame->Draw(0, 0, frame->GetWidth(), frame->GetHeight(),
                gpWindowManager->screenBitmap, 0, 0, false);
    VideoNextFrame();
    gpInputManager->Flush();
    gpWindowManager->UpdateScreen();

    while (!done && VideoPlaying()) {
        Process1WindowsMessage();
        msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            if (msg.codeX == KEYCODE_F4)
                break;
            // fall through
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            if (!gbFirstTimeThrough)
                done = true;
            break;
        }
        if (!done && VideoNeedsUpdate())
            VideoDrawRects();
    }

    VideoClose();
    ResourceManager::Dispose(frame);
}

void LostGame()
{
    bool done = false;
    message msg;
    VideoOpen(VIDEO_ID_LOSE_GAME, 0, 0, 0, 0, 0, true, true);
    gpSoundManager->StartMP3("UltimateLose", MILES_PLAY_ONCE);
    for (int i = 0; i < 3; i++) {
        Sleep(500);
        gpSoundManager->service_sounds();
    }
    gpInputManager->Flush();
    if (VideoNeedsUpdate())
        VideoDrawRects();
    while (!done && VideoPlaying()) {
        Process1WindowsMessage();
        msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            if (msg.codeX == KEYCODE_F4)
                break;
            // fall through
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            if (!gbFirstTimeThrough)
                done = true;
            break;
        }
        if (!done && VideoNeedsUpdate())
            VideoDrawRects();
    }

    VideoClose();
    gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
    int status;
    do {
        gpSoundManager->service_sounds();
        Sleep(100);
        status = AIL_stream_status(MP3stream);
    } while (MP3stream && !done && status == SMP_PLAYING);
}

// oldmain formats the completed game's turn count here.
char gcWinText[300];

// A campaign map can already have a score when the player starts it.
// Ordinary defeat and victory set giEndSequence to 0 and 1.
const int g_gameResultCampaignMapScored = 2;

// A network game waits until the other players are ready.
// A campaign victory saves the scenario before its closing movie.
void WaitForReadyToPlayMsg();
bool SaveGame(bool bCampaignWinMode);
static void ShowCongrats(int hsType);

static int DoNewGame();
static bool DoCampaignWindow();
static bool DoCampaignWindow(bool newGame, int campaignSet);
static int DoSinglePlayerWindow();
static int DoMultiPlayerWindow();
static int DoLoadGame();
static int PickLoadGame();

// Cancelling the brief returns to the chooser. Cancelling the chooser
// leaves the campaign. Each window closes before the next one opens.
static bool DoCampaignWindow(bool newGame, int campaignSet)
{
    gbInCampaign = true;
    while (1) {
        {
            TCampaignWindow campaignWindow(newGame, campaignSet);
            campaignWindow.DoModal();
        }
        openCampaignVideo();
        VideoPause();
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
            return false;
        {
            TCampaignBrief campaignBrief(newGame, false);
            campaignBrief.DoModal();
        }
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL)
            return true;
    }
    // Unreachable. The loop never falls out.
    return gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL;
}

// The menu can start, load or restart a game. Only restart preserves
// the players and restores their choices after resetting the game.
// A previously scored campaign map goes directly to the ending sequence.
int oldmain()
{
    int command = NO_GAME_COMMAND;

    if (gpExec->InitSystem())
        ShutDown("Initialization failed!");

    KBChangeMenu(gDefaultMenu);

    gGamePalette = ResourceManager::GetPalette("game.pal");
    gPlayerPalette = ResourceManager::GetPalette("Players.pal");
    gPlayerPalette24 = ResourceManager::GetPalette24("Players.pal");

    tinyFont = ResourceManager::GetFont("tiny.fnt");
    smallFont = ResourceManager::GetFont("smalfont.fnt");
    medFont = ResourceManager::GetFont("medfont.fnt");
    bigFont = ResourceManager::GetFont("bigfont.fnt");
    caligFont = ResourceManager::GetFont("Calli10R.fnt");

    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);
    SetupCDRom();

    if (gpSoundManager->Open(-1))
        ShutDown((*GameText)[GENERAL_TEXT_SOUND_INITIALIZATION_ERROR]);

    if (giDebugLevel < 9)
        CheckMem();
    if (giDebugLevel > 0)
        GlobalTimer.enable();

    for (int i = 0; i < kNumPlayers; ++i) {
        gpGame->player[i].Init();
    }

    g_lobbyLaunched = TestIfLobbyLaunched();
    if (g_lobbyLaunched) {
        logFile.Log("We were launched by a DirectPlay lobby!!!");
    } else {
        delete pDPlay;
        pDPlay = NULL;
    }
    chatMan.Init();

    if (gbFirstTimeThrough && !gbNoCDRom) {
        gConfig.PreferBink = 0;
        VideoPlay(VIDEO_ID_BINK_TEST, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

        float numerator;
        float limit;
        numerator = static_cast<float>(BinkSummary.TotalDecompTime * 100);
        giTestDecomp = static_cast<int>(
            numerator / static_cast<float>(BinkSummary.TotalTime));
        numerator = static_cast<float>(BinkSummary.TotalBlitTime * 100);
        giTestBlit = static_cast<int>(
            numerator / static_cast<float>(BinkSummary.TotalTime));
        numerator = static_cast<float>(BinkSummary.TotalReadTime * 100);
        giTestRead = static_cast<int>(
            numerator / static_cast<float>(BinkSummary.TotalTime));
        limit = static_cast<float>(
            1000 * (BinkSummary.TotalFrames / BinkSummary.FrameRate) + 500);

        if (static_cast<float>(BinkSummary.TotalTime) <= limit
            && giTestDecomp < 40
            && giTestBlit < 25
            && giTestRead < 10)
            gConfig.PreferBink = 1;

        if (g_lobbyLaunched)
            WritePrefs();
    }

    gpWindowManager->screenBitmap->FillRect(
        0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    gpWindowManager->UpdateScreen();

    if (!g_lobbyLaunched) {
        gpMouseManager->HidePointer();
        if (giShowIntro || gbFirstTimeThrough) {
            if (VideoPlay(VIDEO_ID_3DO_LOGO, 0, 0,
                          SCREEN_WIDTH, SCREEN_HEIGHT)
                && VideoPlay(VIDEO_ID_NWC_LOGO, 0, 0,
                             SCREEN_WIDTH, SCREEN_HEIGHT)) {
                ShowBorderedMovie(
                    VIDEO_ID_H3_INTRO,
                    "introrim.pcx");
            }
        }

        if (gbFirstTimeThrough) {
            gbFirstTimeThrough = 0;
            WritePrefs();
        }
    }

    if (gpHighScoreManager->Open(-1))
        ShutDown("Initialization failed!");

    gpMouseManager->ShowPointer(false);

    int done = 0;
    while (!done) {
        // Cancelling setup returns here without testing done. The game-over
        // path goes back through the test.
    mainMenu:
        if (!mainBack) {
            mainBack = ResourceManager::GetBitmap16(
                "mainmenu.pcx");
            g_gameSelectBack = ResourceManager::GetBitmap16(
                "GamSelBk.pcx");
            openCampaignVideo();
        }
        VideoNextFrame();
        VideoDrawCurrentFrame();
        g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                             g_gameSelectBack->GetHeight(),
                             gpWindowManager->screenBitmap, 0, 0, false);
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                                   mouseManager::DEFAULT_SET);
        if (gGameCommand != TMainMenu::QUIT_ID)
            gpWindowManager->colorCyclingOn = 1;

        if (g_lobbyLaunched) {
            bForceCheckTimeEvent = 1;
            gpWindowManager->UpdateScreen();
            VideoPause();
            if (!LobbyLaunchConnect()) {
                RemoteCleanup();
                NormalDialog((*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
                             NORMAL_DIALOG_DEFAULT);
                done = 1;
            } else if (pDPlay && pDPlay->IsHost()) {
                VideoResume();
                {
                    TMainMenu main_menu;
                    main_menu.DoModal();
                }
                VideoPause();

                if (gpWindowManager->dialogReturn
                    == TMainMenu::LOAD_GAME_ID) {
                    gpWindowManager->dialogReturn = DIALOG_RETURN_NONE;
                    if (!PickLoadGame())
                        done = 1;
                    else
                        VideoResume();
                } else if (gpWindowManager->dialogReturn
                           == TMainMenu::NEW_GAME_ID) {
                    gpWindowManager->dialogReturn = DIALOG_RETURN_NONE;
                    if (!DoSinglePlayerWindow())
                        done = 1;
                    else
                        VideoResume();
                } else {
                    done = 1;
                }
            } else {
                if (!DoSinglePlayerWindow())
                    done = 1;
                else
                    VideoResume();
            }
        } else if (gGameCommand != NO_GAME_COMMAND
                   && gGameCommand != TMainMenu::MAIN_MENU_ID) {
            command = gGameCommand;
            gGameCommand = NO_GAME_COMMAND;
        } else {
            gbInSetupDialog = 1;
            {
                TMainMenu main_menu;
                main_menu.DoModal();
            }
            gbInSetupDialog = 0;
            command = gpWindowManager->dialogReturn;
        }

        switch (command) {
        case TMainMenu::NEW_GAME_ID: {
            if (!DoNewGame())
                goto mainMenu;
            break;
        }

        case TMainMenu::LOAD_GAME_ID: {
            if (!DoLoadGame())
                goto mainMenu;
            bForceCheckTimeEvent = 0;
            break;
        }

        case TMainMenu::RESTART_ID: {
            gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
            ShowProgressBar();
            IncProgressBar(true);

            playerData playerSave[kNumPlayers];
            TTownType alignment[kNumPlayers];
            for (int i = 0; i < kNumPlayers; ++i)
                playerSave[i] = gpGame->player[i];

            memcpy(alignment, gpGame->sSetup.alignment, sizeof(alignment));

            if (gbInCampaign)
                gpGame->ResetGame(gpGame->sSetup.difficulty,
                                  gpGame->sCampaign.get_scenario_id(),
                                  &gpGame->sMapHeader);
            else
                gpGame->ResetGame(gpGame->sSetup.difficulty, 0, NULL);

            if (gbInCampaign) {
                // Retail bug: the temporary string dies before the header
                // constructor runs. Its c_str() can dangle when the copy
                // does not share the campaign's buffer.
                const char* campaignFilename =
                    gpGame->sCampaign.get_file_name().c_str();
                t_campaign_header campaignHeader(
                    campaignFilename);
                int briefingChoice = gpGame->sCampaign.get_bonus_choice();
                int currentMap = gpGame->sCampaign.get_scenario_id();
                // Retail bug: a missing campaign file goes unnoticed here.
                // The header then holds no scenarios and the next lookup
                // crashes the game.
                campaignHeader.open();
                gpGame->sCampaign.start_scenario(briefingChoice);
                int playerPos =
                    campaignHeader.get_starting_position(currentMap, briefingChoice);
                gpGame->player[playerPos].isHuman = true;
                gpGame->player[playerPos].isLocal = true;
                giThisGamePos = playerPos;
                IncProgressBar(true);
                gpGame->SetupFirstPlayer();
                campaignHeader.start_scenario(currentMap, briefingChoice);
            } else {
                for (int j = 0; j < kNumPlayers; ++j) {
                    if (gpGame->sMapHeader.PlayerSlotAttributes[j]
                            .legal_alignments
                        & (1 << alignment[j])) {
                        gpGame->sSetup.alignment[j] = alignment[j];
                        playerHeroFaces[j] = gpGame->sSetup.startingHero[j];
                    }
                    strcpy(gpGame->player[j].cName, playerSave[j].cName);
                    gpGame->player[j].isLocal = playerSave[j].isLocal;
                    gpGame->player[j].isHuman = playerSave[j].isHuman;
                    ArtifactGoldResource[j] = gpGame->sSetup.startingBonus[j];
                }

                IncProgressBar(true);
                gpGame->SetupFirstPlayer();
                gpGame->NewMap(gpGame->sSetup.m_path, gpGame->sSetup.cFilename,
                               playerHeroFaces, gpGame->iGameType);
            }
            IncProgressBar(true);
            IncProgressBar(true);
            break;
        }

        case TMainMenu::HIGH_SCORE_ID:
            VideoPause();
            gpHighScoreManager->ViewHiScore();
            VideoResume();
            VideoRestart();
            g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                                   g_gameSelectBack->GetHeight(),
                                   gpWindowManager->screenBitmap, 0, 0, false);
            goto mainMenu;

        case TMainMenu::CREDITS_ID:
            ShowCredits();
            goto mainMenu;

        case TMainMenu::QUIT_ID:
            done = 1;
            break;
            // Unhandled commands fall through to cleanup.
        }

        ResourceManager::Dispose(mainBack);
        mainBack = NULL;
        ResourceManager::Dispose(g_gameSelectBack);
        g_gameSelectBack = NULL;
        VideoClose();

        if (!done) {
        runGame:
            gpWindowManager->colorCyclingOn = 1;
            ComputeAdvNetControl();
            gbGameInitialized = 1;
            gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);

            if (gbInCampaign) {
                // Never read. The game reads both indices
                // but only uses the current map.
                int currentCampaign = gpGame->sCampaign.getCurrentCampaign();
                int currentMap = gpGame->sCampaign.get_scenario_id();
                if (gpGame->sCampaign.get_scenario(currentMap).m_completed) {
                    progressCount = g_progressSegments;
                    ShowProgressBar();
                    giEndSequence = g_gameResultCampaignMapScored;
                    UnloadProgressBar();
                    // An already scored map skips the gbGameOver test.
                    goto gameOver;
                }
            }

            if (gpExec->AddManager(gpAdvManager, APPEND_PRIORITY))
                ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
            UnloadProgressBar();

            if (gbRemoteOn) {
                WaitForReadyToPlayMsg();
                gpGame->GetLocalPlayer()->quickCombat = gConfig.QuickCombat;
                TransmitRemoteData(&CCombatTypeMsg(gConfig.QuickCombat),
                                   NET_MESSAGE_RECIPIENT_ALL, false, true);
            }

            if (command == TMainMenu::NEW_GAME_ID
                || command == TMainMenu::RESTART_ID
                || bForceCheckTimeEvent) {
                bForceCheckTimeEvent = 0;
                launch_sample(
                    "newday.wav",
                    CALENDAR_SAMPLE_TIMEOUT_MS);
                gpGame->CheckForTimeEvent();
                gpGame->CheckForTownEvent();
            }

            g_turnDuration.Start();
            gpExec->MainLoop();
            gpSoundManager->m_playSounds = 1;
            gbGoSolo = false;
            gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);
            gpExec->RemoveManager(gpAdvManager);
            gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);

            if (gGameCommand != TMainMenu::RESTART_ID)
                RemoteCleanup();
            if (g_lobbyLaunched)
                done = 1;
        }

        if (gbGameOver) {
        gameOver:
            RemoteCleanup();
            bShowIt = 1;
            gpMouseManager->SetPointer(
                mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
            sprintf(gcWinText, (*GameText)[GENERAL_TEXT_CAMPAIGN_COMPLETE_FORMAT],
                    gpGame->get_current_turn());

            if (!giEndSequence) {
                LostGame();
            } else if (gbInCampaign) {
                t_campaign_state& campaign = gpGame->sCampaign;

                if (giEndSequence != g_gameResultCampaignMapScored) {
                    t_campaign_header campaignHeader(
                        campaign.get_file_name().c_str());
                    // Retail bug: a missing campaign file goes unnoticed
                    // here too. The win is saved, then show_epilog crashes
                    // the game.
                    campaignHeader.open();
                    // The epilogue keeps the original reference.
                    gpGame->sCampaign.set_won(campaignHeader);
                    SaveGame(true);
                    campaign.show_epilog(campaignHeader);
                    if ((campaign.getCurrentCampaign() == CAMPAIGN_GOOD3
                         && campaign.campaign_won())
                        || (campaign.getCurrentCampaign() == CAMPAIGN_FINAL
                            && campaign.campaign_won())) {
                        if (campaign.getCurrentCampaign() == CAMPAIGN_GOOD3)
                            ShowBorderedMovie(
                                VIDEO_ID_ENDGAME,
                                "IntroRim.pcx");
                        ShowCongrats(SCORE_CAMPAIGN);
                        if (gbShowHighScore) {
                            gbShowHighScore = 0;
                            gpHighScoreManager->ViewHiScore();
                        }
                        gbInCampaign = gbGameOver = false;
                        continue;
                    }
                }

                int campaignSet;
                if (campaign.getCurrentCampaign() < CAMPAIGN_AB)
                    campaignSet = TCampaignWindow::CAMPAIGN_SET_ROE;
                else if (campaign.getCurrentCampaign() < CAMPAIGN_CRAG)
                    campaignSet = TCampaignWindow::CAMPAIGN_SET_AB;
                else
                    campaignSet = TCampaignWindow::CAMPAIGN_SET_SOD;

                if (campaign.campaign_won()
                    && giEndSequence
                           != g_gameResultCampaignMapScored) {
                    ShowCongrats(SCORE_CAMPAIGN);
                    if (gbShowHighScore) {
                        gbShowHighScore = 0;
                        gpHighScoreManager->ViewHiScore();
                    }
                    if (campaign.getCurrentCampaign() != CAMPAIGN_CUSTOM) {
                        if (DoCampaignWindow(false, campaignSet)) {
                            gbGameOver = 0;
                            bForceCheckTimeEvent = 1;
                            goto runGame;
                        }
                    }
                } else {
                    // Only this path retries based on the dialog result.
                    if (giEndSequence == g_gameResultCampaignMapScored
                        && campaign.campaign_won()) {
                        if (campaign.getCurrentCampaign() != CAMPAIGN_CUSTOM) {
                            DoCampaignWindow(false, campaignSet);
                        }
                    } else {
                        TCampaignBrief campaignBrief(false, false);
                        campaignBrief.DoModal();
                    }

                    if (gpWindowManager->dialogReturn
                        != DIALOG_RETURN_CANCEL) {
                        gbGameOver = 0;
                        bForceCheckTimeEvent = 1;
                        goto runGame;
                    }
                }
            } else {
                ShowCongrats(SCORE_STANDARD);
                if (!gbShowHighScore)
                    gpWindowManager->colorCyclingOn = 1;
                else
                    gpSoundManager->StartMP3(
                        "Win Scenario");
            }

            gbGameOver = 0;
            if (gbShowHighScore) {
                gbShowHighScore = 0;
                gpHighScoreManager->ViewHiScore();
            }
        }

        if (gbRemoteOn)
            done = 1;
    }

    ShutDown(NULL);
    return 0;
}

// The chooser returns to the campaign video after a cancelled set.
// The custom campaign window instead opens the brief directly.
static bool DoCampaignWindow()
{
    bool exitCampaigns = false;

    g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                         g_gameSelectBack->GetHeight(),
                         gpWindowManager->screenBitmap, 0, 0, false);

    do {
        {
            t_campaign_type_window campaignSetWindow;
            campaignSetWindow.DoModal();
        }

        switch (gpWindowManager->dialogReturn) {
        case DIALOG_RETURN_CANCEL:
            exitCampaigns = true;
            break;

        case t_campaign_type_window::CAMPAIGN_SET_SOD_ID: {
            VideoPause();
            if (DoCampaignWindow(true, TCampaignWindow::CAMPAIGN_SET_SOD))
                return true;
            openCampaignVideo();
            break;
        }

        case t_campaign_type_window::CAMPAIGN_SET_AB_ID: {
            VideoPause();
            if (DoCampaignWindow(true, TCampaignWindow::CAMPAIGN_SET_AB))
                return true;
            openCampaignVideo();
            break;
        }

        case t_campaign_type_window::CAMPAIGN_SET_ROE_ID: {
            VideoPause();
            if (DoCampaignWindow(true, TCampaignWindow::CAMPAIGN_SET_ROE))
                return true;
            openCampaignVideo();
            break;
        }

        case t_campaign_type_window::CUSTOM_CAMPAIGN_ID: {
            VideoPause();
            t_custom_campaign_window customCampaignWindow;
            customCampaignWindow.DoModal(false);
            if (gpWindowManager->dialogReturn) {
                gbInCampaign = true;
                TCampaignBrief campaignBrief(true, false);
                campaignBrief.DoModal();
                if (gpWindowManager->dialogReturn
                    != DIALOG_RETURN_CANCEL)
                    return true;
                gbInCampaign = false;
            }
            break;
        }
        }

        VideoResume();
        VideoRestart();
        g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                             g_gameSelectBack->GetHeight(),
                             gpWindowManager->screenBitmap, 0, 0, false);
    } while (!exitCampaigns);

    return false;
}

// The game type window closes before setup begins.
static int DoNewGame()
{
    gbInSetupDialog = 1;
    gbInCampaign = false;
    iMPExtendedType = MP_TYPE_RESET;
    iMPBaseType = MP_TYPE_RESET;
    giNumHumanPlayers = 1;
    gbWaitForRemoteReceive = 0;
    gbDirectConnect = 0;
    gpGame->is_tutorial = false;
    giSetupGameType = 0;

    g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                         g_gameSelectBack->GetHeight(),
                         gpWindowManager->screenBitmap, 0, 0, false);

    bool exitNewGame = false;
    while (!exitNewGame) {
        {
            TGameTypeWindow game_type_window(false);
            game_type_window.DoModal();
        }

        if (gpWindowManager->dialogReturn != TGameTypeWindow::QUIT_ID
            && gpWindowManager->dialogReturn != TGameTypeWindow::CAMPAIGN_ID)
            VideoPause();

        switch (static_cast<short>(gpWindowManager->dialogReturn)) {
        case TGameTypeWindow::SINGLE_ID:
            if (DoSinglePlayerWindow())
                exitNewGame = true;
            break;

        case TGameTypeWindow::CAMPAIGN_ID:
            if (DoCampaignWindow())
                exitNewGame = true;
            else
                gbInCampaign = false;
            break;

        case TGameTypeWindow::MULTIPLAYER_ID:
            if (DoMultiPlayerWindow()
                && DoSinglePlayerWindow())
                exitNewGame = true;
            break;

        case TGameTypeWindow::TUTORIAL_ID: {
            gpGame->is_tutorial = true;
            gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
            ShowProgressBar();
            IncProgressBar(true);

            strcpy(gpGame->sSetup.m_path,
                   "maps");
            strcpy(gpGame->sSetup.cFilename,
                   "tutorial.tut");
            gConfig.bCombatShowMouseHex = 1;
            gConfig.iCombatGridLevel = 1;

            gpGame->ResetGame(0, 0, NULL);
            IncProgressBar(true);

            gpGame->player[0].isLocal = true;
            gpGame->player[0].isHuman = true;
            strcpy(gpGame->player[0].cName, gConfig.cNetName);

            for (int i = 0; i < kNumPlayers; ++i) {
                ArtifactGoldResource[i] = NEW_MAP_BONUS_RANDOM;
                gpGame->sSetup.startingBonus[i] = NEW_MAP_BONUS_RANDOM;
                gpGame->sSetup.startingHero[i] = eHeroNone;
            }
            gpGame->sSetup.turnDuration = TURN_DURATION_UNLIMITED;
            giThisGamePos = 0;
            gpGame->SetupFirstPlayer();

            if (!gpGame->NewMap(gpGame->sSetup.m_path,
                                gpGame->sSetup.cFilename, NULL, GAME_TYPE_DEFAULT)) {
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                NormalDialog((*GameText)[GENERAL_TEXT_TUTORIAL_MAP_MISSING],
                             NORMAL_DIALOG_DEFAULT);
                break;
            }
            IncProgressBar(true);
            IncProgressBar(true);
            exitNewGame = true;
            break;
        }

        case TGameTypeWindow::QUIT_ID:
            VideoRestart();
            exitNewGame = true;
            break;
        }

        if (!exitNewGame) {
            VideoResume();
            VideoRestart();
            g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                                 g_gameSelectBack->GetHeight(),
                                 gpWindowManager->screenBitmap,
                                 0, 0, false);
        }
    }

    gbInSetupDialog = 0;
    return gpWindowManager->dialogReturn != TGameTypeWindow::QUIT_ID;
}

// Debug only. The incompatible-format report appears only in the debug
// build.
static int DoSinglePlayerWindow()
{
    // Never read. Both Cancel and a successful selection set done.
    // Neither path reads it.
    bool done = false;
    gpGame->is_tutorial = false;
    {
        TSingleSelectionWindow singleSelectionWindow(0);
        singleSelectionWindow.DoModal(false);
    }

    switch (gpWindowManager->dialogReturn) {
    case DIALOG_RETURN_OK:
        if (!gpGame->sMapHeader.Get(gpGame->sSetup.m_path,
                                    gpGame->sSetup.cFilename, 0)
            && gpGame->sMapHeader.minNumHumanPlayers <= giNumHumanPlayers) {
#ifdef _DEBUG
            if (gpGame->sMapHeader.iVersion != MAP_FORMAT_SHADOW_OF_DEATH
                && gpGame->sMapHeader.iVersion
                       != MAP_FORMAT_RESTORATION_OF_ERATHIA
                && gpGame->sMapHeader.iVersion
                       != MAP_FORMAT_ARMAGEDDONS_BLADE) {
                char message[1024];
                sprintf(message,
                        "The map '%s' has an incompatible format.\n"
                        "The map file's format is version %d, but this "
                        "version of the game loads only version %d maps.",
                        gpGame->sSetup.cFilename,
                        gpGame->sMapHeader.iVersion,
                        MAP_FORMAT_SHADOW_OF_DEATH);
                MessageBoxA(hwndApp, message, "DoSingleSelectionWindow",
                            MB_OK);
            }
#endif
            strcpy(gMapName, gpGame->sSetup.cFilename);
            done = true;
        }
        break;

    case DIALOG_RETURN_CANCEL:
        done = true;
        break;
    }

    return gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL;
}

static int DoMultiPlayerWindow()
{
    // Never read. Both replies set the same unused flag.
    bool done = false;
    {
        TMultiPlayerWindow multi_player_window;
        multi_player_window.DoModal(false);
    }

    switch (gpWindowManager->dialogReturn) {
    case DIALOG_RETURN_OK:
        done = true;
        break;

    case DIALOG_RETURN_CANCEL:
        done = true;
        break;
    }

    return gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL;
}

// A cancelled choice returns to the game type window. Cancel or Quit
// in the game type window returns to the main menu.
static int DoLoadGame()
{
    gbInSetupDialog = 1;
    gbInCampaign = false;
    iMPExtendedType = MP_TYPE_RESET;
    iMPBaseType = MP_TYPE_RESET;
    giNumHumanPlayers = 1;
    gbWaitForRemoteReceive = 0;
    gbDirectConnect = 0;
    gpGame->is_tutorial = false;
    giSetupGameType = 1;

    g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                         g_gameSelectBack->GetHeight(),
                         gpWindowManager->screenBitmap, 0, 0, false);

    bool exitLoadGame = false;
    while (!exitLoadGame) {
        {
            TGameTypeWindow game_type_window(true);
            game_type_window.DoModal();
        }

        if (gpWindowManager->dialogReturn != TGameTypeWindow::QUIT_ID)
            VideoPause();

        switch (static_cast<short>(gpWindowManager->dialogReturn)) {
        case TGameTypeWindow::SINGLE_ID:
            if (PickLoadGame())
                exitLoadGame = true;
            break;

        case TGameTypeWindow::CAMPAIGN_ID:
            if (PickLoadGame()) {
                gbInCampaign = true;
                exitLoadGame = true;
            }
            break;

        case TGameTypeWindow::MULTIPLAYER_ID:
            if (DoMultiPlayerWindow() && PickLoadGame())
                exitLoadGame = true;
            break;

        case TGameTypeWindow::TUTORIAL_ID:
            gpGame->is_tutorial = true;
            if (PickLoadGame())
                exitLoadGame = true;
            break;

        case TGameTypeWindow::QUIT_ID:
        case DIALOG_RETURN_CANCEL:
            VideoRestart();
            exitLoadGame = true;
            break;
        }

        if (!exitLoadGame) {
            VideoResume();
            VideoRestart();
            g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                                 g_gameSelectBack->GetHeight(),
                                 gpWindowManager->screenBitmap,
                                 0, 0, false);
        }
    }

    gbInSetupDialog = 0;
    return gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL
        && gpWindowManager->dialogReturn != TGameTypeWindow::QUIT_ID;
}

static int PickLoadGame()
{
    {
        TSingleSelectionWindow single_selection_window(SINGLE_SELECTION_LOAD_GAME);
        single_selection_window.DoModal(false);
    }
    // Every reply except Cancel accepts the selection.
    switch (gpWindowManager->dialogReturn) {
    case DIALOG_RETURN_CANCEL:
        break;
    default:
        return 1;
    }
    return 0;
}

// Never called. Copy one command-line token into the TCP host address.
void ReadTCPAddressArgument(const char* argument)
{
    int i = 0;
    while (argument[i] != ' ' && argument[i] != 0) {
        gcTCPAddress[i] = argument[i];
        i++;
    }
    gcTCPAddress[i] = 0;
}

// Read the intro and sound options, enable developer menus for
// /NWCGRAIL and show usage on request.
static int InterpretCommandLine()
{
    int i;
    int showUsage;
    int length;

    gbMPlayer = false;
    gbUseWaveout = 0;
    giDebugLevel = 0;
    gbNoSound = 0;
    giScreenScroll = 1;
    giLimitPlayer = 0;
    gbBlackoutPlayer = 1;
    showUsage = 0;
    strcpy(gMapName, (*GameText)[GENERAL_TEXT_DEFAULT_MAP_FILENAME]);
    length = strlen(gcCommandLine);
    strupr(gcCommandLine);
    for (i = 0; i < length; i++) {
        if (gcCommandLine[i] == ' ' && i + 1 < length
            && (gcCommandLine[i + 1] == '?' || gcCommandLine[i + 1] == 'h'
                || gcCommandLine[i + 1] == 'H'))
            showUsage = 1;
        if (gcCommandLine[i] == '/' && i + 1 < length) {
            switch (toupper(gcCommandLine[i + 1])) {
            case 'N':  // /NWCGRAIL enables the cheat menus.
                if (i + 8 < length
                    && toupper(gcCommandLine[i + 2]) == 'W'
                    && toupper(gcCommandLine[i + 3]) == 'C'
                    && toupper(gcCommandLine[i + 4]) == 'G'
                    && toupper(gcCommandLine[i + 5]) == 'R'
                    && toupper(gcCommandLine[i + 6]) == 'A'
                    && toupper(gcCommandLine[i + 7]) == 'I'
                    && toupper(gcCommandLine[i + 8]) == 'L')
                    gbCheatMenus = 1;
                break;
            case 'S':
                if (i + 2 < length)
                    gbNoSound = 1 - (gcCommandLine[i + 2] - '0');
                break;
            case 'I':
                if (i + 2 < length)
                    giShowIntro = gcCommandLine[i + 2] - '0';
                break;
            // Debug only. The /P debug level and the /K switch that hosts
            // sessions without DirectPlay keep-alives.
#ifdef _DEBUG
            case 'P':
                if (i + 2 < length)
                    giDebugLevel = gcCommandLine[i + 2] - '0';
                break;
            case 'K':
                gbKeepAlive = false;
                break;
#endif
            }
        }
    }
    if (showUsage)
        ShutDown((*GameText)[GENERAL_TEXT_COMMAND_LINE_HELP]);
    return 1;
}

// Nested dialogs save and restore the selected choice.
static int g_normalDialogReturnValue;

int NullHandler(message& msg)
{
    return 1;
}

int gbFunctionComplete;

static int WaitHandler(message& msg)
{
    int exitDialog = 0;

    gbFunctionComplete = 1;
    PollSound();
    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_CLOSE:
            case DIALOG_RETURN_CANCEL:
            case DIALOG_RETURN_OK:
                gbFunctionComplete = 0;
                exitDialog = 1;
                break;
            }
            break;
        }
    }
    if (exitDialog) {
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        msg.id = MESSAGE_WIDGET;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Pick a default answer when the dialog is forced to close.
// Choice dialogs select one of the two answers at random.
int ExitNormalDialog(message& msg)
{
    switch (giNormalDialogMBType) {
    case NORMAL_DIALOG_DEFAULT:
    case NORMAL_DIALOG_WAIT_OK:
        gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
        break;
    case NORMAL_DIALOG_YESNO:
        gpWindowManager->dialogReturn = DIALOG_RETURN_DECLINE;
        break;
    case NORMAL_DIALOG_CHOOSE:
    case NORMAL_DIALOG_CHOOSE_OPTIONAL:
        if (rand() % 2 == 0)
            gpWindowManager->dialogReturn = DIALOG_RETURN_CHOICE_1;
        else
            gpWindowManager->dialogReturn = DIALOG_RETURN_CHOICE_2;
        break;
    default:
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        break;
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeY = widget::WIDGET_END_DIALOG;
    msg.codeX = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

// Retail bug: both timeout paths store the remaining duration where
// EventWindowHandler expects an absolute deadline. A dialog can expire
// immediately even when part of its fifteen seconds remains.
int NormalDialogHandler(message& msg)
{
    if (gpAdvManager && gpAdvManager->advWindow)
        gpAdvManager->advWindow->animate_bottom_view(true);
    if (!giDialogTimeout && g_turnDuration.IsExpired()) {
        if (GameTime::ElapsedSince(giNormalDialogStart) < DIALOG_TIMEOUT_MS)
            giDialogTimeout = DIALOG_TIMEOUT_MS
                - GameTime::ElapsedSince(giNormalDialogStart);
        else
            return ExitNormalDialog(msg);
    }
    if (gbRemoteOn && !giDialogTimeout) {
        bool msgReceived = false;
        if (pDPlay) {
            CNetMsgHandler* handler = pDPlay->GetNetMsgHandler();
            if (handler) {
                handler->CheckHandleNet(true, &msgReceived);
                if (msgReceived && handler->GetAbortPopupMsg()) {
                    if (GameTime::ElapsedSince(giNormalDialogStart)
                            < DIALOG_TIMEOUT_MS)
                        giDialogTimeout = DIALOG_TIMEOUT_MS
                            - GameTime::ElapsedSince(giNormalDialogStart);
                    else
                        return ExitNormalDialog(msg);
                }
            }
        }
    }
    return EventWindowHandler(msg);
}

type_normal_dialog_frame::type_normal_dialog_frame(
    long _x, long _y, long _w, long _h, long _id,
    EGameResource _resource, long _qualifier)
    : coloredBorderFrame(_x, _y, _w, _h, _id,
                         gGamePalette->Palette[SELECTION_COLOR],
                         widget::COLORED_BORDER)
{
    m_resource = _resource;
    m_qualifier = _qualifier;
}

// Right-clicking an icon displays help for the resource and qualifier
// attached to the frame.
bool type_normal_dialog_frame::handle_click(bool down_click,
                                                     bool right_click)
{
    if (!down_click)
        return false;
    if (right_click) {
        switch (m_resource) {
        case RES_GOOD_LUCK:
            NormalDialog(cLuckInfo[MORALE_LUCK_TEXT_GOOD], NORMAL_DIALOG_POPUP);
            break;
        case RES_NEUTRAL_LUCK:
            NormalDialog(cLuckInfo[MORALE_LUCK_TEXT_NEUTRAL], NORMAL_DIALOG_POPUP);
            break;
        case RES_BAD_LUCK:
            NormalDialog(cLuckInfo[MORALE_LUCK_TEXT_BAD], NORMAL_DIALOG_POPUP);
            break;
        case RES_GOOD_MORALE:
            NormalDialog(cMoraleInfo[MORALE_LUCK_TEXT_GOOD], NORMAL_DIALOG_POPUP);
            break;
        case RES_NEUTRAL_MORALE:
            NormalDialog(cMoraleInfo[MORALE_LUCK_TEXT_NEUTRAL], NORMAL_DIALOG_POPUP);
            break;
        case RES_BAD_MORALE:
            NormalDialog(cMoraleInfo[MORALE_LUCK_TEXT_BAD], NORMAL_DIALOG_POPUP);
            break;
        case RES_EXPERIENCE:
            NormalDialog((*GameText)[GENERAL_TEXT_EXPERIENCE_HELP], NORMAL_DIALOG_POPUP);
            break;
        case RES_MANA:
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_POINTS_HELP], NORMAL_DIALOG_POPUP);
            break;
        case RES_ARTIFACT: {
            // The low word identifies the artifact. Scrolls carry their
            // spell in the high word.
            type_artifact artifact(eArtifactNone);
            artifact.type = static_cast<TArtifact>(LOWORD(m_qualifier));
            artifact.spell = SpellID(HIWORD(m_qualifier));

            if (artifact.type == eArtifactSpellScroll)
                NormalDialog(artifact.get_description().c_str(),
                             NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER,
                             RES_SPELL, artifact.spell);
            else
                NormalDialog(artifact.get_description().c_str(), NORMAL_DIALOG_POPUP);
            break;
        }
        case RES_SPELL:
            NormalDialog(akSpellTraits[m_qualifier].m_description[0], NORMAL_DIALOG_POPUP);
            break;
        case RES_SECONDARY_SKILL: {
            // The qualifier is the icon frame. Each group holds one skill,
            // starting at group 1. The remainder indexes the description.
            //
            //     skill ID           Basic   Advanced   Expert
            //     0  Pathfinding       3         4         5
            //     1  Archery           6         7         8
            int skill = m_qualifier / kNumMasteries - 1;
            int mastery = m_qualifier % kNumMasteries;

            NormalDialog(akSSkillTraits[skill].m_levelDescriptions[mastery],
                         NORMAL_DIALOG_POPUP);
            break;
        }
        case RES_PRIMARY_SKILL_ATTACK:
        case RES_PRIMARY_SKILL_DEFENSE:
        case RES_PRIMARY_SKILL_POWER:
        case RES_PRIMARY_SKILL_KNOWLEDGE:
            NormalDialog(gStatDesc[m_resource - RES_PRIMARY_SKILL_ATTACK],
                         NORMAL_DIALOG_POPUP);
            break;
        case WOOD:
        case MERCURY:
        case ORE:
        case SULFUR:
        case CRYSTAL:
        case GEMS:
        case GOLD:
        case RES_SMALL_GOLD:
            NormalDialog((*GameText)[GENERAL_TEXT_RESOURCES_HELP], NORMAL_DIALOG_POPUP);
            break;
        }
        return true;
    }
    return false;
}

int EventWindowHandler(message& msg)
{
    if (giDialogTimeout && GameTime::IsPast(giDialogTimeout)) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = DIALOG_RETURN_TIMEOUT;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        giDialogTimeout = 0;
        return MESSAGE_DISPATCH_FORWARD;
    }
    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_CHOICE_1:
                if (giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL
                    || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE) {
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_CHOICE_1)
                        ->set_visible(true);
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_CHOICE_2)
                        ->set_visible(false);
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_OK)->enable(true);
                    g_normalDialogReturnValue = DIALOG_RETURN_CHOICE_1;
                    GetCurrentNormalDialog()->DrawWindow(true);
                }
                break;

            case DIALOG_RETURN_CHOICE_2:
                if (giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL
                    || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE) {
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_CHOICE_1)
                        ->set_visible(false);
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_CHOICE_2)
                        ->set_visible(true);
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_OK)->enable(true);
                    g_normalDialogReturnValue = DIALOG_RETURN_CHOICE_2;
                    GetCurrentNormalDialog()->DrawWindow(true);
                }
                break;

            case DIALOG_RETURN_OK: {
                if (giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL
                    || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE) {
                    gpWindowManager->dialogReturn = g_normalDialogReturnValue;
                } else {
                    gpWindowManager->dialogReturn = msg.codeY;
                }
                msg.codeY = widget::WIDGET_END_DIALOG;
                msg.codeX = widget::WIDGET_END_DIALOG;
                giDialogTimeout = 0;
                return MESSAGE_DISPATCH_FORWARD;
            }
            case DIALOG_RETURN_CLOSE:
            case DIALOG_RETURN_CANCEL:
            case DIALOG_RETURN_ACCEPT:
            case DIALOG_RETURN_DECLINE:
                gpWindowManager->dialogReturn = msg.codeY;
                msg.codeY = widget::WIDGET_END_DIALOG;
                msg.codeX = widget::WIDGET_END_DIALOG;
                giDialogTimeout = 0;
                return MESSAGE_DISPATCH_FORWARD;
            }
            break;
        }
    }
    return MESSAGE_DISPATCH_CONSUME;
}

int TrueFalseDialogHandler(message& msg)
{
    return EventWindowHandler(msg);
}

void PlayerDead(int iWhichPlayer)
{
    int i;

    gbRetreatWin = false;
    gbSurrenderWin = false;

    playerData* player = &gpGame->player[iWhichPlayer];
    gpGame->playerDead[iWhichPlayer] = 1;

    for (int level = 0; level < gpGame->GetNumMapLevels(); level++) {
        for (int y = 0; y < MAP_HEIGHT; y++) {
            for (int x = 0; x < MAP_WIDTH; x++) {
                NewmapCell* cell = gpGame->worldMap.cell(x, y, level);

                if (cell->is_trigger && cell->type == SHIPYARD &&
                    cell->shipyard_info.owner == iWhichPlayer) {
                    gpGame->ClaimShipyard(
                        type_point(static_cast<short>(x),
                                   static_cast<short>(y),
                                   static_cast<short>(level)), NO_PLAYER);
                }
            }
        }
    }

    for (i = 0; i < gpGame->minePool.size(); i++) {
        if (gpGame->minePool[i].playerOwner == iWhichPlayer)
            gpGame->ClaimMine(i, NO_PLAYER, const_normal_action);
    }

    for (i = 0; i < gpGame->generatorPool.size(); i++) {
        if (gpGame->generatorPool[i].get_owner() == iWhichPlayer)
            gpGame->ClaimGenerator(i, NO_PLAYER);
    }

    for (i = 0; i < gpGame->garrisonPool.size(); i++) {
        if (gpGame->garrisonPool[i].playerOwner == iWhichPlayer)
            gpGame->ClaimGarrison(i, NO_PLAYER);
    }

    for (i = player->numHeroes - 1; i >= 0; i--)
        gpGame->GetHero(player->heroes[i])->Deallocate(true, false);

    for (i = 0; i < playerData::TAVERN_RECRUIT_COUNT; i++) {
        THeroID recruitId = player->recruits[i];
        if (recruitId != eHeroNone && gpGame->heroAllocInfo[recruitId] ==
                hero::HERO_AVAILABILITY_RESERVED)
            gpGame->heroAllocInfo[recruitId] = hero::HERO_AVAILABILITY_FREE;
    }

    if (gbRemoteOn) {
        if (gpGame->IsHuman(iWhichPlayer)) {
            HandleRemoteDeadPlayerExit(iWhichPlayer, false);
        } else {
            SendMapChange(&CMCDeadPlayer(iWhichPlayer));
        }
    }
}

// A player without a town has seven days to take one. Losing every
// hero and town ends that player's game immediately. The solo path
// temporarily gives a remote player local control for the messages.
static void check_player_loss()
{
    if (!gbThisNetGotAdventureControl)
        return;
    if (gbInNewGameSetup)
        return;
    if (gbGameOver)
        return;
    bool tookLocalControl;
    playerData* player;
    int i;
    tookLocalControl = false;
    if (gbGoSolo && giCurPlayer == giSoloPos
        && !gpGame->player[giSoloPos].isLocal) {
        gpGame->player[giSoloPos].isHuman = true;
        gpGame->player[giSoloPos].isLocal = true;
        tookLocalControl = true;
    }

    for (i = 0; i < kNumPlayers; i++) {
        if (!gpGame->playerDead[i]) {
            player = &gpGame->player[i];
            if (player->numHeroes == 0
                && player->numTowns == 0) {
                PlayerDead(i);
                if (i == gpGame->GetLocalPlayerGamePos()) {
                    gbGoSolo = false;
                    NormalDialog((*GameText)[GENERAL_TEXT_LOCAL_PLAYER_DEFEATED],
                                 NORMAL_DIALOG_DEFAULT);
                } else {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT],
                            gpGame->GetPlayerName(i));
                    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                                 RES_COLOR, i, const_no_resource, -1,
                                 NORMAL_DIALOG_NO_SPECIAL,
                                 PLAYER_DEFEATED_TIMEOUT_MS);
                }
            } else if (player->numTowns == 0) {
                if (player->iDeathCountDown == -1) {
                    if (gpGame->IsLocalHuman(i) && i == giCurPlayer) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_LAST_TOWN_WARNING_FORMAT],
                                gpGame->GetPlayerName(i));
                        NormalDialog(gText, NORMAL_DIALOG_DEFAULT,
                                     DIALOG_CENTER, DIALOG_CENTER, RES_COLOR, i);
                    }
                    player->iDeathCountDown = DAYS_PER_WEEK;
                } else if (player->iDeathCountDown == 0) {
                    PlayerDead(i);
                    if (gpGame->IsLocalHuman(i) && i == giCurPlayer) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_BANISHED_FORMAT],
                                gpGame->GetPlayerName(i));
                        gbGoSolo = false;
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_BANISHED_THIRD_PERSON_FORMAT],
                                gpGame->GetPlayerName(i));
                    }
                    NormalDialog(gText, NORMAL_DIALOG_DEFAULT,
                                 DIALOG_CENTER, DIALOG_CENTER, RES_COLOR, i);
                }
            } else {
                player->iDeathCountDown = -1;
            }
        }
    }

    if (gbGoSolo && giCurPlayer == giSoloPos
        && tookLocalControl) {
        gpGame->player[giSoloPos].isHuman = false;
        gpGame->player[giSoloPos].isLocal = false;
    }
}

// Retail bug: on teams of three or more, the last two separators both
// include the ampersand.
bool GetTeamNames(int player, char* sNames)
{
    unsigned short teamMask = gpGame->GetTeamMask(player);
    int playerBit;
    int numPlayers = 0;
    int i;

    for (i = 0; i < kNumPlayers; ++i) {
        playerBit = 1 << i;
        if ((playerBit & teamMask) && !gpGame->playerDead[i])
            ++numPlayers;
    }

    if (numPlayers == 1) {
        strcpy(sNames, gpGame->GetPlayerName(player));
        return false;
    }

    sNames[0] = 0;
    int numPlayersAdded = 0;
    for (i = 0; i < kNumPlayers; ++i) {
        playerBit = 1 << i;
        if ((playerBit & teamMask) && !gpGame->playerDead[i]) {
            strcat(sNames, gpGame->GetPlayerName(i));
            ++numPlayersAdded;
            if (numPlayersAdded < numPlayers) {
                if (numPlayers == TEAM_NAMES_PAIR) {
                    strcat(sNames,
                           " & ");
                } else if (numPlayersAdded
                           < numPlayers - TEAM_NAMES_PAIR) {
                    strcat(sNames, ", ");
                } else {
                    strcat(sNames,
                           ", & ");
                }
            }
        }
    }
    return true;
}

// Notify the other players before leaving the game.
void SendPlayerWon()
{
    if (gbRemoteOn) {
        TransmitRemoteData(
            &CPlayerWonMsg(gpGame->sMapHeader.m_victoryCondition.playerWinner,
                           gpGame->sMapHeader.m_victoryCondition),
            NET_MESSAGE_RECIPIENT_ALL, false, true);
        gbGameOver = 1;
    }
}

// CPlayerLostMsg constructs the loss condition before copying the map's
// record.
void SendPlayerLost()
{
    if (gbRemoteOn) {
        TransmitRemoteData(
            &CPlayerLostMsg(gpGame->sMapHeader.m_lossCondition.playerLoser,
                            gpGame->sMapHeader.m_lossCondition),
            NET_MESSAGE_RECIPIENT_ALL, false, true);
        gbGameOver = 1;
    }
}

// Announce the map's victory condition from the local player's point of
// view. Campaign artifact victories have their own text but share the
// notification and dialog with ordinary artifact victories.
bool DisplayVCWinLoss(VictoryConditionStruct& VictoryCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck)
{
    char sNames[256];

    switch (VictoryCondition.Type) {
    case eVCAquireArtifact:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (gbInCampaign
                && gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_AB
                && gpGame->sCampaign.get_scenario_id() == GAME_SCENARIO_1) {
                strcpy(gText, (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE_COMPLETE]);
            } else if (gbInCampaign
                && gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_FINAL
                && gpGame->sCampaign.get_scenario_id() == GAME_SCENARIO_8) {
                strcpy(gText, (*GameText)[GENERAL_TEXT_ANGELIC_ALLIANCE_RECOVERED]);
            } else if (gbInCampaign
                && gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_FINAL
                && gpGame->sCampaign.get_scenario_id() == GAME_SCENARIO_9) {
                strcpy(gText, (*GameText)[GENERAL_TEXT_ANGELIC_ALLIANCE_COMPONENTS_RECOVERED]);
            } else {
                if (bGameWon) {
                    if (remoteCheck) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_ALLIED_ARTIFACT_VICTORY_FORMAT],
                                gpGame->GetPlayerName(
                                    VictoryCondition.playerWinner),
                                akArtifactTraits[
                                    VictoryCondition.ArtifactNum].m_name);
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_LOCAL_ARTIFACT_VICTORY_FORMAT],
                                akArtifactTraits[
                                    VictoryCondition.ArtifactNum].m_name);
                    }
                } else {
                    if (remoteCheck) {
                        if (GetTeamNames(VictoryCondition.playerWinner,
                                         sNames)) {
                            sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_TEAM_ARTIFACT_VICTORY_FORMAT], sNames,
                                    akArtifactTraits[
                                        VictoryCondition.ArtifactNum].m_name);
                        } else {
                            sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_PLAYER_ARTIFACT_VICTORY_FORMAT], sNames,
                                    akArtifactTraits[
                                        VictoryCondition.ArtifactNum].m_name);
                        }
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_ENEMY_ARTIFACT_VICTORY_FORMAT],
                                akArtifactTraits[
                                    VictoryCondition.ArtifactNum].m_name);
                    }
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            break;
        }
        // fall through
    case eVCNone:
        break;

    case eVCAccumulateCreature:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (bGameWon) {
                sprintf(gText, (*GameText)[GENERAL_TEXT_LOCAL_CREATURE_COUNT_VICTORY_FORMAT],
                        VictoryCondition.NumCreatures,
                        GetArmyName(VictoryCondition.CreatureType,
                                    VictoryCondition.NumCreatures));
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_TEAM_CREATURE_COUNT_VICTORY_FORMAT], sNames,
                                VictoryCondition.NumCreatures,
                                GetArmyName(VictoryCondition.CreatureType,
                                            VictoryCondition.NumCreatures));
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_PLAYER_CREATURE_COUNT_VICTORY_FORMAT], sNames,
                                VictoryCondition.NumCreatures,
                                GetArmyName(VictoryCondition.CreatureType,
                                            VictoryCondition.NumCreatures));
                    }
                } else {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_ENEMY_CREATURE_COUNT_VICTORY_FORMAT],
                            VictoryCondition.NumCreatures,
                            GetArmyName(VictoryCondition.CreatureType,
                                        VictoryCondition.NumCreatures));
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCAccumulateResource:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (bGameWon) {
                sprintf(gText, (*GameText)[GENERAL_TEXT_LOCAL_RESOURCE_COUNT_VICTORY_FORMAT],
                        VictoryCondition.NumResources,
                        gResourceNames[VictoryCondition.ResourceType]);
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_TEAM_RESOURCE_COUNT_VICTORY_FORMAT], sNames,
                                VictoryCondition.NumResources,
                                gResourceNames[
                                    VictoryCondition.ResourceType]);
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_PLAYER_RESOURCE_COUNT_VICTORY_FORMAT], sNames,
                                VictoryCondition.NumResources,
                                gResourceNames[
                                    VictoryCondition.ResourceType]);
                    }
                } else {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_ENEMY_RESOURCE_COUNT_VICTORY_FORMAT],
                            VictoryCondition.NumResources,
                            gResourceNames[VictoryCondition.ResourceType]);
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCUpgradeTown:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (bGameWon) {
                if (remoteCheck) {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_ALLIED_UPGRADE_TOWN_VICTORY_FORMAT],
                            gpGame->GetPlayerName(
                                VictoryCondition.playerWinner));
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_LOCAL_UPGRADE_TOWN_VICTORY]);
                }
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_TEAM_UPGRADE_TOWN_VICTORY_FORMAT], sNames);
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_PLAYER_UPGRADE_TOWN_VICTORY_FORMAT], sNames);
                    }
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_ENEMY_UPGRADE_TOWN_VICTORY]);
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCBuildHolyGrailStruct:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (bGameWon) {
                if (remoteCheck) {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_ALLIED_BUILD_GRAIL_VICTORY_FORMAT],
                            gpGame->GetPlayerName(
                                VictoryCondition.playerWinner));
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_LOCAL_BUILD_GRAIL_VICTORY]);
                }
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_TEAM_BUILD_GRAIL_VICTORY_FORMAT], sNames);
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_PLAYER_BUILD_GRAIL_VICTORY_FORMAT], sNames);
                    }
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_ENEMY_BUILD_GRAIL_VICTORY]);
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCDefeatHero:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
                hero* defeatedHero = gpGame->GetHero(VictoryCondition.HeroID);
                sprintf(gText, (*GameText)[GENERAL_TEXT_LOCAL_DEFEAT_HERO_VICTORY_FORMAT],
                        defeatedHero->name);
                if (!remoteCheck)
                    SendPlayerWon();
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            }
        }
        break;

    case eVCCaptureTown:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            town* thisTown = gpGame->GetTown(gpGame->GetTownId(
                VictoryCondition.TownX, VictoryCondition.TownY,
                VictoryCondition.TownZ));
            if (bGameWon) {
                sprintf(gText, (*GameText)[GENERAL_TEXT_LOCAL_CAPTURE_TOWN_VICTORY_FORMAT],
                        thisTown->cName.c_str());
            } else {
                sprintf(gText, (*GameText)[GENERAL_TEXT_ENEMY_CAPTURE_TOWN_VICTORY_FORMAT],
                        thisTown->cName.c_str());
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCDefeatMonster:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (bGameWon) {
                if (remoteCheck) {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_ALLIED_KILL_MONSTER_VICTORY_FORMAT],
                            gpGame->GetPlayerName(
                                VictoryCondition.playerWinner));
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_LOCAL_KILL_MONSTER_VICTORY]);
                }
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_TEAM_KILL_MONSTER_VICTORY_FORMAT], sNames);
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_PLAYER_KILL_MONSTER_VICTORY_FORMAT], sNames);
                    }
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_ENEMY_KILL_MONSTER_VICTORY]);
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCDefeatAllMonsters:
        if (VictoryCondition.GameWon) {
            bGameWon = 1;
            NormalDialog(
                "You have defeated all of the monsters plaguing this land!",
                NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCSurviveTime:
        if (VictoryCondition.GameWon) {
            bGameWon = 1;
            NormalDialog(
                "You have managed to survive!",
                NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCFlagAllCreatureGenerators:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (bGameWon) {
                strcpy(gText, (*GameText)[GENERAL_TEXT_LOCAL_FLAG_DWELLINGS_VICTORY]);
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_TEAM_FLAG_DWELLINGS_VICTORY_FORMAT], sNames);
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_PLAYER_FLAG_DWELLINGS_VICTORY_FORMAT], sNames);
                    }
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_ENEMY_FLAG_DWELLINGS_VICTORY]);
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCFlagAllMines:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (bGameWon) {
                strcpy(gText, (*GameText)[GENERAL_TEXT_LOCAL_FLAG_MINES_VICTORY]);
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_TEAM_FLAG_MINES_VICTORY_FORMAT], sNames);
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_PLAYER_FLAG_MINES_VICTORY_FORMAT], sNames);
                    }
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_ENEMY_FLAG_MINES_VICTORY]);
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;

    case eVCTransportArtifact:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (bGameWon) {
                if (remoteCheck) {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_ALLIED_TRANSPORT_ARTIFACT_VICTORY_FORMAT],
                            gpGame->GetPlayerName(
                                VictoryCondition.playerWinner));
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_LOCAL_TRANSPORT_ARTIFACT_VICTORY]);
                }
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_TEAM_TRANSPORT_ARTIFACT_VICTORY_FORMAT], sNames);
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_REMOTE_PLAYER_TRANSPORT_ARTIFACT_VICTORY_FORMAT], sNames);
                    }
                } else {
                    strcpy(gText, (*GameText)[GENERAL_TEXT_ENEMY_TRANSPORT_ARTIFACT_VICTORY]);
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;
    default:
        break;
    }

    if (bGameWon || bGameLost)
        return true;
    return false;
}

// Count living players outside the local player's team.
int GetEnemyCount()
{
    int enemyCount = 0;
    int teamMask = gpGame->GetTeamMask(gpGame->GetLocalPlayerGamePos());
    int playerBit;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (!gpGame->playerDead[i]) {
            playerBit = 1 << i;
            if (!(teamMask & playerBit))
                ++enemyCount;
        }
    }
    return enemyCount;
}

// Town and hero losses apply to the losing player's entire team.
// Only the local machine sends the initial loss notification.
//
// Never read.
// Each of the three dialogs sets bShowedEndMessage.
bool DisplayLCWinLoss(LossConditionStruct& LossCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck)
{
    bool bShowedEndMessage = false;
    const int localPos = gpGame->GetLocalPlayerGamePos();

    switch (LossCondition.Type) {
    case eLCLoseTown:
        if (LossCondition.GameLost != false) {
            if (gpGame->OnSameTeam(localPos, LossCondition.playerLoser)) {
                bGameLost = 1;
                bShowedEndMessage = true;
                const town* lostTown = gpGame->GetTown(
                    gpGame->GetTownId(LossCondition.TownX,
                                      LossCondition.TownY,
                                      LossCondition.TownZ));
                sprintf(gText, (*GameText)[GENERAL_TEXT_LOSE_TOWN_DEFEAT_FORMAT], lostTown->cName.c_str());
                if (remoteCheck != false) {
                    gbGameOver = 1;
                } else {
                    SendPlayerLost();
                }
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            }
        }
        break;

    case eLCLoseHero:
        if (LossCondition.GameLost != false) {
            if (gpGame->OnSameTeam(localPos, LossCondition.playerLoser)) {
                bGameLost = 1;
                bShowedEndMessage = true;
                if (localPos == LossCondition.playerLoser) {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_LOSE_HERO_DEFEAT_FORMAT],
                            gpGame->GetHero(LossCondition.HeroID)->name);
                } else {
                    const char* loserName =
                        gpGame->GetPlayerName(LossCondition.playerLoser);
                    if (loserName != NULL)
                        sprintf(gText, (*GameText)[GENERAL_TEXT_LOSS_HERO_DEFEATED_FORMAT], loserName,
                                gpGame->GetHero(LossCondition.HeroID)->name);
                }
                if (remoteCheck != false) {
                    gbGameOver = 1;
                } else {
                    SendPlayerLost();
                }
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            }
        }
        break;

    case eLCTimeExpires:
        if (LossCondition.GameLost != false) {
            if (remoteCheck != false)
                gbGameOver = 1;
            else
                SendPlayerLost();
            bGameLost = 1;
            bShowedEndMessage = true;
            NormalDialog((*GameText)[GENERAL_TEXT_TIME_LIMIT_DEFEAT], NORMAL_DIALOG_DEFAULT);
        }
        break;
    }

    if (bGameWon != 0 || bGameLost != 0)
        return true;
    return false;
}

// Never read.
// bRemoteWasOn saves the network flag but no code reads the copy.
void CheckEndGame(int bForceWin)
{
    static bool __inside__ = false;

    if (!gbThisNetGotAdventureControl)
        return;
    if (gbInNewGameSetup)
        return;
    if (gbGameOver)
        return;
    if (__inside__)
        return;
    __inside__ = true;
    int bRemoteWasOn = gbRemoteOn;
    int conditionHandled = 0;
    check_player_loss();
    int enemyCount = GetEnemyCount();

    bool tookLocalControl = false;
    if (gbGoSolo && giCurPlayer == giSoloPos
        && !gpCurPlayer->isLocal) {
        tookLocalControl = true;
        gpCurPlayer->isLocal = true;
        gpCurPlayer->isHuman = true;
    }

    int bGameWon = 0;
    int bGameLost = 0;
    int standardVictoryAllowed = 1;
    if (DisplayVCWinLoss(gpGame->sMapHeader.m_victoryCondition, bGameWon,
                         bGameLost, false))
        conditionHandled = 1;
    if (!conditionHandled) {
        if (DisplayLCWinLoss(gpGame->sMapHeader.m_lossCondition, bGameWon,
                             bGameLost, false))
            conditionHandled = 1;
    }
    if (gpGame->sMapHeader.m_victoryCondition.Type != eVCNone
        && !gpGame->sMapHeader.m_victoryCondition.AllowNormalVictory)
        standardVictoryAllowed = 0;
    if (bGameLost) {
        gbGameOver = 1;
        giEndSequence = 0;
    }
    if (bGameWon) {
        gbGameOver = 1;
        giEndSequence = 1;
    }
    if (standardVictoryAllowed && enemyCount == 0) {
        bDefeatedAllPlayers = true;
        gbGameOver = 1;
        bGameWon = 1;
        giEndSequence = 1;
        if (gbRemoteOn) {
            CNormalWinMsg msg(gpGame->GetLocalPlayerGamePos());
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
        NormalDialog((*GameText)[GENERAL_TEXT_TEAM_VICTORY], NORMAL_DIALOG_DEFAULT);
    } else {
        int i;
        for (i = 0; i < kNumPlayers; i++)
            if (!gpGame->playerDead[i] && gpGame->IsLocalHuman(i))
                break;
        if (i == kNumPlayers) {
            gbGameOver = 1;
            giEndSequence = 0;
        }
    }

    if (bForceWin == END_GAME_FORCE_VICTORY) {
        bGameWon = 1;
        gbGameOver = 1;
        giEndSequence = 1;
    }
    if (bForceWin == END_GAME_FORCE_DEFEAT) {
        bGameLost = 1;
        gbGameOver = 1;
        giEndSequence = 0;
    }
    if (giEndSequence == 1 && gbGameOver) {
        bGameWon = 1;
    }
    if (giEndSequence == 0 && gbGameOver) {
        bGameLost = 1;
    }
    if (!gbGameOver) {
        if (gbGoSolo && giCurPlayer == giSoloPos
            && tookLocalControl) {
            gpCurPlayer->isLocal = false;
            gpCurPlayer->isHuman = false;
        }
    }
    __inside__ = false;
}

// Reset process state after loading the game data.
static void InitVars()
{
    // The play handle is copied from the resource pointer just cleared.
    NULL_SAMPLE2.resSample = NULL;
    NULL_SAMPLE2.playSample =
        reinterpret_cast<HSAMPLE>(NULL_SAMPLE2.resSample);
    gGameCommand = NO_GAME_COMMAND;
    gPalette = NULL;
    gpGame->viewFrame = 0;
    strcpy(gpGame->sSetup.cFilename,
           "test.h3m");
    gpGame->sSetup.bThisFileInitialized = 0;
    gbInNewGameSetup = 0;
    for (int i = 0; i < GLOBAL_TIMER_COUNT; i++)
        glTimers[i] = 0;
    if (gbCheatMenus) {
        gDefaultMenu = LoadMenu(hInstApp,
                                MAKEINTRESOURCE(MENU_ADVENTURE_CHEATS));
        gCombatMenu = LoadMenu(hInstApp,
                               MAKEINTRESOURCE(MENU_COMBAT_CHEATS));
    } else {
        gDefaultMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(MENU_ADVENTURE));
        gCombatMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(MENU_COMBAT));
    }
    InitializeCampaignMapTraitsTable();
}

void game::ShowMoraleInfo(hero* thisHero, int iMBType)
{
    int icon;
    int morale = thisHero->GetMorale(NULL, false, true);
    std::string result;

    if (morale > 0) {
        result = format_string(cMoraleInfo[MORALE_LUCK_TEXT_FORMAT],
                               cMoraleInfo[MORALE_LUCK_TEXT_GOOD]);
        icon = RES_GOOD_MORALE;
    } else if (morale == 0) {
        result = format_string(cMoraleInfo[MORALE_LUCK_TEXT_FORMAT],
                               cMoraleInfo[MORALE_LUCK_TEXT_NEUTRAL]);
        icon = RES_NEUTRAL_MORALE;
    } else {
        result = format_string(cMoraleInfo[MORALE_LUCK_TEXT_FORMAT],
                               cMoraleInfo[MORALE_LUCK_TEXT_BAD]);
        icon = RES_BAD_MORALE;
    }

    std::string modifiers = thisHero->get_morale_description();
    if (modifiers.length() == 0)
        result += cMoraleInfo[MORALE_NO_MODIFIERS];
    else
        result += modifiers;

    NormalDialog(result.c_str(), iMBType, DIALOG_CENTER, hero::HERO_SCREEN_DIALOG_Y,
                 icon, 0);
}

void game::ShowLuckInfo(hero* thisHero, int iMBType)
{
    int icon;
    int luck = thisHero->GetLuck(NULL, false, true);

    if (luck > 0) {
        sprintf(gText, cLuckInfo[MORALE_LUCK_TEXT_FORMAT],
                       cLuckInfo[MORALE_LUCK_TEXT_GOOD]);
        icon = RES_GOOD_LUCK;
    } else if (luck == 0) {
        sprintf(gText, cLuckInfo[MORALE_LUCK_TEXT_FORMAT],
                       cLuckInfo[MORALE_LUCK_TEXT_NEUTRAL]);
        icon = RES_NEUTRAL_LUCK;
    } else {
        sprintf(gText, cLuckInfo[MORALE_LUCK_TEXT_FORMAT],
                       cLuckInfo[MORALE_LUCK_TEXT_BAD]);
        icon = RES_BAD_LUCK;
    }

    std::string modifiers = thisHero->get_luck_description();
    if (modifiers.length() == 0)
        strcat(gText, cLuckInfo[LUCK_NO_MODIFIERS]);
    else
        strcat(gText, modifiers.c_str());

    NormalDialog(gText, iMBType, DIALOG_CENTER, hero::HERO_SCREEN_DIALOG_Y, icon, 0);
}

void ShutDown(const char* cInExitMessage)
{
    static bool __inside__ = false;

    if (__inside__)
        return;

    __inside__ = true;
    gbClosingApp = 1;
    bInShutDown = true;
    gpSoundManager->Close();

    if (cInExitMessage) {
        if (gpWindowManager && gpWindowManager->screenBitmap)
            SetFullScreenStatus(0);
        MessageBox(hwndApp, cInExitMessage,
                   "Unexpected Program Termination",
                   MB_ICONHAND);
    }

    AI_shut_down();
    if (caligFont) {
        ResourceManager::Dispose(caligFont);
        caligFont = NULL;
    }
    if (bigFont) {
        ResourceManager::Dispose(bigFont);
        bigFont = NULL;
    }
    if (smallFont) {
        ResourceManager::Dispose(smallFont);
        smallFont = NULL;
    }
    if (gPlayerPalette24) {
        delete gPlayerPalette24;
        gPlayerPalette24 = NULL;
    }
    RemoteCleanup();
    gpExec->ShutDownSystem();
    chatMan.ShutDown();
    DeleteAnimHeaders();
    DeleteSoundHeaders();

    if (gEventHandle) {
        CloseHandle(gEventHandle);
        gEventHandle = NULL;
    }
    if (mapExtra) {
        delete[] mapExtra;
        mapExtra = NULL;
    }
    DeleteMainClasses();
    ResourceManager::Close();
    AppExit();
    timeEndPeriod(1);
    __inside__ = false;
    exit(0);
}

void FileError(const char* cBuf)
{
    char cTemp[500];

    sprintf(cTemp, (*GameText)[GENERAL_TEXT_FILE_OPEN_ERROR_FORMAT], cBuf);
    NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT);
}

void CongratsWait(int mode, char* rank, int iBase, int iScore, int iDayz)
{
    // Never read. Both the null movie handle and the zero beside it go unused.
    Smack* smk = NULL;
    int x = 0;
    int i;
    int done = 0;
    char temp[100];
    message msg;
    const int columnWidth = SCREEN_WIDTH / CONGRATS_COLUMN_COUNT;
    int color = font::CUSTOM_COLOR | 25;
    font* currentFont = ResourceManager::GetFont("HiScore.fnt");
    const char* WinText[CONGRATS_COLUMN_COUNT] = {
        (*GameText)[GENERAL_TEXT_TOTAL_TIME],
        (*GameText)[GENERAL_TEXT_BASE_SCORE],
        (*GameText)[GENERAL_TEXT_DIFFICULTY_LEVEL],
        (*GameText)[GENERAL_TEXT_FINAL_SCORE],
        (*GameText)[GENERAL_TEXT_CAMPAIGN_RANK]
    };

    gpInputManager->Flush();
    VideoDrawCurrentFrame();
    for (i = 0; i < CONGRATS_COLUMN_COUNT; i++) {
        currentFont->DrawBoundedString(
            WinText[i], gpWindowManager->screenBitmap,
            i * columnWidth, 450, columnWidth, 100,
            font::TColor(color),
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        switch (i) {
        case CONGRATS_COLUMN_DAYS:
            sprintf(temp, "%d", iDayz);
            break;
        case CONGRATS_COLUMN_BASE_SCORE:
            sprintf(temp, "%d", iBase);
            break;
        case CONGRATS_COLUMN_DIFFICULTY:
            strcpy(temp, cDifficulty[gpGame->sSetup.difficulty]);
            break;
        case CONGRATS_COLUMN_SCORE:
            sprintf(temp, "%d", iScore);
            break;
        case CONGRATS_COLUMN_RANK:
            strcpy(temp, rank);
            break;
        }
        currentFont->DrawBoundedString(
            temp, gpWindowManager->screenBitmap,
            i * columnWidth, 540, columnWidth, 50,
            font::TColor(color),
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    }
    gpWindowManager->UpdateScreen();
    while (!done && VideoPlaying()) {
        PollSound();
        Process1WindowsMessage();
        msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            if (msg.codeX == KEYCODE_F4)
                break;
            // fall through
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_LEFT_BUTTON_UP:
        case MESSAGE_RIGHT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_UP:
            done = 1;
            break;
        }
        if (!done && VideoNeedsUpdate()) {
            for (i = 0; i < CONGRATS_COLUMN_COUNT; i++) {
                currentFont->DrawBoundedString(
                    WinText[i], gpWindowManager->screenBitmap,
                    i * columnWidth, 450, columnWidth, 100,
                    font::TColor(color),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
                switch (i) {
                case CONGRATS_COLUMN_DAYS:
                    sprintf(temp, "%d", iDayz);
                    break;
                case CONGRATS_COLUMN_BASE_SCORE:
                    sprintf(temp, "%d", iBase);
                    break;
                case CONGRATS_COLUMN_DIFFICULTY:
                    strcpy(temp, cDifficulty[gpGame->sSetup.difficulty]);
                    break;
                case CONGRATS_COLUMN_SCORE:
                    sprintf(temp, "%d", iScore);
                    break;
                case CONGRATS_COLUMN_RANK:
                    strcpy(temp, rank);
                    break;
                }
                currentFont->DrawBoundedString(
                    temp, gpWindowManager->screenBitmap,
                    i * columnWidth, 540, columnWidth, 50,
                    font::TColor(color),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
            }
            VideoDrawRects();
        }
    }

    ResourceManager::Dispose(currentFont);
}

short game::get_base_map_score() const
{
    short turn = get_current_turn();
    playerData* localPlayer = gpGame->GetLocalPlayer();
    int gamePos = gpGame->GetLocalPlayerGamePos();

    short score = 200 - (turn + 10) / (localPlayer->numTowns + 5)
                  + (bDefeatedAllPlayers ? 25 : 0)
                  + (iWhichPlayerFoundGrail == gamePos ? 25 : 0);
    return score;
}

short game::get_map_score() const
{
    short baseScore = get_base_map_score();
    return static_cast<short>(diffPercent[sSetup.difficulty]
                              * static_cast<float>(baseScore));
}

// A scenario uses the difficulty multiplier. A campaign reports its
// cumulative score and time with a rating of 100. Show the creature
// rank or the cheat label before adding the result to the score table.
static void ShowCongrats(int hsType)
{
    char cTemp[30];
    int score;
    int dayz;
    int base_score;
    int rating;
    std::string land_name;

    gpMouseManager->HidePointer();
    gpWindowManager->colorCyclingOn = 0;
    if (hsType == SCORE_STANDARD) {
        base_score = gpGame->get_base_map_score();
        score = gpGame->get_map_score();
        dayz = gpGame->get_current_turn();
        rating = static_cast<int>(
            100.0f * diffPercent[gpGame->sSetup.difficulty]);
        land_name = gpGame->sMapHeader.Name.c_str();
    } else {
        score = gpGame->sCampaign.get_score();
        base_score = score;
        dayz = gpGame->sCampaign.get_total_time();
        rating = 100;
        land_name = get_campaign_name();
    }

    TCreatureType monType = highScoreManager::GetMonType(score, hsType);
    sprintf(cTemp, GetArmyName(monType, CREATURE_NAME_SINGULAR));
    if (gpGame->bIsCheater)
        strcpy(cTemp, (*GameText)[GENERAL_TEXT_CHEATER]);
    cTemp[0] = static_cast<char>(toupper(cTemp[0]));
    VideoOpen(VIDEO_ID_HIGH_SCORE, 0, 0, 0, 0, 1, false, true);
    gpSoundManager->StartMP3(
        "Win Scenario");
    CongratsWait(hsType, cTemp, base_score, score, dayz);
    VideoClose();
    gpHighScoreManager->AddScoreToHighScore(score, dayz, rating, hsType,
                                           land_name.c_str());
    gpMouseManager->ShowPointer(false);
    gpWindowManager->colorCyclingOn = 1;
    gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
}

void MemError()
{
    static bool __inside__ = false;

    if (__inside__)
        return;
    __inside__ = true;
    sprintf(gText,
        "\n%s\n\nHeroes III encountered an error\n\n",
        (*GameText)[GENERAL_TEXT_OUT_OF_MEMORY]);
    ShutDown(gText);
    __inside__ = false;
}

void EarlyShutDownSystem()
{
}

int GameUnsaved()
{
    if ((gpAdvManager && gpAdvManager->status == baseManager::STATUS_ACTIVE)
        || (gpCombatManager
            && gpCombatManager->status == baseManager::STATUS_ACTIVE)
        || (gpTownManager
            && gpTownManager->status == baseManager::STATUS_ACTIVE))
        return 1;
    return 0;
}

// The adventure event, artifact event, sign and tavern text loads occur
// twice, with the second group after the creature generator names.
static bool LoadGameData()
{
    if (!InitializeGeneralText())
        return false;
    if (!InitializeCustomCampaignText())
        return false;
    if (!InitializeSeerHutText())
        return false;
    if (!InitializeMineEventText())
        return false;
    if (!InitializeAdventureEventText())
        return false;
    if (!InitializeArtifactEventText())
        return false;
    if (!InitializeRandomSignText())
        return false;
    if (!InitializeRandomTavernText())
        return false;
    if (!InitializeCampaignRegionNames())
        return false;
    if (!InitializeHighScoreDefaults())
        return false;
    if (!InitializeTerrainNames())
        return false;
    if (!InitializeAdvObjNames())
        return false;
    if (!InitializeResourceNames())
        return false;
    if (!InitializeMineNames())
        return false;
    if (!InitializePlayerColors())
        return false;
    if (!InitializePrimaryStatNames())
        return false;
    if (!InitializeSecondarySkillLevelNames())
        return false;
    if (!initialize_creature_bank_traits())
        return false;
    if (!InitializeCreatureGeneratorNames())
        return false;
    if (!InitializeAdventureEventText())
        return false;
    if (!InitializeArtifactEventText())
        return false;
    if (!InitializeRandomSignText())
        return false;
    if (!InitializeRandomTavernText())
        return false;
    if (!InitializeCreatureTypeTraitsTable())
        return false;
    InitializeAdvObjectTypeTraitsTable();
    if (!InitializeArtifactTraitsTable())
        return false;
    if (!InitializeSpellTraitsTable())
        return false;
    if (!InitializeHeroTraitsTable())
        return false;
    if (!InitializeHeroClassTraitsTable())
        return false;
    if (!initialize_ballistics_table())
        return false;
    if (!InitializeSSkillTraitsTable())
        return false;
    if (!town::InitializeBuildingCostsTables())
        return false;
    if (!InitializeVCDescriptions())
        return false;
    if (!InitializeLCDescriptions())
        return false;
    if (!InitializeTurnDurationText())
        return false;
    if (!InitializeExtraInfoText())
        return false;
    if (!combatManager::LoadWallTraitsTable())
        return false;
    if (!InitializeHelpText())
        return false;
    if (!InitializeCreatureAnimationTraitsTable())
        return false;
    if (!InitializeNeutralBuildingText())
        return false;
    if (!InitializeSpecialBuildingText())
        return false;
    if (!InitializeDwellingText())
        return false;
    if (!InitializeTownNameText())
        return false;
    if (!InitializeHeroSpecificAbilitiesTable())
        return false;
    if (!InitializeHeroBioText())
        return false;
    if (!InitializeCastleText())
        return false;
    if (!InitializeTavernText())
        return false;
    if (!InitializeHallText())
        return false;
    if (!InitializeTownText())
        return false;
    if (!InitializeOverviewText())
        return false;
    if (!InitializeHeroText())
        return false;
    if (!InitializeCampaignDialogText())
        return false;
    if (!InitializeCreditsText())
        return false;
    if (!InitializeBorderGuardColorsText())
        return false;
    if (!InitializeWinSetupText())
        return false;
    if (!InitializeArrayText())
        return false;
    if (!InitializeCampaignMusicTraitsTable())
        return false;
    return true;
}

int HandleAppSpecificMenuCommands(int idItem)
{
    // Never read. The switch returns 0 or 1 directly, ignoring handled.
    int handled = 0;
    int i;
    hero* currentHero = NULL;
    if (gpCurPlayer && gpGame->GetCurrHeroId() != eHeroNone)
        currentHero = gpGame->GetCurrHero();

    switch (idItem) {
    case APP_MENU_EXIT:
        PostMessageA(hwndApp, WM_CLOSE, 0, 0);
        break;

    case APP_MENU_FORCE_VICTORY:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
        CheckEndGame(END_GAME_FORCE_VICTORY);
        break;

    case APP_MENU_FORCE_DEFEAT:
        CheckEndGame(END_GAME_FORCE_DEFEAT);
        break;

    case APP_MENU_TOGGLE_VIEW_ALL:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
        gpAdvManager->DebugViewAll = !gpAdvManager->DebugViewAll;
        if (gpAdvManager->DebugViewAll)
            CheckMenuItem(hmnuApp, APP_MENU_TOGGLE_VIEW_ALL, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_TOGGLE_VIEW_ALL, MF_UNCHECKED);
        break;

    case APP_MENU_CHEAT_REVEAL: {
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
        for (int level = 0; level < gpGame->GetNumMapLevels(); level++) {
            gpGame->SetVisibility(APP_MENU_REVEAL_COORDINATE,
                                  APP_MENU_REVEAL_COORDINATE, level,
                                  giCurPlayer, APP_MENU_REVEAL_RADIUS, true);
        }
        if (currentHero)
            gpAdvManager->Reseed();
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
        break;
    }

    case APP_MENU_CHEAT_MOVEMENT:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
        if (currentHero)
            currentHero->currMobility = APP_MENU_MOVEMENT_POINTS;
        break;

    case APP_MENU_CHEAT_RESOURCES: {
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
        for (i = 0; i < NUM_RESOURCES; i++) {
            gpCurPlayer->resources[i] +=
                i == GOLD ? CHEAT_GOLD_BONUS : CHEAT_RESOURCE_BONUS;
        }
        if (gpAdvManager->advWindow)
            gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
        break;
    }

    case APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
        gpCombatManager->DebugNoSpellLimit = !gpCombatManager->DebugNoSpellLimit;
        if (gpCombatManager->DebugNoSpellLimit)
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT, MF_UNCHECKED);
        break;

    case APP_MENU_COMBAT_DESTROY_OPPOSING_ARMY:
        if (gpCombatManager)
            gpCombatManager->kill_side(1 - gpCombatManager->currControl);
        break;

    case APP_MENU_COMBAT_DESTROY_ACTING_ARMY:
        if (gpCombatManager)
            gpCombatManager->kill_side(gpCombatManager->currControl);
        break;

    case APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
        gpCombatManager->DebugShowHiddenObjects = !gpCombatManager->DebugShowHiddenObjects;
        if (gpCombatManager->DebugShowHiddenObjects)
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS, MF_UNCHECKED);
        gpCombatManager->DrawFrame();
        break;

    case APP_MENU_COMBAT_SHOW_BLOCKED_HEXES:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
        gpCombatManager->DebugShowBlockedHexes = !gpCombatManager->DebugShowBlockedHexes;
        if (gpCombatManager->DebugShowBlockedHexes)
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_BLOCKED_HEXES, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_BLOCKED_HEXES, MF_UNCHECKED);
        gpCombatManager->bBackgroundDrawn = 0;
        gpCombatManager->DrawFrame();
        break;

    case APP_MENU_COMBAT_ORDINAL_B79E:
        break;

    case APP_MENU_COMBAT_REBUILD_OBSTACLES:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
        gpCombatManager->PlaceAllObstacles();
        gpCombatManager->DrawFrame();
        break;

    default:
        if (idItem >= APP_MENU_ARMY_FIRST && idItem < APP_MENU_ARMY_END) {
            gpGame->bIsCheater = 1;
            if (gbInCampaign)
                gpGame->sCampaign.set_cheated(true);
            if (gpGame->GetCurrHeroId() != eHeroNone) {
                gpGame->GiveArmy(&gpGame->GetCurrHero()->heroArmy,
                    idItem - APP_MENU_ARMY_FIRST, APP_MENU_ARMY_QUANTITY, -1);
                gpAdvManager->UpdBottomView(true, true, true);
            }
            break;
        }

        if (idItem >= APP_MENU_SECONDARY_FIRST
                && idItem < APP_MENU_SECONDARY_END) {
            gpGame->bIsCheater = 1;
            if (gbInCampaign)
                gpGame->sCampaign.set_cheated(true);
            if (gpCombatManager->status == baseManager::STATUS_ACTIVE)
                currentHero = gpCombatManager->Heroes[gpCombatManager->currControl];
            if (currentHero) {
                currentHero->SetSS(
                    (idItem - APP_MENU_SECONDARY_FIRST)
                        / (kNumMasteries + 1),
                    (idItem - APP_MENU_SECONDARY_FIRST)
                        % (kNumMasteries + 1));
            }
        }

        else if (idItem >= APP_MENU_ARTIFACT_FIRST
                && idItem < APP_MENU_ARTIFACT_END) {
            gpGame->bIsCheater = 1;
            if (gbInCampaign)
                gpGame->sCampaign.set_cheated(true);
            type_artifact artifact(
                TArtifact(idItem - APP_MENU_ARTIFACT_FIRST));
            if (currentHero)
                currentHero->GiveArtifact(artifact, false, false);
        }

        else if (idItem >= APP_MENU_SPELL_ALL
                && idItem < APP_MENU_SPELL_END) {
            if (gpCombatManager->status == baseManager::STATUS_ACTIVE)
                currentHero = gpCombatManager->Heroes[gpCombatManager->currControl];
            if (currentHero) {
                type_artifact artifact(eArtifactNone);
                gpGame->bIsCheater = 1;
                if (gbInCampaign)
                    gpGame->sCampaign.set_cheated(true);
                if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
                    artifact.type = TArtifact(eArtifactSpellbook);
                    currentHero->GiveArtifact(artifact);
                }

                switch (idItem) {
                case APP_MENU_SPELL_ALL: {
                    for (i = 0; i < kNumSpells; i++)
                        currentHero->AddSpell(i);
                    break;
                }

                case APP_MENU_SPELL_SCHOOL_AIR:
                case APP_MENU_SPELL_SCHOOL_FIRE:
                case APP_MENU_SPELL_SCHOOL_WATER:
                case APP_MENU_SPELL_SCHOOL_EARTH: {
                    for (i = 0; i < kNumSpells; i++) {
                        if (akSpellTraits[i].m_school
                                & (eSchoolAir << (idItem - APP_MENU_SPELL_SCHOOL_AIR)))
                            currentHero->AddSpell(i);
                    }
                    break;
                }

                case APP_MENU_SPELL_LEVEL_ONE:
                case APP_MENU_SPELL_LEVEL_TWO:
                case APP_MENU_SPELL_LEVEL_THREE:
                case APP_MENU_SPELL_LEVEL_FOUR:
                case APP_MENU_SPELL_LEVEL_FIVE: {
                    for (i = 0; i < kNumSpells; i++) {
                        if (akSpellTraits[i].m_level
                                == idItem - APP_MENU_SPELL_LEVEL_BASE)
                            currentHero->AddSpell(i);
                    }
                    break;
                }
                }
                currentHero->mana = CHEAT_SPELL_POINTS;
            }
        }
        return 1;
    }

    return 0;
}

void CleanUpMenus()
{
    if (hmnuApp) {
        SetMenu(hwndApp, NULL);
        if (gDefaultMenu)
            DestroyMenu(gDefaultMenu);
        if (gCombatMenu)
            DestroyMenu(gCombatMenu);
    }
    hmnuApp = NULL;
}

// Find the next living human player, excluding the starting seat.
int GetNextHumanPlayer(int start)
{
    int checked = 0;
    int originalStart = start;
    start = (start + 1) % kNumPlayers;

    while (!gpGame->IsHuman(start) || gpGame->playerDead[start]) {
        start = (start + 1) % kNumPlayers;
        ++checked;
        if (checked >= kNumPlayers) {
            return NO_PLAYER;
        }
    }
    if (start == originalStart) {
        return NO_PLAYER;
    }
    return start;
}

void HandleRemoteDeadPlayerExit(int iDPGamePos, bool showMsg)
{
    if (!gbRemoteOn)
        return;
    if (iDPGamePos == gpGame->GetLocalPlayerGamePos()) {
        int nextPlayer = GetNextHumanPlayer(iDPGamePos);
        if (nextPlayer != NO_PLAYER) {
            CPlayerDeadMsg msg(iDPGamePos);
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false,
                               true);
            if (iDPGamePos == giCurPlayer) {
                int i;

                giCurPlayer = nextPlayer;
                gpCurPlayer = &gpGame->player[giCurPlayer];
                giCurPlayerBit = 1 << giCurPlayer;
                for (i = 0;
                     i < gpGame->player[giCurPlayer].numHeroes;
                     i++) {
                    hero* currentHero = &gpGame->heroPool
                        [gpGame->player[giCurPlayer].heroes[i]];
                    currentHero->currMobility = currentHero->GetMobility();
                    currentHero->maxMobility = currentHero->currMobility;
                }
                for (i = 0; i < playerData::TAVERN_RECRUIT_COUNT; i++) {
                    if (gpGame->player[giCurPlayer].recruits[i]
                        == eHeroNone)
                        continue;
                    hero* currentHero = gpGame->GetHero(
                        gpGame->player[giCurPlayer].recruits[i]);
                    currentHero->currMobility = currentHero->GetMobility();
                    currentHero->maxMobility = currentHero->currMobility;
                }
                for (i = 0;
                     i < gpGame->player[giCurPlayer].numTowns;
                     i++) {
                    town* currentTown = gpGame->GetTown(
                        gpGame->player[giCurPlayer].towns[i]);
                    if (currentTown->garrisonHero >= 0) {
                        hero* currentHero =
                            gpGame->GetHero(currentTown->garrisonHero);
                        currentHero->currMobility = currentHero->GetMobility();
                        currentHero->maxMobility = currentHero->currMobility;
                        currentHero->IsSleeping = 0;
                    }
                }
            }
            if (!gpGame->TransmitSaveGame(nextPlayer, 0, true, false))
                ShutDown(NULL);
        }
        RemoteCleanup();
    } else {
        CPlayerDeadMsg msg(iDPGamePos);
        TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        HandlePlayerDead(iDPGamePos, showMsg);
    }
}

static int CheckMem()
{
    giTotalHighMem = 16000;
    giHighMemBuffer = 8000;
    return 1;
}

// A dialog icon combines a sprite frame and an optional caption.
// The resource kind determines how to unpack the qualifier.
void type_dialog_icon::set(EGameResource _resource, long _qualifier)
{
    m_resource = _resource;
    m_qualifier = _qualifier;
    m_textWidth = 0;
    m_textHeight = 0;
    m_spriteWidth = 0;
    m_spriteHeight = 0;
    m_spriteFrameIndex = 0;

    if (m_resource == const_no_resource)
        return;

    switch (m_resource) {
    case RES_BUILDING_TT_0:
    case RES_BUILDING_TT_1:
    case RES_BUILDING_TT_2:
    case RES_BUILDING_TT_3:
    case RES_BUILDING_TT_4:
    case RES_BUILDING_TT_5:
    case RES_BUILDING_TT_6:
    case RES_BUILDING_TT_7:
    case RES_BUILDING_TT_8:
        m_spriteName = townBuildingSpriteNames[m_resource - RES_BUILDING_TT_0];
        m_text = GetBuildingName(m_resource - RES_BUILDING_TT_0, m_qualifier);
        m_spriteFrameIndex = m_qualifier;
        break;

    case WOOD:
    case MERCURY:
    case ORE:
    case SULFUR:
    case CRYSTAL:
    case GEMS:
    case GOLD:
        if (m_qualifier > 0)
            m_text = format_string(
                "%d",
                m_qualifier);
        else if (m_qualifier == 0)
            m_text = "";
        else if (m_qualifier < -type_dialog_resource::RESOURCE_LOSS_OFFSET)
            m_text = format_string(
                "%d",
                m_qualifier + type_dialog_resource::RESOURCE_LOSS_OFFSET);
        else
            m_text = format_string((*GameText)[GENERAL_TEXT_PER_DAY_FORMAT], -m_qualifier);
        m_spriteName = "resour82.def";
        m_spriteFrameIndex = m_resource;
        break;

    case RES_SMALL_GOLD:
        if (m_qualifier > 0)
            m_text = format_string(
                "%d",
                m_qualifier);
        else if (m_qualifier == 0)
            m_text = "";
        else if (m_qualifier < -type_dialog_resource::RESOURCE_LOSS_OFFSET)
            m_text = format_string(
                "%d",
                m_qualifier + type_dialog_resource::RESOURCE_LOSS_OFFSET);
        else
            m_text = format_string((*GameText)[GENERAL_TEXT_PER_DAY_FORMAT], -m_qualifier);
        m_spriteName = "resource.def";
        m_spriteFrameIndex = GOLD;
        break;

    case RES_ARTIFACT:
        m_text = akArtifactTraits[static_cast<unsigned short>(m_qualifier)].m_name;
        m_spriteName = "artifact.def";
        m_spriteFrameIndex = static_cast<unsigned short>(m_qualifier);
        break;

    case RES_SPELL:
        m_text = akSpellTraits[m_qualifier].m_name;
        m_spriteName = "spellScr.def";
        m_spriteFrameIndex = m_qualifier;
        break;

    case RES_COLOR:
        m_text = gColors[m_qualifier];
        m_spriteName = "crest58.def";
        m_spriteFrameIndex = m_qualifier;
        break;

    case RES_PRIMARY_SKILL_ATTACK:
    case RES_PRIMARY_SKILL_DEFENSE:
    case RES_PRIMARY_SKILL_POWER:
    case RES_PRIMARY_SKILL_KNOWLEDGE:
        m_spriteName = "pskill.def";
        m_spriteFrameIndex = m_resource - RES_PRIMARY_SKILL_ATTACK;
        if (m_qualifier == 0)
            m_text = "";
        else if (HIWORD(m_qualifier)
                 == HIWORD(hero::PRIMARY_STAT_RESOURCE_QUANTITY))
            m_text = format_string(
                "%d %s",
                static_cast<unsigned short>(m_qualifier),
                gStatNames[m_spriteFrameIndex]);
        else
            m_text = format_string(
                "+%d %s",
                m_qualifier, gStatNames[m_spriteFrameIndex]);
        break;

    case RES_MONSTER: {
        unsigned long count = HIWORD(m_qualifier);
        m_spriteFrameIndex = LOWORD(m_qualifier) + CREATURE_PORTRAIT_FIRST_FRAME;
        if (count != 0) {
            m_text = format_string(
                "%d %s",
                count, GetArmyName(LOWORD(m_qualifier), count));
        } else {
            m_text = GetArmyName(LOWORD(m_qualifier));
        }
        m_spriteName = "twcrport.def";
        break;
    }

    case RES_SECONDARY_SKILL:
        m_text = gSecondarySkillLevels[m_qualifier % kNumMasteries];
        m_text += " ";
        m_text += akSSkillTraits[m_qualifier / kNumMasteries - 1].m_name;
        m_spriteName = "secsk82.def";
        m_spriteFrameIndex = m_qualifier;
        break;

    case RES_EXPERIENCE:
        m_spriteName = "pskill.def";
        m_spriteFrameIndex = PRIMARY_ICON_EXPERIENCE;
        if (m_qualifier == DIALOG_ONE_LEVEL) {
            m_text = (*GameText)[GENERAL_TEXT_ONE_LEVEL_BONUS];
        } else if (m_qualifier == 0) {
            m_text = "";
        } else {
            m_text = format_string(
                "%d",
                m_qualifier);
        }
        break;

    case RES_MANA:
        m_spriteName = "pskill.def";
        m_spriteFrameIndex = PRIMARY_ICON_MANA;
        m_text = format_string(
            "%d %s",
            m_qualifier, (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL]);
        break;

    case RES_GOOD_MORALE:
        m_spriteName = "imrl82.def";
        m_spriteFrameIndex = MORALE_LUCK_NEUTRAL_FRAME + 1;
        break;
    case RES_NEUTRAL_MORALE:
        m_spriteName = "imrl82.def";
        m_spriteFrameIndex = MORALE_LUCK_NEUTRAL_FRAME;
        break;
    case RES_BAD_MORALE:
        m_spriteName = "imrl82.def";
        m_spriteFrameIndex = MORALE_LUCK_NEUTRAL_FRAME - 1;
        break;
    case RES_GOOD_LUCK:
        m_spriteName = "ilck82.def";
        m_spriteFrameIndex = MORALE_LUCK_NEUTRAL_FRAME + 1;
        break;
    case RES_NEUTRAL_LUCK:
        m_spriteName = "ilck82.def";
        m_spriteFrameIndex = MORALE_LUCK_NEUTRAL_FRAME;
        break;
    case RES_BAD_LUCK:
        m_spriteName = "ilck82.def";
        m_spriteFrameIndex = MORALE_LUCK_NEUTRAL_FRAME - 1;
        break;

    default:
        m_spriteName = "resour82.def";
        m_spriteFrameIndex = m_resource;
        break;
    }

    CSprite* image = ResourceManager::GetSprite(m_spriteName.c_str());
    m_spriteWidth = image->GetWidth() + 2;
    m_spriteHeight = image->GetHeight() + 2;
    ResourceManager::Dispose(image);

    if (!m_text.length())
        return;

    m_textWidth = max(m_spriteWidth, 50);

    int wordWidth;
    const char* current = m_text.c_str();
    while (*current) {
        while (*current == ' ')
            ++current;

        wordWidth = 2;
        while (*current && *current != ' ') {
            wordWidth += smallFont->GetCharacterWidth(*current);
            ++current;
        }
        if (wordWidth > m_textWidth)
            m_textWidth = wordWidth;
    }

    m_textWidth = min(m_textWidth, g_dialogIconMaxTextWidth);
    int lines = smallFont->LineLength(m_text.c_str(), m_textWidth);
    m_textHeight = lines * smallFont->fs.height;

    while (lines > 1 && m_textHeight > m_textWidth * 2 / 3) {
        m_textWidth = m_textWidth * 3 / 2;
        m_textWidth = min(m_textWidth, g_dialogIconMaxTextWidth);
        lines = smallFont->LineLength(m_text.c_str(), m_textWidth);
        m_textHeight = lines * smallFont->fs.height;
        if (m_textWidth == g_dialogIconMaxTextWidth)
            break;
    }
}

// Arrange up to eight icons in two rows. Measure the widest icon
// and caption overhang, then wrap the text above the rows. Text taller
// than 200 pixels scrolls. Round the box dimensions to a 64-pixel grid
// and center the icons and their captions in each row.
void CalculateNormalDialogSize(TNormalDialogInfo& dialog_info)
{
    const int maxWrapWidth = 578;
    const int maxTextHeight = 200;
    const int textMargins = 50;
    const int gridMask = TDialogBox::EDGE_SIZE - 1;
    long widest_icon = 0;
    int i;
    long spacing = 0;
    int numIcons = 0;
    int iconRows;
    int icons_per_line;
    int icon_height[g_dialogIconMaxRows];
    int label_height[g_dialogIconMaxRows];
    int row;

    for (i = 0; i < g_dialogIconMaxRows; ++i) {
        icon_height[i] = 0;
        label_height[i] = 0;
    }

    numIcons = 0;
    for (i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        if (dialog_info.icons[i].m_resource != const_no_resource)
            numIcons++;
    iconRows = (numIcons + g_dialogIconsPerRow - 1) / g_dialogIconsPerRow;
    if (iconRows > 0)
        icons_per_line = (numIcons + iconRows - 1) / iconRows;
    for (i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++) {
        if (dialog_info.icons[i].m_resource != const_no_resource) {
            row = i / icons_per_line;
            widest_icon = max(dialog_info.icons[i].m_spriteWidth, widest_icon);
            widest_icon = max(dialog_info.icons[i].m_textWidth, widest_icon);
            spacing = max(spacing, dialog_info.icons[i].m_textWidth
                                      - dialog_info.icons[i].m_spriteWidth);
            icon_height[row] = max(icon_height[row],
                                        dialog_info.icons[i].m_spriteHeight);
            label_height[row] = max(label_height[row],
                                      dialog_info.icons[i].m_textHeight);
        }
    }

    dialog_info.width = 40;
    if (numIcons > 0) {
        icons_per_line = (numIcons + iconRows - 1) / iconRows;
        dialog_info.width = max(dialog_info.width,
                                 icons_per_line * widest_icon
                                     + (icons_per_line - 1) * (spacing + 40)
                                     + 40);
    }

    font* currentFont = medFont;
    int boxHeight = 60;
    int lines;
    dialog_info.m_useTextScroller = false;
    // The final text width depends on the box size.
    dialog_info.text_widget_width = max(
        256, currentFont->longest_word_length(dialog_info.dialog_text.c_str()));
    int maximum_width =
        currentFont->LongestLineWidth(dialog_info.dialog_text.c_str());
    bool width_changed;
    do {
        width_changed = false;
        lines = currentFont->LineLength(dialog_info.dialog_text.c_str(),
                                        dialog_info.text_widget_width);
        dialog_info.text_widget_height = lines * currentFont->fs.height;
        if (maximum_width <= dialog_info.text_widget_width) {
            dialog_info.text_widget_width = maximum_width;
            break;
        }
        if (dialog_info.text_widget_width < maxWrapWidth
            && (dialog_info.text_widget_height > maxTextHeight
                || 3 * dialog_info.text_widget_height
                       > 2 * dialog_info.text_widget_width)) {
            dialog_info.text_widget_width =
                min(3 * dialog_info.text_widget_width / 2, maxWrapWidth);
            width_changed = true;
        } else {
            dialog_info.text_widget_width =
                currentFont->LongestWrappedLineWidth(
                    dialog_info.dialog_text.c_str(),
                    dialog_info.text_widget_width);
        }
    } while (width_changed);
    if (dialog_info.text_widget_height > maxTextHeight) {
        dialog_info.text_widget_height = maxTextHeight;
        dialog_info.m_useTextScroller = true;
    }

    dialog_info.width = max(dialog_info.width, dialog_info.text_widget_width + textMargins);
    dialog_info.width = (dialog_info.width + gridMask) & ~gridMask;
    if (dialog_info.iMBType == NORMAL_DIALOG_POPUP
        && dialog_info.width < 128)
        dialog_info.width = 128;
    else if (dialog_info.iMBType != NORMAL_DIALOG_POPUP
        && dialog_info.width < 256)
        dialog_info.width = 256;
    dialog_info.text_widget_width = dialog_info.width - textMargins;

    boxHeight += dialog_info.text_widget_height;
    if (numIcons > 0) {
        boxHeight += 20;
        for (row = 0; row < iconRows; row++)
            boxHeight += icon_height[row] + label_height[row];
        boxHeight += (iconRows - 1) * 20;
    }
    if (dialog_info.iMBType != NORMAL_DIALOG_POPUP)
        boxHeight += 50;
    dialog_info.height = (boxHeight + gridMask) & ~gridMask;
    dialog_info.height = max(dialog_info.height, 128);
    dialog_info.text_widget_y += (dialog_info.height - boxHeight) / 2;
    // Even a box one pixel short of the edge is centered again.
    if (dialog_info.x == DIALOG_CENTER
        || dialog_info.width + dialog_info.x >= SCREEN_WIDTH - 1)
        dialog_info.x = (SCREEN_WIDTH - dialog_info.width) / 2;
    if (dialog_info.y == DIALOG_CENTER
        || dialog_info.height + dialog_info.y >= SCREEN_HEIGHT - 1)
        dialog_info.y = (SCREEN_HEIGHT - dialog_info.height) / 2;
    if (numIcons == 0)
        return;

    // A row holds up to four icons. With two rows the odd icon goes
    // above. Each caption is centered below its own sprite.
    //
    //    [0] [1] [2] [3]   seven icons
    //      [4] [5] [6]
    //
    // Leave another 50 pixels for buttons unless this is a popup.
    //
    // Retail bug: with two rows, the lower one is placed by the caption
    // height of the upper one. Captions that are much taller in one row
    // than in the other run into the icons or buttons below them.
    int iconY = dialog_info.height - 30 - label_height[0];
    if (dialog_info.iMBType != NORMAL_DIALOG_POPUP)
        iconY -= 50;
    if (iconRows == g_dialogIconMaxRows)
        iconY -= icon_height[1] + label_height[1] + 20;
    i = 0;
    for (row = 0; row < iconRows; row++) {
        icons_per_line = (numIcons - i + iconRows - row - 1) / (iconRows - row);
        switch (icons_per_line) {
        case 1:
            dialog_info.icons[i].m_spriteX =
                (dialog_info.width - dialog_info.icons[i].m_spriteWidth) / 2;
            break;
        case 2:
            dialog_info.icons[i].m_spriteX =
                (dialog_info.width - 40 - spacing) / 2
                - dialog_info.icons[i].m_spriteWidth;
            dialog_info.icons[i + 1].m_spriteX =
                (dialog_info.width + spacing + 40) / 2;
            break;
        case 3:
            dialog_info.icons[i + 1].m_spriteX =
                (dialog_info.width - dialog_info.icons[i + 1].m_spriteWidth) / 2;
            dialog_info.icons[i].m_spriteX =
                dialog_info.icons[i + 1].m_spriteX - 40
                - dialog_info.icons[i].m_spriteWidth;
            dialog_info.icons[i + 2].m_spriteX =
                dialog_info.icons[i + 1].m_spriteX
                + dialog_info.icons[i + 1].m_spriteWidth + 40;
            break;
        case 4:
            dialog_info.icons[i + 1].m_spriteX =
                (dialog_info.width - 40 - spacing) / 2
                - dialog_info.icons[i + 1].m_spriteWidth;
            dialog_info.icons[i].m_spriteX =
                dialog_info.icons[i + 1].m_spriteX - 40
                - dialog_info.icons[i].m_spriteWidth;
            dialog_info.icons[i + 2].m_spriteX =
                (dialog_info.width + spacing + 40) / 2;
            dialog_info.icons[i + 3].m_spriteX =
                dialog_info.icons[i + 2].m_spriteX + 40
                + dialog_info.icons[i + 2].m_spriteWidth;
            break;
        }
        for (int k = 0; k < icons_per_line; k++) {
            dialog_info.icons[i].m_textY = iconY;
            dialog_info.icons[i].m_spriteY =
                iconY - dialog_info.icons[i].m_spriteHeight;
            dialog_info.icons[i].m_textX =
                dialog_info.icons[i].m_spriteX
                + (dialog_info.icons[i].m_spriteWidth
                   - dialog_info.icons[i].m_textWidth) / 2;
            i++;
        }
        iconY += icon_height[1] + label_height[1] + 20;
    }
}

// Retail bug: the size calculation adjusts text_widget_y without an
// initial value. This caller only takes the width and height.
void get_quickview_size(const char* text, int* width, int* height)
{
    TNormalDialogInfo dialog_info;
    dialog_info.dialog_text = text;
    dialog_info.x = DIALOG_CENTER;
    dialog_info.y = DIALOG_CENTER;
    dialog_info.iMBType = NORMAL_DIALOG_POPUP;
    for (int i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        dialog_info.icons[i].set(const_no_resource, 0);
    CalculateNormalDialogSize(dialog_info);
    *width = dialog_info.width;
    *height = dialog_info.height;
}

// Active dialog, saved and restored when a nested dialog opens.
static TDialogBox* pNormalDialogWindow = NULL;

TDialogBox* GetCurrentNormalDialog()
{
    return pNormalDialogWindow;
}

// Destroy the eight icons before releasing the dialog text.

void NormalDialogTimeOut(const char* cText, int iMBType, int timeOut,
    int x, int y, int iResType1, int iResExtra1, int iResType2,
    int iResExtra2, int iSpecial, int iResType3, int iResExtra3)
{
    NormalDialog(cText, iMBType, x, y, iResType1, iResExtra1,
                 iResType2, iResExtra2, iSpecial, timeOut,
                 iResType3, iResExtra3);
}

// Fill three icon slots, clear the other five and pass the sized
// dialog to DoNormalDialog by value.
void NormalDialog(const char* cText, int iMBType, int x, int y,
    int iResType1, int iResExtra1, int iResType2, int iResExtra2,
    int iSpecial, int iTimeout, int iResType3, int iResExtra3)
{
    TNormalDialogInfo dialog_info;
    dialog_info.dialog_text = cText;
    dialog_info.x = x;
    dialog_info.y = y;
    // The Chinese edition starts dialogs at 612 by 356 pixels.
    // English editions start them at 256 by 128.
    dialog_info.width = 256;
    dialog_info.height = 128;
    // Retail bug: the text field ends 30 pixels before the right edge but
    // starts 20 from the left one, so the text sits 5 pixels left of the
    // middle.
    dialog_info.text_widget_x = 20;
    dialog_info.text_widget_y = 30;
    dialog_info.iMBType = iMBType;
    dialog_info.iSpecial = iSpecial;
    dialog_info.timeout = iTimeout;
    dialog_info.icons[0].set(static_cast<EGameResource>(iResType1), iResExtra1);
    dialog_info.icons[1].set(static_cast<EGameResource>(iResType2), iResExtra2);
    dialog_info.icons[2].set(static_cast<EGameResource>(iResType3), iResExtra3);
    for (int i = 3; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        dialog_info.icons[i].set(const_no_resource, -1);
    CalculateNormalDialogSize(dialog_info);
    DoNormalDialog(dialog_info);
}

// Passing the dialog by value copies all eight icons.

void DoNormalDialog(TNormalDialogInfo dialog_info)
{
    if (!gbRemoteOn
            && !g_turnDuration.IsOn()
            && !gbGoSolo)
        dialog_info.timeout = 0;

    // Values from 2 through 19999 are delays in milliseconds. Other
    // values already name a deadline, with zero leaving the timer off.
    if (dialog_info.timeout > 1 && dialog_info.timeout < 20000)
        giDialogTimeout = GameTime::Get() + dialog_info.timeout;
    else
        giDialogTimeout = dialog_info.timeout;

    if (!giDialogTimeout && g_turnDuration.IsClose(DIALOG_TIMEOUT_MS))
        giDialogTimeout = GameTime::Get() + DIALOG_TIMEOUT_MS;

    if (!giDialogTimeout && pDPlay) {
        CNetMsgHandler* pNetMsgHandler = pDPlay->GetNetMsgHandler();
        if (pNetMsgHandler && pNetMsgHandler->GetAbortPopupMsg())
            giDialogTimeout = GameTime::Get() + DIALOG_TIMEOUT_MS;
    }

    if (gbGameOver)
        giDialogTimeout = 0;

    TDialogBox* pSaveNormalDialogWindow;
    int SaveNormalDialogType;
    int SaveNormalDialogSelection;
    giNormalDialogStart = GameTime::Get();
    pSaveNormalDialogWindow = pNormalDialogWindow;
    SaveNormalDialogType = giNormalDialogMBType;
    SaveNormalDialogSelection = g_normalDialogReturnValue;
    giNormalDialogMBType = dialog_info.iMBType;
    g_normalDialogReturnValue = -1;

    pNormalDialogWindow = new TDialogBox(
        dialog_info.x, dialog_info.y,
        dialog_info.width, dialog_info.height,
        heroWindow::SAVEBACK | heroWindow::DROP_SHADOW);
    if (!pNormalDialogWindow) {
        MemError();
    }

    // Never read.
    // The palette broadcast takes the message fields as separate arguments.
    message msg;
    playerData* localPlayer = gpGame->GetLocalPlayer();
    if (localPlayer) {
        for (int id = pNormalDialogWindow->beginID;
             id <= pNormalDialogWindow->endID; ++id) {
            pNormalDialogWindow->BroadcastMessage(
                MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS, id,
                gpGame->GetLocalPlayerGamePos());
        }
    }

    const int textWidgetId = 1;
    std::vector<widget*> widgets;
    textWidget* text;

    if (dialog_info.m_useTextScroller) {
        widgets.push_back(new type_text_scroller(
            dialog_info.dialog_text.c_str(),
            dialog_info.text_widget_x, dialog_info.text_widget_y,
            dialog_info.text_widget_width, dialog_info.text_widget_height,
            "medfont.fnt",
            font::PRIMARY, slider::BROWN));
    } else {
        text = new textWidget(
            dialog_info.text_widget_x, dialog_info.text_widget_y,
            dialog_info.text_widget_width, dialog_info.text_widget_height,
            dialog_info.dialog_text.c_str(),
            "medfont.fnt",
            font::PRIMARY, textWidgetId, font::CENTER_JUSTIFIED);
        widgets.push_back(text);
    }

    // The button positions include the one-pixel frames.
    //
    //     left frame    center    right frame
    //   +------------+     |     +------------+
    //   |     66     |--8--|--8--|     66     |
    //   +------------+           +------------+
    const int halfGap = 8;
    int LeftButtonLoc = dialog_info.width / 2 - (BUTTON_BOX_WIDTH + halfGap);
    if (LeftButtonLoc < 1)
        LeftButtonLoc = 1;

    int rightButtonLoc = dialog_info.width / 2 + halfGap;
    if (rightButtonLoc > dialog_info.width - BUTTON_BOX_WIDTH)
        rightButtonLoc = dialog_info.width - BUTTON_BOX_WIDTH;
    int centerButtonLoc = (dialog_info.width - BUTTON_BOX_WIDTH) / 2;
    int buttonY = dialog_info.height - (BUTTON_BOX_HEIGHT + 30);

    // The one-pixel border uses the button's ID plus 100.
    const int frameIdOffset = 100;
    button* dialogButton;
    border* frame;
    switch (dialog_info.iMBType) {
    case NORMAL_DIALOG_YESNO: {
        frame = new bitmapBorder(
            LeftButtonLoc, buttonY, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
            DIALOG_RETURN_ACCEPT + frameIdOffset,
            "Box64x30.pcx", widget::BITMAP_BORDER);
        dialogButton = new button(
            LeftButtonLoc + 1, buttonY + 1, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
            DIALOG_RETURN_ACCEPT,
            "iOkay.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);

        frame = new bitmapBorder(
            rightButtonLoc, buttonY, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
            DIALOG_RETURN_DECLINE + frameIdOffset,
            "Box64x30.pcx", widget::BITMAP_BORDER);
        dialogButton = new button(
            rightButtonLoc + 1, buttonY + 1, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
            DIALOG_RETURN_DECLINE,
            "iCancel.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);
        break;
    }

    case NORMAL_DIALOG_OK_CANCEL:
    case NORMAL_DIALOG_CHOOSE_OPTIONAL: {
        frame = new bitmapBorder(
            rightButtonLoc, buttonY, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
            DIALOG_RETURN_CANCEL + frameIdOffset,
            "Box64x30.pcx", widget::BITMAP_BORDER);
        dialogButton = new button(
            rightButtonLoc + 1, buttonY + 1, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
            DIALOG_RETURN_CANCEL,
            "iCancel.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);

        frame = new bitmapBorder(
            LeftButtonLoc, buttonY, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
            DIALOG_RETURN_OK + frameIdOffset,
            "Box64x30.pcx", widget::BITMAP_BORDER);
        dialogButton = new button(
            LeftButtonLoc + 1, buttonY + 1, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
            DIALOG_RETURN_OK,
            "iOkay.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER);
        if (dialog_info.iMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL)
            dialogButton->enable(false);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);
        break;
    }

    case NORMAL_DIALOG_DEFAULT:
    case NORMAL_DIALOG_WAIT_OK: {
        frame = new bitmapBorder(
            centerButtonLoc, buttonY, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
            DIALOG_RETURN_OK + frameIdOffset,
            "Box64x30.pcx", widget::BITMAP_BORDER);
        dialogButton = new button(
            centerButtonLoc + 1, buttonY + 1, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
            DIALOG_RETURN_OK,
            "iOkay.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);
        break;
    }

    case NORMAL_DIALOG_CHOOSE: {
        frame = new bitmapBorder(
            centerButtonLoc, buttonY, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
            DIALOG_RETURN_OK + frameIdOffset,
            "Box64x30.pcx", widget::BITMAP_BORDER);
        dialogButton = new button(
            centerButtonLoc + 1, buttonY + 1, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
            DIALOG_RETURN_OK,
            "iOkay.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER);
        dialogButton->enable(false);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);
        break;
    }

    case NORMAL_DIALOG_WAIT_CANCEL: {
        frame = new bitmapBorder(
            centerButtonLoc, buttonY, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
            DIALOG_RETURN_CANCEL + frameIdOffset,
            "Box64x30.pcx", widget::BITMAP_BORDER);
        dialogButton = new button(
            centerButtonLoc + 1, buttonY + 1, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
            DIALOG_RETURN_CANCEL,
            "iCancel.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);
        break;
    }
    }

    iconWidget* image;
    int i;
    for (i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; ++i) {
        if (dialog_info.icons[i].m_resource == const_no_resource)
            break;
        image = new iconWidget(
            dialog_info.icons[i].m_spriteX,
            dialog_info.icons[i].m_spriteY,
            dialog_info.icons[i].m_spriteWidth,
            dialog_info.icons[i].m_spriteHeight,
            NO_WIDGET_ID, dialog_info.icons[i].m_spriteName.c_str(),
            dialog_info.icons[i].m_spriteFrameIndex);
        if (!image) {
            MemError();
        }
        widgets.push_back(image);

        if (dialog_info.icons[i].m_text.length() > 0) {
            text = new textWidget(
                dialog_info.icons[i].m_textX,
                dialog_info.icons[i].m_textY,
                dialog_info.icons[i].m_textWidth,
                dialog_info.icons[i].m_textHeight,
                dialog_info.icons[i].m_text.c_str(),
                "smalfont.fnt",
                font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED);
            if (!text) {
                MemError();
            }
            widgets.push_back(text);
        }

        frame = new type_normal_dialog_frame(
            dialog_info.icons[i].m_spriteX - 1,
            dialog_info.icons[i].m_spriteY - 1,
            dialog_info.icons[i].m_spriteWidth + 2,
            dialog_info.icons[i].m_spriteHeight + 2,
            DIALOG_RETURN_CHOICE_1 + i,
            dialog_info.icons[i].m_resource,
            dialog_info.icons[i].m_qualifier);
        frame->set_visible(false);
        widgets.push_back(frame);
    }

    if (dialog_info.iSpecial == NORMAL_DIALOG_SHOW_OR_TEXT) {
        long text_x;
        long text_y;
        long textWidth = medFont->LineWidth(
            (*GameText)[GENERAL_TEXT_OR]);
        long textHeight = medFont->fs.height;
        text_x = (dialog_info.width - textWidth) / 2;
        text_y = dialog_info.icons[0].m_textY - textHeight;
        text = new textWidget(
            text_x, text_y, textWidth, textHeight,
            (*GameText)[GENERAL_TEXT_OR],
            "medfont.fnt",
            font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED);
        if (!text) {
            MemError();
        }
        widgets.push_back(text);
    }

    for (i = 0; i < widgets.size(); ++i)
        pNormalDialogWindow->AddWidget(widgets[i], APPEND_PRIORITY);

    mouseManager::EPointerSet oldSet = gpMouseManager->GetSet();
    int oldFrame = gpMouseManager->GetFrame();
    gpMouseManager->ShowPointer(true);
    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);

    VideoPause();
    if (gbGoSolo)
        giDialogTimeout = GameTime::Get() + SOLO_DIALOG_TIMEOUT_MS;

    if (dialog_info.iMBType == NORMAL_DIALOG_WAIT_CANCEL
            || dialog_info.iMBType == NORMAL_DIALOG_WAIT_OK) {
        gpWindowManager->DoDialog(pNormalDialogWindow, WaitHandler);
    } else if (dialog_info.iMBType == NORMAL_DIALOG_POPUP) {
        gpWindowManager->DoQuickView(pNormalDialogWindow);
    } else {
        gpWindowManager->DoDialog(
            pNormalDialogWindow, NormalDialogHandler);
    }
    VideoResume();

    delete pNormalDialogWindow;
    gpMouseManager->SetPointer(oldFrame, oldSet);
    pNormalDialogWindow = pSaveNormalDialogWindow;

    for (i = 0; i < widgets.size(); ++i)
        delete widgets[i];

    g_normalDialogReturnValue = SaveNormalDialogSelection;
    giNormalDialogMBType = SaveNormalDialogType;
}

// Show up to eight resources per page. Only the first page includes the
// description.
void extended_dialog(const char* text,
                     std::vector<type_dialog_resource>& resources,
                     long x, long y, long timeout)
{
    long i = 0;
    int icon;

    do {
        int count = resources.size() - i;
        if (count > TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT)
            count = TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT;

        TNormalDialogInfo dialog_info;
        dialog_info.dialog_text = text;
        dialog_info.timeout = timeout;
        dialog_info.x = x;
        dialog_info.y = y;
        // The Chinese edition starts dialogs at 612 by 356 pixels.
        // English editions start them at 256 by 128.
        dialog_info.width = 256;
        dialog_info.height = 128;
        dialog_info.text_widget_x = 25;
        dialog_info.text_widget_y = 30;
        dialog_info.iMBType = NORMAL_DIALOG_DEFAULT;
        dialog_info.iSpecial = NORMAL_DIALOG_NO_SPECIAL;

        for (icon = 0; icon < count; ++icon) {
            dialog_info.icons[icon].set(resources[i].resource, resources[i].qualifier);
            ++i;
        }
        while (icon < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT)
            dialog_info.icons[icon++].set(const_no_resource, -1);

        text = "";
        CalculateNormalDialogSize(dialog_info);
        DoNormalDialog(dialog_info);
    } while (i < resources.size());
}

unsigned short GetMapExtra(int x, int y, int z)
{
    return mapExtra[x + y * MAP_WIDTH + z * MAP_WIDTH * MAP_HEIGHT];
}

unsigned short* GetMapExtraPtr(int x, int y, int z)
{
    return &mapExtra[x + y * MAP_WIDTH + z * MAP_WIDTH * MAP_HEIGHT];
}
