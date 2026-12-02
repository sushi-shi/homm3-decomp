#include "va.h"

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

// Initial contents recovered from the pinned Complete image.
DATA(0x0067f558) float g_mapScoreDifficultyFactor[5] = { 0.800000011920929f, 1.0f, 1.2999999523162842f, 1.600000023841858f, 2.0f };
// Retail kb.obj .data 0x67f56c holds 1 between the difficulty factors and
// 0x67f570 (5; Dreamcast's giHighMemBuffer), and no retail code names it.
// Dreamcast's kb.obj has gbSkipIntro, gbDoMemCheck and gbAllBlack between
// giTestBlit and gbDirectConnect; retail keeps gbAllBlack (0x699538) and one
// more zero cell (0x699534) in the explicit-zero tail, so this initialized
// one is the third. Which of gbSkipIntro and gbDoMemCheck it is, no retail
// reference shows; by position the tail cell next to gbAllBlack is
// gbDoMemCheck (its Dreamcast neighbour), which leaves gbSkipIntro here.
DATA(0x0067f56c) int gbSkipIntro = 1;
// The rest of kb.obj's initialized .data before its string literals, in
// retail address order (each was defined in a unit that reads it; retail's
// kb.obj .data 0x67f558.. holds them, and Dreamcast's kb.obj defines
// giHighMemBuffer, ColorCyclingEnabled and townBuildingSpriteNames in this
// order).
DATA(0x0067f570) int g_highMemBuffer = 5;
DATA(0x0067f574) unsigned char g_colorCyclingEnabled = 1;
// The nine town-hall icon definitions, indexed by town::type. Dreamcast
// publishes the shared name townBuildingSpriteNames; townmgr's two readers
// and type_dialog_icon::set here use it.
DATA(0x0067f578) const char* g_townBuildingSpriteNames[kNumTownTypes] = {
    "HALLCSTL.def", "HALLRAMP.def", "HALLtowr.def", "HALLINFR.def",
    "HALLNECR.def", "HALLDUNG.def", "HALLSTRN.def", "HALLFORT.def",
    "HALLelem.def"
};

// Original DC name: giLimitPlayer; InterpretCommandLine initializes the AI player filter.
DATA(0x006994f0) int giLimitPlayer;
// Players.pal and game.pal results stored by oldmain, before any dialogs.
DATA(0x006aaca8) TPalette16* g_playerPalette;
DATA(0x006aacac) TPalette24* g_playerPalette24;
DATA(0x006aacb0) TPalette16* g_systemPalette;

// Retail scalar state; startup initial values come from the pinned image.
// Original DC name: giTotalHighMem; CheckMem sets it beside giHighMemBuffer.
DATA(0x006994ec) int giTotalHighMem;

// Original DC name: gLowPageScreenSelector.
DATA(0x00699264) int gLowPageScreenSelector;

// Manager pointer slots written by InitMainClasses, in its retail call
// order. Every slot is in the PE zero-fill tail; shutdown owns deletion.
DATA(0x00699500) executive* gpExec;
DATA(0x006994e0) inputManager* gpInputManager;
DATA(0x00699260) mouseManager* gpMouseManager;
DATA(0x00699280) heroWindowManager* gpWindowManager;
DATA(0x006993c4) soundManager* gpSoundManager;
DATA(0x006994e8) game* gpGame;
DATA(0x00699268) advManager* gpAdvManager;
DATA(0x006993d0) combatManager* gpCombatManager;
DATA(0x006994fc) townManager* gpTownManager;
DATA(0x00699284) searchArray* gpSearchArray;
DATA(0x0069928c) philAI* gpPhilAI;

// Objects of kb.obj's name-ordered .bss run (0x699250..0x699513) that were
// defined in the unit that used them. Retail places each between kb's own:
// an object's uninitialized globals are one contribution, in the order VC6
// derives from their names (docs/vc6/data-layout.md). Dreamcast's kb.obj
// owns the same objects in the same order (its sstModule contribution
// 3:0x2e240). In retail address order; a moved comment that argues for the
// former owner predates this evidence.
DATA(0x00699258) SAMPLE2 NULL_SAMPLE2;
// Original DC name: giNumHumanPlayers; DoNewGame / DoLoadGame.
DATA(0x00699274) int giNumHumanPlayers;
// Armed by all three retail host paths before they create a DirectPlay
// session. DC DoNewGame/DoLoadGame identifies iMPExtendedType.
// Original DC name: iMPExtendedType; DoNewGame / DoLoadGame.
DATA(0x0069927c) int iMPExtendedType;
// Armed beside the two known multiplayer start flags by Complete's generic
// join path. Its only other retail writes are in the adjacent host flows.
// Original DC name: gbWaitForRemoteReceive; DoNewGame / DoLoadGame.
DATA(0x00699288) int gbWaitForRemoteReceive;
DATA(0x00699290) int gbNoSound;
DATA(0x006993c0)
int giShowIntro;
DATA(0x006993cc) highScoreManager* gpHighScoreManager;
// Original DC name: gbBlackoutPlayer; command-line initialization and hotseat handoff.
DATA(0x006993dc) int gbBlackoutPlayer;
// Dreamcast types gMapName as char[260]; retail cannot: gpInputManager, in the
// same compiland, starts 0x100 bytes in and VC6 places a pointer on 4 bytes,
// so the retail array holds 253..256 bytes (256 fills the slot).
// LobbyLaunchConnect copies the selected setup filename here.
DATA(0x006993e0) char gMapName[256];
// Original DC name: iMPBaseType; DoNewGame / DoLoadGame.
DATA(0x006994e4) int iMPBaseType;
DATA(0x0069950c) int iWhichPlayerFoundGrail;
// Dreamcast's giEndSequence at this place of kb.obj's run: its CheckEndGame
// sets giEndSequence on every terminal path and bDefeatedAllPlayers once, as
// retail sets these two cells.
DATA(0x00699510) int giEndSequence;

// kb.obj's explicit-zero .bss tail (0x699514..0x699593). VC6 puts an
// object defined with an explicit zero initializer behind the object's
// name-ordered uninitialized run, in definition order (docs/vc6/data-
// layout.md); Dreamcast's kb.obj holds the same objects as zeros in .data
// in the same order (mainBack .. giNormalDialogStart, then three
// function-local statics). In retail address order. The unreferenced
// cells 0x699534, 0x699564 and 0x699568 take Dreamcast's names by position
// (see each).

// Dreamcast publishes mainBack. Complete adds a second, game-selection
// backdrop beside it; both are private to oldmain's retail image range.
DATA(0x00699514)
Bitmap16Bit* mainBack = NULL;
DATA(0x00699518)
static Bitmap16Bit* g_gameSelectBack = NULL;
DATA(0x0069951c) unsigned char bDefeatedAllPlayers = 0;
DATA(0x00699520)
int giNormalDialogMBType = 0;
DATA(0x00699524)
int gbFirstTimeThrough = 0;
DATA(0x00699528)
int giTestDecomp = 0;
DATA(0x0069952c)
int giTestRead = 0;
DATA(0x00699530)
int giTestBlit = 0;
// No retail reference. Dreamcast has gbSkipIntro, gbDoMemCheck, gbAllBlack
// here; gbAllBlack is the referenced cell behind it, and the one next to it
// in Dreamcast's order is gbDoMemCheck (the alternative, gbSkipIntro, is
// then retail's initialized 0x67f56c; see there).
DATA(0x00699534) int gbDoMemCheck = 0;
// Dreamcast's gbAllBlack: retail reads this cell in drawShroud,
// updateRadar, completeDraw, updBottomView, the locator updates and
// game::showComputerScreen; Dreamcast's gbSkipIntro and gbDoMemCheck have no
// reference at all.
DATA(0x00699538) int gbAllBlack = 0;
// Original DC name: gbDirectConnect; DoNewGame / DoLoadGame.
DATA(0x0069953c)
int gbDirectConnect = 0;
DATA(0x00699540) int gbInCombat = 0;
// Original DC name: giForceSwitchMusic; StartLocalPlayerTurn timestamps the music switch.
DATA(0x00699544) unsigned long giForceSwitchMusic = 0;
DATA(0x00699548) int gAdvDisposeLevel = 0;
// The network-session latch: it prevents local window deactivation from
// pausing a live network game.
// Original DC name: gbRemoteOn; StartLocalPlayerTurn and remote message paths.
DATA(0x0069954c)
int gbRemoteOn = 0;
// These adjacent PC bytes are the packed counterparts of Dreamcast's bool
// gbMPlayer/gbMPlayerHost pair. TestIfLobbyLaunched and HandleMPlayerLaunch
// independently distinguish their roles.
DATA(0x00699550) bool gbMPlayer = false;
DATA(0x00699551) bool gbMPlayerHost = false;
DATA(0x00699554) int giThisGamePos = 0;
// Original DC name: gbGameInitialized; oldmain sets it before entering the adventure loop.
DATA(0x00699558)
int gbGameInitialized = 0;
DATA(0x0069955c) int gbShowHighScore = 0;
// Original DC name: gbLowMemory; ProcessDeselect drops/restores environment sounds around overview.
DATA(0x00699560) int gbLowMemory = 0;
// No retail reference. Dreamcast has giHighMemBuffer, gLowPage and
// gbLowPageGrabbed between gbLowMemory and loadBar; Complete initializes
// giHighMemBuffer (retail .data 0x67f570 = 5, read by the sound and event
// code as this tree's g_highMemBuffer), which leaves these two here, with
// the types their Dreamcast decorated names give.
DATA(0x00699564) void* gLowPage = NULL;
DATA(0x00699568) int gbLowPageGrabbed = 0;
// The loading-screen progress bar, kb.obj's own .bss triple right below
// PollSound's latch: the backdrop loadbar.pcx, the loadprog.def segment
// sprite and the number of segments lit (capped at twenty). DC's S_PUB32
// names are loadBar, progDots and progressCount (data 0x137cc/0x137d0/0x137d4),
// proving external identities, not the formerly inferred file-static ones.
// Complete changes the backdrop from Bitmap816 to Bitmap16Bit. Restoring
// names/linkage is byte-flat across the four helpers and oldmain.
DATA(0x0069956c)
Bitmap16Bit* loadBar = NULL;
DATA(0x00699570)
CSprite* progDots = NULL;
DATA(0x00699574)
int progressCount = 0;
// The re-entrancy latch PollSound holds while it runs; DC ?gbInPollSound@@3HA,
// retail .bss 0x699578, kb.obj's own.
DATA(0x00699578)
int gbInPollSound = 0;
// SetupCDDrive's result is stored by kb.obj's startup path and consumed here
// to select the localized missing-CD wording. No public DC name survives.
DATA(0x0069957c) int g_cdRomErr = 0;
// kb.obj's own once-only latch: a reloc census over the whole image finds
// exactly two references to 0x699580 and both are in EarlySetup, so kb.cpp
// owns it. The cell at 0x6985bc is the same case - InitVars' single zero
// store is its only reference anywhere. Dreamcast publishes both as external
// globals: bEarlySetupDone (kb.obj) and gPalette (global.obj,
// `?gPalette@@3PAVpalette@@A`).
// Original DC name: bEarlySetupDone.
DATA(0x00699580)
int bEarlySetupDone = 0;
DATA(0x00699584)
static int g_runStartEventsOnEntry = 0;
DATA(0x00699588)
int giNormalDialogStart = 0;
// The re-entry latch CheckEndGame holds while it runs; its only five
// references in the whole image are that row's own read and four writes, so
// kb.cpp owns it under the same rule as oldmain's private cells.
DATA(0x0069958c)
static unsigned char g_inCheckEndGame = 0;
// DC ?bInShutDown@@3_NA; retail .bss 0x69958d, ShutDown's re-entry guard.
DATA(0x0069958d)
bool bInShutDown = false;
// kb.obj-owned recursion guard: both writers (the credits loop 0x4edda0
// and MemError below) live in this TU, and the .bss slot sits in kb's
// band.  Name provisional, role byte-proven.
DATA(0x0069958e)
unsigned char g_inMemError = 0;
DATA(0x00699590)
static TDialogBox* g_normalDialogWindow = NULL;

// type_dialog_icon::set's two Dreamcast min calls and retail's equality exit
// use the same text-column clamp.
static const int g_dialogIconMaxTextWidth = 110;

// CalculateNormalDialogSize lays out at most two rows of four icons.
// Retail dispatches centring through four cases on each row's icon count.
static const int g_dialogIconMaxRows = 2;
static const int g_dialogIconRowSingle = 1;
static const int g_dialogIconRowPair = 2;
static const int g_dialogIconRowTriple = 3;
static const int g_dialogIconRowQuad = 4;

VA(0x004ed230, 0x6A)
DC_ADDRESS(0x0df160, 0x7c)
MAC_ADDRESS(0x10e850, 0xb8)
void drawProgressCount()
{
    if (!progDots)
        return;
    for (int i = 0; i < progressCount; i++) {
        progDots->Draw(0, i, 0, 0,
                         progDots->GetWidth(),
                         progDots->GetHeight(),
                         gpWindowManager->m_screenBitmap,
                         395 + i * 18, 548, false, false);
    }
}

VA(0x004ed2a0, 0xA7)
DC_ADDRESS(0x0df1dc, 0x4a)
MAC_ADDRESS(0x10e908, 0x90)
void incProgressBar(bool update)
{
    if (!progDots)
        return;
    progressCount++;
    if (progressCount > 20)
        progressCount = 20;
    drawProgressCount();
    if (update)
        gpWindowManager->updateScreen(395, 548, 358, 16);
}

VA(0x004ed350, 0xF3)
DC_ADDRESS(0x0df228, 0x7c)
MAC_ADDRESS(0x10e998, 0xd8)
void showProgressBar()
{
    if (!loadBar) {
        loadBar = ResourceManager::GetBitmap16(
            DATA_COMPGEN(0x0067f5bc, progressBarBackName, "loadbar.pcx"));
        progDots = ResourceManager::GetSprite(
            DATA_COMPGEN(0x0067f5ac, progressBarSpriteName, "loadprog.def"));
        progressCount = 0;
    }
    if (loadBar) {
        loadBar->Draw(0, 0, loadBar->GetWidth(),
                        loadBar->GetHeight(),
                        gpWindowManager->m_screenBitmap, 0, 0, false);
        drawProgressCount();
        gpWindowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                      WINDOW_SCREEN_HEIGHT);
    }
}

VA(0x004ed450, 0x3D)
DC_ADDRESS(0x0df2a4, 0x8c)
MAC_ADDRESS(0x10ea70, 0x80)
void unloadProgressBar()
{
    if (loadBar)
        ResourceManager::Dispose(loadBar);
    if (progDots)
        ResourceManager::Dispose(progDots);
    progressCount = 0;
    progDots = NULL;
    loadBar = NULL;
}

