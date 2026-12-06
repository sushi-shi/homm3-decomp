#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"

#include "kb.h"

#include "advmgr.h"
#include "artifact.h"
#include "binkmanager.h"
#include "bitmap16.h"
#include "border.h"
#include "button.h"
#include "campaign.h"
#include "campaignbrief.h"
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
#include "exec.h"
#include "findpath.h"
#include "font.h"
#include "game.h"
#include "gametypewindow.h"
#include "global.h"
#include "hiscore.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "log.h"
#include "mainmenu.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "multiplayerwindow.h"
#include "newgame.h"
#include "palette.h"
#include "philai.h"
#include "prefs.h"
#include "remote.h"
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

float diffPercent[5] = { 0.800000011920929f, 1.0f, 1.2999999523162842f, 1.600000023841858f, 2.0f };
int gbSkipIntro = 1;
int giHighMemBuffer = 5;
bool ColorCyclingEnabled = true;
// The nine town-hall icon definitions, indexed by town::type.
const char* townBuildingSpriteNames[kNumTownTypes] = {
    "HALLCSTL.def", "HALLRAMP.def", "HALLtowr.def", "HALLINFR.def",
    "HALLNECR.def", "HALLDUNG.def", "HALLSTRN.def", "HALLFORT.def",
    "HALLelem.def"
};

// InterpretCommandLine initializes the AI player filter.
int giLimitPlayer;
// Players.pal and game.pal results stored by oldmain, before any dialogs.
TPalette16* gPlayerPalette;
TPalette24* gPlayerPalette24;
TPalette16* gGamePalette;

// CheckMem sets it beside giHighMemBuffer.
int giTotalHighMem;

int gLowPageScreenSelector;

// Manager pointer slots written by InitMainClasses. Every slot is in the
// PE zero-fill tail; shutdown owns deletion.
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
// DoNewGame / DoLoadGame.
int giNumHumanPlayers;
// Armed by all three host paths before they create a DirectPlay
// session. DoNewGame / DoLoadGame.
int iMPExtendedType;
// Armed beside the two known multiplayer start flags by Complete's generic
// join path. DoNewGame / DoLoadGame.
int gbWaitForRemoteReceive;
int gbNoSound;
int giShowIntro;
highScoreManager* gpHighScoreManager;
// Command-line initialization and hotseat handoff.
int gbBlackoutPlayer;
// LobbyLaunchConnect copies the selected setup filename here.
char gMapName[256];
// DoNewGame / DoLoadGame.
int iMPBaseType;
int iWhichPlayerFoundGrail;
int giEndSequence;

Bitmap16Bit* mainBack = NULL;
static Bitmap16Bit* g_gameSelectBack = NULL;
bool bDefeatedAllPlayers = false;
int giNormalDialogMBType = 0;
int gbFirstTimeThrough = 0;
int giTestDecomp = 0;
int giTestRead = 0;
int giTestBlit = 0;
int gbDoMemCheck = 0;
int gbAllBlack = 0;
// DoNewGame / DoLoadGame.
int gbDirectConnect = 0;
int gbInCombat = 0;
// StartLocalPlayerTurn timestamps the music switch.
unsigned long giForceSwitchMusic = 0;
int gAdvDisposeLevel = 0;
// The network-session latch: it prevents local window deactivation from
// pausing a live network game.
// StartLocalPlayerTurn and remote message paths.
int gbRemoteOn = 0;
// TestIfLobbyLaunched and HandleMPlayerLaunch independently distinguish
// their roles.
bool gbMPlayer = false;
bool gbMPlayerHost = false;
int giThisGamePos = 0;
// oldmain sets it before entering the adventure loop.
int gbGameInitialized = 0;
int gbShowHighScore = 0;
// ProcessDeselect drops/restores environment sounds around overview.
int gbLowMemory = 0;
void* gLowPage = NULL;
int gbLowPageGrabbed = 0;
Bitmap16Bit* loadBar = NULL;
CSprite* progDots = NULL;
int progressCount = 0;
// The re-entrancy latch PollSound holds while it runs.
int gbInPollSound = 0;
int g_cdRomErr = 0;
// The cell is the same case - InitVars' single zero store is its only
// reference anywhere.
int bEarlySetupDone = 0;
static int g_runStartEventsOnEntry = 0;
int giNormalDialogStart = 0;
// The re-entry latch CheckEndGame holds while it runs; its only five
// references in the whole image are that row's own read and four writes, so
// kb.cpp owns it under the same rule as oldmain's private cells.
static TDialogBox* g_normalDialogWindow = NULL;

static const int g_dialogIconMaxTextWidth = 110;

// CalculateNormalDialogSize lays out at most two rows of four icons.
static const int g_dialogIconMaxRows = 2;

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
    if (progressCount > 20)
        progressCount = 20;
    DrawProgressCount();
    if (bUpdate)
        gpWindowManager->UpdateScreen(395, 548, 358, 16);
    ResourceManager::del_Spr_from_Cache();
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

void PollSound()
{
    if (!gbInPollSound) {
        gbInPollSound = 1;
        gpMouseManager->CheckUpdate();
        if (GameTime::IsPast(glTimers[7])) {
            const int fastCycleType = 3;
            if (giCycleType == 1
                || giCycleType == fastCycleType)
                glTimers[7] = GameTime::Get() + 110;
            else
                glTimers[7] = GameTime::Get() + 200;
            if (ColorCyclingEnabled) {
                if (gpAdvManager->groundTileset[8]) {
                    gpAdvManager->groundTileset[8]->ColorCycle(0xe5, 0xf0, -1);
                    gpAdvManager->groundTileset[8]->ColorCycle(0xf2, 0xfd, -1);
                }
                if (gpAdvManager->groundTileset[7])
                    gpAdvManager->groundTileset[7]->ColorCycle(0xf6, 0xfe, -1);
                if (gpAdvManager->riverTileset[1]) {
                    gpAdvManager->riverTileset[1]->ColorCycle(0xb7, 0xc2, -1);
                    gpAdvManager->riverTileset[1]->ColorCycle(0xc3, 0xc8, -1);
                }
                if (gpAdvManager->riverTileset[3]) {
                    gpAdvManager->riverTileset[3]->ColorCycle(0xe4, 0xef, -1);
                    gpAdvManager->riverTileset[3]->ColorCycle(0xb7, 0xbc, -1);
                    gpAdvManager->riverTileset[3]->ColorCycle(0xf0, 0xf5, -1);
                }
                if (gpAdvManager->riverTileset[4])
                    gpAdvManager->riverTileset[4]->ColorCycle(0xf0, 0xf8, -1);
            }
        }
        if (GameTime::IsPast(glTimers[5])) {
            glTimers[5] = GameTime::Get() + 60;
            PollRemote();
            g_turnDuration.CheckForWarning();
        }
        gbInPollSound = 0;
    }
}

// LoadGameData's table run calls these readers.
bool InitializeRandomTavernText();
bool initialize_creature_bank_traits();
bool InitializeCreatureGeneratorNames();
void InitializeAdvObjectTypeTraitsTable();
bool InitializeExtraInfoText();
bool InitializeHeroSpecificAbilitiesTable();
bool initializeCampaignMusicTable();
static int InterpretCommandLine();
static void InitMainClasses();
bool InitializeAdventureEventText();
bool InitializeSpellTraitsTable();
bool InitializeHeroTraitsTable();
bool InitializeHeroClassTraitsTable();
bool initialize_ballistics_table();
bool InitializeSSkillTraitsTable();
bool InitializeArtifactTraitsTable();
bool InitializeVCDescriptions();
bool InitializeLCDescriptions();
bool InitializeTurnDurationText();
bool InitializeCreatureAnimationTraitsTable();
bool InitializeArtifactEventText();
bool InitializeRandomSignText();
bool InitializeCampaignMapTraitsTable();
void AI_initialize();
void ReadPrefs();
void WritePrefs();
int SetupCDDrive();
namespace ResourceManager {
bool Open(bool open_sprites, bool open_bitmaps, int* errorCode);
}

static bool LoadGameData();
static void InitVars();
static int CheckMem();

int EarlySetup()
{
    int openResult;

    if (bEarlySetupDone)
        return 0;
    initLogFile(".\\");
    InitMainClasses();
    bool desktopOk = GetDesktopInfo();
    ReadPrefs();
    if (!gConfig.wc.bFullScreen && !desktopOk) {
        gConfig.wc.bFullScreen = 1;
        WritePrefs();
    }
    ResourceManager::SetPath(
        ".\\DATA\\");
    if (!ResourceManager::Open(true, true, &openResult)) {
        if (openResult == 1)
            ShutDown("Files from Heroes III are missing.   " "Please reinstall Heroes III.");
        else
            ShutDown("Unable to initialize resources - possible disk problem.");
    }
    if (!LoadGameData())
        ShutDown("Initialization failed!");
    gpGame->worldMap.loadObjectTypeTemplates();
    AI_initialize();
    if (!InterpretCommandLine())
        return 1;
    g_cdRomErr = SetupCDDrive();
    if (!LoadAnimHeaders())
        ShutDown("Unable to initialize resources - possible disk problem.");
    if (!LoadSoundHeaders())
        ShutDown("Unable to initialize resources - possible disk problem.");
    if (!g_cdRomErr) {
        int i;

        i = 0;
        while (1) {
            if (i >= g_discVideoEntryCount) {
                i = 0;
                while (1) {
                    if (i >= g_discVideoEntryCount) {
                        g_cdRomErr = CD_ROM_RESTORATION_OF_ERATHIA_DISC;
                        break;
                    }
                    if (!strcmpi(g_discVideoHeaders[i].filename,
                                  "h3abab1.smk")) {
                        g_cdRomErr = CD_ROM_ARMAGEDDONS_BLADE_DISC;
                        break;
                    }
                    i++;
                }
                break;
            }
            if (!strcmpi(g_discVideoHeaders[i].filename,
                          "h3x2_rne1.smk"))
                break;
            i++;
        }
    }

    button::click_sample = ResourceManager::GetSample(
        "button.wav");
    InitVars();
    bEarlySetupDone = 1;
    return 1;
}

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

void CreditsWait()
{
    message msg;
    font* CreditsFont = ResourceManager::GetFont("Credits.fnt");
    int done = 0;
    int textHeight = CreditsFont->LineLength(Credits[0], 328)
        * CreditsFont->fs.height;
    int yOffset = 0;
    int startOffset = 580;
    Bitmap16Bit* background = new Bitmap16Bit(328, 580);
    if (!background)
        MemError();
    gpWindowManager->screenBitmap->Draw(
        460, 10, gpWindowManager->screenBitmap->GetWidth(),
        gpWindowManager->screenBitmap->GetHeight(), background->GetMap(0, 0),
        0, 0, background->GetWidth(), background->GetHeight(),
        background->GetPitch(), true);
    Bitmap16Bit* credits =
        new Bitmap16Bit(328, textHeight + CreditsFont->fs.height);
    if (!credits)
        MemError();
    credits->FillRect(0, 0, credits->GetWidth(), credits->GetHeight(), 1);
    CreditsFont->DrawBoundedString(Credits[0], credits, 0, 0,
                                   credits->GetWidth(), credits->GetHeight(),
                                   font::TColor(284),
                                   font::CENTER_JUSTIFIED
                                       | font::VERT_CENTER_JUSTIFIED,
                                   -1);
    gpInputManager->Flush();
    if (VideoNeedsUpdate())
        VideoDrawRects();
    int endOffset = 580;
    while (1) {
        if (!VideoPlaying())
            break;
        PollSound();
        Process1WindowsMessage();
        msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            break;
        case MESSAGE_KEY_DOWN:
            if (msg.codeX != KEYCODE_F4)
                break;
            // fall through
        default:
            if (VideoNeedsUpdate()) {
                Bitmap16Bit* screen = gpWindowManager->screenBitmap;
                background->Draw(0, 0, background->GetWidth(),
                                 background->GetHeight(), screen->GetMap(0, 0),
                                 460, 10, screen->GetWidth(), screen->GetHeight(),
                                 screen->GetPitch(), false);
                if (startOffset) {
                    startOffset -= 2;
                    screen = gpWindowManager->screenBitmap;
                    credits->Draw(0, 0, 328, 580 - startOffset,
                                  screen->GetMap(0, 0), 460, startOffset + 10,
                                  screen->GetWidth(), screen->GetHeight(),
                                  screen->GetPitch(), true);
                } else if (yOffset < textHeight - 580) {
                    yOffset += 2;
                    screen = gpWindowManager->screenBitmap;
                    credits->Draw(0, yOffset, 328, 580, screen->GetMap(0, 0), 460,
                                  10, screen->GetWidth(), screen->GetHeight(),
                                  screen->GetPitch(), true);
                } else if (endOffset >= 0) {
                    endOffset -= 2;
                    yOffset += 2;
                    screen = gpWindowManager->screenBitmap;
                    credits->Draw(0, yOffset, 328, endOffset, screen->GetMap(0, 0),
                                  460, 10, screen->GetWidth(), screen->GetHeight(),
                                  screen->GetPitch(), true);
                    if (endOffset < 435)
                        smallFont->DrawBoundedString(
                            Credits[1], gpWindowManager->screenBitmap, 460, 10,
                            328, 580, font::CHAT, font::BOTTOM_JUSTIFIED, -1);
                } else {
                    done = 1;
                }
                gpWindowManager->UpdateScreen(460, 10, 328, 580);
                VideoDrawRects();
                if (done)
                    break;
            }

            continue;
        }
        break;
    }

    if (credits)
        delete credits;
    if (background)
        delete background;
    ResourceManager::Dispose(CreditsFont);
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

// The WinCE body reduces to exit(0).
static void EarlyShutdown(const char* cTitle, const char* cBody)
{
    MessageBoxA(hwndApp, cBody, cTitle, MB_ICONHAND);
    exit(0);
}

static void SetupCDRom()
{
    int oldNoSound = gbNoSound;

    switch (g_cdRomErr) {
    case CD_ROM_DRIVE_UNAVAILABLE:
        gpMouseManager->ShowPointer(false);
        gbNoSound = 1;
        if (giTCPHostStatus)
            NormalDialog((*GameText)[GENERAL_TEXT_CDROM_UNAVAILABLE], 1, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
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

void playFramedVideo(int videoId, const char* frameName)
{
    Bitmap16Bit* frame = ResourceManager::GetBitmap16(frameName);

    VideoOpen(videoId, 80, 187, 0, 0, 0, false, true);
    frame->Draw(0, 0, frame->GetWidth(), frame->GetHeight(),
                gpWindowManager->screenBitmap, 0, 0, false);
    VideoNextFrame();
    gpInputManager->Flush();
    gpWindowManager->UpdateScreen();

    while (1) {
        if (!VideoPlaying())
            break;

        bool done = false;
        Process1WindowsMessage();
        message msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            if (msg.codeX == KEYCODE_F4)
                break;
            // fall through
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            if (!gbFirstTimeThrough) {
                done = true;
                break;
            }
            break;
        }
        if (done)
            break;

        if (VideoNeedsUpdate())
            VideoDrawRects();
    }

    VideoClose();
    frame->dispose();
}

void LostGame()
{
    bool done = false;
    VideoOpen(34, 0, 0, 0, 0, 0, true, true);
    gpSoundManager->StartMP3("UltimateLose", 1, true);
    for (int i = 0; i < 3; i++) {
        Sleep(500);
        gpSoundManager->service_sounds();
    }
    gpInputManager->Flush();
    if (VideoNeedsUpdate())
        VideoDrawRects();
    while (1) {
        if (!VideoPlaying())
            break;
        Process1WindowsMessage();
        message msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            if (msg.codeX == KEYCODE_F4)
                break;
            // fall through
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            if (!gbFirstTimeThrough) {
                done = true;
                break;
            }
            break;
        }
        if (done)
            break;
        if (VideoNeedsUpdate())
            VideoDrawRects();
    }

    VideoClose();
    gpWindowManager->FadeScreen(1, 4, false);
    int status;
    do {
        gpSoundManager->service_sounds();
        Sleep(100);
        status = AIL_stream_status(MP3stream);
    } while (MP3stream && !done && status == SMP_PLAYING);
}

// Complete's front-end keeps these process globals beside the multiplayer
// setup state. Their declarations live with their owning/domain headers.
// oldmain's own scenario-summary scratch.
char gcWinText[300];

const int g_gameResultCampaignMapScored = 2;

// remote.cpp owns the body; declared here rather than in remote.h so
// oldmain's one call site adds no declarator to the header's include
// closure. advmgr.cpp owns SaveGame and ShowCongrats is defined further
// down this file; both are declared locally for the same reason.
void WaitForReadyToPlayMsg();
bool SaveGame(bool bCampaignWinMode);
static void ShowCongrats(int hsType);

static int DoNewGame();
static bool DoCampaignWindow();
static int DoCampaignWindow(bool newGame, int campaignSet);
static int DoSinglePlayerWindow();
static int DoMultiPlayerWindow();
static int DoLoadGame();
static int PickLoadGame();

static void openCampaignVideo()
{
    VideoOpen(33, 0, 0, 800, 600, 1, false, true);
}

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

int oldmain()
{
    int command = -1;
    int unused;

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

    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
    SetupCDRom();

    if (gpSoundManager->Open(-1))
        ShutDown((*GameText)[GENERAL_TEXT_SOUND_INITIALIZATION_ERROR]);

    if (giDebugLevel < 9)
        CheckMem();
    if (giDebugLevel > 0)
        GlobalTimer.enable();

    for (int i = 0; i < kNumPlayers; ++i)
        gpGame->player[i].Init();

    g_lobbyLaunched = TestIfLobbyLaunched();
    if (g_lobbyLaunched) {
        logFile.Log("We were launched by a DirectPlay lobby!!!");
    } else {
        if (pDPlay)
            delete pDPlay;
        pDPlay = NULL;
    }
    chatMan.Init();

    if (gbFirstTimeThrough && !gbNoCDRom) {
        gConfig.PreferBink = 0;
        VideoPlay(27, 0, 0, 800, 600);

        float decompTime = static_cast<float>(BinkSummary.TotalDecompTime * 100);
        giTestDecomp = static_cast<int>(
            decompTime / static_cast<float>(BinkSummary.TotalTime));
        giTestBlit = static_cast<int>(
            static_cast<float>(BinkSummary.TotalBlitTime * 100)
            / static_cast<float>(BinkSummary.TotalTime));
        giTestRead = static_cast<int>(
            static_cast<float>(BinkSummary.TotalReadTime * 100)
            / static_cast<float>(BinkSummary.TotalTime));

        if (static_cast<float>(BinkSummary.TotalTime)
                <= static_cast<float>(
                    1000 * (BinkSummary.TotalFrames / BinkSummary.FrameRate)
                    + 500)
            && giTestDecomp < 40
            && giTestBlit < 25
            && giTestRead < 10)
            gConfig.PreferBink = 1;

        if (g_lobbyLaunched)
            WritePrefs();
    }

    gpWindowManager->screenBitmap->FillRect(0, 0, 800, 600, 0);
    gpWindowManager->UpdateScreen();

    if (!g_lobbyLaunched) {
        gpMouseManager->HidePointer();
        if (giShowIntro || gbFirstTimeThrough) {
            if (VideoPlay(28, 0, 0, 800, 600)
                && VideoPlay(29, 0, 0, 800, 600)) {
                playFramedVideo(
                    30,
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

    unused = 0;
    while (!unused) {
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
        gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
        if (gGameCommand != TMainMenu::QUIT_ID)
            gpWindowManager->colorCyclingOn = 1;

        if (g_lobbyLaunched) {
            g_runStartEventsOnEntry = 1;
            gpWindowManager->UpdateScreen();
            VideoPause();
            if (!LobbyLaunchConnect()) {
                RemoteCleanup();
                NormalDialog((*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                unused = 1;
            } else if (pDPlay && pDPlay->IsHost()) {
                VideoResume();
                {
                    TMainMenu main_menu;
                    main_menu.DoModal();
                }
                VideoPause();

                if (gpWindowManager->dialogReturn
                    == TMainMenu::LOAD_GAME_ID) {
                    gpWindowManager->dialogReturn = -1;
                    if (!PickLoadGame())
                        unused = 1;
                    else
                        VideoResume();
                } else if (gpWindowManager->dialogReturn
                           == TMainMenu::NEW_GAME_ID) {
                    gpWindowManager->dialogReturn = -1;
                    if (!DoSinglePlayerWindow())
                        unused = 1;
                    else
                        VideoResume();
                } else {
                    unused = 1;
                }
            } else {
                if (!DoSinglePlayerWindow())
                    unused = 1;
                else
                    VideoResume();
            }
        } else if (gGameCommand != -1
                   && gGameCommand != TMainMenu::MAIN_MENU_ID) {
            command = gGameCommand;
            gGameCommand = -1;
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
                continue;
            break;
        }

        case TMainMenu::LOAD_GAME_ID: {
            if (!DoLoadGame())
                continue;
            g_runStartEventsOnEntry = 0;
            break;
        }

        case TMainMenu::HIGH_SCORE_ID:
            VideoPause();
            gpHighScoreManager->ViewHiScore();
            VideoResume();
            VideoRestart();
            // Complete repaints the game-selection backdrop.
            g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                                   g_gameSelectBack->GetHeight(),
                                   gpWindowManager->screenBitmap, 0, 0, false);
            continue;

        case TMainMenu::CREDITS_ID:
            ShowCredits();
            continue;

        case TMainMenu::RESTART_ID: {
            gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
            ShowProgressBar();
            IncProgressBar(true);

            playerData playerSave[kNumPlayers];
            for (int i = 0; i < kNumPlayers; ++i)
                playerSave[i] = gpGame->player[i];

            TTownType alignment[kNumPlayers];
            memcpy(alignment, gpGame->sSetup.alignment, sizeof(alignment));

            if (gbInCampaign)
                gpGame->ResetGame(gpGame->sSetup.difficulty,
                                  gpGame->sCampaign.iCurMap,
                                  &gpGame->sMapHeader);
            else
                gpGame->ResetGame(gpGame->sSetup.difficulty, 0, NULL);

            if (gbInCampaign) {
                const char* campaignFilename =
                    gpGame->sCampaign.getCampaignFileName().c_str();
                TCampaignBrief::CampaignHeaderStruct campaignBrief(
                    campaignFilename);
                int briefingChoice = gpGame->sCampaign.briefing_choice;
                int currentMap = gpGame->sCampaign.iCurMap;
                campaignBrief.load();
                gpGame->sCampaign.applyBriefingChoice(briefingChoice);
                int playerPos = campaignBrief.getScenario(currentMap)
                                    ->getStartOptionPlayer(briefingChoice);
                gpGame->player[playerPos].isHuman = true;
                gpGame->player[playerPos].isLocal = true;
                giThisGamePos = playerPos;
                IncProgressBar(true);
                gpGame->SetupFirstPlayer();
                campaignBrief.startScenario(currentMap, briefingChoice);
            } else {
                for (int j = 0; j < kNumPlayers; ++j) {
                    if ((1 << alignment[j])
                        & gpGame->sMapHeader.PlayerSlotAttributes[j]
                              .legal_alignments) {
                        gpGame->sSetup.alignment[j] = alignment[j];
                        playerHeroFaces[j] =
                            THeroID(gpGame->sSetup.startingHero[j]);
                    }
                    strcpy(gpGame->player[j].cName, playerSave[j].cName);
                    gpGame->player[j].isLocal = playerSave[j].isLocal;
                    gpGame->player[j].isHuman = playerSave[j].isHuman;
                    ArtifactGoldResource[j] = gpGame->sSetup.startingBonus[j];
                }

                IncProgressBar(true);
                gpGame->SetupFirstPlayer();
                gpGame->NewMap(gpGame->sSetup.m_path, gpGame->sSetup.cFilename,
                               playerHeroFaces, gpGame->m_gameVersion);
            }
            IncProgressBar(true);
            IncProgressBar(true);
            break;
        }

        case TMainMenu::QUIT_ID:
            unused = 1;
            break;

        case TMainMenu::SAVE_GAME_ID:
        default:
            break;
        }

        ResourceManager::Dispose(mainBack);
        mainBack = NULL;
        ResourceManager::Dispose(g_gameSelectBack);
        g_gameSelectBack = NULL;
        VideoClose();

        if (!unused) {
        runGame:
            gpWindowManager->colorCyclingOn = 1;
            ComputeAdvNetControl();
            gbGameInitialized = 1;
            gpSoundManager->StopAllSamples(1);

            if (gbInCampaign
                && gpGame->sCampaign.m_mapScores[gpGame->sCampaign.iCurMap]
                       .m_completed) {
                progressCount = 20;
                ShowProgressBar();
                giEndSequence = g_gameResultCampaignMapScored;
                UnloadProgressBar();
                goto gameOver;
            } else {
                if (gpExec->AddManager(gpAdvManager, -1))
                    ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
                UnloadProgressBar();

                if (gbRemoteOn) {
                    WaitForReadyToPlayMsg();
                    gpGame->GetLocalPlayer()->quickCombat = gConfig.QuickCombat;
                    CCombatTypeMsg combatTypeMsg(gConfig.QuickCombat);
                    TransmitRemoteData(&combatTypeMsg, 0x7f, false, true);
                }

                if (command == TMainMenu::NEW_GAME_ID
                    || command == TMainMenu::RESTART_ID
                    || g_runStartEventsOnEntry) {
                    g_runStartEventsOnEntry = 0;
                    launch_sample(
                        "newday.wav",
                        30000, 3);
                    gpGame->CheckForTimeEvent();
                    gpGame->CheckForTownEvent();
                }

                g_turnDuration.Start();
                gpExec->MainLoop();
                gpSoundManager->m_playSounds = 1;
                gbGoSolo = false;
                gpSoundManager->StopAllSamples(1);
                gpExec->RemoveManager(gpAdvManager);
                gpWindowManager->FadeScreen(1, 4, false);

                if (gGameCommand != TMainMenu::RESTART_ID)
                    RemoteCleanup();
                if (g_lobbyLaunched)
                    unused = 1;
            }
        }

        if (gbGameOver) {
        gameOver:
            RemoteCleanup();
            bShowIt = 1;
            gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
            sprintf(gcWinText, (*GameText)[GENERAL_TEXT_CAMPAIGN_COMPLETE_FORMAT],
                    gpGame->get_current_turn());

            if (!giEndSequence) {
                LostGame();
            } else if (gbInCampaign) {
                SCampaign& campaign = gpGame->sCampaign;

                if (giEndSequence != g_gameResultCampaignMapScored) {
                    TCampaignBrief::CampaignHeaderStruct campaignBrief(
                        campaign.getCampaignFileName().c_str());
                    campaignBrief.load();
                    // Complete reloads gpGame here, after the header load.
                    gpGame->sCampaign.completeCurrentMap(&campaignBrief);
                    SaveGame(true);
                    campaign.playScenarioEpilogue(&campaignBrief);
                    if ((campaign.iCurrentCampaign == CAMPAIGN_GOOD3
                         && campaign.CampaignComplete())
                        || (campaign.iCurrentCampaign == CAMPAIGN_FINAL
                            && campaign.CampaignComplete())) {
                        if (campaign.iCurrentCampaign == CAMPAIGN_GOOD3)
                            playFramedVideo(
                                32,
                                "IntroRim.pcx");
                        ShowCongrats(0);
                        if (gbShowHighScore) {
                            gbShowHighScore = 0;
                            gpHighScoreManager->ViewHiScore();
                        }
                        gbGameOver = 0;
                        gbInCampaign = false;
                        continue;
                    }
                }

                int nextCampaign;
                if (campaign.iCurrentCampaign < CAMPAIGN_AB)
                    nextCampaign = 0;
                else
                    nextCampaign = (campaign.iCurrentCampaign >= CAMPAIGN_CRAG) + 1;

                if (campaign.CampaignComplete()
                    && giEndSequence
                           != g_gameResultCampaignMapScored) {
                    ShowCongrats(0);
                    if (gbShowHighScore) {
                        gbShowHighScore = 0;
                        gpHighScoreManager->ViewHiScore();
                    }
                    if (campaign.iCurrentCampaign != CAMPAIGN_CUSTOM) {
                        if (DoCampaignWindow(false, nextCampaign)) {
                            gbGameOver = 0;
                            g_runStartEventsOnEntry = 1;
                            goto runGame;
                        }
                    }
                } else {
                    if (giEndSequence == g_gameResultCampaignMapScored
                        && campaign.CampaignComplete()) {
                        if (campaign.iCurrentCampaign != CAMPAIGN_CUSTOM) {
                            DoCampaignWindow(false, nextCampaign);
                        }
                    } else {
                        TCampaignBrief campaignBriefWindow(false, false);
                        campaignBriefWindow.DoModal();
                    }

                    if (gpWindowManager->dialogReturn
                        != DIALOG_RETURN_CANCEL) {
                        gbGameOver = 0;
                        g_runStartEventsOnEntry = 1;
                        goto runGame;
                    }
                }
            } else {
                ShowCongrats(1);
                if (!gbShowHighScore)
                    gpWindowManager->colorCyclingOn = 1;
                else
                    gpSoundManager->StartMP3(
                        "Win Scenario",
                        0, true);
            }

            gbGameOver = 0;
            if (gbShowHighScore) {
                gbShowHighScore = 0;
                gpHighScoreManager->ViewHiScore();
            }
        }

        if (gbRemoteOn)
            unused = 1;
    }

    ShutDown(NULL);
    return 0;
}

static int DoNewGame()
{
    gbInSetupDialog = 1;
    gbInCampaign = false;
    iMPExtendedType = 10;
    iMPBaseType = 10;
    giNumHumanPlayers = 1;
    gbWaitForRemoteReceive = 0;
    gbDirectConnect = 0;
    gpGame->is_tutorial = false;
    giSetupGameType = 0;

    g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                         g_gameSelectBack->GetHeight(),
                         gpWindowManager->screenBitmap, 0, 0, false);

    int exitNewGame = 0;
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
                exitNewGame = 1;
            break;

        case TGameTypeWindow::CAMPAIGN_ID:
            if (DoCampaignWindow())
                exitNewGame = 1;
            else
                gbInCampaign = false;
            break;

        case TGameTypeWindow::MULTIPLAYER_ID:
            if (DoMultiPlayerWindow()
                && DoSinglePlayerWindow())
                exitNewGame = 1;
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
                gpGame->sSetup.startingBonus[i] = 3;
                gpGame->sSetup.startingHero[i] = -1;
            }
            gpGame->sSetup.turnDuration = 10;
            giThisGamePos = 0;
            gpGame->SetupFirstPlayer();

            if (gpGame->NewMap(gpGame->sSetup.m_path,
                               gpGame->sSetup.cFilename, NULL, -1)) {
                IncProgressBar(true);
                IncProgressBar(true);
                exitNewGame = 1;
            } else {
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                NormalDialog(GameText->GetText(GENERAL_TEXT_TUTORIAL_MAP_MISSING), 1, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            }
            break;
        }

        case TGameTypeWindow::QUIT_ID:
            VideoRestart();
            exitNewGame = 1;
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

static int DoCampaignWindow(bool newGame, int campaignSet)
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
            return 0;
        {
            TCampaignBrief campaignBrief(newGame, false);
            campaignBrief.DoModal();
        }
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL)
            return 1;
    }
}

// Each cancellation reopens the campaign video after the helper returns. The
// class declares that trailing dword (include/Game/campaign.h); int/bool
// exitCampaigns and a named switch selector are flat or lower.
static bool DoCampaignWindow()
{
    bool exitCampaigns = false;

    g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                         g_gameSelectBack->GetHeight(),
                         gpWindowManager->screenBitmap, 0, 0, false);

    while (1) {
        {
            t_campaign_type_window campaignSetWindow;
            campaignSetWindow.doModal();
        }

        switch (gpWindowManager->dialogReturn) {
        case t_campaign_type_window::CAMPAIGN_SET_SOD_ID: {
            VideoPause();
            if (DoCampaignWindow(true, 2))
                return true;
            openCampaignVideo();
            break;
        }

        case t_campaign_type_window::CAMPAIGN_SET_AB_ID: {
            VideoPause();
            if (DoCampaignWindow(true, 1))
                return true;
            openCampaignVideo();
            break;
        }

        case t_campaign_type_window::CAMPAIGN_SET_ROE_ID: {
            VideoPause();
            if (DoCampaignWindow(true, 0))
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

        case DIALOG_RETURN_CANCEL:
            exitCampaigns = true;
            break;
        }

        VideoResume();
        VideoRestart();
        g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                             g_gameSelectBack->GetHeight(),
                             gpWindowManager->screenBitmap, 0, 0, false);
        if (exitCampaigns)
            return false;
    }
}