VA(0x004ed490, 0x1B5)
DC_ADDRESS(0x0df330, 0x1b4)
MAC_ADDRESS(0x10eaf0, 0x1e0)
void pollSound()
{
    if (!gbInPollSound) {
        gbInPollSound = 1;
        gpMouseManager->checkUpdate();
        if (GameTime::isPast(glTimers[7])) {
            const int fastCycleType = 3;
            if (giCycleType == 1
                || giCycleType == fastCycleType)
                glTimers[7] = GameTime::get() + 110;
            else
                glTimers[7] = GameTime::get() + 200;
            if (g_colorCyclingEnabled) {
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
        if (GameTime::isPast(glTimers[5])) {
            glTimers[5] = GameTime::get() + 60;
            pollRemote();
            g_turnDuration.checkForWarning();
        }
        gbInPollSound = 0;
    }
}

// LoadGameData's table run calls these readers; each body is claimed in its
// own unit and opens the .txt or table named here. Names are the Dreamcast
// CodeView spellings where a Dreamcast row exists:
//   0x5bc690  the image-wide `ret` /OPT:ICF folded every empty function
//             onto. The Dreamcast calls logFile.InitLogFile() at kb.cpp:648;
//             Complete passes the log directory ".\" and the body is empty.
//   0x56c3e0  seerhut.obj    InitializeSeerHutText            (seerhut.txt)
//   0x4b8410  game.obj       InitializeRandomTavernText       (randtvrn.txt)
//   0x47ab30  creature_bank  initialize_creature_bank_traits  (crbanks.txt)
//   0x405d20  advmgr.obj     InitializeCreatureGeneratorNames (crgen1.txt)
//   0x47b290  creaturetype   InitializeCreatureTypeTraitsTable(crtraits.txt)
//   0x41b500  objnames.obj   InitializeAdvObjectTypeTraitsTable, the second
//             objnames.txt reader and the only call in the run whose
//             result is not tested; no Dreamcast row.
//   0x5c14c0  town.obj       InitializeBuildingCostsTables    (building.txt)
//   0x405d80  advmgr.obj     InitializeExtraInfoText
//   0x4d71a0  hero.obj       InitializeHeroSpecificAbilitiesTable
//                                                             (herospec.txt)
//   0x45e250  campaignmusic  initializeCampaignMusicTable (cmpmusic.txt); no
//             Dreamcast row.
// The remaining declarations below are the ordinary free functions whose
// bodies are claimed elsewhere but whose owner headers carry them only as
// CODEVIEW comments.
unsigned char initializeRandomTavernText();
unsigned char initializeCreatureBankTraits();
unsigned char initializeCreatureGeneratorNames();
void InitializeAdvObjectTypeTraitsTable();
unsigned char initializeExtraInfoText();
unsigned char initializeHeroSpecificAbilitiesTable();
unsigned char initializeCampaignMusicTable();
static int interpretCommandLine();
// DC InitMainClasses is (static); EarlySetup calls it before its body.
static void initMainClasses();
bool initializeAdventureEventText();
unsigned char InitializeSpellTraitsTable();
unsigned char InitializeHeroTraitsTable();
bool InitializeHeroClassTraitsTable();
unsigned char initializeBallisticsTable();
bool InitializeSSkillTraitsTable();
bool InitializeArtifactTraitsTable();
bool initializeVCDescriptions();
bool initializeLCDescriptions();
bool initializeTurnDurationText();
unsigned char initializeCreatureAnimationTraitsTable();
bool initializeArtifactEventText();
bool initializeRandomSignText();
unsigned char initializeCampaignMapTraitsTable();
void aiInitialize();
void readPrefs();
void writePrefs();
int setupCDDrive();
namespace ResourceManager {
bool Open(bool openSprites, bool openBitmaps, int* errorCode);
}

// Source-static helpers defined later in CodeView order.
static unsigned char loadGameData();
static void initVars();
static int checkMem();

// E:\gamedcs\kb.cpp:645
// WinMain's first gate, and the Dreamcast line program matches it row for
// row: the once-only latch, the log directory, the twelve
// manager singletons, the desktop probe, the preferences round trip, the
// resource archive, the whole game-data table run, the AI tables and the
// command line - then, only if the command line asked for a game, the CD
// probe, the video and sound archives, the click sample and the process
// variable reset.  Complete adds the object-type loader before
// AI_initialize and expands both LoadGameData and InitVars in place.
// Residual (99.82%): one opcode byte. Retail's guard at 0x4ed9df reads
// `test eax, eax; push edi; jmp +0x70` (eb 70) where this source compiles
// `jne +0x70` (75 70), and both scans follow the jump unreached: an
// unconditional jump after a live test over reachable-looking code is a
// post-link patch of the shipped image, so no source closes it.
// Two explicit head-tested while(1) scans remove
// four control labels and improve the 95.3801% goto version. The older
// claim that an unconditional retail back edge proved source goto was
// too strong. Changing these headers to conventional for-tests, including
// the earlier found-result variant, scores 94.2515%.
// Complete patches the guard to an unconditional jump over the CD scans
// (0x4ed9df). Preserve setupCDDrive's no-CD-required result while retaining
// the legacy scan for actual CD modes, as in the startup fix from #78.
// Checking each scan's exhaustion independently instead of taking its found
// exit scores 99.0000% for the first scan, 92.4123% for the fallback, and
// 91.8275% together, versus 99.5994%. Both must skip the version fallback
// on success; those scoped alternatives do so but change the retail CFG.
// The other differences exchange the 5/6 assignment blocks and one InitVars
// store. The named InitLogFile mismatch resolves to the shared bare-ret
// body represented by textWidget::dim at 0x5bc690, not a different action.
// Keeping the two explicit while(1) headers and adding a found result
// removes both CD-version exits at 99.5994%: 1251 compiled bytes and 122
// references/addends agree. Bool, byte and int results are identical; the
// older flag probe also changed the loop headers and is not this control.
// The release logging hook belongs to a separate source unit: keeping its
// empty body here incorrectly eliminates retail's call (99.0146 -> 99.5994).
VA(0x004ed650, 0x4E8)
DC_ADDRESS(0x0df91c, 0x11e)
MAC_ADDRESS(0x10f24c, 0x208)  // anchor-caller (kbwin WinMain) + dc-order-map
int earlySetup()
{
    int openResult;

    if (bEarlySetupDone)
        return 0;
    initLogFile(DATA_COMPGEN(0x0067f690, logDirectory, ".\\"));
    initMainClasses();
    unsigned char desktopOk = getDesktopInfo();
    readPrefs();
    if (!gConfig.m_windowConfig.m_fullScreen && !desktopOk) {
        gConfig.m_windowConfig.m_fullScreen = 1;
        writePrefs();
    }
    ResourceManager::SetPath(
        DATA_COMPGEN(0x00677d88, dataDirectoryPrefix, ".\\DATA\\"));
    if (!ResourceManager::Open(true, true, &openResult)) {
        if (openResult == 1)
            shutDown(DATA_COMPGEN(0x0067f64c, filesMissingMessage,
                "Files from Heroes III are missing.   "
                "Please reinstall Heroes III."));
        else
            shutDown(DATA_COMPGEN(0x0067f614, resourcesUnavailableMessage,
                "Unable to initialize resources - possible disk problem."));
    }
    if (!loadGameData())
        shutDown(DATA_COMPGEN(0x0067f5fc, remoteInitializationFailed,
            "Initialization failed!"));
    gpGame->m_worldMap.loadObjectTypeTemplates();
    aiInitialize();
    if (!interpretCommandLine())
        return 1;
    g_cdRomErr = setupCDDrive();
    if (!loadAnimHeaders())
        shutDown(DATA_COMPGEN(0x0067f614, resourcesUnavailableMessage,
            "Unable to initialize resources - possible disk problem."));
    if (!loadSoundHeaders())
        shutDown(DATA_COMPGEN(0x0067f614, resourcesUnavailableMessage,
            "Unable to initialize resources - possible disk problem."));
    if (!g_cdRomErr) {
        int i;

        i = 0;
        while (1) {
            if (i >= g_videoCount3) {
                i = 0;
                while (1) {
                    if (i >= g_videoCount3) {
                        g_cdRomErr = CD_ROM_RESTORATION_OF_ERATHIA_DISC;
                        break;
                    }
                    if (!strcmpi(g_videoHeader3[i].m_name,
                                  DATA_COMPGEN(0x0067f5e0, expansionOneVideoName,
                                      "h3abab1.smk"))) {
                        g_cdRomErr = CD_ROM_ARMAGEDDONS_BLADE_DISC;
                        break;
                    }
                    i++;
                }
                break;
            }
            if (!strcmpi(g_videoHeader3[i].m_name,
                          DATA_COMPGEN(0x0067f5ec, expansionTwoVideoName,
                              "h3x2_rne1.smk")))
                break;
            i++;
        }
    }

    button::s_clickSample = ResourceManager::GetSample(
        DATA_COMPGEN(0x0067f5d4, buttonClickSampleName, "button.wav"));
    initVars();
    bEarlySetupDone = 1;
    return 1;
}

VA(0x004edb40, 0x256)
DC_ADDRESS(0x0df4e4, 0x1ec)
MAC_ADDRESS(0x10ecd0, 0x1ac)
static void initMainClasses()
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

VA(0x004edda0, 0x407)
DC_ADDRESS(0x0dfa3c, 0x520)
MAC_ADDRESS(0x10f454, 0x430)
void creditsWait()
{
    message msg;
    font* creditsFont = ResourceManager::GetFont("Credits.fnt");
    int done = 0;
    int textHeight = creditsFont->LineLength(g_credits[0], 328)
        * creditsFont->fs.height;
    int yOffset = 0;
    int startOffset = 580;
    Bitmap16Bit* background = new Bitmap16Bit(328, 580);
    if (!background)
        memError();
    gpWindowManager->m_screenBitmap->Draw(
        460, 10, gpWindowManager->m_screenBitmap->GetWidth(),
        gpWindowManager->m_screenBitmap->GetHeight(), background->GetMap(0, 0),
        0, 0, background->GetWidth(), background->GetHeight(),
        background->GetPitch(), true);
    Bitmap16Bit* credits =
        new Bitmap16Bit(328, textHeight + creditsFont->fs.height);
    if (!credits)
        memError();
    credits->FillRect(0, 0, credits->GetWidth(), credits->GetHeight(), 1);
    creditsFont->DrawBoundedString(g_credits[0], credits, 0, 0,
                                   credits->GetWidth(), credits->GetHeight(),
                                   font::TColor(284),
                                   font::CENTER_JUSTIFIED
                                       | font::VERT_CENTER_JUSTIFIED,
                                   -1);
    gpInputManager->flush();
    if (videoNeedsUpdate())
        videoDrawRects();
    int endOffset = 580;
    while (1) {
        if (!videoPlaying())
            break;
        pollSound();
        process1WindowsMessage();
        msg = gpInputManager->getEvent();
        switch (msg.id) {
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            break;
        case MESSAGE_KEY_DOWN:
            if (msg.codeX != KEYCODE_F4)
                break;
            // fall through
        default:
            if (videoNeedsUpdate()) {
                Bitmap16Bit* screen = gpWindowManager->m_screenBitmap;
                background->Draw(0, 0, background->GetWidth(),
                                 background->GetHeight(), screen->GetMap(0, 0),
                                 460, 10, screen->GetWidth(), screen->GetHeight(),
                                 screen->GetPitch(), false);
                if (startOffset) {
                    startOffset -= 2;
                    screen = gpWindowManager->m_screenBitmap;
                    credits->Draw(0, 0, 328, 580 - startOffset,
                                  screen->GetMap(0, 0), 460, startOffset + 10,
                                  screen->GetWidth(), screen->GetHeight(),
                                  screen->GetPitch(), true);
                } else if (yOffset < textHeight - 580) {
                    yOffset += 2;
                    screen = gpWindowManager->m_screenBitmap;
                    credits->Draw(0, yOffset, 328, 580, screen->GetMap(0, 0), 460,
                                  10, screen->GetWidth(), screen->GetHeight(),
                                  screen->GetPitch(), true);
                } else if (endOffset >= 0) {
                    endOffset -= 2;
                    yOffset += 2;
                    screen = gpWindowManager->m_screenBitmap;
                    credits->Draw(0, yOffset, 328, endOffset, screen->GetMap(0, 0),
                                  460, 10, screen->GetWidth(), screen->GetHeight(),
                                  screen->GetPitch(), true);
                    if (endOffset < 435)
                        smallFont->DrawBoundedString(
                            g_credits[1], gpWindowManager->m_screenBitmap, 460, 10,
                            328, 580, font::CHAT, font::BOTTOM_JUSTIFIED, -1);
                } else {
                    done = 1;
                }
                gpWindowManager->updateScreen(460, 10, 328, 580);
                videoDrawRects();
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
    ResourceManager::Dispose(creditsFont);
}

#if 0  // @carcass

// E:\gamedcs\kb.cpp:645 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:962
// Located by the same PollSound..oldmain order-mapping (4532->7172 B);
// WinMain's final call - the game main loop.
// RETAIL_LOCATED(0x004ee3e0, 0x1C04)  // linkorder, dc 0xe0158
int oldmain()
{
    // @stub
}

// E:\gamedcs\kb.cpp:2367
// RETAIL_LOCATED(0x004f08d0, 0x20C): anchor-callee + dialog-global shape.
// Its order-checked retail claim lives below; this row preserves DC source order.

// E:\gamedcs\kb.cpp:2452 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:2549 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:2630 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:2636 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:2720 - ordinary static helper reconstructed below.
// E:\gamedcs\kb.cpp:2878 - reconstructed above as the inline helper
// retail expands at every DisplayLCWinLoss arm.

// E:\gamedcs\kb.cpp:3419 - ordinary helper reconstructed below.
// E:\gamedcs\kb.cpp:3440 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:3566 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:3763 - reconstructed above as the source-static
// retail expands into EarlySetup.

// E:\gamedcs\kb.cpp:3798 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:3830
#endif  // @carcass

// E:\gamedcs\kb.cpp:481. Inlined at its single call site, ShutDown (the
// Dreamcast keeps it out of line). The delete order is the Dreamcast's
// statement order exactly; combatManager and advManager have
// compiler-generated destructors, soundManager's is the header inline, and
// the window, input, town and executive managers plus the AI turn driver
// are trivially destructible.
DC_ADDRESS(0x0df6d0, 0x170)
MAC_ADDRESS(0x10ee7c, 0x248)
static void deleteMainClasses()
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

// E:\gamedcs\kb.cpp:553. The WinCE body reduces to exit(0), but the two
// parameter names and SetupCDRom call sites survive in CodeView. Retail's
// corresponding paths inline the Win32 MessageBoxA body and then exit.
DC_ADDRESS(0x0df840, 0x12)
MAC_ADDRESS(0x10f0c4, 0x30)
static void earlyShutdown(const char* title, const char* body)
{
    MessageBoxA(g_hwndApp, body, title, MB_ICONHAND);
    exit(0);
}

// E:\gamedcs\kb.cpp:580. This is source-static in CodeView and retail has no
// standalone body: VC6 /Ob2 folds it into oldmain at +0xd7..+0x245. Keep the
// helper real so its source boundary participates in the inliner naturally.
DC_ADDRESS(0x0df854, 0xc6)
MAC_ADDRESS(0x10f0f4, 0x158)
static void setupCDRom()
{
    int oldNoSound = gbNoSound;

    switch (g_cdRomErr) {
    case CD_ROM_DRIVE_UNAVAILABLE:
        gpMouseManager->showPointer(false);
        gbNoSound = 1;
        if (giTCPHostStatus)
            normalDialog((*g_generalText)[GENERAL_TEXT_CDROM_UNAVAILABLE], 1, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        gbNoCDRom = 1;
        break;

    case CD_ROM_DISC_MISSING:
    case CD_ROM_RESTORATION_OF_ERATHIA_DISC:
    case CD_ROM_ARMAGEDDONS_BLADE_DISC:
        gpMouseManager->showPointer(false);
        gbNoSound = 1;
        gbNoCDRom = 1;
        break;

    case CD_ROM_GAME_DIRECTORY_MISSING:
        earlyShutdown(
            DATA_COMPGEN(0x0067f728, oldMainStartupError, "Startup error"),
            (*g_generalText)[GENERAL_TEXT_GAME_DIRECTORY_CHANGE_ERROR]);
        exit(0);

    case CD_ROM_DATA_FILES_MISSING:
        earlyShutdown(
            DATA_COMPGEN(0x0067f728, oldMainStartupError, "Startup error"),
            (*g_generalText)[GENERAL_TEXT_GAME_DATA_NOT_FOUND]);
        exit(0);
    }

    gbNoSound = oldNoSound;
}

VA(0x004ee1b0, 0xF6)
MAC_ADDRESS(0x10f960, 0x19c)
static void playFramedVideo(int videoId, const char* frameName)
{
    Bitmap16Bit* frame = ResourceManager::GetBitmap16(frameName);

    videoOpen(videoId, 80, 187, 0, 0, 0, false, true);
    frame->Draw(0, 0, frame->GetWidth(), frame->GetHeight(),
                gpWindowManager->m_screenBitmap, 0, 0, false);
    videoNextFrame();
    gpInputManager->flush();
    gpWindowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                  WINDOW_SCREEN_HEIGHT);

    while (1) {
        if (!videoPlaying())
            break;

        bool done = false;
        process1WindowsMessage();
        message msg = gpInputManager->getEvent();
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

        if (videoNeedsUpdate())
            videoDrawRects();
    }

    videoClose();
    frame->dispose();
}

VA(0x004ee2b0, 0x121)
DC_ADDRESS(0x0dffe4, 0x174)
MAC_ADDRESS(0x10fafc, 0x1a4)
void lostGame()
{
    unsigned char done = 0;
    videoOpen(34, 0, 0, 0, 0, 0, true, true);
    gpSoundManager->startMP3("UltimateLose", 1, 1);
    for (int i = 0; i < 3; i++) {
        Sleep(500);
        gpSoundManager->serviceSounds();
    }
    gpInputManager->flush();
    if (videoNeedsUpdate())
        videoDrawRects();
    while (1) {
        if (!videoPlaying())
            break;
        process1WindowsMessage();
        message msg = gpInputManager->getEvent();
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            if (msg.codeX == KEYCODE_F4)
                break;
            // fall through
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            if (!gbFirstTimeThrough) {
                done = 1;
                break;
            }
            break;
        }
        if (done)
            break;
        if (videoNeedsUpdate())
            videoDrawRects();
    }

    videoClose();
    gpWindowManager->fadeScreen(1, 4, 0);
    int status;
    do {
        gpSoundManager->serviceSounds();
        Sleep(100);
        // Complete calls the Miles stream-status import here (Mac calls
        // musicPlaying).
        status = AIL_stream_status(g_mp3Stream);
    } while (g_mp3Stream && !done && status == AIL_STREAM_PLAYING);
}

// Complete's front-end keeps these process globals beside the multiplayer
// setup state. Their declarations live with their owning/domain headers;
// gbDirectConnect and gbGameInitialized (in the explicit-zero tail above)
// are only referenced by oldmain in retail, but Dreamcast publishes both
// (`?gbDirectConnect@@3HA`, `?gbGameInitialized@@3HA`), as it does gcWinText
// and giSetupGameType.
// oldmain's own scenario-summary scratch: the only retail reference to
// this .bss cell is the sprintf that formats general text row 116 with
// the finished game's turn number. The extent is NOT proven - nothing
// else in the image touches the 0x12c bytes up to gpSoundManager's
// neighbour - so the declared width is a placeholder, not a claim.
// Original DC name: gcWinText; oldmain formats the completed game turn count.
DATA(0x00699294)
char gcWinText[300];

// Dreamcast CodeView marks these menu helpers source-static.  Complete's
// VC6 build expands DoNewGame and DoLoadGame into oldmain but retains the
// three modal leaf helpers below as real functions.  Keep the source
// boundaries and let /Ob2 make that per-caller decision.
// The two numeric domains oldmain's end-of-game arm screens on, named
// here rather than in a shared header because oldmain is their only
// reader. The value is giEndSequence (kb.obj's cell): remote.cpp writes 0
// and 1 for lost/won, and the campaign-map arm below writes 2 for "this
// campaign map was already scored". In the campaign arm, CAMPAIGN_GOOD3
// and CAMPAIGN_FINAL are the two campaigns whose completion runs the
// epilogue frame and the congratulations screen with no following page,
// and CAMPAIGN_CUSTOM offers no next campaign.
const int g_gameResultLocalPlayerLost = 0;
const int g_gameResultCampaignMapScored = 2;

// remote.cpp owns the body (0x51d900); declared here rather than in
// remote.h so oldmain's one call site adds no declarator to the header's
// include closure. advmgr.cpp owns SaveGame (E:\gamedcs\advmgr.cpp:9693)
// and ShowCongrats is defined further down this file; both are declared
// locally for the same reason.
void waitForReadyToPlayMsg();
bool saveGame(bool campaignWinMode);
static void showCongrats(int hsType);

static int doNewGame();
static unsigned char doCampaignWindow();
static int doCampaignWindow(bool newGame, int campaignSet);
static int doSinglePlayerWindow();
static int doMultiPlayerWindow();
static int doLoadGame();
static int pickLoadGame();

// The Mac campaign paths retain this no-argument helper at 0x10e810.
// Complete expands its fixed VideoOpen call at each source site.
MAC_ADDRESS(0x10e810, 0x40)
static void openCampaignVideo()
{
    videoOpen(33, 0, 0, 800, 600, 1, false, true);
}

// E:\gamedcs\kb.cpp:814. Dreamcast exposes this source boundary and its
// five statement rows; Complete expands it into oldmain's credits arm.  The
// first Draw lowers inline while the later identical Draw reaches the
// compiler-emitted forwarding wrapper, exactly the kind of site-specific
// /Ob2 decision that must remain expressed as one source-level operation.
DC_ADDRESS(0x0dff5c, 0x86)
MAC_ADDRESS(0x10f884, 0xdc)
void showCredits()
{
    videoDrawCurrentFrame();
    mainBack->Draw(0, 0, mainBack->GetWidth(), mainBack->GetHeight(),
                   gpWindowManager->m_screenBitmap, 460, 0, false);
    creditsWait();
    videoDrawCurrentFrame();
    mainBack->Draw(0, 0, mainBack->GetWidth(), mainBack->GetHeight(),
                   gpWindowManager->m_screenBitmap, 460, 0, false);
}

// E:\gamedcs\kb.cpp:962. Dreamcast proves the menu/helper boundaries,
// playerSave lifetime, and TTownType alignment[8]; retail fixes the Complete
// commands and 0x1c04 extent. Its command table at +0x1bc0 sends NEW_GAME
// to +0x834, LOAD_GAME to +0xb64, and RESTART to +0xddc. Successful new/load
// helpers skip restart setup: new goes directly to cleanup (+0x142b), load
// clears the launch latch at +0xdcd first. Only RESTART reconstructs player
// setup. The previous separate new/load/restart condition reset a newly
// created or loaded game a second time and also cleared the latch for
// unrelated commands. Restoring these paths is retained through the dip.

// DC1287/1297/1310 preserve the three lobby helper calls below. The former
// pasted new-game bodies incorrectly refreshed on CANCEL and read the
// maximum player count. Retail +0x679/+0x743 accepts only OK and reads the
// minimum count, exactly as canonical DoSinglePlayerWindow does.
// Remaining inline-boundary leads: DoNewGame's multiplayer helper,
// restart progress drawing and CampaignComplete. The explicit PickLoadGame
// return guards recover its campaign-arm boundary. Restoring the original
// parameterized campaign operation at DC1732/1744 raises this body to 81.1882%.
// A byte-formal trial reaches 83.3705% only with the briefing constructor's
// obsolete byte signature; restoring its proven bool,bool removes that gain.
// Earlier retry-loop alternatives did not resolve those expansions. All three
// inherited DoLoadGame inline-depth pins are now removable without byte changes.
// Their expansions still differ from retail; equal aggregate call counts
// do not establish matching boundaries. The original DC video-mode dialog,
// 8-bit startup graphics and fixed-array campaign setup are port differences:
// Complete's startup, 16-bit graphics and dynamic campaign header are proved
// by its retail calls, not substitutions to satisfy the DC helper audit.
// DC1462..1538 orders restart before high scores/credits. Moving those whole
// arms in Complete scores 75.4381% and retains the campaign/progress inline
// differences; retail's machine order supports the current arm order.
// DC1113/1557 retains ResourceManager::Dispose at the bitmap cleanup sites.
// Restoring that wrapper raises Windows oldmain from 88.0713% to 88.6306%.
// A signed CampaignComplete index, suggested by DC's older scalar bound,
// is byte-flat across all 64 header consumers and does not restore its
// missing retained body. Complete's vector-bound counter type stays unresolved.
// Moving the pure Complete query to an ordinary cpp definition restores its
// exact 67-byte retained body and four calls here (81.4021%). That diagnostic
// does not establish a source-location change from DC's substantive header
// implementation; keep its positive ownership until stronger evidence emerges.
// A condition-owned do/while retry makes DoCampaignWindow eligible and
// recovers the 0x5d18 frame, but duplicates dialog blocks absent from retail
// (81.1222%, or 80.6745% with a direct cancel return). Bool/byte formals
// converge in those models; neither control form resolves the remaining CFG.
// Separate nested multiplayer/single-player guards at DC1896/1898 and
// DC2110/2112 are byte-identical to the current short-circuit conditions,
// including all kb bodies and EH/relocation graphs. They do not repair the
// misplaced DoMultiPlayerWindow expansion in the new-game arm.
// Restart progress (2026-10-25 replay): retail calls drawProgressCount from
// four of the five incProgressBar expansions (the restart, campaign, plain
// and first final one). That needs 10..12 more depth-1 candidates after the
// runGame showProgressBar, or this caller at cb ~2400 (ours 2951). Mac's
// tail calls and DC 1583..1754 add no accessor or helper call there, and the
// fields read in that tail have no inline accessors; still unidentified.
// 2026-11-28 bounds: the first restart incProgressBar (trace site 102) sees
// budget 3444 with 24 root candidates left, a nested budget of 140 against
// drawProgressCount's cb 99. Retail refuses it, so it had either at least 35
// candidates left there or a budget below 2444 (1000 less: root cb 500
// lighter, or 1000 more charged by the eleven expansions before it).
// Braces do not supply that: Dreamcast records 186 scopes against this
// body's 184, the body has 50 braces in all, and a brace pair is two units.
// Mac's call list has no helper call this body pastes: its 0x111020 and
// 0x119808 after the eight playerData constructors are the vector members
// of the same expanded playerData assignment under another element type.
// 2026-11-28 bink ratio: retail computes the TotalDecompTime numerator
// before the TotalTime divisor (its temps are [ebp-0x10] then [ebp-0x14]);
// DC SH4 does the same (mul.l, float fr4, then float fr5 and fdiv fr5,fr4).
// VC6 loads TotalTime first for the bare spelling. A named numerator local
// reproduces the order and slots: oldmain 88.6000% -> 89.0500%. The local
// is a hypothesis (DC CodeView lists no such local; the name is ours).
// Failed or neutral probes: C-style casts, an implicit divisor conversion,
// `100 * TotalDecompTime`, and removing the if-block keep the divisor-first
// order; the same local for TotalBlitTime and TotalReadTime drops to
// 88.4000%; `false` for `0` in the gameSelectBack Draw is byte-flat;
// declaring unused at its first assignment, swapping the command/unused
// declarations, renaming or hoisting the restart loop counter keep unused
// at [ebp-0x14] and the loop counter at [ebp-0x10] (retail has them at
// -0x10/-0x14; dropping the loop moves unused to -0x10 but breaks the bink
// temps). Diagnostic `#pragma auto_inline(off)` before drawProgressCount
// reaches 92.5800% without the numerator local and 93.0900% with it (not
// committable): the restart incProgressBar expansions of drawProgressCount
// (trace sites 103, 117, 122, 127) are the budget loss, and the zero-register
// Draw pattern is independent of them. The solver's fits need root cb
// 2398..2447 (ours 2951) or eleven free candidate sites that no DC or Mac
// call evidence identifies.
VA(0x004ee3e0, 0x1C04)
DC_ADDRESS(0x0e0158, 0x11b4)
MAC_ADDRESS(0x10fd68, 0x12b8)
int oldmain()
{
    int command = -1;
    int unused;

    if (gpExec->initSystem())
        shutDown("Initialization failed!");

    kbChangeMenu(gDefaultMenu);

    g_systemPalette = ResourceManager::GetPalette("game.pal");
    g_playerPalette = ResourceManager::GetPalette("Players.pal");
    g_playerPalette24 = ResourceManager::GetPalette24("Players.pal");

    tinyFont = ResourceManager::GetFont("tiny.fnt");
    smallFont = ResourceManager::GetFont("smalfont.fnt");
    medFont = ResourceManager::GetFont("medfont.fnt");
    bigFont = ResourceManager::GetFont("bigfont.fnt");
    caligFont = ResourceManager::GetFont("Calli10R.fnt");

    gpMouseManager->setPointer(0, mouseManager::DEFAULT_SET);
    setupCDRom();

    if (gpSoundManager->open(-1))
        shutDown((*g_generalText)[GENERAL_TEXT_SOUND_INITIALIZATION_ERROR]);

    if (giDebugLevel < 9)
        checkMem();
    if (giDebugLevel > 0)
        GlobalTimer.enable();

    for (int i = 0; i < NUM_PLAYERS; ++i)
        gpGame->m_players[i].init();

    g_lobbyLaunched = testIfLobbyLaunched();
    if (g_lobbyLaunched) {
        g_logFile.log(DATA_COMPGEN(
            0x0067f738, oldMainLobbyLaunchLog,
            "We were launched by a DirectPlay lobby!!!"));
    } else {
        if (g_dPlay)
            delete g_dPlay;
        g_dPlay = NULL;
    }
    g_chatMan.init();

    if (gbFirstTimeThrough && !gbNoCDRom) {
        gConfig.m_binkVideo = 0;
        videoPlay(27, 0, 0, 800, 600);

        // Numerator first, as retail orders it; see the oldmain note.
        float decompTime = static_cast<float>(g_binkSummary.TotalDecompTime * 100);
        giTestDecomp = static_cast<int>(
            decompTime / static_cast<float>(g_binkSummary.TotalTime));
        giTestBlit = static_cast<int>(
            static_cast<float>(g_binkSummary.TotalBlitTime * 100)
            / static_cast<float>(g_binkSummary.TotalTime));
        giTestRead = static_cast<int>(
            static_cast<float>(g_binkSummary.TotalReadTime * 100)
            / static_cast<float>(g_binkSummary.TotalTime));

        if (static_cast<float>(g_binkSummary.TotalTime)
                <= static_cast<float>(
                    1000 * (g_binkSummary.TotalFrames / g_binkSummary.FrameRate)
                    + 500)
            && giTestDecomp < 40
            && giTestBlit < 25
            && giTestRead < 10)
            gConfig.m_binkVideo = 1;

        if (g_lobbyLaunched)
            writePrefs();
    }

    gpWindowManager->m_screenBitmap->FillRect(0, 0, 800, 600, 0);
    gpWindowManager->updateScreen(0, 0, 800, 600);

    if (!g_lobbyLaunched) {
        gpMouseManager->hidePointer();
        if (giShowIntro || gbFirstTimeThrough) {
            if (videoPlay(28, 0, 0, 800, 600)
                && videoPlay(29, 0, 0, 800, 600)) {
                playFramedVideo(
                    30,
                    DATA_COMPGEN(0x0067f718, oldMainIntroFrame,
                                 "introrim.pcx"));
            }
        }

        if (gbFirstTimeThrough) {
            gbFirstTimeThrough = 0;
            writePrefs();
        }
    }

    if (gpHighScoreManager->open(-1))
        shutDown("Initialization failed!");

    gpMouseManager->showPointer(false);

    unused = 0;
    while (!unused) {
        if (!mainBack) {
            mainBack = ResourceManager::GetBitmap16(
                DATA_COMPGEN(0x0067f708, oldMainMenuBackground,
                             "mainmenu.pcx"));
            g_gameSelectBack = ResourceManager::GetBitmap16(
                DATA_COMPGEN(0x0067f6f8, oldGameSelectBackground,
                             "GamSelBk.pcx"));
            openCampaignVideo();
        }
        videoNextFrame();
        videoDrawCurrentFrame();
        g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                             g_gameSelectBack->GetHeight(),
                             gpWindowManager->m_screenBitmap, 0, 0, false);
        gpMouseManager->setPointer(0, mouseManager::DEFAULT_SET);
        if (gGameCommand != TMainMenu::QUIT_ID)
            gpWindowManager->m_colorCyclingOn = 1;

        if (g_lobbyLaunched) {
            g_runStartEventsOnEntry = 1;
            gpWindowManager->updateScreen(0, 0, 800, 600);
            videoPause();
            if (!lobbyLaunchConnect()) {
                remoteCleanup();
                normalDialog((*g_generalText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                unused = 1;
            } else if (g_dPlay && g_dPlay->isHost()) {
                videoResume();
                {
                    TMainMenu mainMenu;
                    mainMenu.doModal();
                }
                videoPause();

                if (gpWindowManager->m_dialogReturn
                    == TMainMenu::LOAD_GAME_ID) {
                    gpWindowManager->m_dialogReturn = -1;
                    if (!pickLoadGame())
                        unused = 1;
                    else
                        videoResume();
                } else if (gpWindowManager->m_dialogReturn
                           == TMainMenu::NEW_GAME_ID) {
                    gpWindowManager->m_dialogReturn = -1;
                    if (!doSinglePlayerWindow())
                        unused = 1;
                    else
                        videoResume();
                } else {
                    unused = 1;
                }
            } else {
                if (!doSinglePlayerWindow())
                    unused = 1;
                else
                    videoResume();
            }
        } else if (gGameCommand != -1
                   && gGameCommand != TMainMenu::MAIN_MENU_ID) {
            command = gGameCommand;
            gGameCommand = -1;
        } else {
            gbInSetupDialog = 1;
            {
                TMainMenu mainMenu;
                mainMenu.doModal();
            }
            gbInSetupDialog = 0;
            command = gpWindowManager->m_dialogReturn;
        }

        switch (command) {
        case TMainMenu::NEW_GAME_ID: {
            if (!doNewGame())
                continue;
            break;
        }

        case TMainMenu::LOAD_GAME_ID: {
            if (!doLoadGame())
                continue;
            g_runStartEventsOnEntry = 0;
            break;
        }

        case TMainMenu::HIGH_SCORE_ID:
            videoPause();
            gpHighScoreManager->viewHiScore();
            videoResume();
            videoRestart();
            mainBack->Draw(0, 0, mainBack->GetWidth(), mainBack->GetHeight(),
                           gpWindowManager->m_screenBitmap, 0, 0, false);
            continue;

        case TMainMenu::CREDITS_ID:
            showCredits();
            continue;

        case TMainMenu::RESTART_ID: {
            gpMouseManager->setPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
            showProgressBar();
            incProgressBar(true);

            playerData playerSave[NUM_PLAYERS];
            for (int i = 0; i < NUM_PLAYERS; ++i)
                playerSave[i] = gpGame->m_players[i];

            TTownType alignment[8];
            memcpy(alignment, gpGame->m_setup.m_alignment, sizeof(alignment));

            if (gbInCampaign)
                gpGame->resetGame(gpGame->m_setup.m_difficulty,
                                  gpGame->m_campaign.m_currentMap,
                                  &gpGame->m_mapHeader);
            else
                gpGame->resetGame(gpGame->m_setup.m_difficulty, 0, NULL);

            if (gbInCampaign) {
                // Original lifetime defect: retail +0x10dd destroys the
                // returned string before +0x10e9 constructs the header.
                // VC6 normally shares the campaign member's COW buffer,
                // but frozen/saturated copies can leave this pointer dangling.
                // Preserve that source lifetime; the later scoring path
                // intentionally keeps its temporary through construction.
                const char* campaignFilename =
                    gpGame->m_campaign.getCampaignFileName().c_str();
                TCampaignBrief::CampaignHeaderStruct campaignBrief(
                    campaignFilename);
                int briefingChoice = gpGame->m_campaign.m_briefingChoice;
                int currentMap = gpGame->m_campaign.m_currentMap;
                campaignBrief.load();
                gpGame->m_campaign.applyBriefingChoice(briefingChoice);
                int playerPos =
                    campaignBrief.m_scenarios[currentMap]
                        ->getStartOptions()->getPlayer(briefingChoice);
                gpGame->m_players[playerPos].m_isHuman = 1;
                gpGame->m_players[playerPos].m_isLocal = 1;
                giThisGamePos = playerPos;
                incProgressBar(true);
                gpGame->setupFirstPlayer();
                campaignBrief.startScenario(currentMap, briefingChoice);
            } else {
                for (int j = 0; j < NUM_PLAYERS; ++j) {
                    if ((1 << alignment[j])
                        & gpGame->m_mapHeader.m_playerSlotAttributes[j]
                              .m_legalAlignments) {
                        gpGame->m_setup.m_alignment[j] = alignment[j];
                        g_startingHeroOverrides[j] =
                            THeroID(gpGame->m_setup.m_startingHero[j]);
                    }
                    strcpy(gpGame->m_players[j].m_name, playerSave[j].m_name);
                    gpGame->m_players[j].m_isLocal = playerSave[j].m_isLocal;
                    gpGame->m_players[j].m_isHuman = playerSave[j].m_isHuman;
                    g_newMapStartingBonus[j] = gpGame->m_setup.m_startingBonus[j];
                }

                incProgressBar(true);
                gpGame->setupFirstPlayer();
                gpGame->newMap(gpGame->m_setup.m_path, gpGame->m_setup.m_filename,
                               g_startingHeroOverrides, gpGame->m_gameVersion);
            }
            incProgressBar(true);
            incProgressBar(true);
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
        videoClose();

        bool campaignScored = false;
        if (!unused) {
        runGame:
            campaignScored = false;
            gpWindowManager->m_colorCyclingOn = 1;
            computeAdvNetControl();
            gbGameInitialized = 1;
            gpSoundManager->stopAllSamples(1);

            if (gbInCampaign
                && gpGame->m_campaign.m_mapScores[gpGame->m_campaign.m_currentMap]
                       .m_completed) {
                progressCount = 20;
                showProgressBar();
                giEndSequence = g_gameResultCampaignMapScored;
                unloadProgressBar();
                campaignScored = true;
            } else {

                if (gpExec->addManager(gpAdvManager, -1))
                    shutDown((*g_generalText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
                unloadProgressBar();

                if (gbRemoteOn) {
                    waitForReadyToPlayMsg();
                    gpGame->getLocalPlayer()->m_quickCombat = gConfig.m_quickCombat;
                    CCombatTypeMsg combatTypeMsg(gConfig.m_quickCombat);
                    transmitRemoteData(&combatTypeMsg, 0x7f, false, true);
                }

                if (command == TMainMenu::NEW_GAME_ID
                    || command == TMainMenu::RESTART_ID
                    || g_runStartEventsOnEntry) {
                    g_runStartEventsOnEntry = 0;
                    launchSample(
                        DATA_COMPGEN(0x00660c80, oldMainNewDaySample,
                                     "newday.wav"),
                        30000, 3);
                    gpGame->checkForTimeEvent();
                    gpGame->checkForTownEvent();
                }

                g_turnDuration.start();
                gpExec->mainLoop();
                gpSoundManager->m_playSounds = 1;
                g_goSolo = false;
                gpSoundManager->stopAllSamples(1);
                gpExec->removeManager(gpAdvManager);
                gpWindowManager->fadeScreen(1, 4, false);

                if (gGameCommand != TMainMenu::RESTART_ID)
                    remoteCleanup();
                if (g_lobbyLaunched)
                    unused = 1;
            }
        }

        if (campaignScored || gbGameOver) {
            remoteCleanup();
            bShowIt = 1;
            gpMouseManager->setPointer(0, mouseManager::DEFAULT_SET);
            sprintf(gcWinText, (*g_generalText)[GENERAL_TEXT_CAMPAIGN_COMPLETE_FORMAT],
                    gpGame->getCurrentTurn());

            if (!giEndSequence) {
                lostGame();
            } else if (gbInCampaign) {
                SCampaign& campaign = gpGame->m_campaign;

                if (giEndSequence != g_gameResultCampaignMapScored) {
                    TCampaignBrief::CampaignHeaderStruct campaignBrief(
                        campaign.getCampaignFileName().c_str());
                    campaignBrief.load();
                    // Complete reloads gpGame here (+0x1572), after the
                    // header load; the following epilogue keeps cached ESI.
                    gpGame->m_campaign.completeCurrentMap(&campaignBrief);
                    saveGame(true);
                    campaign.playScenarioEpilogue(&campaignBrief);
                    if ((campaign.m_currentCampaign == CAMPAIGN_GOOD3
                         && campaign.campaignComplete())
                        || (campaign.m_currentCampaign == CAMPAIGN_FINAL
                            && campaign.campaignComplete())) {
                        if (campaign.m_currentCampaign == CAMPAIGN_GOOD3)
                            playFramedVideo(
                                32,
                                DATA_COMPGEN(0x0067f6d8,
                                             oldMainCampaignIntroFrame,
                                             "IntroRim.pcx"));
                        showCongrats(0);
                        if (gbShowHighScore) {
                            gbShowHighScore = 0;
                            gpHighScoreManager->viewHiScore();
                        }
                        gbGameOver = 0;
                        gbInCampaign = false;
                        continue;
                    }
                }

                int nextCampaign;
                if (campaign.m_currentCampaign < 7)
                    nextCampaign = 0;
                else
                    nextCampaign = (campaign.m_currentCampaign >= 13) + 1;

                if (campaign.campaignComplete()
                    && giEndSequence
                           != g_gameResultCampaignMapScored) {
                    showCongrats(0);
                    if (gbShowHighScore) {
                        gbShowHighScore = 0;
                        gpHighScoreManager->viewHiScore();
                    }
                    if (campaign.m_currentCampaign != CAMPAIGN_CUSTOM) {
                        if (doCampaignWindow(false, nextCampaign)) {
                            gbGameOver = 0;
                            g_runStartEventsOnEntry = 1;
                            goto runGame;
                        }
                    }
                } else if (giEndSequence
                               == g_gameResultCampaignMapScored
                           && campaign.campaignComplete()) {
                    if (campaign.m_currentCampaign != CAMPAIGN_CUSTOM) {
                        doCampaignWindow(false, nextCampaign);
                    }
                } else {
                    TCampaignBrief campaignBriefWindow(false, false);
                    campaignBriefWindow.doModal();
                }

                if (gpWindowManager->m_dialogReturn != DIALOG_RETURN_CANCEL) {
                    gbGameOver = 0;
                    g_runStartEventsOnEntry = 1;
                    goto runGame;
                }
            } else {
                showCongrats(1);
                if (!gbShowHighScore)
                    gpWindowManager->m_colorCyclingOn = 1;
                else
                    gpSoundManager->startMP3(
                        DATA_COMPGEN(0x0066c29c, congratsMusicName,
                                     "Win Scenario"),
                        0, 1);
            }

            gbGameOver = 0;
            if (gbShowHighScore) {
                gbShowHighScore = 0;
                gpHighScoreManager->viewHiScore();
            }
        }

        if (gbRemoteOn)
            unused = 1;
    }

    shutDown(NULL);
    return 0;
}

// E:\gamedcs\kb.cpp:1841. Dreamcast proves the source-static helper,
// the one TGameTypeWindow lifetime, all five command arms, and the retry
// loop. Complete expands this body into oldmain at +0x834; retail adds the
// tutorial-player setup below and skips VideoPause before the campaign arm.
DC_ADDRESS(0x0e130c, 0x2a4)
MAC_ADDRESS(0x11128c, 0x490)
static int doNewGame()
{
    gbInSetupDialog = 1;
    gbInCampaign = false;
    iMPExtendedType = 10;
    iMPBaseType = 10;
    giNumHumanPlayers = 1;
    gbWaitForRemoteReceive = 0;
    gbDirectConnect = 0;
    gpGame->m_isTutorial = false;
    giSetupGameType = 0;

    g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                         g_gameSelectBack->GetHeight(),
                         gpWindowManager->m_screenBitmap, 0, 0, false);

    int exitNewGame = 0;
    while (!exitNewGame) {
        {
            TGameTypeWindow gameTypeWindow(false);
            gameTypeWindow.doModal();
        }

        if (gpWindowManager->m_dialogReturn != TGameTypeWindow::QUIT_ID
            && gpWindowManager->m_dialogReturn != TGameTypeWindow::CAMPAIGN_ID)
            videoPause();

        switch (static_cast<short>(gpWindowManager->m_dialogReturn)) {
        case TGameTypeWindow::SINGLE_ID:
            // DC kb.cpp:1875 and retail oldmain+0x940 retain this call.
            // The old inline pin is unnecessary after the menu/source fixes:
            // ordinary depth is byte-flat (2026-09-07); cb 157 exceeds the
            // measured budget 143. Keep the ordinary helper call.
            if (doSinglePlayerWindow())
                exitNewGame = 1;
            break;

        case TGameTypeWindow::CAMPAIGN_ID:
            if (doCampaignWindow())
                exitNewGame = 1;
            else
                gbInCampaign = false;
            break;

        case TGameTypeWindow::MULTIPLAYER_ID:
            // INLINE BOUNDARY: DoNewGame -> DoMultiPlayerWindow and
            // DoSinglePlayerWindow. Dreamcast kb.cpp:1896/1898 and retail
            // oldmain+0x933/+0x940 retain both calls. The pin that held this
            // is now a LOSS: removing it is oldmain 77.56300 -> 77.74638,
            // and with the CAMPAIGN_ID load pin out too the pair is 78.01930
            // (2026-09-06, polish lane 50, full 32-subset enumeration over
            // the five candidate pins in this body).
            if (doMultiPlayerWindow()
                && doSinglePlayerWindow())
                exitNewGame = 1;
            break;

        case TGameTypeWindow::TUTORIAL_ID: {
            gpGame->m_isTutorial = true;
            gpMouseManager->setPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
            showProgressBar();
            incProgressBar(true);

            strcpy(gpGame->m_setup.m_path,
                   DATA_COMPGEN(0x006772d0, oldMainMapsDir, "maps"));
            strcpy(gpGame->m_setup.m_filename,
                   DATA_COMPGEN(0x0067f6e8, oldMainTutorialMap,
                                "tutorial.tut"));
            gConfig.m_showCombatMouseHex = 1;
            gConfig.m_combatShadeLevel = 1;

            gpGame->resetGame(0, 0, NULL);
            incProgressBar(true);

            gpGame->m_players[0].m_isLocal = 1;
            gpGame->m_players[0].m_isHuman = 1;
            strcpy(gpGame->m_players[0].m_name, gConfig.m_networkDefaultName);

            for (int i = 0; i < NUM_PLAYERS; ++i) {
                g_newMapStartingBonus[i] = 3;
                gpGame->m_setup.m_startingBonus[i] = 3;
                gpGame->m_setup.m_startingHero[i] = -1;
            }
            gpGame->m_setup.m_turnDuration = 10;
            giThisGamePos = 0;
            gpGame->setupFirstPlayer();

            if (gpGame->newMap(gpGame->m_setup.m_path,
                               gpGame->m_setup.m_filename, NULL, -1)) {
                incProgressBar(true);
                incProgressBar(true);
                exitNewGame = 1;
            } else {
                gpMouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                normalDialog(g_generalText->GetText(GENERAL_TEXT_TUTORIAL_MAP_MISSING), 1, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            }
            break;
        }

        case TGameTypeWindow::QUIT_ID:
            videoRestart();
            exitNewGame = 1;
            break;
        }

        if (!exitNewGame) {
            videoResume();
            videoRestart();
            g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                                 g_gameSelectBack->GetHeight(),
                                 gpWindowManager->m_screenBitmap,
                                 0, 0, false);
        }
    }

    gbInSetupDialog = 0;
    return gpWindowManager->m_dialogReturn != TGameTypeWindow::QUIT_ID;
}

// Original DoCampaignWindow, DC kb.cpp:1962, dc 0xe15b0. DC proves the int
// return and records a lowered byte newGame; semantic bool here is inferred.
// Oldmain1732/1744 call this operation: the first tests its int result,
// the second discards it. Complete expands both calls and adds a campaign
// set to the window constructor; the overload's second parameter is inferred
// from those retail arguments. Keep the two modal-object lifetimes here.
// Mac 0x10fd08 returns zero on chooser cancellation; 0x10fd44 retries
// only a cancelled brief and otherwise returns one. These direct exits give
// the campaign-set front end below retail's 30 blocks and 44 calls; a common
// recomputed return adds two comparison blocks. An int/byte return is flat.
MAC_ADDRESS(0x10fca0, 0xc8)
static int doCampaignWindow(bool newGame, int campaignSet)
{
    gbInCampaign = true;
    while (1) {
        {
            TCampaignWindow campaignWindow(newGame, campaignSet);
            campaignWindow.doModal();
        }
        openCampaignVideo();
        videoPause();
        if (gpWindowManager->m_dialogReturn == DIALOG_RETURN_CANCEL)
            return 0;
        {
            TCampaignBrief campaignBrief(newGame, false);
            campaignBrief.doModal();
        }
        if (gpWindowManager->m_dialogReturn != DIALOG_RETURN_CANCEL)
            return 1;
    }
}

// Mac retains doCampaignWindow(true, set) in all three campaign-set arms
// (0x111108, 0x111130, 0x111158). Each cancellation reopens the campaign
// video after the helper returns; keep that caller operation separate.
// Retail's set-window object occupies 0x50 bytes: the modal object sits at
// [ebp-0x60], heroWindow's 0x4c bytes end at [ebp-0x15], and the four bytes
// above it ([ebp-0x14..-0x11]) are touched by no instruction. The class
// declares that trailing dword (include/campaign.h); int/bool exitCampaigns
// (99.77/99.89%) and a named switch selector are flat or lower.
VA(0x004f00a0, 0x3EE)
MAC_ADDRESS(0x111028, 0x264)
static unsigned char doCampaignWindow()
{
    unsigned char exitCampaigns = 0;

    g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                         g_gameSelectBack->GetHeight(),
                         gpWindowManager->m_screenBitmap, 0, 0, false);

    while (1) {
        {
            TCampaignSetWindow campaignSetWindow;
            campaignSetWindow.doModal();
        }

        switch (gpWindowManager->m_dialogReturn) {
        case TCampaignSetWindow::CAMPAIGN_SET_SOD_ID: {
            videoPause();
            if (doCampaignWindow(true, 2))
                return 1;
            openCampaignVideo();
            break;
        }

        case TCampaignSetWindow::CAMPAIGN_SET_AB_ID: {
            videoPause();
            if (doCampaignWindow(true, 1))
                return 1;
            openCampaignVideo();
            break;
        }

        case TCampaignSetWindow::CAMPAIGN_SET_ROE_ID: {
            videoPause();
            if (doCampaignWindow(true, 0))
                return 1;
            openCampaignVideo();
            break;
        }

        case TCampaignSetWindow::CUSTOM_CAMPAIGN_ID: {
            videoPause();
            TCustomCampaignWindow customCampaignWindow;
            customCampaignWindow.doModal(false);
            if (gpWindowManager->m_dialogReturn) {
                gbInCampaign = true;
                TCampaignBrief campaignBrief(true, false);
                campaignBrief.doModal();
                if (gpWindowManager->m_dialogReturn
                    != DIALOG_RETURN_CANCEL)
                    return 1;
                gbInCampaign = false;
            }
            break;
        }

        case DIALOG_RETURN_CANCEL:
            exitCampaigns = 1;
            break;
        }

        videoResume();
        videoRestart();
        g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                             g_gameSelectBack->GetHeight(),
                             gpWindowManager->m_screenBitmap, 0, 0, false);
        if (exitCampaigns)
            return 0;
    }
}

// E:\gamedcs\kb.cpp:1988. Complete retains this static helper out of line
// at 0x4f0490. Retail independently proves the modal object's 0x1970 size,
// the cancel/okay pair, the map-header refresh, and the final boolean.
// DC 2003 (CANCEL test, then OK test, shared return at 2032) and Mac's
// 0x7802 compare tree support a switch with an empty CANCEL arm. That switch
// scores 94.92%: VC6 drops the empty case and emits cmp, where retail keeps
// sub/je/dec/jne. Measured 2026-11-05: OK first, an explicit default, a
// switch local or braces are all 94.92%; switching on dialogReturn - CANCEL
// scores 98.58%, and if/else-if chains 98.30%. Only a goto from the CANCEL
// arm to a label after the switch keeps the case (100%); that is the form
// below.
VA(0x004f0490, 0xFB)
DC_ADDRESS(0x0e1630, 0x110)
MAC_ADDRESS(0x11171c, 0xec)
static int doSinglePlayerWindow()
{
    gpGame->m_isTutorial = false;
    {
        TSingleSelectionWindow singleSelectionWindow(0);
        singleSelectionWindow.doModal(false);
    }

    // The empty CANCEL arm is kept as a goto to the shared return (100%).
    // The former dead dialogResult subtraction/assignment pushed the front-end
    // size estimate past the 175 save gate, so oldmain's two lobby sites
    // could not expand this helper; the goto form stays under it (oldmain
    // 80.81% -> 88.67% CUR).
    switch (gpWindowManager->m_dialogReturn) {
    case DIALOG_RETURN_CANCEL:
        goto done;

    case DIALOG_RETURN_OK: {
        game* currentGame = gpGame;
        if (!currentGame->m_mapHeader.get(currentGame->m_setup.m_path,
                                        currentGame->m_setup.m_filename, 0)
            && gpGame->m_mapHeader.m_minNumHumanPlayers <= giNumHumanPlayers)
            strcpy(gMapName, gpGame->m_setup.m_filename);
        break;
    }
    }

done:
    return gpWindowManager->m_dialogReturn != DIALOG_RETURN_CANCEL;
}

VA(0x004f0590, 0x71)
DC_ADDRESS(0x0e1740, 0x36)
MAC_ADDRESS(0x111808, 0x58)
static int doMultiPlayerWindow()
{
    {
        TMultiPlayerWindow multiPlayerWindow;
        multiPlayerWindow.doModal(false);
    }
    return gpWindowManager->m_dialogReturn != DIALOG_RETURN_CANCEL;
}

// E:\gamedcs\kb.cpp:2059. Dreamcast proves the source-static helper, its
// one TGameTypeWindow lifetime, five command arms, retry loop, and final
// cancel/quit predicate. Complete expands it into oldmain at +0xb64; the
// x86 jump table independently fixes each command-to-arm mapping.
DC_ADDRESS(0x0e1778, 0x1d8)
MAC_ADDRESS(0x111860, 0x25c)
static int doLoadGame()
{
    gbInSetupDialog = 1;
    gbInCampaign = false;
    iMPExtendedType = 10;
    iMPBaseType = 10;
    giNumHumanPlayers = 1;
    gbWaitForRemoteReceive = 0;
    gbDirectConnect = 0;
    gpGame->m_isTutorial = false;
    giSetupGameType = 1;

    g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                         g_gameSelectBack->GetHeight(),
                         gpWindowManager->m_screenBitmap, 0, 0, false);

    int exitLoadGame = 0;
    while (!exitLoadGame) {
        {
            TGameTypeWindow gameTypeWindow(true);
            gameTypeWindow.doModal();
        }

        if (gpWindowManager->m_dialogReturn != TGameTypeWindow::QUIT_ID)
            videoPause();

        switch (static_cast<short>(gpWindowManager->m_dialogReturn)) {
        case TGameTypeWindow::SINGLE_ID:
            // DC2096 and retail oldmain+0xc68 retain PickLoadGame.
            // The recovered helper/control flow needs no compiler pin.
            if (pickLoadGame())
                exitLoadGame = 1;
            break;

        case TGameTypeWindow::CAMPAIGN_ID:
            // Same proven PickLoadGame boundary, retail oldmain+0xc54.
            if (pickLoadGame()) {
                gbInCampaign = true;
                exitLoadGame = 1;
            }
            break;

        case TGameTypeWindow::MULTIPLAYER_ID:
            // DC2110/2112 and retail oldmain+0xc5f/+0xc68 retain both calls.
            if (doMultiPlayerWindow() && pickLoadGame())
                exitLoadGame = 1;
            break;

        case TGameTypeWindow::TUTORIAL_ID:
            gpGame->m_isTutorial = true;
            // DC2122 and retail's tutorial-load arm retain PickLoadGame.
            if (pickLoadGame())
                exitLoadGame = 1;
            break;

        case TGameTypeWindow::QUIT_ID:
        case DIALOG_RETURN_CANCEL:
            videoRestart();
            exitLoadGame = 1;
            break;
        }

        if (!exitLoadGame) {
            videoResume();
            videoRestart();
            g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                                 g_gameSelectBack->GetHeight(),
                                 gpWindowManager->m_screenBitmap,
                                 0, 0, false);
        }
    }

    gbInSetupDialog = 0;
    return gpWindowManager->m_dialogReturn != DIALOG_RETURN_CANCEL
        && gpWindowManager->m_dialogReturn != TGameTypeWindow::QUIT_ID;
}

// DC2153/2159/2162 records the success guard and separate final return.
VA(0x004f0610, 0x77)
DC_ADDRESS(0x0e1950, 0x3e)
MAC_ADDRESS(0x111abc, 0x60)
static int pickLoadGame()
{
    {
        TSingleSelectionWindow singleSelectionWindow(1);
        singleSelectionWindow.doModal(false);
    }
    if (gpWindowManager->m_dialogReturn != DIALOG_RETURN_CANCEL)
        return 1;
    return 0;
}

// E:\gamedcs\kb.cpp:2174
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
VA(0x004f0690, 0x238)
DC_ADDRESS(0x0e1990, 0x1fe)
MAC_ADDRESS(0x111b1c, 0x84)  // anchor-caller (EarlySetup) + gcCommandLine walk
static int interpretCommandLine()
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
    strcpy(gMapName, (*g_generalText)[GENERAL_TEXT_DEFAULT_MAP_FILENAME]);
    length = strlen(g_commandLine);
    strupr(g_commandLine);
    for (i = 0; i < length; i++) {
        if (g_commandLine[i] == ' ' && i + 1 < length
            && (g_commandLine[i + 1] == '?' || g_commandLine[i + 1] == 'h'
                || g_commandLine[i + 1] == 'H'))
            showUsage = 1;
        if (g_commandLine[i] == '/' && i + 1 < length) {
            switch (toupper(g_commandLine[i + 1])) {
            case 'I':
                if (i + 2 < length)
                    giShowIntro = g_commandLine[i + 2] - '0';
                break;
            case 'N':
                if (i + 8 < length
                    && toupper(g_commandLine[i + 2]) == 'W'
                    && toupper(g_commandLine[i + 3]) == 'C'
                    && toupper(g_commandLine[i + 4]) == 'G'
                    && toupper(g_commandLine[i + 5]) == 'R'
                    && toupper(g_commandLine[i + 6]) == 'A'
                    && toupper(g_commandLine[i + 7]) == 'I'
                    && toupper(g_commandLine[i + 8]) == 'L')
                    gbCheatMenus = 1;
                break;
            case 'S':
                if (i + 2 < length)
                    gbNoSound = 1 - (g_commandLine[i + 2] - '0');
                break;
            }
        }
    }
    if (showUsage)
        shutDown(g_generalText->GetText(GENERAL_TEXT_COMMAND_LINE_HELP));
    return 1;
}

// The normal-dialog state is private to kb.obj. Dreamcast publishes the
// giNormalDialogMBType/giNormalDialogStart spellings; retail fixes their PC
// cells and independently proves the saved selection/window companions.
DATA(0x006993d4)
static int g_normalDialogSelection;

// Original: NullHandler; kb.cpp:2270
// The complete SH4 body returns one. No distinct retail address is claimed.
DC_ADDRESS(0x0e1b90, 0x4)
int nullHandler(message& msg)
{
    return 1;
}

// E:\gamedcs\kb.cpp:2332
// The dialog's forced answer: the default button for the message-box
// type (a coin toss between the two choices of the choose dialogs), then
// standard OK-widget message. Inlined into both of the handler's exits. DC
// records message& and a zero-remainder first arm at kb.cpp:2345/2346.
DC_ADDRESS(0x0e1bf8, 0xd4)
MAC_ADDRESS(0x111c64, 0xd4)
int exitNormalDialog(message& msg)
{
    switch (giNormalDialogMBType) {
    case NORMAL_DIALOG_DEFAULT:
    case NORMAL_DIALOG_ORDINAL_5:
        gpWindowManager->m_dialogReturn = DIALOG_RETURN_OK;
        break;
    case NORMAL_DIALOG_YESNO:
        gpWindowManager->m_dialogReturn = DIALOG_RETURN_DECLINE;
        break;
    case NORMAL_DIALOG_CHOOSE:
    case NORMAL_DIALOG_CHOOSE_OPTIONAL:
        if (rand() % 2 == 0)
            gpWindowManager->m_dialogReturn = DIALOG_RETURN_CHOICE_1;
        else
            gpWindowManager->m_dialogReturn = DIALOG_RETURN_CHOICE_2;
        break;
    default:
        gpWindowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
        break;
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeY = widget::WIDGET_END_DIALOG;
    msg.codeX = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

VA(0x004f08d0, 0x20C)
DC_ADDRESS(0x0e1ccc, 0x118)
MAC_ADDRESS(0x111d38, 0x184)
int normalDialogHandler(message& msg)
{
    if (gpAdvManager && gpAdvManager->advWindow)
        gpAdvManager->advWindow->animateBottomView(1);
    if (!giDialogTimeout && g_turnDuration.isExpired()) {
        if (GameTime::elapsedSince(giNormalDialogStart) < 15000)
            giDialogTimeout = 15000 - GameTime::elapsedSince(giNormalDialogStart);
        else
            return exitNormalDialog(msg);
    }
    if (gbRemoteOn && !giDialogTimeout) {
        bool msgReceived = 0;
        if (g_dPlay) {
            CNetMsgHandler* handler = g_dPlay->getNetMsgHandler();
            if (handler) {
                handler->checkHandleNet(1, &msgReceived);
                if (msgReceived && handler->getAbortPopupMsg()) {
                    if (GameTime::elapsedSince(giNormalDialogStart) < 15000)
                        giDialogTimeout =
                            15000 - GameTime::elapsedSince(giNormalDialogStart);
                    else
                        return exitNormalDialog(msg);
                }
            }
        }
    }
    return eventWindowHandler(msg);
}

// E:\gamedcs\kb.cpp:2442
DC_ADDRESS(0x0e1de4, 0x74)
MAC_ADDRESS(0x111ebc, 0x6c)
type_normal_dialog_frame::type_normal_dialog_frame(
    long x, long y, long w, long h, long id,
    EGameResource newResource, long newQualifier)
    : coloredBorderFrame(x, y, w, h, id, g_systemPalette->Palette[45], 0x400)
{
    m_resource = newResource;
    m_qualifier = newQualifier;
}

VA_COMPGEN(0x004f0ae0, 0x21, SCALAR_DELETING_DTOR, type_normal_dialog_frame)

VA_COMPGEN(0x004f0b10, 0x5, IMPLICIT_DTOR, type_normal_dialog_frame)

// E:\gamedcs\kb.cpp:2452
// The dialog picture's click handler: `this` carries an EGameResource at
// +0x38 and a long qualifier at +0x3c, and the switch covers the whole
// EGameResource domain (WOOD=0 .. RES_SMALL_GOLD=0x24), arm for arm as in
// the Dreamcast statement map (kb.cpp:2452..2538).
// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x004f0b20, 0x491)
DC_ADDRESS(0x0e1e58, 0x214)
MAC_ADDRESS(0x111f28, 0x4dc)  // anchor-vtable + jump-table domain
bool type_normal_dialog_frame::handleClick(bool downClick,
                                                     bool rightClick)
{
    if (downClick && rightClick) {
        switch (m_resource) {
        case RES_GOOD_LUCK:
            normalDialog(g_luckInfo[0], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_NEUTRAL_LUCK:
            normalDialog(g_luckInfo[1], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_BAD_LUCK:
            normalDialog(g_luckInfo[2], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_GOOD_MORALE:
            normalDialog(g_moraleInfo[0], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_NEUTRAL_MORALE:
            normalDialog(g_moraleInfo[1], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_BAD_MORALE:
            normalDialog(g_moraleInfo[2], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_EXPERIENCE:
            normalDialog((*g_generalText)[GENERAL_TEXT_EXPERIENCE_HELP], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_MANA:
            normalDialog((*g_generalText)[GENERAL_TEXT_SPELL_POINTS_HELP], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_ARTIFACT: {
            // The Complete resource message packs an artifact ordinal in its low word and scroll payload in its high word; the constructor keeps DC TArtifact.
            type_artifact artifact(static_cast<TArtifact>(LOWORD(m_qualifier)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
            artifact.m_extra = HIWORD(m_qualifier);

            if (artifact.m_artifactId == ARTIFACT_SPELL_SCROLL)
                normalDialog(artifact.getDescription().c_str(),
                             NORMAL_DIALOG_POPUP, -1, -1,
                             RES_SPELL, artifact.m_extra, -1, 0, -1, 0, -1, 0);
            else
                normalDialog(artifact.getDescription().c_str(),
                             NORMAL_DIALOG_POPUP, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        }
        case RES_SPELL:
            normalDialog(akSpellTraits[m_qualifier].m_description[0],
                         NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case RES_SECONDARY_SKILL: {
            int skill = m_qualifier / 3;
            int mastery = m_qualifier % 3;

            normalDialog(akSSkillTraits[skill - 1].m_levelNames[mastery],
                         NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        }
        case RES_PRIMARY_SKILL_ATTACK:
        case RES_PRIMARY_SKILL_DEFENSE:
        case RES_PRIMARY_SKILL_POWER:
        case RES_PRIMARY_SKILL_KNOWLEDGE:
            normalDialog(g_statDesc[m_resource - RES_PRIMARY_SKILL_ATTACK],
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
            normalDialog((*g_generalText)[GENERAL_TEXT_RESOURCES_HELP], NORMAL_DIALOG_POPUP, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        }
        return true;
    }
    return false;
}

VA(0x004f0fc0, 0x1C3)
DC_ADDRESS(0x0e206c, 0x1ee)
MAC_ADDRESS(0x112404, 0x25c)
int eventWindowHandler(message& msg)
{
    if (giDialogTimeout && GameTime::isPast(giDialogTimeout)) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->m_dialogReturn = DIALOG_RETURN_TIMEOUT;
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
                    getCurrentNormalDialog()->getWidget(DIALOG_RETURN_CHOICE_1);
                first->setVisible(true);
                widget* second =
                    getCurrentNormalDialog()->getWidget(DIALOG_RETURN_CHOICE_2);
                second->setVisible(false);
                getCurrentNormalDialog()->getWidget(DIALOG_RETURN_OK)->enable(1);
                g_normalDialogSelection = DIALOG_RETURN_CHOICE_1;
                getCurrentNormalDialog()->drawWindow(
                    true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
            }
            break;

        case DIALOG_RETURN_CHOICE_2:
            if (giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL
                || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE) {
                widget* first =
                    getCurrentNormalDialog()->getWidget(DIALOG_RETURN_CHOICE_1);
                first->setVisible(false);
                widget* second =
                    getCurrentNormalDialog()->getWidget(DIALOG_RETURN_CHOICE_2);
                second->setVisible(true);
                getCurrentNormalDialog()->getWidget(DIALOG_RETURN_OK)->enable(1);
                g_normalDialogSelection = DIALOG_RETURN_CHOICE_2;
                getCurrentNormalDialog()->drawWindow(
                    true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
            }
            break;

        case DIALOG_RETURN_OK: {
            if (giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL
                || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE) {
                gpWindowManager->m_dialogReturn = g_normalDialogSelection;
            } else {
                gpWindowManager->m_dialogReturn = msg.codeY;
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
            gpWindowManager->m_dialogReturn = msg.codeY;
            msg.codeY = widget::WIDGET_END_DIALOG;
            msg.codeX = widget::WIDGET_END_DIALOG;
            giDialogTimeout = 0;
            return MESSAGE_DISPATCH_FORWARD;
        }
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x004f1190, 0x5)
DC_ADDRESS(0x0e225c, 0x10)
MAC_ADDRESS(0x112660, 0x20)
int trueFalseDialogHandler(message* msg)
{
    return eventWindowHandler(*msg);
}

VA(0x004f11a0, 0x2bc)
DC_ADDRESS(0x0e226c, 0x234)
MAC_ADDRESS(0x112680, 0x36c)
void playerDead(int whichPlayer)
{
    int level;
    int y;
    int x;
    int i;

    gbRetreatWin = 0;
    gbSurrenderWin = 0;

    playerData* player = &gpGame->m_players[whichPlayer];
    gpGame->m_playerDisabled[whichPlayer] = 1;

    for (level = 0; level < gpGame->getNumMapLevels(); level++) {
        for (y = 0; y < MAP_HEIGHT; y++) {
            for (x = 0; x < MAP_WIDTH; x++) {
                NewmapCell* cell = gpGame->m_worldMap.cell(x, y, level);

                if (cell->m_isTrigger && cell->m_typeValue == SHIPYARD &&
                    cell->m_shipyardInfo.owner == whichPlayer) {
                    gpGame->claimShipyard(
                        type_point(static_cast<short>(x),
                                   static_cast<short>(y),
                                   static_cast<short>(level)), -1);
                }
            }
        }
    }

    for (i = 0; i < gpGame->m_mines.size(); i++) {
        if (gpGame->m_mines[i].m_playerOwner == whichPlayer)
            gpGame->claimMine(i, -1, const_normal_action);
    }

    for (i = 0; i < gpGame->m_generators.size(); i++) {
        if (gpGame->m_generators[i].getOwner() == whichPlayer)
            gpGame->claimGenerator(i, -1);
    }

    for (i = 0; i < gpGame->m_garrisons.size(); i++) {
        if (gpGame->m_garrisons[i].m_playerOwner == whichPlayer)
            gpGame->claimGarrison(i, -1);
    }

    for (i = player->m_numHeroes - 1; i >= 0; i--)
        gpGame->getHero(player->m_heroes[i])->deallocate(true, false);

    for (i = 0; i < 2; i++) {
        int recruitId = player->m_recruits[i];
        if (recruitId != -1 && gpGame->m_heroAvailability[recruitId] ==
                hero::HERO_AVAILABILITY_TAVERN_POOL)
            gpGame->m_heroAvailability[recruitId] = -1;
    }

    if (gbRemoteOn) {
        if (gpGame->isHuman(whichPlayer)) {
            handleRemoteDeadPlayerExit(whichPlayer, 0);
        } else {
            CMCDeadPlayer deadMsg(whichPlayer);
            sendMapChange(&deadMsg);
        }
    }
}

// DC kb.cpp:2720..2808 names this source-static helper, its three entry
// guards, temporary local control and seat/countdown walk; inlined inside
// checkEndGame. DC 2750 computes the player-record address before the 2752
// joined heroes/towns predicate and keeps that record through the 2776
// countdown store.
DC_ADDRESS(0x0e24a0, 0x366)
MAC_ADDRESS(0x1129ec, 0x3e8)
static void checkPlayerLoss()
{
    if (!gbThisNetGotAdventureControl)
        return;
    if (gbInNewGameSetup)
        return;
    if (gbGameOver)
        return;
    unsigned char tookLocalControl;
    tookLocalControl = 0;
    if (g_goSolo && g_netLocalGamePos == g_soloPos
        && !gpGame->m_players[g_soloPos].m_isLocal) {
        gpGame->m_players[g_soloPos].m_isHuman = 1;
        tookLocalControl = 1;
        gpGame->m_players[g_soloPos].m_isLocal = 1;
    }

    for (int i = 0; i < NUM_PLAYERS; i++) {
        if (gpGame->m_playerDisabled[i])
            continue;
        playerData& player = gpGame->m_players[i];
        if (player.m_numHeroes == 0
            && player.m_numTowns == 0) {
            playerDead(i);
            if (i == gpGame->getLocalPlayerGamePos()) {
                g_goSolo = false;
                normalDialog((*g_generalText)[GENERAL_TEXT_LOCAL_PLAYER_DEFEATED], NORMAL_DIALOG_DEFAULT,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                const char* deadFormat = (*g_generalText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT];
                sprintf(gText, deadFormat, gpGame->getPlayerName(i));
                normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_COLOR, i, -1, -1, -1, 5000, -1, 0);
            }
        } else if (player.m_numTowns == 0) {
            if (player.m_deathCountDown == -1) {
                if (gpGame->isLocalHuman(i) && i == g_netLocalGamePos) {
                    const char* warnFormat = (*g_generalText)[GENERAL_TEXT_PLAYER_LAST_TOWN_WARNING_FORMAT];
                    sprintf(gText, warnFormat, gpGame->getPlayerName(i));
                    normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                                 RES_COLOR, i, -1, 0, -1, 0, -1, 0);
                }
                player.m_deathCountDown = 7;
            } else if (player.m_deathCountDown == 0) {
                playerDead(i);
                if (gpGame->isLocalHuman(i) && i == g_netLocalGamePos) {
                    const char* localFormat = (*g_generalText)[GENERAL_TEXT_PLAYER_BANISHED_FORMAT];
                    sprintf(gText, localFormat, gpGame->getPlayerName(i));
                    g_goSolo = false;
                } else {
                    const char* otherFormat = (*g_generalText)[GENERAL_TEXT_PLAYER_BANISHED_THIRD_PERSON_FORMAT];
                    sprintf(gText, otherFormat, gpGame->getPlayerName(i));
                }
                normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_COLOR, i, -1, 0, -1, 0, -1, 0);
            }
        } else {
            player.m_deathCountDown = -1;
        }
    }

    if (g_goSolo && g_netLocalGamePos == g_soloPos
        && tookLocalControl) {
        gpGame->m_players[g_soloPos].m_isHuman = 0;
        gpGame->m_players[g_soloPos].m_isLocal = 0;
    }
}

VA(0x004f1460, 0x172)
DC_ADDRESS(0x0e2808, 0x128)
MAC_ADDRESS(0x112dd4, 0x294)
unsigned char getTeamNames(int player, char* names)
{
    unsigned short teamMask = gpGame->getTeamMask(player);
    int numPlayers = 0;
    int i;

    for (i = 0; i < NUM_PLAYERS; ++i) {
        if ((teamMask & (1 << i)) && !gpGame->m_playerDisabled[i])
            ++numPlayers;
    }

    if (numPlayers == 1) {
        strcpy(names, gpGame->getPlayerName(player));
        return 0;
    }

    names[0] = 0;
    int numPlayersAdded = 0;
    for (i = 0; i < NUM_PLAYERS; ++i) {
        if ((teamMask & (1 << i)) && !gpGame->m_playerDisabled[i]) {
            strcat(names, gpGame->getPlayerName(i));
            ++numPlayersAdded;
            if (numPlayersAdded < numPlayers) {
                if (numPlayers == TEAM_NAMES_PAIR) {
                    strcat(names,
                           DATA_COMPGEN(0x0067f794, twoNameSeparator,
                                        " & "));
                } else if (numPlayersAdded
                           < numPlayers - TEAM_NAMES_PAIR) {
                    strcat(names, ", ");
                } else {
                    strcat(names,
                           DATA_COMPGEN(0x0067f78c, finalNameSeparator,
                                        ", & "));
                }
            }
        }
    }
    return 1;
}

// E:\gamedcs\kb.cpp:2867. Dreamcast preserves this source helper and its
// two calls. Complete expands it at every DisplayVCWinLoss site, including
// the nested CPlayerWonMsg constructor. Mac retains the call, matching the
// ordinary sendPlayerLost helper immediately below.
DC_ADDRESS(0x0e2930, 0x3a)
MAC_ADDRESS(0x113068, 0xc4)
void sendPlayerWon()
{
    if (gbRemoteOn) {
        CPlayerWonMsg msg(
            gpGame->m_mapHeader.m_victoryCondition.m_playerWinner,
            gpGame->m_mapHeader.m_victoryCondition);
        transmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        gbGameOver = 1;
    }
}

// E:\gamedcs\kb.cpp:2878, SendPlayerWon's twin. Dreamcast emits one retained
// global body, Mac calls that body at all three loss arms, and VC6 auto-inlines
// the ordinary visible definition at each arm. The record it builds -
// RS_PLAYER_LOST, 0x3c bytes,
// the losing seat at +0x14 and the map's own loss condition assigned over a
// default-constructed member at +0x18 - is what proves CPlayerLostMsg's
// layout and its constructor's statement order.
DC_ADDRESS(0x0e296c, 0x3a)
MAC_ADDRESS(0x11312c, 0xdc)
void sendPlayerLost()
{
    if (gbRemoteOn) {
        CPlayerLostMsg msg(gpGame->m_mapHeader.m_lossCondition.m_playerLoser,
                           gpGame->m_mapHeader.m_lossCondition);
        transmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        gbGameOver = 1;
    }
}

// E:\gamedcs\kb.cpp:2888. The DC line program supplies the reference ABI,
// 256-byte sNames local, switch/source order, helper boundaries and all ten
// RoE-era message families. Retail corroborates those facts and adds the two
// Complete-only victory kinds plus three campaign-specific artifact texts.
// The Complete campaign artifact cases each write their own string,
// followed by the ordinary victory announcement/dialog tail (no labels).
// DC supplies the base
// artifact/ordinary-victory scopes and common tail; PC retail adds the
// 714/764/738 campaign texts. The closing empty default (100%) is what
// lets VC6 keep the shared TransmitRemoteData/NormalDialog tail in the
// artifact arm, as retail does; without it every identical tail jumps into
// the flag-mines arm's copy. The out-of-range dispatch reaches
// the switch exit on DC and Mac either way. The NONE case stays first and
// explicit: moving it last, or dropping it with no default, is byte-flat.
// A campaign text ID selector, or a text pointer plus an explicit found
// flag, is lower. Do not test the text pointer itself as a
// success flag: that would change behavior if a text lookup returns null.
// An explicit first-campaign send/dialog followed by switch break adds a
// second CNetMsg construction (59 versus 57 calls).
// DC retains a text lookup in the older victory arms. Keep Complete's getText
// helper; this spelling is Windows byte-flat here.
// DC 3165/3167 separately admits a won defeat-hero condition and its team;
// keep those nested predicates as in the loss display (byte-flat).
VA(0x004f15e0, 0x1348)
DC_ADDRESS(0x0e29a8, 0xb1a)
MAC_ADDRESS(0x113208, 0x154c)  // linkorder + anchor-string/callee
bool displayVCWinLoss(VictoryConditionStruct& victoryCondition,
                      int& gameWon, int& gameLost, bool remoteCheck)
{
    // A 512-byte Mac-only buffer matches the target frame size but changes
    // just one compared byte; Dreamcast records 256 and Windows uses 0x168.
    char names[256];

    switch (victoryCondition.m_type) {
    // Dreamcast dispatches type+1 over -1..10; Mac Complete uses -1..12.
    // The sentinel exits through the common switch tail on both targets.
    case VICTORY_CONDITION_NONE:
        break;
    case VICTORY_CONDITION_ARTIFACT:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            if (gbInCampaign
                && gpGame->m_campaign.m_currentCampaign == CAMPAIGN_AB
                && gpGame->m_campaign.m_currentMap == GAME_SCENARIO_1) {
                strcpy(gText, g_generalText->GetText(GENERAL_TEXT_ARMAGEDDONS_BLADE_COMPLETE));
            } else if (gbInCampaign
                && gpGame->m_campaign.m_currentCampaign == CAMPAIGN_FINAL
                && gpGame->m_campaign.m_currentMap == GAME_SCENARIO_8) {
                strcpy(gText, g_generalText->GetText(GENERAL_TEXT_ANGELIC_ALLIANCE_RECOVERED));
            } else if (gbInCampaign
                && gpGame->m_campaign.m_currentCampaign == CAMPAIGN_FINAL
                && gpGame->m_campaign.m_currentMap == GAME_SCENARIO_9) {
                strcpy(gText, g_generalText->GetText(GENERAL_TEXT_ANGELIC_ALLIANCE_COMPONENTS_RECOVERED));
            } else {
                if (gameWon) {
                    if (remoteCheck) {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ALLIED_ARTIFACT_VICTORY_FORMAT),
                                gpGame->getPlayerName(
                                    victoryCondition.m_playerWinner),
                                akArtifactTraits[
                                    victoryCondition.m_artifactNum].m_name);
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_ARTIFACT_VICTORY_FORMAT),
                                akArtifactTraits[
                                    victoryCondition.m_artifactNum].m_name);
                    }
                } else {
                    if (remoteCheck) {
                        if (getTeamNames(victoryCondition.m_playerWinner,
                                         names)) {
                            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_TEAM_ARTIFACT_VICTORY_FORMAT), names,
                                    akArtifactTraits[
                                        victoryCondition.m_artifactNum].m_name);
                        } else {
                            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_PLAYER_ARTIFACT_VICTORY_FORMAT), names,
                                    akArtifactTraits[
                                        victoryCondition.m_artifactNum].m_name);
                        }
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_ARTIFACT_VICTORY_FORMAT),
                                akArtifactTraits[
                                    victoryCondition.m_artifactNum].m_name);
                    }
                }
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);

        }
        break;

    case VICTORY_CONDITION_TOTAL_CREATURES:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            if (gameWon) {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_CREATURE_COUNT_VICTORY_FORMAT),
                        victoryCondition.m_numCreatures,
                        getArmyName(victoryCondition.m_creatureType,
                                    victoryCondition.m_numCreatures));
            } else {
                if (remoteCheck) {
                    if (getTeamNames(victoryCondition.m_playerWinner,
                                     names)) {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_TEAM_CREATURE_COUNT_VICTORY_FORMAT), names,
                                victoryCondition.m_numCreatures,
                                getArmyName(victoryCondition.m_creatureType,
                                            victoryCondition.m_numCreatures));
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_PLAYER_CREATURE_COUNT_VICTORY_FORMAT), names,
                                victoryCondition.m_numCreatures,
                                getArmyName(victoryCondition.m_creatureType,
                                            victoryCondition.m_numCreatures));
                    }
                } else {
                    sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_CREATURE_COUNT_VICTORY_FORMAT),
                            victoryCondition.m_numCreatures,
                            getArmyName(victoryCondition.m_creatureType,
                                        victoryCondition.m_numCreatures));
                }
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_TOTAL_RESOURCES:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            if (gameWon) {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_RESOURCE_COUNT_VICTORY_FORMAT),
                        victoryCondition.m_resourceAmount,
                        g_resourceNames[victoryCondition.m_resourceType]);
            } else {
                if (remoteCheck) {
                    if (getTeamNames(victoryCondition.m_playerWinner,
                                     names)) {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_TEAM_RESOURCE_COUNT_VICTORY_FORMAT), names,
                                victoryCondition.m_resourceAmount,
                                g_resourceNames[
                                    victoryCondition.m_resourceType]);
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_PLAYER_RESOURCE_COUNT_VICTORY_FORMAT), names,
                                victoryCondition.m_resourceAmount,
                                g_resourceNames[
                                    victoryCondition.m_resourceType]);
                    }
                } else {
                    sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_RESOURCE_COUNT_VICTORY_FORMAT),
                            victoryCondition.m_resourceAmount,
                            g_resourceNames[victoryCondition.m_resourceType]);
                }
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_UPGRADE_TOWN:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            if (gameWon) {
                if (remoteCheck) {
                    sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ALLIED_UPGRADE_TOWN_VICTORY_FORMAT),
                            gpGame->getPlayerName(
                                victoryCondition.m_playerWinner));
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_UPGRADE_TOWN_VICTORY));
                }
            } else {
                if (remoteCheck) {
                    if (getTeamNames(victoryCondition.m_playerWinner,
                                     names)) {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_TEAM_UPGRADE_TOWN_VICTORY_FORMAT), names);
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_PLAYER_UPGRADE_TOWN_VICTORY_FORMAT), names);
                    }
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_UPGRADE_TOWN_VICTORY));
                }
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_BUILD_GRAIL:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            if (gameWon) {
                if (remoteCheck) {
                    sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ALLIED_BUILD_GRAIL_VICTORY_FORMAT),
                            gpGame->getPlayerName(
                                victoryCondition.m_playerWinner));
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_BUILD_GRAIL_VICTORY));
                }
            } else {
                if (remoteCheck) {
                    if (getTeamNames(victoryCondition.m_playerWinner,
                                     names)) {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_TEAM_BUILD_GRAIL_VICTORY_FORMAT), names);
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_PLAYER_BUILD_GRAIL_VICTORY_FORMAT), names);
                    }
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_BUILD_GRAIL_VICTORY));
                }
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_DEFEAT_HERO:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_DEFEAT_HERO_VICTORY_FORMAT),
                        gpGame->getHero(victoryCondition.m_heroId)->name);
                if (!remoteCheck)
                    sendPlayerWon();
                normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            }
        }
        break;

    case VICTORY_CONDITION_CAPTURE_TOWN:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            town* thisTown = gpGame->getTown(gpGame->getTownId(
                victoryCondition.m_townX, victoryCondition.m_townY,
                victoryCondition.m_townZ));
            if (gameWon) {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_CAPTURE_TOWN_VICTORY_FORMAT),
                        thisTown->m_name.c_str());
            } else {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_CAPTURE_TOWN_VICTORY_FORMAT),
                        thisTown->m_name.c_str());
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_DEFEAT_MONSTER:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            if (gameWon) {
                if (remoteCheck) {
                    sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ALLIED_KILL_MONSTER_VICTORY_FORMAT),
                            gpGame->getPlayerName(
                                victoryCondition.m_playerWinner));
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_KILL_MONSTER_VICTORY));
                }
            } else {
                if (remoteCheck) {
                    if (getTeamNames(victoryCondition.m_playerWinner,
                                     names)) {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_TEAM_KILL_MONSTER_VICTORY_FORMAT), names);
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_PLAYER_KILL_MONSTER_VICTORY_FORMAT), names);
                    }
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_KILL_MONSTER_VICTORY));
                }
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_DEFEAT_ALL_MONSTERS:
        if (victoryCondition.m_gameWon) {
            gameWon = 1;
            normalDialog(
                DATA_COMPGEN(
                    0x0067f7b8, allMonstersDefeatedText,
                    "You have defeated all of the monsters plaguing this land!"),
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_SURVIVE_TIME:
        if (victoryCondition.m_gameWon) {
            gameWon = 1;
            normalDialog(
                DATA_COMPGEN(0x0067f798, survivedVictoryText,
                             "You have managed to survive!"),
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_FLAG_ALL_GENERATORS:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            if (gameWon) {
                strcpy(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_FLAG_DWELLINGS_VICTORY));
            } else {
                if (remoteCheck) {
                    if (getTeamNames(victoryCondition.m_playerWinner,
                                     names)) {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_TEAM_FLAG_DWELLINGS_VICTORY_FORMAT), names);
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_PLAYER_FLAG_DWELLINGS_VICTORY_FORMAT), names);
                    }
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_FLAG_DWELLINGS_VICTORY));
                }
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_FLAG_ALL_MINES:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            if (gameWon) {
                strcpy(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_FLAG_MINES_VICTORY));
            } else {
                if (remoteCheck) {
                    if (getTeamNames(victoryCondition.m_playerWinner,
                                     names)) {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_TEAM_FLAG_MINES_VICTORY_FORMAT), names);
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_PLAYER_FLAG_MINES_VICTORY_FORMAT), names);
                    }
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_FLAG_MINES_VICTORY));
                }
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case VICTORY_CONDITION_TRANSPORT_ARTIFACT:
        if (victoryCondition.m_gameWon) {
            if (gpGame->onSameTeam(gpGame->getLocalPlayerGamePos(),
                                   victoryCondition.m_playerWinner)) {
                gameWon = 1;
            } else {
                gameLost = 1;
            }

            if (gameWon) {
                if (remoteCheck) {
                    sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ALLIED_TRANSPORT_ARTIFACT_VICTORY_FORMAT),
                            gpGame->getPlayerName(
                                victoryCondition.m_playerWinner));
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_LOCAL_TRANSPORT_ARTIFACT_VICTORY));
                }
            } else {
                if (remoteCheck) {
                    if (getTeamNames(victoryCondition.m_playerWinner,
                                     names)) {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_TEAM_TRANSPORT_ARTIFACT_VICTORY_FORMAT), names);
                    } else {
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_REMOTE_PLAYER_TRANSPORT_ARTIFACT_VICTORY_FORMAT), names);
                    }
                } else {
                    strcpy(gText, g_generalText->GetText(GENERAL_TEXT_ENEMY_TRANSPORT_ARTIFACT_VICTORY));
                }
            }
            if (!remoteCheck)
                sendPlayerWon();
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;
    default:
        break;
    }

    if (gameWon || gameLost)
        return true;
    return false;
}

// DC kb.cpp:3419..3436 names this ordinary function and its nested
// GetLocalPlayerGamePos/GetTeamMask calls; inlined in checkEndGame.
// GetTeamMask's byte return is consumed as int.
DC_ADDRESS(0x0e34c4, 0x92)
MAC_ADDRESS(0x114754, 0x1d0)
int getEnemyCount()
{
    int enemyCount = 0;
    int teamMask = gpGame->getTeamMask(gpGame->getLocalPlayerGamePos());
    for (int i = 0; i < NUM_PLAYERS; ++i) {
        if (!gpGame->m_playerDisabled[i]) {
            int playerBit = 1 << i;
            if (!(teamMask & playerBit))
                ++enemyCount;
        }
    }
    return enemyCount;
}

// E:\gamedcs\kb.cpp:3440. Dreamcast proves the reference parameters,
// entry-time GetLocalPlayerGamePos (3442), separate town lookup (3460)
// before formatting (3461), and explicit return branch (3559/3560).
// Complete's three condition arms preserve the network helper boundaries
// and add their retail dialogs.

// The member is default-constructed before the subsequent assignment:
// CPlayerLostMsg's DC netmsg.h:519 calls both base/member ctors, then 520
// stores loser and 521 copies the condition.
// Original DC ?DisplayLCWinLoss@@YA_NAAULossConditionStruct@@AAH1_N@Z proves
// bool return and remoteCheck, while gameWon/gameLost remain int&. DC
// 3448/3452 and 3491/3493 record separate nested admission tests; both
// remote game-over arms are braced (DC 3467/3472, 3519/3524), and DC
// 3473..3486 and 3528..3538 each hold an empty braced else of the same-team
// test, where CodeView keeps the never-emitted local bShowedEndMessage (its
// stores and check emit nothing).
VA(0x004f2960, 0x37E)
DC_ADDRESS(0x0e3558, 0x228)
MAC_ADDRESS(0x114924, 0x3b8)  // decorated identity (kb.h) + anchor-caller (CheckEndGame)
bool displayLCWinLoss(LossConditionStruct& lossCondition,
                      int& gameWon, int& gameLost, bool remoteCheck)
{
    int localPos = gpGame->getLocalPlayerGamePos();
    unsigned char showedEndMessage = 0;

    switch (lossCondition.m_type) {
    case LOSS_CONDITION_LOSE_TOWN:
        if (lossCondition.m_gameLost) {
            if (gpGame->onSameTeam(localPos, lossCondition.m_playerLoser)) {
                gameLost = 1;
                town* lostTown = gpGame->getTown(
                    gpGame->getTownId(lossCondition.m_townX,
                                      lossCondition.m_townY,
                                      lossCondition.m_townZ));
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_LOSE_TOWN_DEFEAT_FORMAT), lostTown->m_name.c_str());
                if (remoteCheck) {
                    gbGameOver = 1;
                } else {
                    sendPlayerLost();
                }
                normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
                showedEndMessage = 1;
            } else {
                HOMM3_RELEASE_VERIFY(localPos != lossCondition.m_playerLoser);
            }
        }
        break;

    case LOSS_CONDITION_LOSE_HERO:
        if (lossCondition.m_gameLost) {
            if (gpGame->onSameTeam(localPos, lossCondition.m_playerLoser)) {
                gameLost = 1;
                if (localPos == lossCondition.m_playerLoser) {
                    sprintf(gText, g_generalText->GetText(GENERAL_TEXT_LOSE_HERO_DEFEAT_FORMAT),
                            gpGame->getHero(lossCondition.m_heroId)->name);
                } else {
                    char* loserName =
                        gpGame->getPlayerName(lossCondition.m_playerLoser);
                    if (loserName)
                        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_LOSS_HERO_DEFEATED_FORMAT), loserName,
                                gpGame->getHero(lossCondition.m_heroId)->name);
                }
                if (remoteCheck) {
                    gbGameOver = 1;
                } else {
                    sendPlayerLost();
                }
                normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
                showedEndMessage = 1;
            } else {
                HOMM3_RELEASE_VERIFY(localPos != lossCondition.m_playerLoser);
            }
        }
        break;

    case LOSS_CONDITION_TIME_LIMIT:
        if (lossCondition.m_gameLost) {
            if (remoteCheck)
                gbGameOver = 1;
            else
                sendPlayerLost();
            gameLost = 1;
            normalDialog(g_generalText->GetText(GENERAL_TEXT_TIME_LIMIT_DEFEAT), NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
            showedEndMessage = 1;
        }
        break;
    }

    if (gameWon || gameLost)
        return true;
    return false;
}