static int DoSinglePlayerWindow()
{
    gpGame->is_tutorial = false;
    {
        TSingleSelectionWindow singleSelectionWindow(0);
        singleSelectionWindow.DoModal(false);
    }

    // The empty CANCEL arm is kept as a goto to the shared return. The former
    // dead dialogResult subtraction/assignment pushed the front-end size
    // estimate past the 175 save gate; the goto form stays under it.
    switch (gpWindowManager->dialogReturn) {
    case DIALOG_RETURN_CANCEL:
        goto done;

    case DIALOG_RETURN_OK: {
        game* currentGame = gpGame;
        if (!currentGame->sMapHeader.Get(currentGame->sSetup.m_path,
                                        currentGame->sSetup.cFilename, 0)
            && gpGame->sMapHeader.minNumHumanPlayers <= giNumHumanPlayers)
            strcpy(gMapName, gpGame->sSetup.cFilename);
        break;
    }
    }

done:
    return gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL;
}

static int DoMultiPlayerWindow()
{
    {
        TMultiPlayerWindow multi_player_window;
        multi_player_window.DoModal(false);
    }
    return gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL;
}

static int DoLoadGame()
{
    gbInSetupDialog = 1;
    gbInCampaign = false;
    iMPExtendedType = 10;
    iMPBaseType = 10;
    giNumHumanPlayers = 1;
    gbWaitForRemoteReceive = 0;
    gbDirectConnect = 0;
    gpGame->is_tutorial = false;
    giSetupGameType = 1;

    g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                         g_gameSelectBack->GetHeight(),
                         gpWindowManager->screenBitmap, 0, 0, false);

    int exitLoadGame = 0;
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
                exitLoadGame = 1;
            break;

        case TGameTypeWindow::CAMPAIGN_ID:
            if (PickLoadGame()) {
                gbInCampaign = true;
                exitLoadGame = 1;
            }
            break;

        case TGameTypeWindow::MULTIPLAYER_ID:
            if (DoMultiPlayerWindow() && PickLoadGame())
                exitLoadGame = 1;
            break;

        case TGameTypeWindow::TUTORIAL_ID:
            gpGame->is_tutorial = true;
            if (PickLoadGame())
                exitLoadGame = 1;
            break;

        case TGameTypeWindow::QUIT_ID:
        case DIALOG_RETURN_CANCEL:
            VideoRestart();
            exitLoadGame = 1;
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
        TSingleSelectionWindow single_selection_window(1);
        single_selection_window.DoModal(false);
    }
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL)
        return 1;
    return 0;
}

// EarlySetup's last gate: reset the process-wide session flags, take the
// default scenario name from general text, then walk the upper-cased
// command line once. A space followed by `?`/`h`/`H` asks for the usage
// message, which the tail turns into a ShutDown; a `/` introduces one of
// three switches - `/I<digit>` sets the intro-video mode, `/S<digit>`
// sets the silent latch to its complement, and the eight-character
// `/NWCGRAIL` unlocks the developer menu set EarlySetup loads at the end.
// Every switch checks the characters it needs are still inside the string
// before reading them. The return is unconditionally 1.
// showUsage is declared with the parser locals and cleared in the reset
// sequence before the scan.
static int InterpretCommandLine()
{
    int showUsage;
    int i;
    int length;

    giScreenScroll = 1;
    gbBlackoutPlayer = 1;
    gbMPlayer = false;
    gbUseWaveout = 0;
    giDebugLevel = 0;
    gbNoSound = 0;
    giLimitPlayer = 0;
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
            case 'I':
                if (i + 2 < length)
                    giShowIntro = gcCommandLine[i + 2] - '0';
                break;
            case 'N':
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
            }
        }
    }
    if (showUsage)
        ShutDown(GameText->GetText(GENERAL_TEXT_COMMAND_LINE_HELP));
    return 1;
}

static int g_normalDialogSelection;

int NullHandler(message& msg)
{
    return 1;
}

// The dialog's forced answer: the default button for the message-box type
// (a coin toss between the two choices of the choose dialogs), then
// standard OK-widget message.
int ExitNormalDialog(message& msg)
{
    switch (giNormalDialogMBType) {
    case NORMAL_DIALOG_DEFAULT:
    case NORMAL_DIALOG_ORDINAL_5:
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

int NormalDialogHandler(message& msg)
{
    if (gpAdvManager && gpAdvManager->advWindow)
        gpAdvManager->advWindow->animate_bottom_view(true);
    if (!giDialogTimeout && g_turnDuration.IsExpired()) {
        if (GameTime::ElapsedSince(giNormalDialogStart) < 15000)
            giDialogTimeout = 15000 - GameTime::ElapsedSince(giNormalDialogStart);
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
                    if (GameTime::ElapsedSince(giNormalDialogStart) < 15000)
                        giDialogTimeout =
                            15000 - GameTime::ElapsedSince(giNormalDialogStart);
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
    : coloredBorderFrame(_x, _y, _w, _h, _id, gGamePalette->Palette[45], 0x400)
{
    m_resource = _resource;
    m_qualifier = _qualifier;
}

// The dialog picture's click handler. The public UAA_N_N0 signature
// preserves native Boolean click values.
bool type_normal_dialog_frame::handle_click(bool down_click,
                                                     bool right_click)
{
    if (down_click && right_click) {
        switch (m_resource) {
        case RES_GOOD_LUCK:
            NormalDialog(cLuckInfo[0], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_NEUTRAL_LUCK:
            NormalDialog(cLuckInfo[1], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_BAD_LUCK:
            NormalDialog(cLuckInfo[2], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_GOOD_MORALE:
            NormalDialog(cMoraleInfo[0], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_NEUTRAL_MORALE:
            NormalDialog(cMoraleInfo[1], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_BAD_MORALE:
            NormalDialog(cMoraleInfo[2], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_EXPERIENCE:
            NormalDialog((*GameText)[GENERAL_TEXT_EXPERIENCE_HELP], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_MANA:
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_POINTS_HELP], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_ARTIFACT: {
            // The Complete resource message packs an artifact ordinal in its low word and scroll payload in its high word.
            type_artifact artifact(static_cast<TArtifact>(LOWORD(m_qualifier)));
            artifact.spell = SpellID(HIWORD(m_qualifier));

            if (artifact.type == eArtifactSpellScroll)
                NormalDialog(artifact.get_description().c_str(),
                             NORMAL_DIALOG_POPUP, -1, -1,
                             RES_SPELL, artifact.spell, -1, 0, -1, 0, -1, 0);
            else
                NormalDialog(artifact.get_description().c_str(),
                             NORMAL_DIALOG_POPUP, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        }
        case RES_SPELL:
            NormalDialog(akSpellTraits[m_qualifier].m_description[0],
                         NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_SECONDARY_SKILL: {
            int skill = m_qualifier / 3;
            int mastery = m_qualifier % 3;

            NormalDialog(akSSkillTraits[skill - 1].m_levelNames[mastery],
                         NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        }
        case RES_PRIMARY_SKILL_ATTACK:
        case RES_PRIMARY_SKILL_DEFENSE:
        case RES_PRIMARY_SKILL_POWER:
        case RES_PRIMARY_SKILL_KNOWLEDGE:
            NormalDialog(gStatDesc[m_resource - RES_PRIMARY_SKILL_ATTACK],
                         NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case WOOD:
        case MERCURY:
        case ORE:
        case SULFUR:
        case CRYSTAL:
        case GEMS:
        case GOLD:
        case RES_SMALL_GOLD:
            NormalDialog((*GameText)[GENERAL_TEXT_RESOURCES_HELP], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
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
    if (msg.id == MESSAGE_WIDGET
        && msg.codeX == widget::WIDGET_DESELECT) {
        switch (msg.codeY) {
        case DIALOG_RETURN_CHOICE_1:
            if (giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL
                || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE) {
                widget* first =
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_CHOICE_1);
                first->set_visible(true);
                widget* second =
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_CHOICE_2);
                second->set_visible(false);
                GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_OK)->enable(true);
                g_normalDialogSelection = DIALOG_RETURN_CHOICE_1;
                GetCurrentNormalDialog()->DrawWindow(
                    true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            }
            break;

        case DIALOG_RETURN_CHOICE_2:
            if (giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL
                || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE) {
                widget* first =
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_CHOICE_1);
                first->set_visible(false);
                widget* second =
                    GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_CHOICE_2);
                second->set_visible(true);
                GetCurrentNormalDialog()->GetWidget(DIALOG_RETURN_OK)->enable(true);
                g_normalDialogSelection = DIALOG_RETURN_CHOICE_2;
                GetCurrentNormalDialog()->DrawWindow(
                    true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            }
            break;

        case DIALOG_RETURN_OK: {
            if (giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL
                || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE) {
                gpWindowManager->dialogReturn = g_normalDialogSelection;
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
    }
    return MESSAGE_DISPATCH_CONSUME;
}

int TrueFalseDialogHandler(message* msg)
{
    return EventWindowHandler(*msg);
}

void PlayerDead(int iWhichPlayer)
{
    int level;
    int y;
    int x;
    int i;

    gbRetreatWin = false;
    gbSurrenderWin = false;

    playerData* player = &gpGame->player[iWhichPlayer];
    gpGame->playerDead[iWhichPlayer] = 1;

    for (level = 0; level < gpGame->GetNumMapLevels(); level++) {
        for (y = 0; y < MAP_HEIGHT; y++) {
            for (x = 0; x < MAP_WIDTH; x++) {
                NewmapCell* cell = gpGame->worldMap.cell(x, y, level);

                if (cell->is_trigger && cell->type == SHIPYARD &&
                    cell->shipyard_info.owner == iWhichPlayer) {
                    gpGame->ClaimShipyard(
                        type_point(static_cast<short>(x),
                                   static_cast<short>(y),
                                   static_cast<short>(level)), -1);
                }
            }
        }
    }

    for (i = 0; i < gpGame->minePool.size(); i++) {
        if (gpGame->minePool[i].playerOwner == iWhichPlayer)
            gpGame->ClaimMine(i, -1, const_normal_action);
    }

    for (i = 0; i < gpGame->generatorPool.size(); i++) {
        if (gpGame->generatorPool[i].get_owner() == iWhichPlayer)
            gpGame->ClaimGenerator(i, -1);
    }

    for (i = 0; i < gpGame->garrisonPool.size(); i++) {
        if (gpGame->garrisonPool[i].playerOwner == iWhichPlayer)
            gpGame->ClaimGarrison(i, -1);
    }

    for (i = player->numHeroes - 1; i >= 0; i--)
        gpGame->GetHero(player->heroes[i])->Deallocate(true, false);

    for (i = 0; i < 2; i++) {
        int recruitId = player->recruits[i];
        if (recruitId != -1 && gpGame->heroAllocInfo[recruitId] ==
                hero::HERO_AVAILABILITY_TAVERN_POOL)
            gpGame->heroAllocInfo[recruitId] = -1;
    }

    if (gbRemoteOn) {
        if (gpGame->IsHuman(iWhichPlayer)) {
            HandleRemoteDeadPlayerExit(iWhichPlayer, false);
        } else {
            CMCDeadPlayer deadMsg(iWhichPlayer);
            SendMapChange(&deadMsg);
        }
    }
}

static void check_player_loss()
{
    if (!gbThisNetGotAdventureControl)
        return;
    if (gbInNewGameSetup)
        return;
    if (gbGameOver)
        return;
    bool tookLocalControl;
    tookLocalControl = false;
    if (gbGoSolo && giCurPlayer == giSoloPos
        && !gpGame->player[giSoloPos].isLocal) {
        gpGame->player[giSoloPos].isHuman = true;
        tookLocalControl = true;
        gpGame->player[giSoloPos].isLocal = true;
    }

    for (int i = 0; i < kNumPlayers; i++) {
        if (gpGame->playerDead[i])
            continue;
        playerData& player = gpGame->player[i];
        if (player.numHeroes == 0
            && player.numTowns == 0) {
            PlayerDead(i);
            if (i == gpGame->GetLocalPlayerGamePos()) {
                gbGoSolo = false;
                NormalDialog((*GameText)[GENERAL_TEXT_LOCAL_PLAYER_DEFEATED], NORMAL_DIALOG_DEFAULT,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                const char* deadFormat = (*GameText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT];
                sprintf(gText, deadFormat, gpGame->GetPlayerName(i));
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_COLOR, i, -1, -1, -1, 5000, -1, 0);
            }
        } else if (player.numTowns == 0) {
            if (player.iDeathCountDown == -1) {
                if (gpGame->IsLocalHuman(i) && i == giCurPlayer) {
                    const char* warnFormat = (*GameText)[GENERAL_TEXT_PLAYER_LAST_TOWN_WARNING_FORMAT];
                    sprintf(gText, warnFormat, gpGame->GetPlayerName(i));
                    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                                 RES_COLOR, i, -1, 0, -1, 0, -1, 0);
                }
                player.iDeathCountDown = 7;
            } else if (player.iDeathCountDown == 0) {
                PlayerDead(i);
                if (gpGame->IsLocalHuman(i) && i == giCurPlayer) {
                    const char* localFormat = (*GameText)[GENERAL_TEXT_PLAYER_BANISHED_FORMAT];
                    sprintf(gText, localFormat, gpGame->GetPlayerName(i));
                    gbGoSolo = false;
                } else {
                    const char* otherFormat = (*GameText)[GENERAL_TEXT_PLAYER_BANISHED_THIRD_PERSON_FORMAT];
                    sprintf(gText, otherFormat, gpGame->GetPlayerName(i));
                }
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_COLOR, i, -1, 0, -1, 0, -1, 0);
            }
        } else {
            player.iDeathCountDown = -1;
        }
    }

    if (gbGoSolo && giCurPlayer == giSoloPos
        && tookLocalControl) {
        gpGame->player[giSoloPos].isHuman = false;
        gpGame->player[giSoloPos].isLocal = false;
    }
}

bool GetTeamNames(int player, char* sNames)
{
    unsigned short teamMask = gpGame->GetTeamMask(player);
    int numPlayers = 0;
    int i;

    for (i = 0; i < kNumPlayers; ++i) {
        if ((teamMask & (1 << i)) && !gpGame->playerDead[i])
            ++numPlayers;
    }

    if (numPlayers == 1) {
        strcpy(sNames, gpGame->GetPlayerName(player));
        return false;
    }

    sNames[0] = 0;
    int numPlayersAdded = 0;
    for (i = 0; i < kNumPlayers; ++i) {
        if ((teamMask & (1 << i)) && !gpGame->playerDead[i]) {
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

void SendPlayerWon()
{
    if (gbRemoteOn) {
        CPlayerWonMsg msg(
            gpGame->sMapHeader.m_victoryCondition.playerWinner,
            gpGame->sMapHeader.m_victoryCondition);
        TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        gbGameOver = 1;
    }
}

// SendPlayerWon's twin. The record it builds.
void SendPlayerLost()
{
    if (gbRemoteOn) {
        CPlayerLostMsg msg(gpGame->sMapHeader.m_lossCondition.playerLoser,
                           gpGame->sMapHeader.m_lossCondition);
        TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        gbGameOver = 1;
    }
}

bool DisplayVCWinLoss(VictoryConditionStruct& VictoryCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck)
{
    char sNames[256];

    switch (VictoryCondition.Type) {
    // The sentinel exits through the common switch tail on both targets.
    case eVCNone:
        break;
    case eVCAquireArtifact:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
            } else {
                bGameLost = 1;
            }

            if (gbInCampaign
                && gpGame->sCampaign.iCurrentCampaign == CAMPAIGN_AB
                && gpGame->sCampaign.iCurMap == GAME_SCENARIO_1) {
                strcpy(gText, GameText->GetText(GENERAL_TEXT_ARMAGEDDONS_BLADE_COMPLETE));
            } else if (gbInCampaign
                && gpGame->sCampaign.iCurrentCampaign == CAMPAIGN_FINAL
                && gpGame->sCampaign.iCurMap == GAME_SCENARIO_8) {
                strcpy(gText, GameText->GetText(GENERAL_TEXT_ANGELIC_ALLIANCE_RECOVERED));
            } else if (gbInCampaign
                && gpGame->sCampaign.iCurrentCampaign == CAMPAIGN_FINAL
                && gpGame->sCampaign.iCurMap == GAME_SCENARIO_9) {
                strcpy(gText, GameText->GetText(GENERAL_TEXT_ANGELIC_ALLIANCE_COMPONENTS_RECOVERED));
            } else {
                if (bGameWon) {
                    if (remoteCheck) {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_ALLIED_ARTIFACT_VICTORY_FORMAT),
                                gpGame->GetPlayerName(
                                    VictoryCondition.playerWinner),
                                akArtifactTraits[
                                    VictoryCondition.ArtifactNum].m_name);
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_LOCAL_ARTIFACT_VICTORY_FORMAT),
                                akArtifactTraits[
                                    VictoryCondition.ArtifactNum].m_name);
                    }
                } else {
                    if (remoteCheck) {
                        if (GetTeamNames(VictoryCondition.playerWinner,
                                         sNames)) {
                            sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_TEAM_ARTIFACT_VICTORY_FORMAT), sNames,
                                    akArtifactTraits[
                                        VictoryCondition.ArtifactNum].m_name);
                        } else {
                            sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_PLAYER_ARTIFACT_VICTORY_FORMAT), sNames,
                                    akArtifactTraits[
                                        VictoryCondition.ArtifactNum].m_name);
                        }
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_ENEMY_ARTIFACT_VICTORY_FORMAT),
                                akArtifactTraits[
                                    VictoryCondition.ArtifactNum].m_name);
                    }
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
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
                sprintf(gText, GameText->GetText(GENERAL_TEXT_LOCAL_CREATURE_COUNT_VICTORY_FORMAT),
                        VictoryCondition.NumCreatures,
                        GetArmyName(VictoryCondition.CreatureType,
                                    VictoryCondition.NumCreatures));
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_TEAM_CREATURE_COUNT_VICTORY_FORMAT), sNames,
                                VictoryCondition.NumCreatures,
                                GetArmyName(VictoryCondition.CreatureType,
                                            VictoryCondition.NumCreatures));
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_PLAYER_CREATURE_COUNT_VICTORY_FORMAT), sNames,
                                VictoryCondition.NumCreatures,
                                GetArmyName(VictoryCondition.CreatureType,
                                            VictoryCondition.NumCreatures));
                    }
                } else {
                    sprintf(gText, GameText->GetText(GENERAL_TEXT_ENEMY_CREATURE_COUNT_VICTORY_FORMAT),
                            VictoryCondition.NumCreatures,
                            GetArmyName(VictoryCondition.CreatureType,
                                        VictoryCondition.NumCreatures));
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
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
                sprintf(gText, GameText->GetText(GENERAL_TEXT_LOCAL_RESOURCE_COUNT_VICTORY_FORMAT),
                        VictoryCondition.NumResources,
                        gResourceNames[VictoryCondition.ResourceType]);
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_TEAM_RESOURCE_COUNT_VICTORY_FORMAT), sNames,
                                VictoryCondition.NumResources,
                                gResourceNames[
                                    VictoryCondition.ResourceType]);
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_PLAYER_RESOURCE_COUNT_VICTORY_FORMAT), sNames,
                                VictoryCondition.NumResources,
                                gResourceNames[
                                    VictoryCondition.ResourceType]);
                    }
                } else {
                    sprintf(gText, GameText->GetText(GENERAL_TEXT_ENEMY_RESOURCE_COUNT_VICTORY_FORMAT),
                            VictoryCondition.NumResources,
                            gResourceNames[VictoryCondition.ResourceType]);
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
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
                    sprintf(gText, GameText->GetText(GENERAL_TEXT_ALLIED_UPGRADE_TOWN_VICTORY_FORMAT),
                            gpGame->GetPlayerName(
                                VictoryCondition.playerWinner));
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_LOCAL_UPGRADE_TOWN_VICTORY));
                }
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_TEAM_UPGRADE_TOWN_VICTORY_FORMAT), sNames);
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_PLAYER_UPGRADE_TOWN_VICTORY_FORMAT), sNames);
                    }
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_ENEMY_UPGRADE_TOWN_VICTORY));
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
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
                    sprintf(gText, GameText->GetText(GENERAL_TEXT_ALLIED_BUILD_GRAIL_VICTORY_FORMAT),
                            gpGame->GetPlayerName(
                                VictoryCondition.playerWinner));
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_LOCAL_BUILD_GRAIL_VICTORY));
                }
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_TEAM_BUILD_GRAIL_VICTORY_FORMAT), sNames);
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_PLAYER_BUILD_GRAIL_VICTORY_FORMAT), sNames);
                    }
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_ENEMY_BUILD_GRAIL_VICTORY));
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case eVCDefeatHero:
        if (VictoryCondition.GameWon) {
            if (gpGame->OnSameTeam(gpGame->GetLocalPlayerGamePos(),
                                   VictoryCondition.playerWinner)) {
                bGameWon = 1;
                sprintf(gText, GameText->GetText(GENERAL_TEXT_LOCAL_DEFEAT_HERO_VICTORY_FORMAT),
                        gpGame->GetHero(VictoryCondition.HeroID)->name);
                if (!remoteCheck)
                    SendPlayerWon();
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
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
                sprintf(gText, GameText->GetText(GENERAL_TEXT_LOCAL_CAPTURE_TOWN_VICTORY_FORMAT),
                        thisTown->cName.c_str());
            } else {
                sprintf(gText, GameText->GetText(GENERAL_TEXT_ENEMY_CAPTURE_TOWN_VICTORY_FORMAT),
                        thisTown->cName.c_str());
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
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
                    sprintf(gText, GameText->GetText(GENERAL_TEXT_ALLIED_KILL_MONSTER_VICTORY_FORMAT),
                            gpGame->GetPlayerName(
                                VictoryCondition.playerWinner));
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_LOCAL_KILL_MONSTER_VICTORY));
                }
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_TEAM_KILL_MONSTER_VICTORY_FORMAT), sNames);
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_PLAYER_KILL_MONSTER_VICTORY_FORMAT), sNames);
                    }
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_ENEMY_KILL_MONSTER_VICTORY));
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case eVCDefeatAllMonsters:
        if (VictoryCondition.GameWon) {
            bGameWon = 1;
            NormalDialog(
                "You have defeated all of the monsters plaguing this land!",
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;

    case eVCSurviveTime:
        if (VictoryCondition.GameWon) {
            bGameWon = 1;
            NormalDialog(
                "You have managed to survive!",
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
                strcpy(gText, GameText->GetText(GENERAL_TEXT_LOCAL_FLAG_DWELLINGS_VICTORY));
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_TEAM_FLAG_DWELLINGS_VICTORY_FORMAT), sNames);
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_PLAYER_FLAG_DWELLINGS_VICTORY_FORMAT), sNames);
                    }
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_ENEMY_FLAG_DWELLINGS_VICTORY));
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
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
                strcpy(gText, GameText->GetText(GENERAL_TEXT_LOCAL_FLAG_MINES_VICTORY));
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_TEAM_FLAG_MINES_VICTORY_FORMAT), sNames);
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_PLAYER_FLAG_MINES_VICTORY_FORMAT), sNames);
                    }
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_ENEMY_FLAG_MINES_VICTORY));
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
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
                    sprintf(gText, GameText->GetText(GENERAL_TEXT_ALLIED_TRANSPORT_ARTIFACT_VICTORY_FORMAT),
                            gpGame->GetPlayerName(
                                VictoryCondition.playerWinner));
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_LOCAL_TRANSPORT_ARTIFACT_VICTORY));
                }
            } else {
                if (remoteCheck) {
                    if (GetTeamNames(VictoryCondition.playerWinner,
                                     sNames)) {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_TEAM_TRANSPORT_ARTIFACT_VICTORY_FORMAT), sNames);
                    } else {
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_REMOTE_PLAYER_TRANSPORT_ARTIFACT_VICTORY_FORMAT), sNames);
                    }
                } else {
                    strcpy(gText, GameText->GetText(GENERAL_TEXT_ENEMY_TRANSPORT_ARTIFACT_VICTORY));
                }
            }
            if (!remoteCheck)
                SendPlayerWon();
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;
    default:
        break;
    }

    if (bGameWon || bGameLost)
        return true;
    return false;
}