void playerDead(int gamePos);

VA(0x004f2ce0, 0x5BA)
DC_ADDRESS(0x0e3780, 0x282)
MAC_ADDRESS(0x114cdc, 0x380)
void checkEndGame(int forceWin)
{
    int gameWon;
    int gameLost;
    int liveOpponents;
    unsigned char tookLocalControl;
    int i;

    if (!gbThisNetGotAdventureControl)
        return;
    if (gbInNewGameSetup)
        return;
    if (gbGameOver)
        return;
    if (g_inCheckEndGame)
        return;
    g_inCheckEndGame = 1;
    bool conditionHandled = false;
    checkPlayerLoss();
    liveOpponents = getEnemyCount();

    tookLocalControl = 0;
    if (g_goSolo && g_netLocalGamePos == g_soloPos
        && !g_currentPlayer->m_isLocal) {
        g_currentPlayer->m_isLocal = 1;
        tookLocalControl = 1;
        g_currentPlayer->m_isHuman = 1;
    }

    gameWon = 0;
    gameLost = 0;
    int standardVictoryAllowed = 1;
    if (displayVCWinLoss(gpGame->m_mapHeader.m_victoryCondition, gameWon,
                         gameLost, false)) {
        conditionHandled = true;
    }
    if (!conditionHandled) {
        displayLCWinLoss(gpGame->m_mapHeader.m_lossCondition, gameWon,
                         gameLost, false);
    }
    if (gpGame->m_mapHeader.m_victoryCondition.m_type != VICTORY_CONDITION_NONE
        && !gpGame->m_mapHeader.m_victoryCondition.m_allowNormalVictory)
        standardVictoryAllowed = 0;
    if (gameLost) {
        gbGameOver = 1;
        giEndSequence = 0;
    }
    if (gameWon) {
        gbGameOver = 1;
        giEndSequence = 1;
    }
    if (standardVictoryAllowed && liveOpponents == 0) {
        bDefeatedAllPlayers = 1;
        gbGameOver = 1;
        gameWon = 1;
        giEndSequence = 1;
        if (gbRemoteOn) {
            CNormalWinMsg winMsg(gpGame->getLocalPlayerGamePos());
            transmitRemoteData(&winMsg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
        normalDialog(g_generalText->GetText(GENERAL_TEXT_TEAM_VICTORY), NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        for (i = 0; i < NUM_PLAYERS; i++)
            if (!gpGame->m_playerDisabled[i] && gpGame->isLocalHuman(i))
                break;
        if (i == NUM_PLAYERS) {
            gbGameOver = 1;
            giEndSequence = 0;
        }
    }

    if (forceWin == END_GAME_FORCE_VICTORY) {
        gameWon = 1;
        gbGameOver = 1;
        giEndSequence = 1;
    }
    if (forceWin == END_GAME_FORCE_DEFEAT) {
        gameLost = 1;
        gbGameOver = 1;
        giEndSequence = 0;
    }
    if (giEndSequence == 1 && gbGameOver) {
        gameWon = 1;
    }
    if (giEndSequence == 0 && gbGameOver) {
        gameLost = 1;
    }
    if (!gbGameOver) {
        if (g_goSolo && g_netLocalGamePos == g_soloPos
            && tookLocalControl) {
            g_currentPlayer->m_isLocal = 0;
            g_currentPlayer->m_isHuman = 0;
        }
    }
    g_inCheckEndGame = 0;
}

VA(0x004f32a0, 0x29c)
DC_ADDRESS(0x0e3a64, 0x11e)
MAC_ADDRESS(0x11513c, 0x1dc)
void game::showMoraleInfo(hero* thisHero, int mbType)
{
    int icon;
    int morale = thisHero->getMorale(NULL, false, true);
    std::string text;

    if (morale > 0) {
        text = formatString(g_moraleInfo[3], g_moraleInfo[0]);
        icon = RES_GOOD_MORALE;
    } else if (morale == 0) {
        text = formatString(g_moraleInfo[3], g_moraleInfo[1]);
        icon = RES_NEUTRAL_MORALE;
    } else {
        text = formatString(g_moraleInfo[3], g_moraleInfo[2]);
        icon = RES_BAD_MORALE;
    }

    std::string modifiers = thisHero->getMoraleDescription();
    if (modifiers.length() == 0)
        text += g_moraleInfo[23];
    else
        text += modifiers;

    normalDialog(text.c_str(), mbType, -1, 28, icon, 0,
                 -1, 0, -1, 0, -1, 0);
}

VA(0x004f3540, 0x14B)
DC_ADDRESS(0x0e3b84, 0x160)
MAC_ADDRESS(0x115318, 0x130)
void game::showLuckInfo(hero* thisHero, int mbType)
{
    int icon;
    int luck = thisHero->getLuck(NULL, false, true);

    if (luck > 0) {
        sprintf(gText, g_luckInfo[3], g_luckInfo[0]);
        icon = RES_GOOD_LUCK;
    } else if (luck == 0) {
        sprintf(gText, g_luckInfo[3], g_luckInfo[1]);
        icon = RES_NEUTRAL_LUCK;
    } else {
        sprintf(gText, g_luckInfo[3], g_luckInfo[2]);
        icon = RES_BAD_LUCK;
    }

    std::string modifiers = thisHero->getLuckDescription();
    if (modifiers.length() == 0)
        strcat(gText, g_luckInfo[18]);
    else
        strcat(gText, modifiers.c_str());

    normalDialog(gText, mbType, -1, 28, icon, 0,
                 -1, 0, -1, 0, -1, 0);
}

// E:\gamedcs\kb.cpp:3763. Source-static and single-call for the same reason
// LoadGameData is: retail expands the whole reset into EarlySetup's tail.
DC_ADDRESS(0x0e3a04, 0x60)
MAC_ADDRESS(0x11505c, 0xe0)
static void initVars()
{
    NULL_SAMPLE2.m_resSample = NULL;
    NULL_SAMPLE2.m_playSample = NULL;
    gGameCommand = -1;
    gPalette = NULL;
    gpGame->m_viewFrame = 0;
    strcpy(gpGame->m_setup.m_filename,
           DATA_COMPGEN(0x0067f5c8, defaultScenarioName, "test.h3m"));
    gpGame->m_setup.m_fileInitialized = 0;
    gbInNewGameSetup = 0;
    memset(glTimers, 0, sizeof(glTimers));
    if (gbCheatMenus) {
        gDefaultMenu = LoadMenu(g_instance, MAKEINTRESOURCE(0x6f));
        gCombatMenu = LoadMenu(g_instance, MAKEINTRESOURCE(0x71));
    } else {
        gDefaultMenu = LoadMenu(g_instance, MAKEINTRESOURCE(0x6e));
        gCombatMenu = LoadMenu(g_instance, MAKEINTRESOURCE(0x70));
    }
    // Mac retains this call inside initVars at 0x11511c.
    initializeCampaignMapTraitsTable();
}

VA(0x004f3690, 0x2A2)
DC_ADDRESS(0x0e3ce4, 0x116)
MAC_ADDRESS(0x115448, 0x1c4)
void shutDown(const char* inExitMessage)
{
    if (!bInShutDown) {
        bInShutDown = true;
        gbClosingApp = 1;
        g_shutDownDone = 1;
        gpSoundManager->close();

        if (inExitMessage) {
            if (gpWindowManager && gpWindowManager->m_screenBitmap)
                setFullScreenStatus(0);
            MessageBox(g_hwndApp, inExitMessage,
                       DATA_COMPGEN(0x0067f7f4, shutDownCaption,
                                    "Unexpected Program Termination"),
                       MB_ICONHAND);
        }

        aiShutDown();
        if (caligFont) {
            caligFont->dispose();
            caligFont = NULL;
        }
        if (bigFont) {
            bigFont->dispose();
            bigFont = NULL;
        }
        if (smallFont) {
            smallFont->dispose();
            smallFont = NULL;
        }
        if (g_playerPalette24) {
            delete g_playerPalette24;
            g_playerPalette24 = NULL;
        }
        remoteCleanup();
        gpExec->shutDownSystem();
        g_chatMan.shutDown();
        deleteAnimHeaders();
        deleteSoundHeaders();

        if (g_gameEvent) {
            CloseHandle(g_gameEvent);
            g_gameEvent = NULL;
        }
        if (mapExtra) {
            delete[] mapExtra;
            mapExtra = NULL;
        }
        deleteMainClasses();
        ResourceManager::Close();
        appExit();
        timeEndPeriod(1);
        bInShutDown = false;
        exit(0);
    }
}

// The two compiler-generated destructors DeleteMainClasses instantiates:
// retail retains kb.obj's copies immediately after ShutDown.
VA_COMPGEN(0x004f3940, 0xA9, IMPLICIT_DTOR, combatManager)

VA_COMPGEN(0x004f39f0, 0x6D, IMPLICIT_DTOR, advManager)

// E:\gamedcs\kb.cpp:4187; Complete's body is empty (see kb.h).
DC_ADDRESS(0x0e4530, 0x78)
MAC_ADDRESS(0x115f68, 0x4)
void earlyShutDownSystem()
{
}

// E:\gamedcs\kb.cpp:4214. Source-static and single-call: retail has no
// standalone body because /Ob2 expands the whole run into EarlySetup, where
// every `return 0` lands on the one ShutDown. The order is retail's; the
// four event/sign/tavern rows genuinely appear TWICE, once before the
// creature tables and once after.
DC_ADDRESS(0x0e45dc, 0x3d4)
MAC_ADDRESS(0x115f6c, 0x484)
static unsigned char loadGameData()
{
    if (!initializeGeneralText())
        return 0;
    if (!initializeCustomCampaignText())
        return 0;
    if (!initializeSeerHutText())
        return 0;
    if (!initializeMineEventText())
        return 0;
    if (!initializeAdventureEventText())
        return 0;
    if (!initializeArtifactEventText())
        return 0;
    if (!initializeRandomSignText())
        return 0;
    if (!initializeRandomTavernText())
        return 0;
    if (!initializeCampaignRegionNames())
        return 0;
    if (!initializeHighScoreDefaults())
        return 0;
    if (!initializeTerrainNames())
        return 0;
    if (!initializeAdvObjNames())
        return 0;
    if (!initializeResourceNames())
        return 0;
    if (!initializeMineNames())
        return 0;
    if (!initializePlayerColors())
        return 0;
    if (!initializePrimaryStatNames())
        return 0;
    if (!initializeSecondarySkillLevelNames())
        return 0;
    if (!initializeCreatureBankTraits())
        return 0;
    if (!initializeCreatureGeneratorNames())
        return 0;
    if (!initializeAdventureEventText())
        return 0;
    if (!initializeArtifactEventText())
        return 0;
    if (!initializeRandomSignText())
        return 0;
    if (!initializeRandomTavernText())
        return 0;
    if (!InitializeCreatureTypeTraitsTable())
        return 0;
    InitializeAdvObjectTypeTraitsTable();
    if (!InitializeArtifactTraitsTable())
        return 0;
    if (!InitializeSpellTraitsTable())
        return 0;
    if (!InitializeHeroTraitsTable())
        return 0;
    if (!InitializeHeroClassTraitsTable())
        return 0;
    if (!initializeBallisticsTable())
        return 0;
    if (!InitializeSSkillTraitsTable())
        return 0;
    if (!town::initializeBuildingCostsTables())
        return 0;
    if (!initializeVCDescriptions())
        return 0;
    if (!initializeLCDescriptions())
        return 0;
    if (!initializeTurnDurationText())
        return 0;
    if (!initializeExtraInfoText())
        return 0;
    if (!combatManager::loadWallTraitsTable())
        return 0;
    if (!initializeHelpText())
        return 0;
    if (!initializeCreatureAnimationTraitsTable())
        return 0;
    if (!initializeNeutralBuildingText())
        return 0;
    if (!initializeSpecialBuildingText())
        return 0;
    if (!initializeDwellingText())
        return 0;
    if (!initializeTownNameText())
        return 0;
    if (!initializeHeroSpecificAbilitiesTable())
        return 0;
    if (!initializeHeroBioText())
        return 0;
    if (!initializeCastleText())
        return 0;
    if (!initializeTavernText())
        return 0;
    if (!initializeHallText())
        return 0;
    if (!initializeTownText())
        return 0;
    if (!initializeOverviewText())
        return 0;
    if (!initializeHeroText())
        return 0;
    if (!initializeCampaignDialogText())
        return 0;
    if (!initializeCreditsText())
        return 0;
    if (!initializeTentColorText())
        return 0;
    if (!initializeWinSetupText())
        return 0;
    if (!initializeArrayText())
        return 0;
    return initializeCampaignMusicTable();
}

// E:\gamedcs\kb.cpp:4855. The helper is source-static and only oldmain calls
// it; retail therefore contains these two stores solely in the caller.
DC_ADDRESS(0x0e52a8, 0x10)
MAC_ADDRESS(0x116780, 0x20)
static int checkMem()
{
    giTotalHighMem = 16000;
    g_highMemBuffer = 8000;
    return 1;
}

#if 0  // @carcass

// E:\gamedcs\kb.cpp:3970 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:4102 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:4197
// Located as AppWndProc's WM_CLOSE gate (homm2 kbwin.cpp calls
// GameUnsaved there); 52 B on DC vs 53 here, directly before
// HandleAppSpecificMenuCommands (retail dropped the static
// LoadGameData between them).
// RETAIL_LOCATED(0x004f4310, 0x35)  // anchor-callee, dc 0xe45a8
int gameUnsaved()
{
    // @stub
}

// E:\gamedcs\kb.cpp:4214 - reconstructed above as the source-static
// retail expands into EarlySetup.

// E:\gamedcs\kb.cpp:4477
// Located by the call-graph lane: sole caller is AppCommand's default
// arm (retail 0x4f8060, homm2 lineage), size 0x7f2 vs DC Cb 0x79c.
// Promoted to the live retail claim below.
// Naming the current hero, army reference/pointer, or common game receiver
// in the army command does not recover retail's combined address calculation;
// six lifetime variants preserve the helpers but do not improve 99.3051%.
int handleAppSpecificMenuCommands(int idItem)
{
    // @stub
}

// E:\gamedcs\kb.cpp:4761
// Located as AppExit's tail callee (kbwin 0x4f7fa0 jmp target; homm2
// AppExit calls CleanUpWinGraphics then CleanUpMenus): SetMenu(hwndApp,
// 0) + DestroyMenu pair over dfltMenu/0x6989e8, zeroes activeMenu.
// RETAIL_LOCATED(0x004f4b50, 0x42)  // anchor-callee, dc 0xe514c
void cleanUpMenus()
{
    // @stub
}

// E:\gamedcs\kb.cpp:4806 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:4897
// Promoted to the live retail claim below.

// E:\gamedcs\kb.cpp:5206 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:5478 - canonical definition follows getQuickviewSize below.
// E:\gamedcs\kb.cpp:5488 - promoted to a live claim (see below).
// E:\gamedcs\kb.cpp:5909
// RETAIL_LOCATED(0x004f7690, 0x312)  // anchor-global, dc 0xe6cf0
void extendedDialog(const char* text, std::vector<type_dialog_resource,std::allocator<type_dialog_resource>* resources, long x, long y, long timeout)
{
    // @stub
}

// E:\gamedcs\kb.cpp:5954
// RETAIL_LOCATED(0x004f79b0, 0x25)  // anchor-bracket, dc 0xe6e2c
unsigned short getMapExtra(int x, int y, int z)
{
    // @stub
}

// E:\gamedcs\kb.cpp:5960
// RETAIL_LOCATED(0x004f79e0, 0x24)  // anchor-global, dc 0xe6e50
unsigned short* getMapExtraPtr(int x, int y, int z)
{
    // @stub
}

// E:\gamedcs\kb.cpp:2445 - both promoted to live claims (see below).
#endif  // @carcass

VA(0x004f3a60, 0x4D)
DC_ADDRESS(0x0e3dfc, 0x4c)
MAC_ADDRESS(0x11560c, 0x88)
void fileError(const char* buf)
{
    char temp[500];

    sprintf(temp, g_generalText->GetText(GENERAL_TEXT_FILE_OPEN_ERROR_FORMAT), buf);
    normalDialog(temp, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
}

VA(0x004f3ab0, 0x374)
DC_ADDRESS(0x0e3e48, 0x450)
MAC_ADDRESS(0x115694, 0x458)
void congratsWait(int mode, char* rank, int base, int score, int dayz)
{
    message msg;
    font* currentFont = ResourceManager::GetFont("HiScore.fnt");
    const char* labels[5] = {
        g_generalText->GetText(GENERAL_TEXT_TOTAL_TIME),
        g_generalText->GetText(GENERAL_TEXT_BASE_SCORE),
        g_generalText->GetText(GENERAL_TEXT_DIFFICULTY_LEVEL),
        g_generalText->GetText(GENERAL_TEXT_FINAL_SCORE),
        g_generalText->GetText(GENERAL_TEXT_CAMPAIGN_RANK)
    };
    char temp[100];
    Smack* smk = NULL;
    int i;
    int x;

    gpInputManager->flush();
    videoDrawCurrentFrame();
    for (i = 0; i < CONGRATS_COLUMN_COUNT; i++) {
        x = i * 160;
        currentFont->DrawBoundedString(labels[i],
                                       gpWindowManager->m_screenBitmap,
                                       x, 450, 160, 100, font::TColor(281),
                                       font::CENTER_JUSTIFIED
                                           | font::VERT_CENTER_JUSTIFIED,
                                       -1);
        switch (i) {
        case CONGRATS_COLUMN_DAYS:
            sprintf(temp, DATA_COMPGEN(0x00660a1c, dialogDecimalFormat,
                "%d"), dayz);
            break;
        case CONGRATS_COLUMN_BASE_SCORE:
            sprintf(temp, DATA_COMPGEN(0x00660a1c, dialogDecimalFormat,
                "%d"), base);
            break;
        case CONGRATS_COLUMN_DIFFICULTY:
            strcpy(temp, g_difficulty[gpGame->m_setup.m_difficulty]);
            break;
        case CONGRATS_COLUMN_SCORE:
            sprintf(temp, DATA_COMPGEN(0x00660a1c, dialogDecimalFormat,
                "%d"), score);
            break;
        case CONGRATS_COLUMN_RANK:
            strcpy(temp, rank);
            break;
        }
        currentFont->DrawBoundedString(temp, gpWindowManager->m_screenBitmap,
                                       x, 540, 160, 50, font::TColor(281),
                                       font::CENTER_JUSTIFIED
                                           | font::VERT_CENTER_JUSTIFIED,
                                       -1);
    }
    gpWindowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                  WINDOW_SCREEN_HEIGHT);
    while (!smk && videoPlaying()) {
        pollSound();
        process1WindowsMessage();
        msg = gpInputManager->getEvent();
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
            if (videoNeedsUpdate()) {
                for (i = 0; i < CONGRATS_COLUMN_COUNT; i++) {
                    x = i * 160;
                    currentFont->DrawBoundedString(
                        labels[i], gpWindowManager->m_screenBitmap, x, 450,
                        160, 100, font::TColor(281),
                        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                        -1);
                    switch (i) {
                    case CONGRATS_COLUMN_DAYS:
                        sprintf(temp, DATA_COMPGEN(0x00660a1c,
                            dialogDecimalFormat, "%d"), dayz);
                        break;
                    case CONGRATS_COLUMN_BASE_SCORE:
                        sprintf(temp, DATA_COMPGEN(0x00660a1c,
                            dialogDecimalFormat, "%d"), base);
                        break;
                    case CONGRATS_COLUMN_DIFFICULTY:
                        strcpy(temp,
                               g_difficulty[gpGame->m_setup.m_difficulty]);
                        break;
                    case CONGRATS_COLUMN_SCORE:
                        sprintf(temp, DATA_COMPGEN(0x00660a1c,
                            dialogDecimalFormat, "%d"), score);
                        break;
                    case CONGRATS_COLUMN_RANK:
                        strcpy(temp, rank);
                        break;
                    }
                    currentFont->DrawBoundedString(
                        temp, gpWindowManager->m_screenBitmap, x, 540, 160,
                        50, font::TColor(281),
                        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                        -1);
                }
                videoDrawRects();
            }

            continue;
        }
        break;
    }

    currentFont->dispose();
}

VA(0x004f3e30, 0x7A)
DC_ADDRESS(0x0e4298, 0x66)
MAC_ADDRESS(0x115aec, 0xd0)
short game::getBaseMapScore() const
{
    short turn = getCurrentTurn();
    playerData* player = gpGame->getLocalPlayer();
    int gamePos = gpGame->getLocalPlayerGamePos();

    return static_cast<short>((iWhichPlayerFoundGrail == gamePos ? 25 : 0)
                              - (turn + 10) / (player->m_numTowns + 5)
                              + (bDefeatedAllPlayers ? 25 : 0)
                              + 200);
}

VA(0x004f3eb0, 0xA7)
DC_ADDRESS(0x0e4300, 0x2e)
MAC_ADDRESS(0x115bbc, 0x78)
// DC kb.cpp:4096 records the base-score call as its own statement and
// 4097 the float scaling, so the short base score is a named local. VC6
// keeps this body unchanged; showCongrats' inline copy now reproduces
// retail's register choice (97.52 -> 100; an int local stays 97.52).
short game::getMapScore() const
{
    short baseScore = getBaseMapScore();
    return static_cast<short>(static_cast<float>(baseScore)
                              * g_mapScoreDifficultyFactor[m_setup.m_difficulty]);
}

std::string getCampaignName();

// E:\gamedcs\kb.cpp:4102
// The victory screen.  The four numbers the high-score table wants are
// gathered per high-score type - a scenario win reads the map score
// family and the calendar, a campaign win the campaign's own score and
// elapsed time with a flat 100% rating - and the rank line is the name of
// the creature highScoreManager::GetMonType picks for the score, upcased,
// or the cheat row when gpGame's cheat latch is up.  Then the closing
// movie and "Win Scenario" run under CongratsWait, and the result is
// banked before the screen fades.
// DC 4123/4124 records campaign score assignment then the separate base-score
// copy (Mac 0x115d28/0x115d2c). The scenario arm's register residual was
// getMapScore's single-expression body; its DC two-statement form matches.
VA(0x004f3f60, 0x357)
DC_ADDRESS(0x0e4330, 0x1be)
MAC_ADDRESS(0x115c34, 0x2a8)  // anchor-callee (CongratsWait/AddScoreToHighScore) + "Win Scenario"
static void showCongrats(int hsType)
{
    std::string landName;
    int baseScore;
    int score;
    int dayz;
    int rating;
    char temp[30];

    gpMouseManager->hidePointer();
    gpWindowManager->m_colorCyclingOn = 0;
    if (hsType == 1) {
        baseScore = gpGame->getBaseMapScore();
        score = gpGame->getMapScore();
        dayz = gpGame->getCurrentTurn();
        rating = static_cast<int>(
            g_mapScoreDifficultyFactor[gpGame->m_setup.m_difficulty] * 100.0f);
        landName = gpGame->m_mapHeader.m_mapName.c_str();
    } else {
        score = gpGame->m_campaign.getScore();
        baseScore = score;
        dayz = gpGame->m_campaign.getTotalTime();
        rating = 100;
        landName = getCampaignName();
    }

    int monType = highScoreManager::getMonType(score, hsType);
    sprintf(temp, getArmyName(monType, 1));
    if (gpGame->m_isCheater)
        strcpy(temp, (*g_generalText)[GENERAL_TEXT_CHEATER]);
    temp[0] = static_cast<char>(toupper(temp[0]));
    videoOpen(0x23, 0, 0, 0, 0, 1, false, true);
    gpSoundManager->startMP3(
        DATA_COMPGEN(0x0066c29c, congratsMusicName, "Win Scenario"), 0, 1);
    congratsWait(hsType, temp, baseScore, score, dayz);
    videoClose();
    gpHighScoreManager->addScoreToHighScore(score, dayz, rating, hsType,
                                           landName.c_str());
    gpMouseManager->showPointer(false);
    gpWindowManager->m_colorCyclingOn = 1;
    gpWindowManager->fadeScreen(1, 4, 0);
}

VA(0x004f42c0, 0x43)
DC_ADDRESS(0x0e44f0, 0x40)
MAC_ADDRESS(0x115edc, 0x8c)
void memError()
{
    if (!g_inMemError) {
        g_inMemError = 1;
        sprintf(gText,
            DATA_COMPGEN(0x0067f694, memErrorFormat,
                "\n%s\n\nHeroes III encountered an error\n\n"),
            g_generalText->GetText(GENERAL_TEXT_OUT_OF_MEMORY));
        shutDown(gText);
        g_inMemError = 0;
    }
}

VA(0x004f4310, 0x35)
DC_ADDRESS(0x0e45a8, 0x34)
int gameUnsaved()
{
    if (gpAdvManager && gpAdvManager->m_status == baseManager::STATUS_ACTIVE)
        return 1;
    if (gpCombatManager && gpCombatManager->m_status == baseManager::STATUS_ACTIVE)
        return 1;
    if (gpTownManager && gpTownManager->m_status == baseManager::STATUS_ACTIVE)
        return 1;
    return 0;
}

// These menu cheats perform the same game/campaign marking operation as
// both chat handlers and the combat cheat worker, through the canonical free
// helper.
VA(0x004f4350, 0x7F2)
DC_ADDRESS(0x0e49b0, 0x79c)
int handleAppSpecificMenuCommands(int idItem)
{
    hero* currentHero = NULL;
    if (g_currentPlayer && gpGame->getCurrHeroId() != -1)
        currentHero = gpGame->getCurrHero();

    switch (idItem) {
    case APP_MENU_EXIT:
        PostMessageA(g_hwndApp, WM_CLOSE, 0, 0);
        break;

    case APP_MENU_FORCE_VICTORY:
        markGameAsCheated();
        checkEndGame(END_GAME_FORCE_VICTORY);
        break;

    case APP_MENU_FORCE_DEFEAT:
        checkEndGame(END_GAME_FORCE_DEFEAT);
        break;

    case APP_MENU_TOGGLE_VIEW_ALL:
        markGameAsCheated();
        gpAdvManager->DebugViewAll = !gpAdvManager->DebugViewAll;
        if (gpAdvManager->DebugViewAll)
            CheckMenuItem(g_activeMenu, APP_MENU_TOGGLE_VIEW_ALL, MF_CHECKED);
        else
            CheckMenuItem(g_activeMenu, APP_MENU_TOGGLE_VIEW_ALL, MF_UNCHECKED);
        break;

    case APP_MENU_CHEAT_REVEAL: {
        markGameAsCheated();
        for (int level = 0; level < gpGame->getNumMapLevels(); level++) {
            gpGame->setVisibility(APP_MENU_REVEAL_COORDINATE,
                                  APP_MENU_REVEAL_COORDINATE, level,
                                  g_netLocalGamePos, APP_MENU_REVEAL_RADIUS, 1);
        }
        if (currentHero)
            gpAdvManager->reseed(0, 0);
        gpAdvManager->updateRadar(true, true, false, false, false);
        gpAdvManager->completeDraw(false);
        gpAdvManager->updateScreen(0, 0);
        break;
    }

    case APP_MENU_CHEAT_MOVEMENT:
        markGameAsCheated();
        if (currentHero)
            currentHero->currMobility = APP_MENU_MOVEMENT_BONUS;
        break;

    case APP_MENU_CHEAT_RESOURCES: {
        markGameAsCheated();
        for (int resource = 0; resource < APP_MENU_RESOURCE_COUNT; resource++) {
            g_currentPlayer->m_resources[resource] +=
                resource == GOLD ? APP_MENU_GOLD_BONUS
                                 : APP_MENU_RESOURCE_BONUS;
        }
        if (gpAdvManager->advWindow)
            gpAdvManager->advWindow->updateResourceDisplay(true, true);
        break;
    }

    case APP_MENU_COMBAT_ORDINAL_B798:
        markGameAsCheated();
        gpCombatManager->m_debugNoSpellLimit = !gpCombatManager->m_debugNoSpellLimit;
        if (gpCombatManager->m_debugNoSpellLimit)
            CheckMenuItem(g_activeMenu, APP_MENU_COMBAT_ORDINAL_B798, MF_CHECKED);
        else
            CheckMenuItem(g_activeMenu, APP_MENU_COMBAT_ORDINAL_B798, MF_UNCHECKED);
        break;

    case APP_MENU_COMBAT_DESTROY_OPPOSING_ARMY:
        if (gpCombatManager)
            gpCombatManager->cheatKillSide(1 - gpCombatManager->m_currentSide);
        break;

    case APP_MENU_COMBAT_DESTROY_ACTING_ARMY:
        if (gpCombatManager)
            gpCombatManager->cheatKillSide(gpCombatManager->m_currentSide);
        break;

    case APP_MENU_COMBAT_ORDINAL_B79B:
        markGameAsCheated();
        gpCombatManager->m_debugShowHiddenObjects = !gpCombatManager->m_debugShowHiddenObjects;
        if (gpCombatManager->m_debugShowHiddenObjects)
            CheckMenuItem(g_activeMenu, APP_MENU_COMBAT_ORDINAL_B79B, MF_CHECKED);
        else
            CheckMenuItem(g_activeMenu, APP_MENU_COMBAT_ORDINAL_B79B, MF_UNCHECKED);
        gpCombatManager->drawFrame(true, false, false, 0, true, false);
        break;

    case APP_MENU_COMBAT_ORDINAL_B79C:
        markGameAsCheated();
        gpCombatManager->m_debugShowBlockedHexes = !gpCombatManager->m_debugShowBlockedHexes;
        if (gpCombatManager->m_debugShowBlockedHexes)
            CheckMenuItem(g_activeMenu, APP_MENU_COMBAT_ORDINAL_B79C, MF_CHECKED);
        else
            CheckMenuItem(g_activeMenu, APP_MENU_COMBAT_ORDINAL_B79C, MF_UNCHECKED);
        gpCombatManager->m_backgroundDrawn = 0;
        gpCombatManager->drawFrame(true, false, false, 0, true, false);
        break;

    case APP_MENU_COMBAT_REBUILD_OBSTACLES:
        markGameAsCheated();
        gpCombatManager->placeAllObstacles();
        gpCombatManager->drawFrame(true, false, false, 0, true, false);
        break;

    case APP_MENU_COMBAT_ORDINAL_B79E:
        break;

    default:
        if (idItem >= APP_MENU_ARMY_FIRST && idItem < APP_MENU_ARMY_LAST) {
            markGameAsCheated();
            if (gpGame->getCurrHeroId() != -1) {
                gpGame->giveArmy(
                    &gpGame->getHeroReference(gpGame->getCurrHeroId()).heroArmy,
                    idItem - APP_MENU_ARMY_FIRST, APP_MENU_ARMY_QUANTITY, -1);
                gpAdvManager->updBottomView(true, true, true);
            }
            break;
        }

        if (idItem >= APP_MENU_SECONDARY_FIRST
                && idItem < APP_MENU_SECONDARY_LAST) {
            markGameAsCheated();
            if (gpCombatManager->m_status == baseManager::STATUS_ACTIVE)
                currentHero = gpCombatManager->m_heroes[gpCombatManager->m_currentSide];
            if (currentHero) {
                currentHero->setSS(
                    (idItem - APP_MENU_SECONDARY_FIRST)
                        / APP_MENU_SECONDARY_LEVELS,
                    (idItem - APP_MENU_SECONDARY_FIRST)
                        % APP_MENU_SECONDARY_LEVELS);
            }
        }

        else if (idItem >= APP_MENU_ARTIFACT_FIRST
                && idItem < APP_MENU_ARTIFACT_LAST) {
            markGameAsCheated();
            type_artifact artifact(
                TArtifact(idItem - APP_MENU_ARTIFACT_FIRST));
            if (currentHero)
                currentHero->giveArtifact(artifact, 0, 0);
        }

        else if (idItem >= APP_MENU_SPELL_ALL
                && idItem < APP_MENU_SPELL_LAST) {
            if (gpCombatManager->m_status == baseManager::STATUS_ACTIVE)
                currentHero = gpCombatManager->m_heroes[gpCombatManager->m_currentSide];
            if (currentHero) {
                type_artifact artifact(ARTIFACT_NONE);
                markGameAsCheated();
                if (!currentHero->isWieldingArtifact(ARTIFACT_SPELLBOOK)) {
                    artifact.m_artifactId = TArtifact(ARTIFACT_SPELLBOOK);
                    currentHero->giveArtifact(artifact, 1, 1);
                }

                switch (idItem) {
                case APP_MENU_SPELL_ALL: {
                    for (int spell = 0; spell < hero::NUM_SPELLS; spell++)
                        currentHero->addSpell(spell);
                    break;
                }

                case APP_MENU_SPELL_SCHOOL_FIRST:
                case APP_MENU_SPELL_SCHOOL_SECOND:
                case APP_MENU_SPELL_SCHOOL_THIRD:
                case APP_MENU_SPELL_SCHOOL_FOURTH: {
                    for (int spell = 0; spell < hero::NUM_SPELLS; spell++) {
                        if (akSpellTraits[spell].m_schoolBits
                                & (1 << (idItem - APP_MENU_SPELL_SCHOOL_FIRST)))
                            currentHero->addSpell(spell);
                    }
                    break;
                }

                case APP_MENU_SPELL_LEVEL_ONE:
                case APP_MENU_SPELL_LEVEL_TWO:
                case APP_MENU_SPELL_LEVEL_THREE:
                case APP_MENU_SPELL_LEVEL_FOUR:
                case APP_MENU_SPELL_LEVEL_FIVE: {
                    for (int spell = 0; spell < hero::NUM_SPELLS; spell++) {
                        if (akSpellTraits[spell].m_level
                                == idItem - APP_MENU_SPELL_LEVEL_BASE)
                            currentHero->addSpell(spell);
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

VA(0x004f4b50, 0x42)
DC_ADDRESS(0x0e514c, 0x50)
void cleanUpMenus()
{
    if (g_activeMenu) {
        SetMenu(g_hwndApp, NULL);
        if (gDefaultMenu)
            DestroyMenu(gDefaultMenu);
        if (gCombatMenu)
            DestroyMenu(gCombatMenu);
    }
    g_activeMenu = NULL;
}

// E:\gamedcs\kb.cpp:4781. DC supplies the public identity and signature.
// The walk is modulo eight, calls IsHuman, honours the disabled flag at
// game+0x1f636 and stops when the scan wraps to its starting seat.
VA(0x004f4ba0, 0x5F)
DC_ADDRESS(0x0e519c, 0x76)
MAC_ADDRESS(0x1163f0, 0xcc)  // anchor-caller (remote 0x556780)
int getNextHumanPlayer(int start)
{
    // The incoming seat is mutated; there is no separate player local.
    int checked = 0;
    int originalStart = start;
    start = (start + 1) % NUM_PLAYERS;

    while (!gpGame->isHuman(start) || gpGame->m_playerDisabled[start]) {
        start = (start + 1) % NUM_PLAYERS;
        ++checked;
        if (checked >= NUM_PLAYERS) {
            return -1;
        }
    }
    if (start == originalStart) {
        return -1;
    }
    return start;
}

VA(0x004f4c00, 0x2AA)
DC_ADDRESS(0x0e5214, 0x94)
MAC_ADDRESS(0x1164bc, 0x2c4)
void handleRemoteDeadPlayerExit(int dpGamePos, unsigned char showMsg)
{
    if (gbRemoteOn) {
        if (dpGamePos == gpGame->getLocalPlayerGamePos()) {
            int nextPlayer = getNextHumanPlayer(dpGamePos);
            if (nextPlayer != -1) {
                CPlayerDeadMsg deadMsg(dpGamePos);
                transmitRemoteData(&deadMsg, NET_MESSAGE_RECIPIENT_ALL, false,
                                   true);
                if (dpGamePos == g_netLocalGamePos) {
                    int i;

                    g_netLocalGamePos = nextPlayer;
                    g_currentPlayer = &gpGame->m_players[nextPlayer];
                    g_curPlayerBit = 1 << nextPlayer;
                    for (i = 0;
                         i < gpGame->m_players[g_netLocalGamePos].m_numHeroes;
                         i++) {
                        hero* currentHero = &gpGame->m_heroes
                            [gpGame->m_players[g_netLocalGamePos].m_heroes[i]];
                        currentHero->maxMobility = currentHero->currMobility =
                            currentHero->getMobility();
                    }
                    for (i = 0; i < 2; i++) {
                        if (gpGame->m_players[g_netLocalGamePos].m_recruits[i]
                            != -1) {
                            hero* currentHero = gpGame->getHero(
                                gpGame->m_players[g_netLocalGamePos]
                                    .m_recruits[i]);
                            currentHero->maxMobility = currentHero->currMobility =
                                currentHero->getMobility();
                        }
                    }
                    for (i = 0;
                         i < gpGame->m_players[g_netLocalGamePos].m_numTowns;
                         i++) {
                        town* currentTown = gpGame->getTown(
                            gpGame->m_players[g_netLocalGamePos].m_townIds[i]);
                        if (currentTown->m_garrisonHeroId >= 0) {
                            hero* currentHero =
                                gpGame->getHero(currentTown->m_garrisonHeroId);
                            currentHero->maxMobility = currentHero->currMobility =
                                currentHero->getMobility();
                            currentHero->IsSleeping = 0;
                        }
                    }
                }
                if (!gpGame->transmitSaveGame(nextPlayer, 0, true, false))
                    shutDown(NULL);
            }
            remoteCleanup();
        } else {
            CPlayerDeadMsg deadMsg(dpGamePos);
            transmitRemoteData(&deadMsg, NET_MESSAGE_RECIPIENT_ALL, false, true);
            handlePlayerDead(dpGamePos, showMsg);
        }
    }
}

// E:\gamedcs\kb.cpp:4897. Dreamcast supplies the switch order, helper
// boundaries, statement groups and text-wrapping scopes. Retail corroborates
// the Complete-only Conflux enum insertion, every field offset, packed
// qualifier interpretation, table stride, literal, and the final CFG.
VA(0x004f4eb0, 0xEC9)
DC_ADDRESS(0x0e52b8, 0x6a8)
MAC_ADDRESS(0x1167a0, 0xa80)  // linkorder + anchor-callee
void type_dialog_icon::set(EGameResource resource, long qualifier)
{
    // Dreamcast 4938/4952/5027 has text lookups and 5086 calls
    // ResourceManager::Dispose; restoring that canonical call gave the
    // retail call set (85 calls) and left one residual at 99.95%: the
    // operand order of the `_Ptr + _Len` terminator address in the eight
    // inlined `_Eos` copies from RES_MANA on (retail pointer-first at the
    // first three, length-first at the last five; a `creature` local gave
    // length-first, then pointer-first seven times).
    // RES_MONSTER closes it. Dreamcast 0xe561c/0xe5632/0xe5660 and Mac
    // 0x116c74/0x116c90/0x116d08 cache only the count and read the creature
    // id from m_qualifier again at each getArmyName call; VC6 folds the
    // re-reads to the same bytes, but without the local C2's expression
    // symbols differ, and with them that operand order. They raise cb from 2094 to
    // 2099, outside the 2070..2094 window in which the /Ob2 replay keeps
    // RES_EXPERIENCE's two `_Eos` calls out of line (99.58%). Dreamcast's
    // line table supplies the difference: the resource, small-gold and
    // primary-skill chains occupy consecutive lines (4931..4938, 4945..4952,
    // 4982..4988) and so have no braces, while RES_MONSTER and
    // RES_EXPERIENCE record every other line (4996..5002, 5025..5035).
    // Those three brace-less chains give cb 2077 and every retail byte.
    // Controls: braces removed everywhere go below the window (97.28%);
    // the re-reads with all braces kept are 99.58%.
    // Earlier probes on the two-call plateau, all byte-flat or worse:
    // statement-scoped inline_depth(0) (94.92%), explicit assign(const
    // char*), const-char-pointer lifetimes, receiver/result families,
    // DC5106's width grouping, morale/luck frame-before-name
    // (96.33..98.55%), sprite pointer/reference and line-count types,
    // signed/unsigned count tests, zero-first monster arms and
    // division-based high-word extraction.
    m_resource = resource;
    m_qualifier = qualifier;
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
        m_spriteName = g_townBuildingSpriteNames[m_resource - RES_BUILDING_TT_0];
        m_text = getBuildingName(m_resource - RES_BUILDING_TT_0, m_qualifier);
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
            m_text = formatString(
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier);
        else if (m_qualifier == 0)
            m_text = DATA_COMPGEN(0x00691210, dialogEmptyText, "");
        else if (m_qualifier < -100000)
            m_text = formatString(
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier + 100000);
        else
            m_text = formatString(g_generalText->GetText(GENERAL_TEXT_PER_DAY_FORMAT), -m_qualifier);
        m_spriteName = DATA_COMPGEN(
            0x00660114, dialogResourceSprite, "resour82.def");
        m_spriteFrameIndex = m_resource;
        break;

    case RES_SMALL_GOLD:
        if (m_qualifier > 0)
            m_text = formatString(
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier);
        else if (m_qualifier == 0)
            m_text = DATA_COMPGEN(0x00691210, dialogEmptyText, "");
        else if (m_qualifier < -100000)
            m_text = formatString(
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier + 100000);
        else
            m_text = formatString(g_generalText->GetText(GENERAL_TEXT_PER_DAY_FORMAT), -m_qualifier);
        m_spriteName = DATA_COMPGEN(
            0x00660224, dialogSmallGoldSprite, "resource.def");
        m_spriteFrameIndex = GOLD;
        break;

    case RES_ARTIFACT:
        m_text = akArtifactTraits[static_cast<unsigned short>(m_qualifier)].m_name;
        m_spriteName = DATA_COMPGEN(
            0x00660214, dialogArtifactSprite, "artifact.def");
        m_spriteFrameIndex = static_cast<unsigned short>(m_qualifier);
        break;

    case RES_SPELL:
        m_text = akSpellTraits[m_qualifier].m_name;
        m_spriteName = DATA_COMPGEN(
            0x00660104, dialogSpellSprite, "spellScr.def");
        m_spriteFrameIndex = m_qualifier;
        break;

    case RES_COLOR:
        m_text = g_colors[m_qualifier];
        m_spriteName = DATA_COMPGEN(
            0x006601fc, dialogPlayerCrestSprite, "crest58.def");
        m_spriteFrameIndex = m_qualifier;
        break;

    case RES_PRIMARY_SKILL_ATTACK:
    case RES_PRIMARY_SKILL_DEFENSE:
    case RES_PRIMARY_SKILL_POWER:
    case RES_PRIMARY_SKILL_KNOWLEDGE:
        m_spriteName = DATA_COMPGEN(
            0x006601f0, dialogPrimarySkillSprite, "pskill.def");
        m_spriteFrameIndex = m_resource - RES_PRIMARY_SKILL_ATTACK;
        if (m_qualifier == 0)
            m_text = DATA_COMPGEN(0x00691210, dialogEmptyText, "");
        else if (HIWORD(m_qualifier) == 1)
            m_text = formatString(
                DATA_COMPGEN(0x006778a4, dialogQuantityFormat, "%d %s"),
                static_cast<unsigned short>(m_qualifier),
                g_statNames[m_spriteFrameIndex]);
        else
            m_text = formatString(
                DATA_COMPGEN(0x00677278, dialogBonusFormat, "+%d %s"),
                m_qualifier, g_statNames[m_spriteFrameIndex]);
        break;

    case RES_MONSTER: {
        unsigned long count = HIWORD(m_qualifier);
        m_spriteFrameIndex = LOWORD(m_qualifier) + 2;
        if (count != 0) {
            m_text = formatString(
                DATA_COMPGEN(0x006778a4, dialogQuantityFormat, "%d %s"),
                count, getArmyName(LOWORD(m_qualifier), count));
        } else {
            m_text = getArmyName(LOWORD(m_qualifier), 2);
        }
        m_spriteName = DATA_COMPGEN(
            0x006601e0, dialogCreatureSprite, "twcrport.def");
        break;
    }

    case RES_SECONDARY_SKILL:
        m_text = g_secondarySkillLevels[m_qualifier % 3];
        m_text += DATA_COMPGEN(0x00660330, dialogSkillSeparator, " ");
        m_text += akSSkillTraits[m_qualifier / 3 - 1].m_name;
        m_spriteName = DATA_COMPGEN(
            0x006600f8, dialogSecondarySkillSprite, "secsk82.def");
        m_spriteFrameIndex = m_qualifier;
        break;

    case RES_EXPERIENCE:
        m_spriteName = DATA_COMPGEN(
            0x006601f0, dialogPrimarySkillSprite, "pskill.def");
        m_spriteFrameIndex = 4;
        if (m_qualifier == -1) {
            m_text = g_generalText->GetText(GENERAL_TEXT_ONE_LEVEL_BONUS);
        } else if (m_qualifier == 0) {
            m_text = DATA_COMPGEN(0x00691210, dialogEmptyText, "");
        } else {
            m_text = formatString(
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier);
        }
        break;

    case RES_MANA:
        m_spriteName = DATA_COMPGEN(
            0x006601f0, dialogPrimarySkillSprite, "pskill.def");
        m_spriteFrameIndex = 5;
        m_text = formatString(
            DATA_COMPGEN(0x006778a4, dialogQuantityFormat, "%d %s"),
            m_qualifier, g_generalText->GetText(GENERAL_TEXT_SPELL_POINTS_LABEL));
        break;

    case RES_GOOD_MORALE:
        m_spriteName = DATA_COMPGEN(
            0x006600ec, dialogMoraleSprite, "imrl82.def");
        m_spriteFrameIndex = 4;
        break;
    case RES_NEUTRAL_MORALE:
        m_spriteName = DATA_COMPGEN(
            0x006600ec, dialogMoraleSprite, "imrl82.def");
        m_spriteFrameIndex = 3;
        break;
    case RES_BAD_MORALE:
        m_spriteName = DATA_COMPGEN(
            0x006600ec, dialogMoraleSprite, "imrl82.def");
        m_spriteFrameIndex = 2;
        break;
    case RES_GOOD_LUCK:
        m_spriteName = DATA_COMPGEN(
            0x006600e0, dialogLuckSprite, "ilck82.def");
        m_spriteFrameIndex = 4;
        break;
    case RES_NEUTRAL_LUCK:
        m_spriteName = DATA_COMPGEN(
            0x006600e0, dialogLuckSprite, "ilck82.def");
        m_spriteFrameIndex = 3;
        break;
    case RES_BAD_LUCK:
        m_spriteName = DATA_COMPGEN(
            0x006600e0, dialogLuckSprite, "ilck82.def");
        m_spriteFrameIndex = 2;
        break;

    default:
        m_spriteName = DATA_COMPGEN(
            0x00660114, dialogResourceSprite, "resour82.def");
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
        // Both retail and the Dreamcast delay slot store the grown width
        // before entering min; the clamp is a second assignment.
        m_textWidth = m_textWidth * 3 / 2;
        m_textWidth = min(m_textWidth, g_dialogIconMaxTextWidth);
        lines = smallFont->LineLength(m_text.c_str(), m_textWidth);
        m_textHeight = smallFont->fs.height * lines;
        if (m_textWidth == g_dialogIconMaxTextWidth)
            break;
    }
}

// E:\gamedcs\kb.cpp:5206
// The whole geometry pass over a TNormalDialogInfo, in four stages.
// (1) The icon grid: at most two rows of at most four, so the row count is
// ceil(icons/4) and the per-row count ceil(icons/rows); the widest sprite
// or caption, the largest caption overhang, and the per-row sprite and
// caption heights all fall out of one walk.  (2) The text block: the width
// starts at max(256, longest word) and the wrap is re-measured until the
// longest line fits, growing by half each pass up to 578 while the block is
// still taller than two thirds of its width, then settling on the longest
// wrapped line; over 200 px it is clamped and the expansion flag goes up.
// (3) The box: width and height are rounded up to a 64 px grid with the
// popup type getting the lower floors, and the box is re-centred whenever
// its origin is unset or it would run off the 800x600 screen.  (4) Icon
// placement: each row is centred by a four-arm jump table on its icon
// count, then every icon's caption is centred under its sprite.
// Source facts: DC 5207/5209 initializes widest_icon before spacing;
// 5219/5220 owns the row-array loop and records two separate zero stores,
// icon then label (as separate statements label_height takes the high frame
// slot and icon_height the low one, which the icon-first height sums need);
// 5223 begins the count; 5284/5285 separates the line count and pixel
// height. DC 5240/5242/5245 and Mac select std::max<long> by const
// reference; VC6 has no public standard max, so the ordinary unqualified
// calls reach includes.h's by-value int wrapper, staging both 32-bit
// operands before cppMax selects their address (the public-name
// compatibility shim changes that boundary and is lower). Native
// 0x117330..0x117370 selects member/local addresses directly; keep the long
// locals and let each compiler's library resolve them. DC 5317/5319 and
// 5321/5323 scopes support the else-if; retail jumps past the second
// predicate after the popup store. It keeps distinct 5312/5315
// maximum/rounding groups and 5328/5329 base-height/text additions. DC5430
// at 0xe5ea8 advances firstInRow inside the placement loop, independently
// of its inner counter; retail's pre-loop ECX += inRow is VC6 strength
// reduction of that per-element cursor, not a bulk source step. The
// rightmost triple-row icon starts at spriteWidth + spriteX + 40; that
// operand order gives the retail load sequence. Byte-flat: array
// declaration order, the value stages, a factored inter-row gap, and
// grouping numIcons before i.
VA(0x004f5d80, 0x51C)
DC_ADDRESS(0x0e5960, 0x574)
MAC_ADDRESS(0x117220, 0xa8c)  // anchor-caller (get_quickview_size/NormalDialog) + dc-order-map
void calculateNormalDialogSize(TNormalDialogInfo& dialogInfo)
{
    long widestIcon = 0;
    long spacing = 0;
    int icon_height[g_dialogIconMaxRows];
    int label_height[g_dialogIconMaxRows];
    int iconRows;
    int i;
    int iconsPerLine;

    for (i = 0; i < g_dialogIconMaxRows; ++i) {
        icon_height[i] = 0;
        label_height[i] = 0;
    }

    int numIcons = 0;
    for (i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        if (dialogInfo.m_icons[i].m_resource != -1)
            numIcons++;
    iconRows = (numIcons + 3) / 4;
    if (iconRows > 0)
        iconsPerLine = (numIcons + iconRows - 1) / iconRows;
    for (i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++) {
        if (dialogInfo.m_icons[i].m_resource != -1) {
            int row = i / iconsPerLine;
            widestIcon = max(dialogInfo.m_icons[i].m_spriteWidth, widestIcon);
            widestIcon = max(dialogInfo.m_icons[i].m_textWidth, widestIcon);
            spacing = max(spacing, dialogInfo.m_icons[i].m_textWidth
                                      - dialogInfo.m_icons[i].m_spriteWidth);
            icon_height[row] = max(icon_height[row],
                                        dialogInfo.m_icons[i].m_spriteHeight);
            label_height[row] = max(label_height[row],
                                      dialogInfo.m_icons[i].m_textHeight);
        }
    }

    dialogInfo.m_width = 40;
    if (numIcons > 0) {
        int perRow = (numIcons + iconRows - 1) / iconRows;
        // Mac retail reloads the initialized width for this maximum;
        // Dreamcast's max<long> call fixes the operand type.
        dialogInfo.m_width = max(static_cast<long>(dialogInfo.m_width),
                                 (perRow - 1) * (spacing + 40)
                                     + perRow * widestIcon + 40);
    }

    font* currentFont = medFont;
    dialogInfo.m_textExpansion = false;
    dialogInfo.m_textWidgetWidth = max(
        256, currentFont->longest_word_length(dialogInfo.m_dialogText.c_str()));
    int maximumWidth =
        currentFont->LongestLineWidth(dialogInfo.m_dialogText.c_str());
    // DC 5282 clears this byte; 5300 sets it after growth and 5308 tests it.
    unsigned char widthChanged;
    do {
        widthChanged = 0;
        int lines = currentFont->LineLength(dialogInfo.m_dialogText.c_str(),
                                    dialogInfo.m_textWidgetWidth);
        dialogInfo.m_textWidgetHeight = currentFont->fs.height * lines;
        if (maximumWidth <= dialogInfo.m_textWidgetWidth) {
            dialogInfo.m_textWidgetWidth = maximumWidth;
            break;
        }
        if (dialogInfo.m_textWidgetWidth < 578
            && (dialogInfo.m_textWidgetHeight > 200
                || 3 * dialogInfo.m_textWidgetHeight
                       > 2 * dialogInfo.m_textWidgetWidth)) {
            dialogInfo.m_textWidgetWidth =
                min(3 * dialogInfo.m_textWidgetWidth / 2, 578);
            widthChanged = 1;
        } else {
            dialogInfo.m_textWidgetWidth =
                currentFont->LongestWrappedLineWidth(
                    dialogInfo.m_dialogText.c_str(),
                    dialogInfo.m_textWidgetWidth);
        }
    } while (widthChanged);
    if (dialogInfo.m_textWidgetHeight > 200) {
        dialogInfo.m_textWidgetHeight = 200;
        dialogInfo.m_textExpansion = true;
    }

    dialogInfo.m_width = max(dialogInfo.m_width, dialogInfo.m_textWidgetWidth + 50);
    dialogInfo.m_width = (dialogInfo.m_width + 63) & ~63;
    if (dialogInfo.m_mbType == NORMAL_DIALOG_POPUP
        && dialogInfo.m_width < 128)
        dialogInfo.m_width = 128;
    else if (dialogInfo.m_mbType != NORMAL_DIALOG_POPUP
        && dialogInfo.m_width < 256)
        dialogInfo.m_width = 256;
    dialogInfo.m_textWidgetWidth = dialogInfo.m_width - 50;

    int boxHeight = 60;
    boxHeight += dialogInfo.m_textWidgetHeight;
    if (numIcons > 0) {
        boxHeight += 20;
        for (int j = 0; j < iconRows; j++)
            boxHeight += icon_height[j] + label_height[j];
        boxHeight += 20 * (iconRows - 1);
    }
    if (dialogInfo.m_mbType != NORMAL_DIALOG_POPUP)
        boxHeight += 50;
    dialogInfo.m_height = (boxHeight + 63) & ~63;
    dialogInfo.m_height = max(dialogInfo.m_height, 128);
    dialogInfo.m_textWidgetY += (dialogInfo.m_height - boxHeight) / 2;
    // Quirk: the off-screen tests use the last pixel, so a box that ends
    // one pixel short of the edge is re-centred too.
    if (dialogInfo.m_x == -1
        || dialogInfo.m_x + dialogInfo.m_width >= WINDOW_SCREEN_WIDTH - 1)
        dialogInfo.m_x = (WINDOW_SCREEN_WIDTH - dialogInfo.m_width) / 2;
    if (dialogInfo.m_y == -1
        || dialogInfo.m_y + dialogInfo.m_height >= WINDOW_SCREEN_HEIGHT - 1)
        dialogInfo.m_y = (WINDOW_SCREEN_HEIGHT - dialogInfo.m_height) / 2;
    if (numIcons == 0)
        return;

    int iconY = dialogInfo.m_height - label_height[0] - 30;
    if (dialogInfo.m_mbType != NORMAL_DIALOG_POPUP)
        iconY -= 50;
    if (iconRows == g_dialogIconMaxRows)
        iconY -= icon_height[1] + label_height[1] + 20;
    int firstInRow = 0;
    for (i = 0; i < iconRows; i++) {
        int rowsLeft = iconRows - i;
        int inRow = (numIcons - firstInRow + rowsLeft - 1) / rowsLeft;
        switch (inRow) {
        case g_dialogIconRowSingle:
            dialogInfo.m_icons[firstInRow].m_spriteX =
                (dialogInfo.m_width
                 - dialogInfo.m_icons[firstInRow].m_spriteWidth) / 2;
            break;
        case g_dialogIconRowPair:
            dialogInfo.m_icons[firstInRow].m_spriteX =
                (dialogInfo.m_width - spacing - 40) / 2
                - dialogInfo.m_icons[firstInRow].m_spriteWidth;
            dialogInfo.m_icons[firstInRow + 1].m_spriteX =
                (dialogInfo.m_width + spacing + 40) / 2;
            break;
        case g_dialogIconRowTriple:
            dialogInfo.m_icons[firstInRow + 1].m_spriteX =
                (dialogInfo.m_width
                 - dialogInfo.m_icons[firstInRow + 1].m_spriteWidth) / 2;
            dialogInfo.m_icons[firstInRow].m_spriteX =
                dialogInfo.m_icons[firstInRow + 1].m_spriteX
                - dialogInfo.m_icons[firstInRow].m_spriteWidth - 40;
            dialogInfo.m_icons[firstInRow + 2].m_spriteX =
                dialogInfo.m_icons[firstInRow + 1].m_spriteWidth
                + dialogInfo.m_icons[firstInRow + 1].m_spriteX + 40;
            break;
        case g_dialogIconRowQuad:
            dialogInfo.m_icons[firstInRow + 1].m_spriteX =
                (dialogInfo.m_width - spacing - 40) / 2
                - dialogInfo.m_icons[firstInRow + 1].m_spriteWidth;
            dialogInfo.m_icons[firstInRow].m_spriteX =
                dialogInfo.m_icons[firstInRow + 1].m_spriteX
                - dialogInfo.m_icons[firstInRow].m_spriteWidth - 40;
            dialogInfo.m_icons[firstInRow + 2].m_spriteX =
                (dialogInfo.m_width + spacing + 40) / 2;
            dialogInfo.m_icons[firstInRow + 3].m_spriteX =
                dialogInfo.m_icons[firstInRow + 2].m_spriteX
                + dialogInfo.m_icons[firstInRow + 2].m_spriteWidth + 40;
            break;
        }
        for (int k = 0; k < inRow; k++) {
            dialogInfo.m_icons[firstInRow].m_textY = iconY;
            dialogInfo.m_icons[firstInRow].m_spriteY =
                iconY - dialogInfo.m_icons[firstInRow].m_spriteHeight;
            dialogInfo.m_icons[firstInRow].m_textX =
                dialogInfo.m_icons[firstInRow].m_spriteX
                + (dialogInfo.m_icons[firstInRow].m_spriteWidth
                   - dialogInfo.m_icons[firstInRow].m_textWidth) / 2;
            // DC5430 advances the current icon before the inner backedge.
            ++firstInRow;
        }
        iconY += icon_height[1] + label_height[1] + 20;
    }
}

VA(0x004f62a0, 0x162)
DC_ADDRESS(0x0e5ed4, 0x8c)
MAC_ADDRESS(0x117cac, 0xec)
void getQuickviewSize(const char* text, int* width, int* height)
{
    TNormalDialogInfo dialogInfo;
    dialogInfo.m_dialogText = text;
    dialogInfo.m_mbType = NORMAL_DIALOG_POPUP;
    dialogInfo.m_x = -1;
    dialogInfo.m_y = -1;
    for (int i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        dialogInfo.m_icons[i].set(const_no_resource, 0);
    calculateNormalDialogSize(dialogInfo);
    *width = dialogInfo.m_width;
    *height = dialogInfo.m_height;
}

// DC kb.cpp:5478..5479 returns gpNormalDialogWindow.
DC_ADDRESS(0x0e5f60, 0x6)
MAC_ADDRESS(0x117eb0, 0x8)
TDialogBox* getCurrentNormalDialog()
{
    return g_normalDialogWindow;
}

// TNormalDialogInfo's implicit destructor, which NormalDialog's by-value
// local instantiates: the eight-element `icons` array through the vector
// destructor iterator (0x4c stride, ??1type_dialog_icon as the element
// hook) and then dialog_text's Dinkumware teardown - members in reverse
// declaration order, exactly as this header models them.
VA_COMPGEN(0x004f6410, 0x74, IMPLICIT_DTOR, TNormalDialogInfo)

VA_COMPGEN(0x004f6490, 0x2A, CLASS_CTOR, type_dialog_icon)
MAC_COMPGEN_ADDRESS(0x117e68, 0x48, CLASS_CTOR, type_dialog_icon)

VA_COMPGEN(0x004f64c0, 0x6D, IMPLICIT_DTOR, type_dialog_icon)
MAC_COMPGEN_ADDRESS(0x117e04, 0x64, IMPLICIT_DTOR, type_dialog_icon)

VA(0x004f6530, 0x34)
DC_ADDRESS(0x0e5f68, 0x52)
MAC_ADDRESS(0x117eb8, 0x58)
void normalDialogTimeOut(const char* text, int mbType, int timeOut,
    int x, int y, int resType1, int resExtra1, int resType2,
    int resExtra2, int special, int resType3, int resExtra3)
{
    normalDialog(text, mbType, x, y, resType1, resExtra1,
                 resType2, resExtra2, special, timeOut,
                 resType3, resExtra3);
}

// E:\gamedcs\kb.cpp:5499
// The twelve-argument front door: fill a TNormalDialogInfo (the three
// named icons, five empty slots, the 256x128 default box with its 20/30
// text inset), size it, and run DoNormalDialog on a by-value copy.
VA(0x004f6570, 0x29B)
DC_ADDRESS(0x0e5fbc, 0x120)
MAC_ADDRESS(0x117f10, 0x224)  // anchor-callee
void normalDialog(const char* text, int mbType, int x, int y,
    int resType1, int resExtra1, int resType2, int resExtra2,
    int special, int timeout, int resType3, int resExtra3)
{
    TNormalDialogInfo dialogInfo;
    dialogInfo.m_dialogText = text;
    dialogInfo.m_x = x;
    dialogInfo.m_y = y;
    dialogInfo.m_width = 256;
    dialogInfo.m_height = 128;
    dialogInfo.m_textWidgetX = 20;
    dialogInfo.m_textWidgetY = 30;
    dialogInfo.m_mbType = static_cast<EMBType>(mbType) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    dialogInfo.m_special = special;
    dialogInfo.m_timeout = timeout;
    dialogInfo.m_icons[0].set(static_cast<EGameResource>(resType1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */, resExtra1);
    dialogInfo.m_icons[1].set(static_cast<EGameResource>(resType2) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */, resExtra2);
    dialogInfo.m_icons[2].set(static_cast<EGameResource>(resType3) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */, resExtra3);
    for (int i = 3; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        dialogInfo.m_icons[i].set(const_no_resource, -1);
    calculateNormalDialogSize(dialogInfo);
    doNormalDialog(dialogInfo);
}

DATA(0x00699254)
static int gbFunctionComplete;

void pollSound();
int normalDialogHandler(message& msg);
static int waitHandler(message& msg);

// The implicit copy constructor of type_dialog_icon: DoNormalDialog takes
// its TNormalDialogInfo BY VALUE, and extended_dialog calls this one eight
// times building that by-value argument.
VA_COMPGEN(0x004f6810, 0x179, IMPLICIT_COPY_CTOR, type_dialog_icon)
MAC_COMPGEN_ADDRESS(0x118134, 0xac, IMPLICIT_COPY_CTOR, type_dialog_icon)

VA(0x004f6990, 0xC8C)
DC_ADDRESS(0x0e60dc, 0xc14)
MAC_ADDRESS(0x1181e0, 0x12f8)
void doNormalDialog(TNormalDialogInfo dialogInfo)
{
    if (!gbRemoteOn
            && !g_turnDuration.isOn()
            && !g_goSolo)
        dialogInfo.m_timeout = 0;

    if (dialogInfo.m_timeout > 1 && dialogInfo.m_timeout < 20000)
        giDialogTimeout = GameTime::get() + dialogInfo.m_timeout;
    else
        giDialogTimeout = dialogInfo.m_timeout;

    if (!giDialogTimeout) {
        if (g_turnDuration.isClose(15000))
            giDialogTimeout = GameTime::get() + 15000;

        if (!giDialogTimeout && g_dPlay) {
            CNetMsgHandler* netMsgHandler = g_dPlay->getNetMsgHandler();
            if (netMsgHandler && netMsgHandler->getAbortPopupMsg())
                giDialogTimeout = GameTime::get() + 15000;
        }
    }

    if (gbGameOver)
        giDialogTimeout = 0;

    int saveNormalDialogType;
    int saveNormalDialogSelection;
    TDialogBox* saveNormalDialogWindow;
    giNormalDialogStart = GameTime::get();
    saveNormalDialogWindow = g_normalDialogWindow;
    saveNormalDialogType = giNormalDialogMBType;
    saveNormalDialogSelection = g_normalDialogSelection;
    giNormalDialogMBType = dialogInfo.m_mbType;
    g_normalDialogSelection = -1;

    g_normalDialogWindow = new TDialogBox(
        dialogInfo.m_x, dialogInfo.m_y,
        dialogInfo.m_width, dialogInfo.m_height,
        WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED);
    if (!g_normalDialogWindow) {
        memError();
    }

    playerData* localPlayer = gpGame->getLocalPlayer();
    if (localPlayer) {
        for (int id = g_normalDialogWindow->m_beginId;
             id <= g_normalDialogWindow->m_endId; ++id) {
            g_normalDialogWindow->broadcastMessage(
                MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS, id,
                gpGame->getLocalPlayerGamePos());
        }
    }

    std::vector<widget*> widgets;

    if (dialogInfo.m_textExpansion) {
        widgets.push_back(new type_text_scroller(
            dialogInfo.m_dialogText.c_str(),
            dialogInfo.m_textWidgetX, dialogInfo.m_textWidgetY,
            dialogInfo.m_textWidgetWidth, dialogInfo.m_textWidgetHeight,
            DATA_COMPGEN(0x0065f2ec, normalDialogMediumFont,
                         "medfont.fnt"),
            font::PRIMARY, slider::BROWN));
    } else {
        widgets.push_back(new textWidget(
            dialogInfo.m_textWidgetX, dialogInfo.m_textWidgetY,
            dialogInfo.m_textWidgetWidth, dialogInfo.m_textWidgetHeight,
            dialogInfo.m_dialogText.c_str(),
            DATA_COMPGEN(0x0065f2ec, normalDialogMediumFont,
                         "medfont.fnt"),
            font::PRIMARY, 1, font::CENTER_JUSTIFIED, 0, 8));
    }

    int leftButtonLoc = dialogInfo.m_width / 2 - 74;
    if (leftButtonLoc < 1)
        leftButtonLoc = 1;

    int rightButtonLoc = dialogInfo.m_width / 2 + 8;
    if (rightButtonLoc > dialogInfo.m_width - 66)
        rightButtonLoc = dialogInfo.m_width - 66;
    int centerButtonLoc = (dialogInfo.m_width - 66) / 2;
    int buttonY = dialogInfo.m_height - 62;

    switch (dialogInfo.m_mbType) {
    case NORMAL_DIALOG_YESNO: {
        bitmapBorder* acceptBorder = new bitmapBorder(
            leftButtonLoc, buttonY, 66, 32, 0x7869,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        button* acceptButton = new button(
            leftButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_ACCEPT,
            DATA_COMPGEN(0x00670160, normalDialogOkayButton, "iOkay.def"),
            0, 1, false, KEYCODE_ENTER, 2);
        widgets.push_back(acceptBorder);
        widgets.push_back(acceptButton);

        bitmapBorder* declineBorder = new bitmapBorder(
            rightButtonLoc, buttonY, 66, 32, 0x786a,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        button* declineButton = new button(
            rightButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_DECLINE,
            DATA_COMPGEN(0x00660b04, normalDialogCancelButton,
                         "iCancel.def"),
            0, 1, false, KEYCODE_ESCAPE, 2);
        widgets.push_back(declineBorder);
        widgets.push_back(declineButton);
        break;
    }

    case NORMAL_DIALOG_ORDINAL_3:
    case NORMAL_DIALOG_CHOOSE_OPTIONAL: {
        bitmapBorder* cancelBorder = new bitmapBorder(
            rightButtonLoc, buttonY, 66, 32, 0x7865,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        button* cancelButton = new button(
            rightButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_CANCEL,
            DATA_COMPGEN(0x00660b04, normalDialogCancelButton,
                         "iCancel.def"),
            0, 1, false, KEYCODE_ESCAPE, 2);
        widgets.push_back(cancelBorder);
        widgets.push_back(cancelButton);

        bitmapBorder* okayBorder = new bitmapBorder(
            leftButtonLoc, buttonY, 66, 32, 0x7866,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        button* okayButton = new button(
            leftButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_OK,
            DATA_COMPGEN(0x00670160, normalDialogOkayButton, "iOkay.def"),
            0, 1, false, KEYCODE_ENTER, 2);
        if (dialogInfo.m_mbType == NORMAL_DIALOG_CHOOSE_OPTIONAL)
            okayButton->enable(0);
        widgets.push_back(okayBorder);
        widgets.push_back(okayButton);
        break;
    }

    case NORMAL_DIALOG_DEFAULT:
    case NORMAL_DIALOG_ORDINAL_5: {
        bitmapBorder* okayBorder = new bitmapBorder(
            centerButtonLoc, buttonY, 66, 32, 0x7866,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        button* okayButton = new button(
            centerButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_OK,
            DATA_COMPGEN(0x00670160, normalDialogOkayButton, "iOkay.def"),
            0, 1, false, KEYCODE_ENTER, 2);
        widgets.push_back(okayBorder);
        widgets.push_back(okayButton);
        break;
    }

    case NORMAL_DIALOG_CHOOSE: {
        bitmapBorder* okayBorder = new bitmapBorder(
            centerButtonLoc, buttonY, 66, 32, 0x7866,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        button* okayButton = new button(
            centerButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_OK,
            DATA_COMPGEN(0x00670160, normalDialogOkayButton, "iOkay.def"),
            0, 1, false, KEYCODE_ENTER, 2);
        okayButton->enable(0);
        widgets.push_back(okayBorder);
        widgets.push_back(okayButton);
        break;
    }

    case NORMAL_DIALOG_ORDINAL_6: {
        bitmapBorder* cancelBorder = new bitmapBorder(
            centerButtonLoc, buttonY, 66, 32, 0x7865,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        button* cancelButton = new button(
            centerButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_CANCEL,
            DATA_COMPGEN(0x00660b04, normalDialogCancelButton,
                         "iCancel.def"),
            0, 1, false, KEYCODE_ESCAPE, 2);
        widgets.push_back(cancelBorder);
        widgets.push_back(cancelButton);
        break;
    }
    }

    for (int iconIndex = 0;
         iconIndex < 8
             && dialogInfo.m_icons[iconIndex].m_resource != const_no_resource;
         ++iconIndex) {
        iconWidget* image = new iconWidget(
            dialogInfo.m_icons[iconIndex].m_spriteX,
            dialogInfo.m_icons[iconIndex].m_spriteY,
            dialogInfo.m_icons[iconIndex].m_spriteWidth,
            dialogInfo.m_icons[iconIndex].m_spriteHeight,
            -1, dialogInfo.m_icons[iconIndex].m_spriteName.c_str(),
            dialogInfo.m_icons[iconIndex].m_spriteFrameIndex,
            0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        if (!image) {
            memError();
        }
        widgets.push_back(image);

        if (dialogInfo.m_icons[iconIndex].m_text.length() > 0) {
            textWidget* text = new textWidget(
                dialogInfo.m_icons[iconIndex].m_textX,
                dialogInfo.m_icons[iconIndex].m_textY,
                dialogInfo.m_icons[iconIndex].m_textWidth,
                dialogInfo.m_icons[iconIndex].m_textHeight,
                dialogInfo.m_icons[iconIndex].m_text.c_str(),
                DATA_COMPGEN(0x0065f2f8, normalDialogSmallFont,
                             "smalfont.fnt"),
                font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
            if (!text) {
                memError();
            }
            widgets.push_back(text);
        }

        type_normal_dialog_frame* frame = new type_normal_dialog_frame(
            dialogInfo.m_icons[iconIndex].m_spriteX - 1,
            dialogInfo.m_icons[iconIndex].m_spriteY - 1,
            dialogInfo.m_icons[iconIndex].m_spriteWidth + 2,
            dialogInfo.m_icons[iconIndex].m_spriteHeight + 2,
            0x7809 + iconIndex,
            dialogInfo.m_icons[iconIndex].m_resource,
            dialogInfo.m_icons[iconIndex].m_qualifier);
        frame->setVisible(false);
        widgets.push_back(frame);
    }

    if (dialogInfo.m_special == 1) {
        long textWidth = medFont->LineWidth(
            g_generalText->GetText(GENERAL_TEXT_LEVEL_UP_OR));
        long textHeight = medFont->fs.height;
        long textX = (dialogInfo.m_width - textWidth) / 2;
        long textY = dialogInfo.m_icons[0].m_textY - textHeight;
        textWidget* special = new textWidget(
            textX, textY, textWidth, textHeight,
            g_generalText->GetText(GENERAL_TEXT_LEVEL_UP_OR),
            DATA_COMPGEN(0x0065f2ec, normalDialogMediumFont,
                         "medfont.fnt"),
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
        if (!special) {
            memError();
        }
        widgets.push_back(special);
    }

    for (int widgetIndex = 0; widgetIndex < widgets.size(); ++widgetIndex)
        g_normalDialogWindow->addWidget(widgets[widgetIndex], -1);

    mouseManager::EPointerSet oldSet = gpMouseManager->getSet();
    int oldFrame = gpMouseManager->getFrame();
    gpMouseManager->showPointer(true);
    gpMouseManager->setPointer(0, mouseManager::DEFAULT_SET);

    videoPause();
    if (g_goSolo)
        giDialogTimeout = GameTime::get() + 2000;

    if (dialogInfo.m_mbType == NORMAL_DIALOG_ORDINAL_6
            || dialogInfo.m_mbType == NORMAL_DIALOG_ORDINAL_5) {
        gpWindowManager->doDialog(g_normalDialogWindow, waitHandler, 0);
    } else if (dialogInfo.m_mbType == NORMAL_DIALOG_POPUP) {
        gpWindowManager->doQuickView(g_normalDialogWindow);
    } else {
        gpWindowManager->doDialog(
            g_normalDialogWindow, normalDialogHandler, 0);
    }
    videoResume();

    delete g_normalDialogWindow;
    gpMouseManager->setPointer(oldFrame, oldSet);
    g_normalDialogWindow = saveNormalDialogWindow;

    for (int deleteIndex = 0; deleteIndex < widgets.size(); ++deleteIndex)
        delete widgets[deleteIndex];

    g_normalDialogSelection = saveNormalDialogSelection;
    giNormalDialogMBType = saveNormalDialogType;
}

VA(0x004f7620, 0x66)
DC_ADDRESS(0x0e1b94, 0x62)
MAC_ADDRESS(0x111ba0, 0xc4)
static int waitHandler(message& msg)
{
    gbFunctionComplete = 1;
    pollSound();
    if (msg.id == MESSAGE_WIDGET
            && msg.codeX == widget::WIDGET_DESELECT
            && msg.codeY >= DIALOG_RETURN_CLOSE
            && msg.codeY <= DIALOG_RETURN_OK) {
        gbFunctionComplete = 0;
        gpWindowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
        msg.id = MESSAGE_WIDGET;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// E:\gamedcs\kb.cpp:5909. The Dreamcast supplies the identity, the exact
// parameter list and the eight-icon paging shape. Complete uses 256x128 with
// the text widget at 25,30, the NORMAL_DIALOG_DEFAULT type and the -1
// special, and leaves the two text-widget extents and the expansion flag for
// CalculateNormalDialogSize to fill in. DC records the page index as long i,
// separate from the eight-icon slot index; timeout is stored before the
// geometry.
VA(0x004f7690, 0x312)
DC_ADDRESS(0x0e6cf0, 0x13a)
MAC_ADDRESS(0x1194d8, 0x254)  // anchor-global + dc parameter list
void extendedDialog(const char* text,
                     std::vector<type_dialog_resource>& resources,
                     long x, long y, long timeout)
{
    long i = 0;

    do {
        int count = resources.size() - i;
        if (count > 8)
            count = 8;

        TNormalDialogInfo dialogInfo;
        dialogInfo.m_dialogText = text;
        dialogInfo.m_timeout = timeout;
        dialogInfo.m_x = x;
        dialogInfo.m_y = y;
        dialogInfo.m_width = 256;
        dialogInfo.m_height = 128;
        dialogInfo.m_textWidgetX = 25;
        dialogInfo.m_textWidgetY = 30;
        dialogInfo.m_mbType = NORMAL_DIALOG_DEFAULT;
        dialogInfo.m_special = -1;

        int icon;
        for (icon = 0; icon < count; ++icon) {
            dialogInfo.m_icons[icon].set(static_cast<EGameResource>(resources[i].m_resource) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */, resources[i].m_qualifier);
            ++i;
        }
        // DC 5943 advances the index before set.
        while (icon < 8)
            dialogInfo.m_icons[icon++].set(const_no_resource, -1);

        // Only the first resource page uses the supplied description.
        text = "";
        calculateNormalDialogSize(dialogInfo);
        doNormalDialog(dialogInfo);
    } while (i < resources.size());
}

VA(0x004f79b0, 0x25)
DC_ADDRESS(0x0e6e2c, 0x24)
MAC_ADDRESS(0x11972c, 0x38)  // decorated identity + map-extents arithmetic
unsigned short getMapExtra(int x, int y, int z)
{
    return mapExtra[(z * MAP_HEIGHT + y) * MAP_WIDTH + x];
}

VA(0x004f79e0, 0x24)
DC_ADDRESS(0x0e6e50, 0x64)
MAC_ADDRESS(0x119764, 0x38)  // decorated identity + map-extents arithmetic
unsigned short* getMapExtraPtr(int x, int y, int z)
{
    return &mapExtra[(z * MAP_HEIGHT + y) * MAP_WIDTH + x];
}