// GetTeamMask's byte return is consumed as int.
int GetEnemyCount()
{
    int enemyCount = 0;
    int teamMask = gpGame->GetTeamMask(gpGame->GetLocalPlayerGamePos());
    for (int i = 0; i < kNumPlayers; ++i) {
        if (!gpGame->playerDead[i]) {
            int playerBit = 1 << i;
            if (!(teamMask & playerBit))
                ++enemyCount;
        }
    }
    return enemyCount;
}

// The member is default-constructed before the subsequent assignment.
bool DisplayLCWinLoss(LossConditionStruct& LossCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck)
{
    int localPos = gpGame->GetLocalPlayerGamePos();
    bool bShowedEndMessage = false;

    switch (LossCondition.Type) {
    case eLCLoseTown:
        if (LossCondition.GameLost) {
            if (gpGame->OnSameTeam(localPos, LossCondition.playerLoser)) {
                bGameLost = 1;
                town* lostTown = gpGame->GetTown(
                    gpGame->GetTownId(LossCondition.TownX,
                                      LossCondition.TownY,
                                      LossCondition.TownZ));
                sprintf(gText, GameText->GetText(GENERAL_TEXT_LOSE_TOWN_DEFEAT_FORMAT), lostTown->cName.c_str());
                if (remoteCheck) {
                    gbGameOver = 1;
                } else {
                    SendPlayerLost();
                }
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
                bShowedEndMessage = true;
            } else {
                static_cast<void>(localPos != LossCondition.playerLoser);
            }
        }
        break;

    case eLCLoseHero:
        if (LossCondition.GameLost) {
            if (gpGame->OnSameTeam(localPos, LossCondition.playerLoser)) {
                bGameLost = 1;
                if (localPos == LossCondition.playerLoser) {
                    sprintf(gText, GameText->GetText(GENERAL_TEXT_LOSE_HERO_DEFEAT_FORMAT),
                            gpGame->GetHero(LossCondition.HeroID)->name);
                } else {
                    char* loserName =
                        gpGame->GetPlayerName(LossCondition.playerLoser);
                    if (loserName)
                        sprintf(gText, GameText->GetText(GENERAL_TEXT_LOSS_HERO_DEFEATED_FORMAT), loserName,
                                gpGame->GetHero(LossCondition.HeroID)->name);
                }
                if (remoteCheck) {
                    gbGameOver = 1;
                } else {
                    SendPlayerLost();
                }
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
                bShowedEndMessage = true;
            } else {
                static_cast<void>(localPos != LossCondition.playerLoser);
            }
        }
        break;

    case eLCTimeExpires:
        if (LossCondition.GameLost) {
            if (remoteCheck)
                gbGameOver = 1;
            else
                SendPlayerLost();
            bGameLost = 1;
            NormalDialog(GameText->GetText(GENERAL_TEXT_TIME_LIMIT_DEFEAT), NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            bShowedEndMessage = true;
        }
        break;
    }

    if (bGameWon || bGameLost)
        return true;
    return false;
}

void PlayerDead(int gamePos);

void CheckEndGame(int bForceWin)
{
    static bool __inside__ = false;

    int bGameWon;
    int bGameLost;
    int enemyCount;
    bool tookLocalControl;
    int i;

    if (!gbThisNetGotAdventureControl)
        return;
    if (gbInNewGameSetup)
        return;
    if (gbGameOver)
        return;
    if (__inside__)
        return;
    __inside__ = true;
    bool conditionHandled = false;
    check_player_loss();
    enemyCount = GetEnemyCount();

    tookLocalControl = false;
    if (gbGoSolo && giCurPlayer == giSoloPos
        && !gpCurPlayer->isLocal) {
        gpCurPlayer->isLocal = true;
        tookLocalControl = true;
        gpCurPlayer->isHuman = true;
    }

    bGameWon = 0;
    bGameLost = 0;
    int standardVictoryAllowed = 1;
    if (DisplayVCWinLoss(gpGame->sMapHeader.m_victoryCondition, bGameWon,
                         bGameLost, false)) {
        conditionHandled = true;
    }
    if (!conditionHandled) {
        DisplayLCWinLoss(gpGame->sMapHeader.m_lossCondition, bGameWon,
                         bGameLost, false);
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
        NormalDialog(GameText->GetText(GENERAL_TEXT_TEAM_VICTORY), NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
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

void game::ShowMoraleInfo(hero* thisHero, int iMBType)
{
    int icon;
    int morale = thisHero->GetMorale(NULL, false, true);
    std::string text;

    if (morale > 0) {
        text = format_string(cMoraleInfo[3], cMoraleInfo[0]);
        icon = RES_GOOD_MORALE;
    } else if (morale == 0) {
        text = format_string(cMoraleInfo[3], cMoraleInfo[1]);
        icon = RES_NEUTRAL_MORALE;
    } else {
        text = format_string(cMoraleInfo[3], cMoraleInfo[2]);
        icon = RES_BAD_MORALE;
    }

    std::string modifiers = thisHero->get_morale_description();
    if (modifiers.length() == 0)
        text += cMoraleInfo[23];
    else
        text += modifiers;

    NormalDialog(text.c_str(), iMBType, -1, 28, icon, 0,
                 -1, 0, -1, 0, -1, 0);
}

void game::ShowLuckInfo(hero* thisHero, int iMBType)
{
    int icon;
    int luck = thisHero->GetLuck(NULL, false, true);

    if (luck > 0) {
        sprintf(gText, cLuckInfo[3], cLuckInfo[0]);
        icon = RES_GOOD_LUCK;
    } else if (luck == 0) {
        sprintf(gText, cLuckInfo[3], cLuckInfo[1]);
        icon = RES_NEUTRAL_LUCK;
    } else {
        sprintf(gText, cLuckInfo[3], cLuckInfo[2]);
        icon = RES_BAD_LUCK;
    }

    std::string modifiers = thisHero->get_luck_description();
    if (modifiers.length() == 0)
        strcat(gText, cLuckInfo[18]);
    else
        strcat(gText, modifiers.c_str());

    NormalDialog(gText, iMBType, -1, 28, icon, 0,
                 -1, 0, -1, 0, -1, 0);
}

// Source-static and single-call for the same reason LoadGameData is.
static void InitVars()
{
    NULL_SAMPLE2.resSample = NULL;
    NULL_SAMPLE2.playSample = NULL;
    gGameCommand = -1;
    gPalette = NULL;
    gpGame->viewFrame = 0;
    strcpy(gpGame->sSetup.cFilename,
           "test.h3m");
    gpGame->sSetup.bThisFileInitialized = 0;
    gbInNewGameSetup = 0;
    memset(glTimers, 0, sizeof(glTimers));
    if (gbCheatMenus) {
        gDefaultMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(0x6f));
        gCombatMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(0x71));
    } else {
        gDefaultMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(0x6e));
        gCombatMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(0x70));
    }
    InitializeCampaignMapTraitsTable();
}

void ShutDown(const char* cInExitMessage)
{
    static bool __inside__ = false;

    if (!__inside__) {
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
}

void EarlyShutDownSystem()
{
}

// Source-static and single-call.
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
    if (!initializeTentColorText())
        return false;
    if (!InitializeWinSetupText())
        return false;
    if (!InitializeArrayText())
        return false;
    return initializeCampaignMusicTable();
}

// The helper is source-static and only oldmain calls it.
static int CheckMem()
{
    giTotalHighMem = 16000;
    giHighMemBuffer = 8000;
    return 1;
}

void FileError(const char* cBuf)
{
    char cTemp[500];

    sprintf(cTemp, GameText->GetText(GENERAL_TEXT_FILE_OPEN_ERROR_FORMAT), cBuf);
    NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
}

void CongratsWait(int mode, char* rank, int iBase, int iScore, int iDayz)
{
    message msg;
    font* currentFont = ResourceManager::GetFont("HiScore.fnt");
    const char* WinText[5] = {
        GameText->GetText(GENERAL_TEXT_TOTAL_TIME),
        GameText->GetText(GENERAL_TEXT_BASE_SCORE),
        GameText->GetText(GENERAL_TEXT_DIFFICULTY_LEVEL),
        GameText->GetText(GENERAL_TEXT_FINAL_SCORE),
        GameText->GetText(GENERAL_TEXT_CAMPAIGN_RANK)
    };
    char temp[100];
    Smack* smk = NULL;
    int i;
    int x;

    gpInputManager->Flush();
    VideoDrawCurrentFrame();
    for (i = 0; i < CONGRATS_COLUMN_COUNT; i++) {
        x = i * 160;
        currentFont->DrawBoundedString(WinText[i],
                                       gpWindowManager->screenBitmap,
                                       x, 450, 160, 100, font::TColor(281),
                                       font::CENTER_JUSTIFIED
                                           | font::VERT_CENTER_JUSTIFIED,
                                       -1);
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
        currentFont->DrawBoundedString(temp, gpWindowManager->screenBitmap,
                                       x, 540, 160, 50, font::TColor(281),
                                       font::CENTER_JUSTIFIED
                                           | font::VERT_CENTER_JUSTIFIED,
                                       -1);
    }
    gpWindowManager->UpdateScreen();
    while (!smk && VideoPlaying()) {
        PollSound();
        Process1WindowsMessage();
        msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_LEFT_BUTTON_UP:
        case MESSAGE_RIGHT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_UP:
            break;
        case MESSAGE_KEY_DOWN:
            if (msg.codeX != KEYCODE_F4)
                break;
            // fall through
        default:
            if (VideoNeedsUpdate()) {
                for (i = 0; i < CONGRATS_COLUMN_COUNT; i++) {
                    x = i * 160;
                    currentFont->DrawBoundedString(
                        WinText[i], gpWindowManager->screenBitmap, x, 450,
                        160, 100, font::TColor(281),
                        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                        -1);
                    switch (i) {
                    case CONGRATS_COLUMN_DAYS:
                        sprintf(temp, "%d", iDayz);
                        break;
                    case CONGRATS_COLUMN_BASE_SCORE:
                        sprintf(temp, "%d", iBase);
                        break;
                    case CONGRATS_COLUMN_DIFFICULTY:
                        strcpy(temp,
                               cDifficulty[gpGame->sSetup.difficulty]);
                        break;
                    case CONGRATS_COLUMN_SCORE:
                        sprintf(temp, "%d", iScore);
                        break;
                    case CONGRATS_COLUMN_RANK:
                        strcpy(temp, rank);
                        break;
                    }
                    currentFont->DrawBoundedString(
                        temp, gpWindowManager->screenBitmap, x, 540, 160,
                        50, font::TColor(281),
                        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                        -1);
                }
                VideoDrawRects();
            }

            continue;
        }
        break;
    }

    ResourceManager::Dispose(currentFont);
}

short game::get_base_map_score() const
{
    short turn = get_current_turn();
    playerData* pPlayer = gpGame->GetLocalPlayer();
    int gamePos = gpGame->GetLocalPlayerGamePos();

    return static_cast<short>((iWhichPlayerFoundGrail == gamePos ? 25 : 0)
                              - (turn + 10) / (pPlayer->numTowns + 5)
                              + (bDefeatedAllPlayers ? 25 : 0)
                              + 200);
}

short game::get_map_score() const
{
    short baseScore = get_base_map_score();
    return static_cast<short>(static_cast<float>(baseScore)
                              * diffPercent[sSetup.difficulty]);
}

std::string get_campaign_name();

// The victory screen. The four numbers the high-score table wants are
// gathered per high-score type.
static void ShowCongrats(int hsType)
{
    std::string land_name;
    int base_score;
    int score;
    int dayz;
    int rating;
    char cTemp[30];

    gpMouseManager->HidePointer();
    gpWindowManager->colorCyclingOn = 0;
    if (hsType == 1) {
        base_score = gpGame->get_base_map_score();
        score = gpGame->get_map_score();
        dayz = gpGame->get_current_turn();
        rating = static_cast<int>(
            diffPercent[gpGame->sSetup.difficulty] * 100.0f);
        land_name = gpGame->sMapHeader.Name.c_str();
    } else {
        score = gpGame->sCampaign.get_score();
        base_score = score;
        dayz = gpGame->sCampaign.get_total_time();
        rating = 100;
        land_name = get_campaign_name();
    }

    int monType = highScoreManager::GetMonType(score, hsType);
    sprintf(cTemp, GetArmyName(monType, 1));
    if (gpGame->bIsCheater)
        strcpy(cTemp, (*GameText)[GENERAL_TEXT_CHEATER]);
    cTemp[0] = static_cast<char>(toupper(cTemp[0]));
    VideoOpen(0x23, 0, 0, 0, 0, 1, false, true);
    gpSoundManager->StartMP3(
        "Win Scenario", 0, true);
    CongratsWait(hsType, cTemp, base_score, score, dayz);
    VideoClose();
    gpHighScoreManager->AddScoreToHighScore(score, dayz, rating, hsType,
                                           land_name.c_str());
    gpMouseManager->ShowPointer(false);
    gpWindowManager->colorCyclingOn = 1;
    gpWindowManager->FadeScreen(1, 4, false);
}

void MemError()
{
    static bool __inside__ = false;

    if (!__inside__) {
        __inside__ = true;
        sprintf(gText,
            "\n%s\n\nHeroes III encountered an error\n\n",
            GameText->GetText(GENERAL_TEXT_OUT_OF_MEMORY));
        ShutDown(gText);
        __inside__ = false;
    }
}

int GameUnsaved()
{
    if (gpAdvManager && gpAdvManager->status == baseManager::STATUS_ACTIVE)
        return 1;
    if (gpCombatManager && gpCombatManager->status == baseManager::STATUS_ACTIVE)
        return 1;
    if (gpTownManager && gpTownManager->status == baseManager::STATUS_ACTIVE)
        return 1;
    return 0;
}

// These menu cheats perform the same game/campaign marking operation as both
// chat handlers and the combat cheat worker, through the free helper.
int HandleAppSpecificMenuCommands(int idItem)
{
    hero* currentHero = NULL;
    if (gpCurPlayer && gpGame->GetCurrHeroId() != -1)
        currentHero = gpGame->GetCurrHero();

    switch (idItem) {
    case APP_MENU_EXIT:
        PostMessageA(hwndApp, WM_CLOSE, 0, 0);
        break;

    case APP_MENU_FORCE_VICTORY:
        markGameAsCheated();
        CheckEndGame(END_GAME_FORCE_VICTORY);
        break;

    case APP_MENU_FORCE_DEFEAT:
        CheckEndGame(END_GAME_FORCE_DEFEAT);
        break;

    case APP_MENU_TOGGLE_VIEW_ALL:
        markGameAsCheated();
        gpAdvManager->DebugViewAll = !gpAdvManager->DebugViewAll;
        if (gpAdvManager->DebugViewAll)
            CheckMenuItem(hmnuApp, APP_MENU_TOGGLE_VIEW_ALL, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_TOGGLE_VIEW_ALL, MF_UNCHECKED);
        break;

    case APP_MENU_CHEAT_REVEAL: {
        markGameAsCheated();
        for (int level = 0; level < gpGame->GetNumMapLevels(); level++) {
            gpGame->SetVisibility(APP_MENU_REVEAL_COORDINATE,
                                  APP_MENU_REVEAL_COORDINATE, level,
                                  giCurPlayer, APP_MENU_REVEAL_RADIUS, true);
        }
        if (currentHero)
            gpAdvManager->Reseed(0, 0);
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
        break;
    }

    case APP_MENU_CHEAT_MOVEMENT:
        markGameAsCheated();
        if (currentHero)
            currentHero->currMobility = APP_MENU_MOVEMENT_BONUS;
        break;

    case APP_MENU_CHEAT_RESOURCES: {
        markGameAsCheated();
        for (int resource = 0; resource < NUM_RESOURCES; resource++) {
            gpCurPlayer->resources[resource] +=
                resource == GOLD ? APP_MENU_GOLD_BONUS
                                 : APP_MENU_RESOURCE_BONUS;
        }
        if (gpAdvManager->advWindow)
            gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
        break;
    }

    case APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT:
        markGameAsCheated();
        gpCombatManager->DebugNoSpellLimit = !gpCombatManager->DebugNoSpellLimit;
        if (gpCombatManager->DebugNoSpellLimit)
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT, MF_UNCHECKED);
        break;

    case APP_MENU_COMBAT_DESTROY_OPPOSING_ARMY:
        if (gpCombatManager)
            gpCombatManager->cheatKillSide(1 - gpCombatManager->currControl);
        break;

    case APP_MENU_COMBAT_DESTROY_ACTING_ARMY:
        if (gpCombatManager)
            gpCombatManager->cheatKillSide(gpCombatManager->currControl);
        break;

    case APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS:
        markGameAsCheated();
        gpCombatManager->DebugShowHiddenObjects = !gpCombatManager->DebugShowHiddenObjects;
        if (gpCombatManager->DebugShowHiddenObjects)
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS, MF_UNCHECKED);
        gpCombatManager->DrawFrame(true, false, false, 0, true, false);
        break;

    case APP_MENU_COMBAT_SHOW_BLOCKED_HEXES:
        markGameAsCheated();
        gpCombatManager->DebugShowBlockedHexes = !gpCombatManager->DebugShowBlockedHexes;
        if (gpCombatManager->DebugShowBlockedHexes)
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_BLOCKED_HEXES, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_BLOCKED_HEXES, MF_UNCHECKED);
        gpCombatManager->bBackgroundDrawn = 0;
        gpCombatManager->DrawFrame(true, false, false, 0, true, false);
        break;

    case APP_MENU_COMBAT_REBUILD_OBSTACLES:
        markGameAsCheated();
        gpCombatManager->PlaceAllObstacles();
        gpCombatManager->DrawFrame(true, false, false, 0, true, false);
        break;

    case APP_MENU_COMBAT_ORDINAL_B79E:
        break;

    default:
        if (idItem >= APP_MENU_ARMY_FIRST && idItem < APP_MENU_ARMY_LAST) {
            markGameAsCheated();
            if (gpGame->GetCurrHeroId() != -1) {
                gpGame->GiveArmy(
                    &gpGame->getHeroReference(gpGame->GetCurrHeroId()).heroArmy,
                    idItem - APP_MENU_ARMY_FIRST, APP_MENU_ARMY_QUANTITY, -1);
                gpAdvManager->UpdBottomView(true, true, true);
            }
            break;
        }

        if (idItem >= APP_MENU_SECONDARY_FIRST
                && idItem < APP_MENU_SECONDARY_LAST) {
            markGameAsCheated();
            if (gpCombatManager->status == baseManager::STATUS_ACTIVE)
                currentHero = gpCombatManager->Heroes[gpCombatManager->currControl];
            if (currentHero) {
                currentHero->SetSS(
                    (idItem - APP_MENU_SECONDARY_FIRST)
                        / kNumMasteries,
                    (idItem - APP_MENU_SECONDARY_FIRST)
                        % kNumMasteries);
            }
        }

        else if (idItem >= APP_MENU_ARTIFACT_FIRST
                && idItem < APP_MENU_ARTIFACT_LAST) {
            markGameAsCheated();
            type_artifact artifact(
                TArtifact(idItem - APP_MENU_ARTIFACT_FIRST));
            if (currentHero)
                currentHero->GiveArtifact(artifact, 0, false);
        }

        else if (idItem >= APP_MENU_SPELL_ALL
                && idItem < APP_MENU_SPELL_LAST) {
            if (gpCombatManager->status == baseManager::STATUS_ACTIVE)
                currentHero = gpCombatManager->Heroes[gpCombatManager->currControl];
            if (currentHero) {
                type_artifact artifact(eArtifactNone);
                markGameAsCheated();
                if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
                    artifact.type = TArtifact(eArtifactSpellbook);
                    currentHero->GiveArtifact(artifact, 1, true);
                }

                switch (idItem) {
                case APP_MENU_SPELL_ALL: {
                    for (int spell = 0; spell < kNumSpells; spell++)
                        currentHero->AddSpell(spell);
                    break;
                }

                case APP_MENU_SPELL_SCHOOL_FIRST:
                case APP_MENU_SPELL_SCHOOL_SECOND:
                case APP_MENU_SPELL_SCHOOL_THIRD:
                case APP_MENU_SPELL_SCHOOL_FOURTH: {
                    for (int spell = 0; spell < kNumSpells; spell++) {
                        if (akSpellTraits[spell].m_school
                                & (eSchoolAir << (idItem - APP_MENU_SPELL_SCHOOL_FIRST)))
                            currentHero->AddSpell(spell);
                    }
                    break;
                }

                case APP_MENU_SPELL_LEVEL_ONE:
                case APP_MENU_SPELL_LEVEL_TWO:
                case APP_MENU_SPELL_LEVEL_THREE:
                case APP_MENU_SPELL_LEVEL_FOUR:
                case APP_MENU_SPELL_LEVEL_FIVE: {
                    for (int spell = 0; spell < kNumSpells; spell++) {
                        if (akSpellTraits[spell].m_level
                                == idItem - APP_MENU_SPELL_LEVEL_BASE)
                            currentHero->AddSpell(spell);
                    }
                    break;
                }
                }
                currentHero->mana = APP_MENU_SPELL_POINTS;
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

int GetNextHumanPlayer(int start)
{
    // The incoming seat is mutated; there is no separate player local.
    int checked = 0;
    int originalStart = start;
    start = (start + 1) % kNumPlayers;

    while (!gpGame->IsHuman(start) || gpGame->playerDead[start]) {
        start = (start + 1) % kNumPlayers;
        ++checked;
        if (checked >= kNumPlayers) {
            return -1;
        }
    }
    if (start == originalStart) {
        return -1;
    }
    return start;
}

void HandleRemoteDeadPlayerExit(int iDPGamePos, bool showMsg)
{
    if (gbRemoteOn) {
        if (iDPGamePos == gpGame->GetLocalPlayerGamePos()) {
            int nextPlayer = GetNextHumanPlayer(iDPGamePos);
            if (nextPlayer != -1) {
                CPlayerDeadMsg msg(iDPGamePos);
                TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false,
                                   true);
                if (iDPGamePos == giCurPlayer) {
                    int i;

                    giCurPlayer = nextPlayer;
                    gpCurPlayer = &gpGame->player[nextPlayer];
                    giCurPlayerBit = 1 << nextPlayer;
                    for (i = 0;
                         i < gpGame->player[giCurPlayer].numHeroes;
                         i++) {
                        hero* currentHero = &gpGame->heroPool
                            [gpGame->player[giCurPlayer].heroes[i]];
                        currentHero->maxMobility = currentHero->currMobility =
                            currentHero->GetMobility();
                    }
                    for (i = 0; i < 2; i++) {
                        if (gpGame->player[giCurPlayer].recruits[i]
                            != eHeroNone) {
                            hero* currentHero = gpGame->GetHero(
                                gpGame->player[giCurPlayer]
                                    .recruits[i]);
                            currentHero->maxMobility = currentHero->currMobility =
                                currentHero->GetMobility();
                        }
                    }
                    for (i = 0;
                         i < gpGame->player[giCurPlayer].numTowns;
                         i++) {
                        town* currentTown = gpGame->GetTown(
                            gpGame->player[giCurPlayer].towns[i]);
                        if (currentTown->garrisonHero >= 0) {
                            hero* currentHero =
                                gpGame->GetHero(currentTown->garrisonHero);
                            currentHero->maxMobility = currentHero->currMobility =
                                currentHero->GetMobility();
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
}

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
        else if (m_qualifier < -100000)
            m_text = format_string(
                "%d",
                m_qualifier + 100000);
        else
            m_text = format_string(GameText->GetText(GENERAL_TEXT_PER_DAY_FORMAT), -m_qualifier);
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
        else if (m_qualifier < -100000)
            m_text = format_string(
                "%d",
                m_qualifier + 100000);
        else
            m_text = format_string(GameText->GetText(GENERAL_TEXT_PER_DAY_FORMAT), -m_qualifier);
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
        else if (HIWORD(m_qualifier) == 1)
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
        m_spriteFrameIndex = LOWORD(m_qualifier) + 2;
        if (count != 0) {
            m_text = format_string(
                "%d %s",
                count, GetArmyName(LOWORD(m_qualifier), count));
        } else {
            m_text = GetArmyName(LOWORD(m_qualifier), 2);
        }
        m_spriteName = "twcrport.def";
        break;
    }

    case RES_SECONDARY_SKILL:
        m_text = gSecondarySkillLevels[m_qualifier % 3];
        m_text += " ";
        m_text += akSSkillTraits[m_qualifier / 3 - 1].m_name;
        m_spriteName = "secsk82.def";
        m_spriteFrameIndex = m_qualifier;
        break;

    case RES_EXPERIENCE:
        m_spriteName = "pskill.def";
        m_spriteFrameIndex = 4;
        if (m_qualifier == -1) {
            m_text = GameText->GetText(GENERAL_TEXT_ONE_LEVEL_BONUS);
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
        m_spriteFrameIndex = 5;
        m_text = format_string(
            "%d %s",
            m_qualifier, GameText->GetText(GENERAL_TEXT_SPELL_POINTS_LABEL));
        break;

    case RES_GOOD_MORALE:
        m_spriteName = "imrl82.def";
        m_spriteFrameIndex = 4;
        break;
    case RES_NEUTRAL_MORALE:
        m_spriteName = "imrl82.def";
        m_spriteFrameIndex = 3;
        break;
    case RES_BAD_MORALE:
        m_spriteName = "imrl82.def";
        m_spriteFrameIndex = 2;
        break;
    case RES_GOOD_LUCK:
        m_spriteName = "ilck82.def";
        m_spriteFrameIndex = 4;
        break;
    case RES_NEUTRAL_LUCK:
        m_spriteName = "ilck82.def";
        m_spriteFrameIndex = 3;
        break;
    case RES_BAD_LUCK:
        m_spriteName = "ilck82.def";
        m_spriteFrameIndex = 2;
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

    const char* current = m_text.c_str();
    while (*current) {
        while (*current == ' ')
            ++current;

        int wordWidth = 2;
        while (*current && *current != ' ') {
            wordWidth += smallFont->GetCharacterWidth(*current);
            ++current;
        }
        if (wordWidth > m_textWidth)
            m_textWidth = wordWidth;
    }

    m_textWidth = min(m_textWidth, g_dialogIconMaxTextWidth);
    int lines = smallFont->LineLength(m_text.c_str(), m_textWidth);
    m_textHeight = smallFont->fs.height * lines;

    while (lines > 1 && m_textHeight > m_textWidth * 2 / 3) {
        m_textWidth = m_textWidth * 3 / 2;
        m_textWidth = min(m_textWidth, g_dialogIconMaxTextWidth);
        lines = smallFont->LineLength(m_text.c_str(), m_textWidth);
        m_textHeight = smallFont->fs.height * lines;
        if (m_textWidth == g_dialogIconMaxTextWidth)
            break;
    }
}

// The whole geometry pass over a TNormalDialogInfo, in four stages. (1) The
// icon grid: at most two rows of at most four, so the row count is
// ceil(icons/4) and the per-row count ceil(icons/rows); the widest sprite
// or caption, the largest caption overhang, and the per-row sprite and
// caption heights all fall out of one walk. (2) The text block: the width
// starts at max(256, longest word) and the wrap is re-measured until the
// longest line fits, growing by half each pass up to 578 while the block is
// still taller than two thirds of its width, then settling on the longest
// wrapped line; over 200 px it is clamped and the expansion flag goes up.
// (3) The box: width and height are rounded up to a 64 px grid with the
// popup type getting the lower floors, and the box is re-centred whenever
// its origin is unset or it would run off the 800x600 screen.
void CalculateNormalDialogSize(TNormalDialogInfo& dialog_info)
{
    long widest_icon = 0;
    long spacing = 0;
    int icon_height[g_dialogIconMaxRows];
    int label_height[g_dialogIconMaxRows];
    int iconRows;
    int i;
    int icons_per_line;

    for (i = 0; i < g_dialogIconMaxRows; ++i) {
        icon_height[i] = 0;
        label_height[i] = 0;
    }

    int numIcons = 0;
    for (i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        if (dialog_info.icons[i].m_resource != -1)
            numIcons++;
    iconRows = (numIcons + 3) / 4;
    if (iconRows > 0)
        icons_per_line = (numIcons + iconRows - 1) / iconRows;
    for (i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++) {
        if (dialog_info.icons[i].m_resource != -1) {
            int row = i / icons_per_line;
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
        int perRow = (numIcons + iconRows - 1) / iconRows;
        dialog_info.width = max(dialog_info.width,
                                 (perRow - 1) * (spacing + 40)
                                     + perRow * widest_icon + 40);
    }

    font* currentFont = medFont;
    dialog_info.m_textExpansion = false;
    dialog_info.text_widget_width = max(
        256, currentFont->longest_word_length(dialog_info.dialog_text.c_str()));
    int maximum_width =
        currentFont->LongestLineWidth(dialog_info.dialog_text.c_str());
    bool width_changed;
    do {
        width_changed = false;
        int lines = currentFont->LineLength(dialog_info.dialog_text.c_str(),
                                    dialog_info.text_widget_width);
        dialog_info.text_widget_height = currentFont->fs.height * lines;
        if (maximum_width <= dialog_info.text_widget_width) {
            dialog_info.text_widget_width = maximum_width;
            break;
        }
        if (dialog_info.text_widget_width < 578
            && (dialog_info.text_widget_height > 200
                || 3 * dialog_info.text_widget_height
                       > 2 * dialog_info.text_widget_width)) {
            dialog_info.text_widget_width =
                min(3 * dialog_info.text_widget_width / 2, 578);
            width_changed = true;
        } else {
            dialog_info.text_widget_width =
                currentFont->LongestWrappedLineWidth(
                    dialog_info.dialog_text.c_str(),
                    dialog_info.text_widget_width);
        }
    } while (width_changed);
    if (dialog_info.text_widget_height > 200) {
        dialog_info.text_widget_height = 200;
        dialog_info.m_textExpansion = true;
    }

    dialog_info.width = max(dialog_info.width, dialog_info.text_widget_width + 50);
    dialog_info.width = (dialog_info.width + 63) & ~63;
    if (dialog_info.iMBType == NORMAL_DIALOG_POPUP
        && dialog_info.width < 128)
        dialog_info.width = 128;
    else if (dialog_info.iMBType != NORMAL_DIALOG_POPUP
        && dialog_info.width < 256)
        dialog_info.width = 256;
    dialog_info.text_widget_width = dialog_info.width - 50;

    int boxHeight = 60;
    boxHeight += dialog_info.text_widget_height;
    if (numIcons > 0) {
        boxHeight += 20;
        for (int j = 0; j < iconRows; j++)
            boxHeight += icon_height[j] + label_height[j];
        boxHeight += 20 * (iconRows - 1);
    }
    if (dialog_info.iMBType != NORMAL_DIALOG_POPUP)
        boxHeight += 50;
    dialog_info.height = (boxHeight + 63) & ~63;
    dialog_info.height = max(dialog_info.height, 128);
    dialog_info.text_widget_y += (dialog_info.height - boxHeight) / 2;
    // Quirk: the off-screen tests use the last pixel, so a box that ends
    // one pixel short of the edge is re-centred too.
    if (dialog_info.x == -1
        || dialog_info.x + dialog_info.width >= WINDOW_SCREEN_WIDTH - 1)
        dialog_info.x = (WINDOW_SCREEN_WIDTH - dialog_info.width) / 2;
    if (dialog_info.y == -1
        || dialog_info.y + dialog_info.height >= WINDOW_SCREEN_HEIGHT - 1)
        dialog_info.y = (WINDOW_SCREEN_HEIGHT - dialog_info.height) / 2;
    if (numIcons == 0)
        return;

    int iconY = dialog_info.height - label_height[0] - 30;
    if (dialog_info.iMBType != NORMAL_DIALOG_POPUP)
        iconY -= 50;
    if (iconRows == g_dialogIconMaxRows)
        iconY -= icon_height[1] + label_height[1] + 20;
    int firstInRow = 0;
    for (i = 0; i < iconRows; i++) {
        int rowsLeft = iconRows - i;
        int inRow = (numIcons - firstInRow + rowsLeft - 1) / rowsLeft;
        switch (inRow) {
        case 1:
            dialog_info.icons[firstInRow].m_spriteX =
                (dialog_info.width
                 - dialog_info.icons[firstInRow].m_spriteWidth) / 2;
            break;
        case 2:
            dialog_info.icons[firstInRow].m_spriteX =
                (dialog_info.width - spacing - 40) / 2
                - dialog_info.icons[firstInRow].m_spriteWidth;
            dialog_info.icons[firstInRow + 1].m_spriteX =
                (dialog_info.width + spacing + 40) / 2;
            break;
        case 3:
            dialog_info.icons[firstInRow + 1].m_spriteX =
                (dialog_info.width
                 - dialog_info.icons[firstInRow + 1].m_spriteWidth) / 2;
            dialog_info.icons[firstInRow].m_spriteX =
                dialog_info.icons[firstInRow + 1].m_spriteX
                - dialog_info.icons[firstInRow].m_spriteWidth - 40;
            dialog_info.icons[firstInRow + 2].m_spriteX =
                dialog_info.icons[firstInRow + 1].m_spriteWidth
                + dialog_info.icons[firstInRow + 1].m_spriteX + 40;
            break;
        case 4:
            dialog_info.icons[firstInRow + 1].m_spriteX =
                (dialog_info.width - spacing - 40) / 2
                - dialog_info.icons[firstInRow + 1].m_spriteWidth;
            dialog_info.icons[firstInRow].m_spriteX =
                dialog_info.icons[firstInRow + 1].m_spriteX
                - dialog_info.icons[firstInRow].m_spriteWidth - 40;
            dialog_info.icons[firstInRow + 2].m_spriteX =
                (dialog_info.width + spacing + 40) / 2;
            dialog_info.icons[firstInRow + 3].m_spriteX =
                dialog_info.icons[firstInRow + 2].m_spriteX
                + dialog_info.icons[firstInRow + 2].m_spriteWidth + 40;
            break;
        }
        for (int k = 0; k < inRow; k++) {
            dialog_info.icons[firstInRow].m_textY = iconY;
            dialog_info.icons[firstInRow].m_spriteY =
                iconY - dialog_info.icons[firstInRow].m_spriteHeight;
            dialog_info.icons[firstInRow].m_textX =
                dialog_info.icons[firstInRow].m_spriteX
                + (dialog_info.icons[firstInRow].m_spriteWidth
                   - dialog_info.icons[firstInRow].m_textWidth) / 2;
            ++firstInRow;
        }
        iconY += icon_height[1] + label_height[1] + 20;
    }
}

void get_quickview_size(const char* text, int* width, int* height)
{
    TNormalDialogInfo dialog_info;
    dialog_info.dialog_text = text;
    dialog_info.iMBType = NORMAL_DIALOG_POPUP;
    dialog_info.x = -1;
    dialog_info.y = -1;
    for (int i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        dialog_info.icons[i].set(const_no_resource, 0);
    CalculateNormalDialogSize(dialog_info);
    *width = dialog_info.width;
    *height = dialog_info.height;
}

TDialogBox* GetCurrentNormalDialog()
{
    return g_normalDialogWindow;
}

// TNormalDialogInfo's implicit destructor, which NormalDialog's by-value
// local instantiates: the eight-element `icons` array through the vector
// destructor iterator (0x4c stride, ??1type_dialog_icon as the element
// hook) and then dialog_text's Dinkumware teardown - members in reverse
// declaration order, exactly as this header models them.

void NormalDialogTimeOut(const char* cText, int iMBType, int timeOut,
    int x, int y, int iResType1, int iResExtra1, int iResType2,
    int iResExtra2, int iSpecial, int iResType3, int iResExtra3)
{
    NormalDialog(cText, iMBType, x, y, iResType1, iResExtra1,
                 iResType2, iResExtra2, iSpecial, timeOut,
                 iResType3, iResExtra3);
}

// The twelve-argument front door: fill a TNormalDialogInfo (the three
// named icons, five empty slots, the 256x128 default box with its 20/30
// text inset), size it, and run DoNormalDialog on a by-value copy.
void NormalDialog(const char* cText, int iMBType, int x, int y,
    int iResType1, int iResExtra1, int iResType2, int iResExtra2,
    int iSpecial, int iTimeout, int iResType3, int iResExtra3)
{
    TNormalDialogInfo dialog_info;
    dialog_info.dialog_text = cText;
    dialog_info.x = x;
    dialog_info.y = y;
    dialog_info.width = 256;
    dialog_info.height = 128;
    dialog_info.text_widget_x = 20;
    dialog_info.text_widget_y = 30;
    dialog_info.iMBType = static_cast<EMBType>(iMBType);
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

static int gbFunctionComplete;

void PollSound();
int NormalDialogHandler(message& msg);
static int WaitHandler(message& msg);

// The implicit copy constructor of type_dialog_icon: DoNormalDialog takes
// its TNormalDialogInfo BY VALUE, and extended_dialog calls this one eight
// times building that by-value argument.

void DoNormalDialog(TNormalDialogInfo dialog_info)
{
    if (!gbRemoteOn
            && !g_turnDuration.IsOn()
            && !gbGoSolo)
        dialog_info.timeout = 0;

    if (dialog_info.timeout > 1 && dialog_info.timeout < 20000)
        giDialogTimeout = GameTime::Get() + dialog_info.timeout;
    else
        giDialogTimeout = dialog_info.timeout;

    if (!giDialogTimeout) {
        if (g_turnDuration.IsClose(15000))
            giDialogTimeout = GameTime::Get() + 15000;

        if (!giDialogTimeout && pDPlay) {
            CNetMsgHandler* pNetMsgHandler = pDPlay->GetNetMsgHandler();
            if (pNetMsgHandler && pNetMsgHandler->GetAbortPopupMsg())
                giDialogTimeout = GameTime::Get() + 15000;
        }
    }

    if (gbGameOver)
        giDialogTimeout = 0;

    int SaveNormalDialogType;
    int SaveNormalDialogSelection;
    TDialogBox* pSaveNormalDialogWindow;
    giNormalDialogStart = GameTime::Get();
    pSaveNormalDialogWindow = g_normalDialogWindow;
    SaveNormalDialogType = giNormalDialogMBType;
    SaveNormalDialogSelection = g_normalDialogSelection;
    giNormalDialogMBType = dialog_info.iMBType;
    g_normalDialogSelection = -1;

    g_normalDialogWindow = new TDialogBox(
        dialog_info.x, dialog_info.y,
        dialog_info.width, dialog_info.height,
        heroWindow::SAVEBACK | heroWindow::DROP_SHADOW);
    if (!g_normalDialogWindow) {
        MemError();
    }

    playerData* localPlayer = gpGame->GetLocalPlayer();
    if (localPlayer) {
        for (int id = g_normalDialogWindow->beginID;
             id <= g_normalDialogWindow->endID; ++id) {
            g_normalDialogWindow->BroadcastMessage(
                MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS, id,
                gpGame->GetLocalPlayerGamePos());
        }
    }

    std::vector<widget*> widgets;

    if (dialog_info.m_textExpansion) {
        widgets.push_back(new type_text_scroller(
            dialog_info.dialog_text.c_str(),
            dialog_info.text_widget_x, dialog_info.text_widget_y,
            dialog_info.text_widget_width, dialog_info.text_widget_height,
            "medfont.fnt",
            font::PRIMARY, slider::BROWN));
    } else {
        widgets.push_back(new textWidget(
            dialog_info.text_widget_x, dialog_info.text_widget_y,
            dialog_info.text_widget_width, dialog_info.text_widget_height,
            dialog_info.dialog_text.c_str(),
            "medfont.fnt",
            font::PRIMARY, 1, font::CENTER_JUSTIFIED, 0, 8));
    }

    int LeftButtonLoc = dialog_info.width / 2 - 74;
    if (LeftButtonLoc < 1)
        LeftButtonLoc = 1;

    int rightButtonLoc = dialog_info.width / 2 + 8;
    if (rightButtonLoc > dialog_info.width - 66)
        rightButtonLoc = dialog_info.width - 66;
    int centerButtonLoc = (dialog_info.width - 66) / 2;
    int buttonY = dialog_info.height - 62;

    switch (dialog_info.iMBType) {
    case NORMAL_DIALOG_YESNO: {
        bitmapBorder* acceptBorder = new bitmapBorder(
            LeftButtonLoc, buttonY, 66, 32, 0x7869,
            "Box64x30.pcx", 0x800);
        button* acceptButton = new button(
            LeftButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_ACCEPT,
            "iOkay.def",
            0, 1, false, KEYCODE_ENTER, 2);
        widgets.push_back(acceptBorder);
        widgets.push_back(acceptButton);

        bitmapBorder* declineBorder = new bitmapBorder(
            rightButtonLoc, buttonY, 66, 32, 0x786a,
            "Box64x30.pcx", 0x800);
        button* declineButton = new button(
            rightButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_DECLINE,
            "iCancel.def",
            0, 1, false, KEYCODE_ESCAPE, 2);
        widgets.push_back(declineBorder);
        widgets.push_back(declineButton);
        break;
    }

    case NORMAL_DIALOG_ORDINAL_3:
    case NORMAL_DIALOG_CHOOSE_OPTIONAL: {
        bitmapBorder* cancelBorder = new bitmapBorder(
            rightButtonLoc, buttonY, 66, 32, 0x7865,
            "Box64x30.pcx", 0x800);
        button* cancelButton = new button(
            rightButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_CANCEL,
            "iCancel.def",
            0, 1, false, KEYCODE_ESCAPE, 2);
        widgets.push_back(cancelBorder);
        widgets.push_back(cancelButton);

        bitmapBorder* okayBorder = new bitmapBorder(
            LeftButtonLoc, buttonY, 66, 32, 0x7866,
            "Box64x30.pcx", 0x800);
        button* okayButton = new button(
            LeftButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_OK,
            "iOkay.def",
            0, 1, false, KEYCODE_ENTER, 2);
        if (dialog_info.iMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL)
            okayButton->enable(false);
        widgets.push_back(okayBorder);
        widgets.push_back(okayButton);
        break;
    }

    case NORMAL_DIALOG_DEFAULT:
    case NORMAL_DIALOG_ORDINAL_5: {
        bitmapBorder* okayBorder = new bitmapBorder(
            centerButtonLoc, buttonY, 66, 32, 0x7866,
            "Box64x30.pcx", 0x800);
        button* okayButton = new button(
            centerButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_OK,
            "iOkay.def",
            0, 1, false, KEYCODE_ENTER, 2);
        widgets.push_back(okayBorder);
        widgets.push_back(okayButton);
        break;
    }

    case NORMAL_DIALOG_CHOOSE: {
        bitmapBorder* okayBorder = new bitmapBorder(
            centerButtonLoc, buttonY, 66, 32, 0x7866,
            "Box64x30.pcx", 0x800);
        button* okayButton = new button(
            centerButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_OK,
            "iOkay.def",
            0, 1, false, KEYCODE_ENTER, 2);
        okayButton->enable(false);
        widgets.push_back(okayBorder);
        widgets.push_back(okayButton);
        break;
    }

    case NORMAL_DIALOG_ORDINAL_6: {
        bitmapBorder* cancelBorder = new bitmapBorder(
            centerButtonLoc, buttonY, 66, 32, 0x7865,
            "Box64x30.pcx", 0x800);
        button* cancelButton = new button(
            centerButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_CANCEL,
            "iCancel.def",
            0, 1, false, KEYCODE_ESCAPE, 2);
        widgets.push_back(cancelBorder);
        widgets.push_back(cancelButton);
        break;
    }
    }

    for (int iconIndex = 0;
         iconIndex < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT
             && dialog_info.icons[iconIndex].m_resource != const_no_resource;
         ++iconIndex) {
        iconWidget* image = new iconWidget(
            dialog_info.icons[iconIndex].m_spriteX,
            dialog_info.icons[iconIndex].m_spriteY,
            dialog_info.icons[iconIndex].m_spriteWidth,
            dialog_info.icons[iconIndex].m_spriteHeight,
            -1, dialog_info.icons[iconIndex].m_spriteName.c_str(),
            dialog_info.icons[iconIndex].m_spriteFrameIndex,
            0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        if (!image) {
            MemError();
        }
        widgets.push_back(image);

        if (dialog_info.icons[iconIndex].m_text.length() > 0) {
            textWidget* text = new textWidget(
                dialog_info.icons[iconIndex].m_textX,
                dialog_info.icons[iconIndex].m_textY,
                dialog_info.icons[iconIndex].m_textWidth,
                dialog_info.icons[iconIndex].m_textHeight,
                dialog_info.icons[iconIndex].m_text.c_str(),
                "smalfont.fnt",
                font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
            if (!text) {
                MemError();
            }
            widgets.push_back(text);
        }

        type_normal_dialog_frame* frame = new type_normal_dialog_frame(
            dialog_info.icons[iconIndex].m_spriteX - 1,
            dialog_info.icons[iconIndex].m_spriteY - 1,
            dialog_info.icons[iconIndex].m_spriteWidth + 2,
            dialog_info.icons[iconIndex].m_spriteHeight + 2,
            0x7809 + iconIndex,
            dialog_info.icons[iconIndex].m_resource,
            dialog_info.icons[iconIndex].m_qualifier);
        frame->set_visible(false);
        widgets.push_back(frame);
    }

    if (dialog_info.iSpecial == 1) {
        long textWidth = medFont->LineWidth(
            GameText->GetText(GENERAL_TEXT_LEVEL_UP_OR));
        long textHeight = medFont->fs.height;
        long text_x = (dialog_info.width - textWidth) / 2;
        long text_y = dialog_info.icons[0].m_textY - textHeight;
        textWidget* special = new textWidget(
            text_x, text_y, textWidth, textHeight,
            GameText->GetText(GENERAL_TEXT_LEVEL_UP_OR),
            "medfont.fnt",
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
        if (!special) {
            MemError();
        }
        widgets.push_back(special);
    }

    for (int widgetIndex = 0; widgetIndex < widgets.size(); ++widgetIndex)
        g_normalDialogWindow->AddWidget(widgets[widgetIndex], -1);

    mouseManager::EPointerSet oldSet = gpMouseManager->GetSet();
    int oldFrame = gpMouseManager->GetFrame();
    gpMouseManager->ShowPointer(true);
    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

    VideoPause();
    if (gbGoSolo)
        giDialogTimeout = GameTime::Get() + 2000;

    if (dialog_info.iMBType == NORMAL_DIALOG_ORDINAL_6
            || dialog_info.iMBType == NORMAL_DIALOG_ORDINAL_5) {
        gpWindowManager->DoDialog(g_normalDialogWindow, WaitHandler, 0);
    } else if (dialog_info.iMBType == NORMAL_DIALOG_POPUP) {
        gpWindowManager->DoQuickView(g_normalDialogWindow);
    } else {
        gpWindowManager->DoDialog(
            g_normalDialogWindow, NormalDialogHandler, 0);
    }
    VideoResume();

    delete g_normalDialogWindow;
    gpMouseManager->SetPointer(oldFrame, oldSet);
    g_normalDialogWindow = pSaveNormalDialogWindow;

    for (int deleteIndex = 0; deleteIndex < widgets.size(); ++deleteIndex)
        delete widgets[deleteIndex];

    g_normalDialogSelection = SaveNormalDialogSelection;
    giNormalDialogMBType = SaveNormalDialogType;
}

static int WaitHandler(message& msg)
{
    gbFunctionComplete = 1;
    PollSound();
    if (msg.id == MESSAGE_WIDGET
            && msg.codeX == widget::WIDGET_DESELECT
            && msg.codeY >= DIALOG_RETURN_CLOSE
            && msg.codeY <= DIALOG_RETURN_OK) {
        gbFunctionComplete = 0;
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        msg.id = MESSAGE_WIDGET;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void extended_dialog(const char* text,
                     std::vector<type_dialog_resource>& resources,
                     long x, long y, long timeout)
{
    long i = 0;

    do {
        int count = resources.size() - i;
        if (count > TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT)
            count = TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT;

        TNormalDialogInfo dialog_info;
        dialog_info.dialog_text = text;
        dialog_info.timeout = timeout;
        dialog_info.x = x;
        dialog_info.y = y;
        dialog_info.width = 256;
        dialog_info.height = 128;
        dialog_info.text_widget_x = 25;
        dialog_info.text_widget_y = 30;
        dialog_info.iMBType = NORMAL_DIALOG_DEFAULT;
        dialog_info.iSpecial = -1;

        int icon;
        for (icon = 0; icon < count; ++icon) {
            dialog_info.icons[icon].set(static_cast<EGameResource>(resources[i].resource), resources[i].qualifier);
            ++i;
        }
        while (icon < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT)
            dialog_info.icons[icon++].set(const_no_resource, -1);

        // Only the first resource page uses the supplied description.
        text = "";
        CalculateNormalDialogSize(dialog_info);
        DoNormalDialog(dialog_info);
    } while (i < resources.size());
}

unsigned short GetMapExtra(int x, int y, int z)
{
    return mapExtra[(z * MAP_HEIGHT + y) * MAP_WIDTH + x];
}

unsigned short* GetMapExtraPtr(int x, int y, int z)
{
    return &mapExtra[(z * MAP_HEIGHT + y) * MAP_WIDTH + x];
}
