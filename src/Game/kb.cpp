#include "va.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"

#include "kb.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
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

// Initial contents recovered from the pinned Complete image.
DATA(0x0067f558) float diffPercent[5] = { 0.800000011920929f, 1.0f, 1.2999999523162842f, 1.600000023841858f, 2.0f };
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
DATA(0x0067f570) int giHighMemBuffer = 5;
DATA(0x0067f574) bool ColorCyclingEnabled = true;
// The nine town-hall icon definitions, indexed by town::type. Dreamcast
// publishes the shared name townBuildingSpriteNames; townmgr's two readers
// and type_dialog_icon::set here use it.
DATA(0x0067f578) const char* townBuildingSpriteNames[kNumTownTypes] = {
    "HALLCSTL.def", "HALLRAMP.def", "HALLtowr.def", "HALLINFR.def",
    "HALLNECR.def", "HALLDUNG.def", "HALLSTRN.def", "HALLFORT.def",
    "HALLelem.def"
};

// InterpretCommandLine initializes the AI player filter.
DATA(0x006994f0) int giLimitPlayer;

// Retail scalar state; startup initial values come from the pinned image.
// CheckMem sets it beside giHighMemBuffer.
DATA(0x006994ec) int giTotalHighMem;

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
// DoNewGame / DoLoadGame.
DATA(0x00699274) int giNumHumanPlayers;
// Armed by all three retail host paths before they create a DirectPlay
// session. DC DoNewGame/DoLoadGame identifies iMPExtendedType.
// DoNewGame / DoLoadGame.
DATA(0x0069927c) int iMPExtendedType;
// Armed beside the two known multiplayer start flags by Complete's generic
// join path. Its only other retail writes are in the adjacent host flows.
// DoNewGame / DoLoadGame.
DATA(0x00699288) int gbWaitForRemoteReceive;
DATA(0x00699290) int gbNoSound;
DATA(0x006993c0)
int giShowIntro;
DATA(0x006993cc) highScoreManager* gpHighScoreManager;
// Command-line initialization and hotseat handoff.
DATA(0x006993dc) int gbBlackoutPlayer;
// Dreamcast types gMapName as char[260]; retail cannot: gpInputManager, in the
// same compiland, starts 0x100 bytes in and VC6 places a pointer on 4 bytes,
// so the retail array holds 253..256 bytes (256 fills the slot).
// LobbyLaunchConnect copies the selected setup filename here.
DATA(0x006993e0) char gMapName[256];
// DoNewGame / DoLoadGame.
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

// Dreamcast publishes mainBack. SoD adds a second, game-selection backdrop
// beside it (the /Od SoD 3.1 build has it too); only kb.cpp names either.
// The second is an external definition like the first, not a file static:
// as a static it costs VC6 8 expression keys more ahead of oldmain's
// restart arm, and the first playerData array copy there is
// `[eax + ebx]` in Complete and in optimized SoD 3.1 only with the lower
// count (the pointer's key 0xbfa, in 0xbf7..0xbff; as a static 0xc02 and
// `[ebx + eax]`). Name ours.
DATA(0x00699514)
Bitmap16Bit* mainBack = NULL;
DATA(0x00699518)
Bitmap16Bit* g_gameSelectBack = NULL;
DATA(0x0069951c) bool bDefeatedAllPlayers = false;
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
// Dead in retail (never used; confirmed in Complete): retail keeps the cell,
// and no code reads or writes it.
// No retail reference. Dreamcast has gbSkipIntro, gbDoMemCheck, gbAllBlack
// here; gbAllBlack is the referenced cell behind it, and the one next to it
// in Dreamcast's order is gbDoMemCheck (the alternative, gbSkipIntro, is
// then retail's initialized 0x67f56c; see there).
DATA(0x00699534) int gbDoMemCheck = 0;
// Dreamcast's gbAllBlack: retail reads this cell in drawShroud,
// UpdateRadar, CompleteDraw, UpdBottomView, the locator updates and
// game::ShowComputerScreen; Dreamcast's gbSkipIntro and gbDoMemCheck have no
// reference at all.
DATA(0x00699538) int gbAllBlack = 0;
// DoNewGame / DoLoadGame.
DATA(0x0069953c)
int gbDirectConnect = 0;
DATA(0x00699540) int gbInCombat = 0;
// StartLocalPlayerTurn timestamps the music switch.
DATA(0x00699544) unsigned long giForceSwitchMusic = 0;
DATA(0x00699548) int gAdvDisposeLevel = 0;
// The network-session latch: it prevents local window deactivation from
// pausing a live network game.
// StartLocalPlayerTurn and remote message paths.
DATA(0x0069954c)
int gbRemoteOn = 0;
// These adjacent PC bytes are the packed counterparts of Dreamcast's bool
// gbMPlayer/gbMPlayerHost pair. TestIfLobbyLaunched and HandleMPlayerLaunch
// independently distinguish their roles.
DATA(0x00699550) bool gbMPlayer = false;
DATA(0x00699551) bool gbMPlayerHost = false;
DATA(0x00699554) int giThisGamePos = 0;
// oldmain sets it before entering the adventure loop.
DATA(0x00699558)
int gbGameInitialized = 0;
DATA(0x0069955c) int gbShowHighScore = 0;
// ProcessDeselect drops/restores environment sounds around overview.
DATA(0x00699560) int gbLowMemory = 0;
// Dead in retail (never used; confirmed in Complete): retail keeps the two
// cells, and no code reads or writes them.
// No retail reference. Dreamcast has giHighMemBuffer, gLowPage and
// gbLowPageGrabbed between gbLowMemory and loadBar; Complete initializes
// giHighMemBuffer (retail .data 0x67f570 = 5, read by the sound and event
// code), which leaves these two here.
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
// The re-entrancy latch PollSound holds while it runs; retail .bss
// 0x699578, kb.obj's own.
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
DATA(0x00699580)
int bEarlySetupDone = 0;
DATA(0x00699584)
static int g_runStartEventsOnEntry = 0;
DATA(0x00699588)
int giNormalDialogStart = 0;

// type_dialog_icon::set's two Dreamcast min calls and retail's equality exit
// use the same text-column clamp.
static const int g_dialogIconMaxTextWidth = 110;

// CalculateNormalDialogSize lays out at most two rows of four icons.
// Retail dispatches centring through four cases on each row's icon count.
static const int g_dialogIconMaxRows = 2;

// The Mac campaign paths retain this no-argument helper at 0x10e810.
// Complete expands its fixed VideoOpen call at each source site.
// SoD gives this definition an incremental jump to 0x58ae70.
MAC_ADDRESS(0x10e810, 0x40)
void openCampaignVideo()
{
    // The /Od SoD 3.1 build (0x58ae70) keeps the origin in two constant
    // locals (0, 370); Complete opens the video at the top (retail
    // +0x484 pushes 0).
    const int x = 0;
    const int y = 370;
    VideoOpen(33, x, y, 800, 600, 1, false, true);
}

VA(0x004ed230, 0x6A)
DC_ADDRESS(0x0df160, 0x7c)
MAC_ADDRESS(0x10e850, 0xb8)
OD_ADDRESS(0x58aec0, 0x86)
DC_LOC(240, 8)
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

VA(0x004ed2a0, 0xA7)
DC_ADDRESS(0x0df1dc, 0x4a)
MAC_ADDRESS(0x10e908, 0x90)
OD_ADDRESS(0x58af70, 0x69)
DC_LOC(252, 15)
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
}

VA(0x004ed350, 0xF3)
DC_ADDRESS(0x0df228, 0x7c)
MAC_ADDRESS(0x10e998, 0xd8)
OD_ADDRESS(0x58b000, 0xa4)
DC_LOC(269, 20)
void ShowProgressBar()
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
                        gpWindowManager->screenBitmap, 0, 0, false);
        DrawProgressCount();
        gpWindowManager->UpdateScreen();
    }
}

VA(0x004ed450, 0x3D)
DC_ADDRESS(0x0df2a4, 0x8c)
MAC_ADDRESS(0x10ea70, 0x80)
OD_ADDRESS(0x58b0d0, 0x5d)
DC_LOC(292, 11)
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

// The colour-cycle type that takes the fast delay beside combat's (1);
// nothing in Complete stores it.
static const int kFastCycleType = 3;

// Dead in retail (never read; SoD 3.1 /Od 0x58b150, unconfirmed in Complete):
// the named delays' storage and the unused 300 ms one. The early return is
// /Od's form.
VA(0x004ed490, 0x1B5)
DC_ADDRESS(0x0df330, 0x1b4)
MAC_ADDRESS(0x10eaf0, 0x1e0)
OD_ADDRESS(0x58b150, 0x22d)
DC_LOC(318, 81)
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
    if (GameTime::IsPast(glTimers[7])) {
        if (giCycleType == 1 || giCycleType == kFastCycleType)
            glTimers[7] = GameTime::Get() + fastCycleDelay;
        else
            glTimers[7] = GameTime::Get() + slowCycleDelay;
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
        glTimers[5] = GameTime::Get() + remotePollDelay;
        PollRemote();
        g_turnDuration.CheckForWarning();
    }
    gbInPollSound = 0;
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
//   0x45e250  campaignmusic  InitializeCampaignMusicTraitsTable (cmpmusic.txt); no
//             Dreamcast row.
// The remaining declarations below are the ordinary free functions whose
// bodies are claimed elsewhere but whose owner headers carry them only as
// CODEVIEW comments.
bool InitializeRandomTavernText();
bool initialize_creature_bank_traits();
bool InitializeCreatureGeneratorNames();
void InitializeAdvObjectTypeTraitsTable();
bool InitializeExtraInfoText();
bool InitializeHeroSpecificAbilitiesTable();
bool InitializeCampaignMusicTraitsTable();
static int InterpretCommandLine();
// DC InitMainClasses is (static); EarlySetup calls it before its body.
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

// Source-static helpers defined later in CodeView order.
static bool LoadGameData();
static void InitVars();
static int CheckMem();

VA(0x004edb40, 0x256)
DC_ADDRESS(0x0df4e4, 0x1ec)
MAC_ADDRESS(0x10ecd0, 0x1ac)
OD_ADDRESS(0x58b6e0, 0x3b5)
DC_LOC(431, 39)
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

// Inlined at its single call site, ShutDown (the
// Dreamcast keeps it out of line). The delete order is the Dreamcast's
// statement order exactly; combatManager and advManager have
// compiler-generated destructors, soundManager's is the header inline, and
// the window, input, town and executive managers plus the AI turn driver
// are trivially destructible.
DC_ADDRESS(0x0df6d0, 0x170)
MAC_ADDRESS(0x10ee7c, 0x248)
DC_LOC(481, 62)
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

// The WinCE body reduces to exit(0), but the two
// parameter names and SetupCDRom call sites survive in CodeView. Retail's
// corresponding paths inline the Win32 MessageBoxA body and then exit.
DC_ADDRESS(0x0df840, 0x12)
MAC_ADDRESS(0x10f0c4, 0x30)
DC_LOC(553, 4)
static void EarlyShutdown(const char* cTitle, const char* cBody)
{
    MessageBoxA(hwndApp, cBody, cTitle, MB_ICONHAND);
    exit(0);
}

// This is source-static in CodeView and retail has no
// standalone body: VC6 /Ob2 folds it into oldmain at +0xd7..+0x245. Keep the
// helper real so its source boundary participates in the inliner naturally.
DC_ADDRESS(0x0df854, 0xc6)
MAC_ADDRESS(0x10f0f4, 0x158)
DC_LOC(580, 50)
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
            DATA_COMPGEN(0x0067f728, oldMainStartupError, "\xc6\xf4\xb6\xaf\xb3\xf6\xb4\xed"),
            (*GameText)[GENERAL_TEXT_GAME_DIRECTORY_CHANGE_ERROR]);
        exit(0);

    case CD_ROM_DATA_FILES_MISSING:
        EarlyShutdown(
            DATA_COMPGEN(0x0067f728, oldMainStartupError, "\xc6\xf4\xb6\xaf\xb3\xf6\xb4\xed"),
            (*GameText)[GENERAL_TEXT_GAME_DATA_NOT_FOUND]);
        exit(0);
    }

    gbNoSound = oldNoSound;
}

// WinMain's first gate, and the Dreamcast line program matches it row for
// row: the once-only latch, the log directory, the twelve
// manager singletons, the desktop probe, the preferences round trip, the
// resource archive, the whole game-data table run, the AI tables and the
// command line - then, only if the command line asked for a game, the CD
// probe, the video and sound archives, the click sample and the process
// variable reset.  Complete adds the object-type loader before
// AI_initialize and expands both LoadGameData and InitVars in place.
// The guard at 0x4ed9df is `jne +0x70` in LINK's bytes, as compiled here;
// the pinned GOG image makes it `jmp` after linking (no-CD edit,
// config/retail/post-link-edits.tsv), and the target is LINK's bytes.
// The two CD scans are for (i = 0; 1; i++) loops whose bodies test the
// bound, which SoD 3.1 /Od 0x58b5e0 shows (increment block, then the
// constant-true test) and Complete compiles to the same bytes as the
// earlier head-tested while(1) spelling. The body opens with Dreamcast's
// logFile.InitLogFile() (kb.cpp:648), an empty member SoD still calls at
// 0x58b419.
// The installed-game hook belongs to a separate source unit: keeping its
// empty body here incorrectly eliminates retail's call.
VA(0x004ed650, 0x4E8)
DC_ADDRESS(0x0df91c, 0x11e)
MAC_ADDRESS(0x10f24c, 0x208)  // anchor-caller (kbwin WinMain) + dc-order-map
DC_LOC(645, 73)
int EarlySetup()
{
    bool desktopOk;
    ResourceManager::t_open_errors openResult;
    int i;

    logFile.InitLogFile();
    if (bEarlySetupDone)
        return 0;
    initLogFile(DATA_COMPGEN(0x0067f690, logDirectory, ".\\"));
    InitMainClasses();
    desktopOk = GetDesktopInfo();
    ReadPrefs();
    if (!gConfig.wc.bFullScreen && !desktopOk) {
        gConfig.wc.bFullScreen = 1;
        WritePrefs();
    }
    ResourceManager::SetPath(
        DATA_COMPGEN(0x00677d88, dataDirectoryPrefix, ".\\DATA\\"));
    if (!ResourceManager::Open(true, true, &openResult)) {
        if (openResult == ResourceManager::openErrorRequiredArchive)
            ShutDown(DATA_COMPGEN(0x0067f64c, filesMissingMessage,
                "\xce\xb4\xd5\xd2\xb5\xbd\xcb\xf9\xd0\xe8\xb5\xc4\xc4\xa7\xb7\xa8\xc3\xc5\xd6\xae\xd3\xa2\xd0\xdb\xce\xde\xb5\xd0III\xce\xc4\xbc\xfe\xa1\xa3"
                "\xc7\xeb\xd6\xd8\xd0\xc2\xb0\xb2\xd7\xb0\xc4\xa7\xb7\xa8\xc3\xc5\xd6\xae\xd3\xa2\xd0\xdb\xce\xde\xb5\xd0III\xa1\xa3"));
        else
            ShutDown(DATA_COMPGEN(0x0067f614, resourcesUnavailableMessage,
                "\xb2\xbb\xc4\xdc\xb3\xf5\xca\xbc\xbb\xaf\xd7\xca\xd4\xb4 - "
                "\xbf\xc9\xc4\xdc\xb4\xc5\xc5\xcc\xd3\xd0\xce\xca\xcc\xe2\xa1\xa3"));
    }
    if (!LoadGameData())
        ShutDown(DATA_COMPGEN(0x0067f5fc, remoteInitializationFailed,
            "\xb3\xf5\xca\xbc\xbb\xaf\xca\xa7\xb0\xdc\xa3\xa1"));
    gpGame->worldMap.loadObjectTypeTemplates();
    AI_initialize();
    if (!InterpretCommandLine())
        return 1;
    g_cdRomErr = SetupCDDrive();
    if (!LoadAnimHeaders())
        ShutDown(DATA_COMPGEN(0x0067f614, resourcesUnavailableMessage,
            "\xb2\xbb\xc4\xdc\xb3\xf5\xca\xbc\xbb\xaf\xd7\xca\xd4\xb4 - "
            "\xbf\xc9\xc4\xdc\xb4\xc5\xc5\xcc\xd3\xd0\xce\xca\xcc\xe2\xa1\xa3"));
    if (!LoadSoundHeaders())
        ShutDown(DATA_COMPGEN(0x0067f614, resourcesUnavailableMessage,
            "\xb2\xbb\xc4\xdc\xb3\xf5\xca\xbc\xbb\xaf\xd7\xca\xd4\xb4 - "
            "\xbf\xc9\xc4\xdc\xb4\xc5\xc5\xcc\xd3\xd0\xce\xca\xcc\xe2\xa1\xa3"));
    if (!g_cdRomErr) {
        for (i = 0; 1; i++) {
            if (i >= numAnim) {
                for (i = 0; 1; i++) {
                    if (i >= numAnim) {
                        g_cdRomErr = CD_ROM_RESTORATION_OF_ERATHIA_DISC;
                        break;
                    }
                    if (!stricmp(AnimHeader[i].filename,
                                 DATA_COMPGEN(0x0067f5e0, expansionOneVideoName,
                                     "h3abab1.smk"))) {
                        g_cdRomErr = CD_ROM_ARMAGEDDONS_BLADE_DISC;
                        break;
                    }
                }
                break;
            }
            if (!stricmp(AnimHeader[i].filename,
                         DATA_COMPGEN(0x0067f5ec, expansionTwoVideoName,
                             "h3x2_rne1.smk")))
                break;
        }
    }

    button::click_sample = ResourceManager::GetSample(
        DATA_COMPGEN(0x0067f5d4, buttonClickSampleName, "button.wav"));
    InitVars();
    bEarlySetupDone = 1;
    return 1;
}

VA(0x004edda0, 0x407)
DC_ADDRESS(0x0dfa3c, 0x520)
MAC_ADDRESS(0x10f454, 0x430)
OD_ADDRESS(0x58bb90, 0x5c8)
DC_LOC(722, 90)
void CreditsWait()
{
    // Dead in retail (never read; SoD 3.1 /Od 0x58bba9, unconfirmed in
    // Complete): the scroll step, the panel rectangle and a sixth constant
    // kept as locals, a second zeroed counter and a flag set once (the
    // last three names ours).
    const int speed = 2;
    const int panelX = 460;
    const int panelY = 10;
    const int panelWidth = 328;
    const int panelHeight = 580;
    const int unused60 = 60;
    message msg;
    font* CreditsFont = ResourceManager::GetFont("Credits.fnt");
    int done = 0;
    int textHeight = CreditsFont->LineLength(Credits[0], 328)
        * CreditsFont->fs.height;
    Bitmap16Bit* credits;
    Bitmap16Bit* background;
    int yOffset = 0;
    int startOffset = 580;
    int endOffset = 0;
    int unusedCount = 0;
    bool unusedFlag = true;
    background = new Bitmap16Bit(328, 580);
    if (!background)
        MemError();
    gpWindowManager->screenBitmap->Draw(
        460, 10, gpWindowManager->screenBitmap->GetWidth(),
        gpWindowManager->screenBitmap->GetHeight(), background->GetMap(0, 0),
        0, 0, background->GetWidth(), background->GetHeight(),
        background->GetPitch(), true);
    credits = new Bitmap16Bit(328, textHeight + CreditsFont->fs.height);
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
                             gpWindowManager->screenBitmap->GetMap(0, 0), 460,
                             10, gpWindowManager->screenBitmap->GetWidth(),
                             gpWindowManager->screenBitmap->GetHeight(),
                             gpWindowManager->screenBitmap->GetPitch(), false);
            if (startOffset) {
                startOffset -= 2;
                int top = startOffset + 10;
                credits->Draw(0, 0, 328, 580 - startOffset,
                              gpWindowManager->screenBitmap->GetMap(0, 0), 460,
                              top, gpWindowManager->screenBitmap->GetWidth(),
                              gpWindowManager->screenBitmap->GetHeight(),
                              gpWindowManager->screenBitmap->GetPitch(), true);
            } else if (yOffset < textHeight - 580) {
                yOffset += 2;
                credits->Draw(0, yOffset, 328, 580,
                              gpWindowManager->screenBitmap->GetMap(0, 0), 460,
                              10, gpWindowManager->screenBitmap->GetWidth(),
                              gpWindowManager->screenBitmap->GetHeight(),
                              gpWindowManager->screenBitmap->GetPitch(), true);
            } else if (endOffset <= 580) {
                yOffset += 2;
                // The remaining height is advanced inside the argument list:
                // SoD 3.1 /Od 0x58bf5e adds the step between the GetMap call
                // and the push of 580 - endOffset.
                credits->Draw(0, yOffset, 328, 580 - (endOffset += 2),
                              gpWindowManager->screenBitmap->GetMap(0, 0), 460,
                              10, gpWindowManager->screenBitmap->GetWidth(),
                              gpWindowManager->screenBitmap->GetHeight(),
                              gpWindowManager->screenBitmap->GetPitch(), true);
                if (endOffset > 145)
                    smallFont->DrawBoundedString(
                        Credits[1], gpWindowManager->screenBitmap, 460, 10,
                        328, 580, font::CHAT, font::BOTTOM_JUSTIFIED, -1);
            } else {
                done = 1;
            }
            gpWindowManager->UpdateScreen(460, 10, 328, 580);
            VideoDrawRects();
        }
    }

    delete credits;
    delete background;
    ResourceManager::Dispose(CreditsFont);
}

// Dreamcast exposes this source boundary and its
// five statement rows; Complete expands it into oldmain's credits arm.  The
// first Draw lowers inline while the later identical Draw reaches the
// compiler-emitted forwarding wrapper, exactly the kind of site-specific
// /Ob2 decision that must remain expressed as one source-level operation.
DC_ADDRESS(0x0dff5c, 0x86)
MAC_ADDRESS(0x10f884, 0xdc)
DC_LOC(814, 10)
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

// External linkage: retail links it in source order before LostGame
// (0x4ee1b0); a file-static body would follow its first caller.
VA(0x004ee1b0, 0xF6)
MAC_ADDRESS(0x10f960, 0x19c)
OD_ADDRESS(0x58c390, 0x146)
void playFramedVideo(int videoId, const char* frameName)
{
    // The /Od SoD 3.1 body (0x58c390) constructs one message up front and
    // assigns each event to it; the loop tests the exit flag first.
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

VA(0x004ee2b0, 0x121)
DC_ADDRESS(0x0dffe4, 0x174)
MAC_ADDRESS(0x10fafc, 0x1a4)
OD_ADDRESS(0x58c530, 0x180)
DC_LOC(879, 68)
void LostGame()
{
    // The /Od SoD 3.1 body (0x58c530) has playFramedVideo's message and
    // loop shape.
    bool done = false;
    message msg;
    VideoOpen(34, 0, 0, 0, 0, 0, true, true);
    gpSoundManager->StartMP3("UltimateLose", 1, true);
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
    gpWindowManager->FadeScreen(1, 4, false);
    int status;
    do {
        gpSoundManager->service_sounds();
        Sleep(100);
        // Complete calls the Miles stream-status import here (Mac calls
        // MusicPlaying).
        status = AIL_stream_status(MP3stream);
    } while (MP3stream && !done && status == SMP_PLAYING);
}

// Complete's front-end keeps these process globals beside the multiplayer
// setup state. Their declarations live with their owning/domain headers;
// gbDirectConnect and gbGameInitialized (in the explicit-zero tail above)
// are only referenced by oldmain in retail, but Dreamcast publishes both,
// as it does gcWinText and giSetupGameType.
// oldmain's own scenario-summary scratch: the only retail reference to
// this .bss cell is the sprintf that formats general text row 116 with
// the finished game's turn number. The extent is NOT proven - nothing
// else in the image touches the 0x12c bytes up to gpSoundManager's
// neighbour - so the declared width is a placeholder, not a claim.
// oldmain formats the completed game turn count.
DATA(0x00699294)
char gcWinText[300];

// Dreamcast CodeView marks these menu helpers source-static.  Complete's
// VC6 build expands DoNewGame and DoLoadGame into oldmain but retains the
// three modal leaf helpers below as real functions.  Keep the source
// boundaries and let /Ob2 make that per-caller decision.
// oldmain writes 2 to giEndSequence after a campaign map has already
// been scored. The ordinary defeat and victory paths write 0 and 1.
const int g_gameResultCampaignMapScored = 2;

// remote.cpp owns the body (0x51d900); declared here rather than in
// remote.h so oldmain's one call site adds no declarator to the header's
// include closure. advmgr.cpp owns SaveGame (E:\gamedcs\advmgr.cpp:9693)
// and ShowCongrats is defined further down this file; both are declared
// locally for the same reason.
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

// Original DoCampaignWindow, DC kb.cpp:1962, dc 0xe15b0. DC's older build
// returns int and records a lowered byte newGame; the /Od SoD 3.1 body
// (0x58e000, with the campaign-set parameter) returns bool, and its callers
// mask the result. Oldmain1732/1744 call this operation: the first tests its
// result, the second discards it. Complete expands both calls and adds a campaign
// set to the window constructor; the overload's second parameter is inferred
// from those retail arguments. Keep the two modal-object lifetimes here.
// Mac 0x10fd08 returns zero on chooser cancellation; 0x10fd44 retries
// only a cancelled brief and otherwise returns one. These direct exits give
// the campaign-set front end below retail's 30 blocks and 44 calls; a common
// recomputed return adds two comparison blocks. An int/byte return is flat.
MAC_ADDRESS(0x10fca0, 0xc8)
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
    // Dead in retail (never reached; SoD 3.1 /Od 0x58e0d5, confirmed in
    // Complete): the loop never falls out.
    return gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL;
}

// E:\gamedcs\kb.cpp:962. Dreamcast proves the menu/helper boundaries,
// playerSave lifetime, and TTownType alignment[kNumPlayers]; retail fixes the Complete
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
// Restart progress (2026-10-25 replay): retail calls DrawProgressCount from
// four of the five IncProgressBar expansions (the restart, campaign, plain
// and first final one). That needs 10..12 more depth-1 candidates after the
// runGame ShowProgressBar, or this caller at cb ~2400 (ours 2951). Mac's
// tail calls and DC 1583..1754 add no accessor or helper call there, and the
// fields read in that tail have no inline accessors; still unidentified.
// 2026-11-28 bounds: the first restart IncProgressBar (trace site 102) sees
// budget 3444 with 24 root candidates left, a nested budget of 140 against
// DrawProgressCount's cb 99. Retail refuses it, so it had either at least 35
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
// temps). Diagnostic `#pragma auto_inline(off)` before DrawProgressCount
// reaches 92.5800% without the numerator local and 93.0900% with it (not
// committable): the restart IncProgressBar expansions of DrawProgressCount
// (trace sites 103, 117, 122, 127) are the budget loss, and the zero-register
// Draw pattern is independent of them. The solver's fits need root cb
// 2398..2447 (ours 2951) or eleven free candidate sites that no DC or Mac
// call evidence identifies.
// 2026-12-03 lane G: a DrawProgressCount cost of 166..173 (ours 99) alone
// reproduces retail's four restart refusals and the fifth expansion
// (`predict-inline --cost`), but the saved budget then expands the second
// ShowProgressBar's GetMap, which retail calls; no byte-identical heavier
// DrawProgressCount spelling is known. DC 240..247 shows only the guard,
// the loop and the Draw row. The existing t_campaign_state::getCurrentScenario()
// at the runGame map-score test is 89.13 -> 89.07%, so that site stays a
// direct read (placeCrossoverHeroes takes the helper, byte-flat).
// 2026-12-03 solver window: the eleven free sites must fall after the
// scored-map ShowProgressBar and before the scoring path's ~string (retail
// expands that _Tidy). Every call there matches retail, Mac and DC 1557..1690,
// and no header accessor covers a field this source reads there directly.
// 2026-12-06 logic recovery (DC 1587/1668 and 1742..1755, retail +0x19ae
// and +0x184e): the scored-campaign arm jumps straight into the game-over
// cleanup (no campaignScored flag), and only the non-congratulations arm
// retries on the dialog result; the old shape let a custom campaign's
// congratulations retry on a stale dialog result. 89.05 -> 88.42%: retail
// keeps the two `goto runGame` tails apart where VC6 merges ours.
// 2026-12-07 state oracle: real C2 at root cost 2408 gives 96.10, 2432
// 94.07, 2457 92.40; 2821..2965 all 89.18 (this body 2941).
// 2026-12-10 (/Od SoD 3.1 build, 0x58c710): the campaign paths read
// t_campaign_state through get_scenario_id/getCurrentCampaign/get_bonus_choice/
// get_scenario, the restart arm asks the header for the start option's
// player in one call, the map-score test declares both indices (the
// campaign's unused) and the quick-combat message is a call temporary:
// 89.18 -> 91.36%, with one more DrawProgressCount call kept as in
// retail; three expansions remain. Flat there: the bink ratios
// through one numerator and a limit local, unused declared at its loop,
// alignment ahead of the copy counter, legal_alignments first, both
// loops' bool exit flags, the tutorial NewMap failure arm first. Not
// retail: the /Od case order (restart before high score and credits)
// 84.25; `gbInCampaign = gbGameOver = 0` flat and not kept. The lobby
// test's else arm deletes pDPlay without a guard of its own, as there
// (91.36 -> 91.41%).
// Conclusion (2026-12-10): with these, the /Od callee list equals ours
// (odbuild compare: only the Complete-only intro playFramedVideo, the arm
// order and the older /Od DoSinglePlayerWindow differ), and DoNewGame,
// DoLoadGame, SetupCDRom and the progress-bar helpers are byte-equal at
// /Od. The oracle still wants root cb 2859..2892 (ours 2985), 2 free
// sites between lines ~1331 and ~1484, or DrawProgressCount +8..+11; the
// /Od body pins everything but tuple-only syntax there, so the remaining
// gap is Complete-only source the /Od build cannot show.
// 2026-12-11 declaration types (they change convert tuples, not /Od code):
// of this body's 43 convert-bearing statements, the literal arguments'
// second converts are pinned `const char*` by Dreamcast and HD Android for
// ShutDown, GetPalette, GetPalette24, GetFont, GetBitmap16, launch_sample
// and StartMP3; base-pointer converts by HD's Dispose/AddManager/
// RemoveManager/TransmitRemoteData; the integer ones by field layout and
// /Od. NewMap's `char*` (2985 -> 2983) was taken from DC/HD names of its
// single-string predecessor; the wrapper itself is `const char*` in the
// /Od SoD 3.1 build (`PBD0`) and is declared so again (lane FS, 2026-12-12:
// byte-flat in game, kb and singleselectionwindow once game is delinked).
// Unbacked `char*` for playFramedVideo (-2) and a non-const
// completeCurrentMap (-1) reach 2980; real C2 is 91.16 over 2960..2990,
// so types cannot supply the ~95..125 tuples.
// 2026-12-11 free sites: the solver also fits 2 more cb <= 40 root sites
// anywhere after the restart arm's last IncProgressBar. Diagnostic inline
// setters there (not source): two for the colorCyclingOn stores 93.22%
// (the plain restart expansion still takes DrawProgressCount at budget
// 99 = cb 99), adding gbGameInitialized 94.76% (all five refused; retail
// expands the last). Either way an ebx/edi swap of the 0/1 constants
// from the main-menu loop (:1195) on remains. No native source has an
// accessor there: /Od SoD 3.1 writes every field after the restart arm
// directly while keeping each inline call, and Dreamcast and Mac read
// the same fields directly.
// 2026-12-11 the menu loop's 0/1 registers: from the backdrop Draw on,
// retail keeps the zero in edi and the one in ebx, while ours swaps them.
// The Draw block's own temporaries are equal on both sides
// ([eax+0x2c]/[eax+0x28] in edi, [eax+0x24] in ebx), so the zero chooses
// between two free registers after them. No globally colored group covers
// those constants there; the t0 constant groups that C2 colors last only
// span the startup (b2..b22), the restart arm (b12, b91..b109) and the
// tail. color-trace --probe over all 202 decisions finds no single
// decision that does it: best k=122 (the Draw's [eax+0x2c] temporary)
// at 92.06, k=111 92.04, all improving ones together 91.78. The priority,
// rotate and handles knobs give at most 91.41. The /Od body writes the
// loop's statements and constants as ours (Draw ... 0, 0, false;
// SetPointer(0, DEFAULT_SET); colorCyclingOn = 1; the lobby block's
// g_runStartEventsOnEntry = 1), and so do Mac and Dreamcast.
// 2026-12-11 lane OM: the callees oldmain expands and the kb ones it
// retains now equal their /Od SoD 3.1 bodies (DoCampaignWindow's bool,
// openCampaignVideo's origin locals, getStartOptionPlayer's direct index,
// the DoMultiPlayerWindow and PickLoadGame switches, LostGame and
// playFramedVideo's message and loop, ShowCongrats, ShutDown), except the
// large CreditsWait/CongratsWait and NormalDialog's Complete frame size:
// 91.16 -> 92.85 through candidate costs alone.
// The oracle then wants root cb 2870..2885 (ours 2983), DrawProgressCount
// +6..+9, or 2 free candidate sites anywhere after the restart arm's
// closing IncProgressBar pair; DrawProgressCount at 107 gives retail's call
// sites exactly and 95.86, and that state's bytes are the same as before
// these callee fixes. There the residue is constant caching, not inlining:
// retail keeps 0 in EDI and 1 in EBX in the menu loop (EBX loaded on both
// edges of the QUIT test, so the colorCyclingOn store uses it), -1 and 1 in
// EBX/ESI later, and is 0x2b bytes longer; ours keeps 0 in EBX and 1 in EDI.
// No knob reaches it at that state: color best single 97.04 (all improving
// 96.01), priority 96.19, handles 96.11 (+27..+38), rotate 95.89, bins
// 95.88, phase flat; the constant-to-register caching decision is not
// hooked (docs/vc6/decision-forcing.md). Not retail there: SoD's arm order
// (restart first) 89.43, `gbInCampaign = gbGameOver = 0` 95.85.
// 2026-12-11 lane OM, round 2: with t_campaign_state::get_file_name a
// header inline as in SoD 3.1 (its body is charged at both call sites
// though retail still calls it), 92.60 -> 93.22 and every inline decision
// gives retail's call counts; only the restart arm is off by one site
// (ours expands DrawProgressCount in the plain arm's IncProgressBar,
// retail in the last final one). Real C2 at root cb 2948..2954 (ours
// 2983) places it as retail and gives 95.86, the same bytes as the forced
// state above, so the constant-caching residue stands. Its input is now
// traced (HOMM3_VC6_CONST_TRACE, docs/vc6/state-oracle.md): the 1 pseudo
// has 70 uses and is not a global coloring group, so the per-region
// choice is made by a later pass, still unhooked.
// 2026-12-11 lane OM, round 4 (braces): a braced body costs two tuples
// more than an unbraced one (open/close). Dreamcast's line positions put
// braces where ours has them (lobby then/else 1029/1031/1033, LostGame
// 1678/1680, the scored-campaign DoCampaignWindow 1743/1745) and on one
// body ours leaves bare (the player Init loop: 1021..1022 gap, `}` row
// 1024); the unbraced ifs ours has are unbraced there too (1014/1015,
// 1017/1018, 972/973, 1009/1010). Its Allman layout braces single
// statements freely, so the evidence adds tuples rather than removing the
// ~30 the inline placement wants; nothing applied.
// 2026-12-11 lane OM3 (inline placement solved in the model): a replay of
// C2's budget rule over the traced site tree reproduces all 183 budgets
// and gives retail's sites (the forced-2950 trace) for exactly these
// single edits: root cb 2944..2959; DrawProgressCount 101..102;
// IncProgressBar 80..83; one more charged (call-free or kept-call)
// candidate of 48..78 anywhere before the plain arm's IncProgressBar
// (or a free one between the closing pair); GetMap 69..84; any callee
// before that point 48..78 dearer. `if (progDots == NULL) return;` in
// DrawProgressCount (101; with the same guard in IncProgressBar, 70,
// still inside) is real C2 95.86 with retail's five DrawProgressCount
// decisions and kb's other 61 functions exact, but it is a cost-only
// spelling: Dreamcast's 241/242 rows and the /Od guard
// (`cmp; jne; jmp`) cannot tell it from `!progDots`, so it is not applied
// until it completes the function. Not reaching: `0, 0` or `FALSE` for
// the Draw's bools (folded, 99), a braced guard (100, and /Od's
// early-return jumps rule it out), get_file_name spelled through a
// temporary (57) or a named copy (77; 97 needed).
// `gbInCampaign = gbGameOver = 0` is not SoD's statement either: the /Od
// build reads the int back as a byte (`mov cl, byte ptr [gbGameOver]`),
// a char-typed gbInCampaign there, while Complete's bool gives `setne`.
// The constant-caching residue at 95.86: retail gives EBX to the 1 in the
// menu loop and in DoNewGame's tutorial setup (`mov cl, bl`, byte stores
// of bl), ours to the 0 (menu loop) and -1 (tutorial strlen); retail
// also leaves more 0/-1 operands as immediates (89/22 `push` against our
// 72/16). Forcing the Draw's [eax+0x2c] temporary (k=113) to EBX gives
// 97.04 (the 0 then takes EDI, the 1 ESI). A store of 1 placed ahead of
// `command = -1` (so 1 is the first constant met) changes nothing there,
// so first-use key order does not decide it. HOMM3_VC6_COVER_SEQ over
// the replay overflows its 2M-hit buffer unless the 161 hottest entries
// are dropped; with them dropped the post-coloring order is 0x32467,
// 0x31ae7, 0x31e76, 0x335b0 (one call each), the pass still unnamed.
// 2026-12-11 lane OM4 (at the 95.86 state): there is no post-coloring
// pass. 0x31ae7 is the scratch fix-up for opcodes needing one, 0x31e76
// the stack layout. The cached constants are split pieces of each
// constant's live range, colored by the global driver like any group
// (regalloc.md "Cached constants are split pieces"; COLOR_DUMP names
// them): in the menu loop the zero is a 90-use piece (k=181, priority
// -344, weight 116) that finds only EBX free (k=179/180, DoLoadGame's
// 6 and 0x68 in ESI/EDI, were colored just before), and the 1
// is a 25-use piece first deferred at weight -6, then colored EDI at +6
// (k=192). Retail's 0 in EDI needs a smaller zero piece or one colored
// before 6/0x68: retail keeps the game-over arm's zeros as immediates
// (push 0) and caches 0x7801 in ESI there, ours caches the zero. Weights
// and priorities scale with loop depth (2^depth); ours puts the runGame
// head and game-over arm at depth 3 (the goto cycle), the MainLoop part
// at 2, the inlined DoCampaignWindow loop at 4. Forcing depths there
// (DEPTH_SET, 54 combinations) peaks at 96.88 (runGame head 1, rest
// unchanged) and gives retail's four `mov esi, 0x7801`, as does forcing
// k=113 (97.04); nothing tried reaches 100, so the residue is still a
// whole-function coloring order, with the source cause open (an IL
// difference that changes loop nesting, block factors or a constant's
// use set without changing an instruction). Retail also keeps both
// `gbGameOver = 0; g_runStartEventsOnEntry = 1; goto runGame` tails
// (+0x1735, +0x1860, each `xor edi, edi; jmp`), where ours tail-merges
// the first into the second: a consequence of the register choice.
// 2026-12-11 lane OM5: the menu arms that go back to the menu (DoNewGame
// or DoLoadGame refused, high scores, credits) jump to the top of the loop
// body, past the `!unused` test, in all three native bodies: /Od SoD 3.1
// (0x58cba0, where the game-over `continue` and the loop end go to the test
// at 0x58cb96), Dreamcast (1442/1539 branch to line 1204, scope depth 2,
// while 1718 and 1828/1829 branch to the 1202 test) and retail (five jumps
// to +0x462, three to +0x457). `continue` reached the test; a label at the
// top of the body and `goto` restore the arms and make the menu its own
// natural loop (depth 2 inside the outer one): 93.22 -> 93.84, and with
// the DrawProgressCount guard lever 95.86 -> 96.84. Every /Od jump now
// targets SoD's statement (the arm order and the intro video aside).
// At that state (`homm3 vc6 states 0x004ee3e0 --with cb=2950` reproduces
// the lever's bytes without editing) the residue is register choice only:
// the menu loop (retail 0 in EDI from the backdrop Draw to the
// gbInSetupDialog store, 1 in EBX loaded on both QUIT-test edges; ours
// leaves the 0s as immediates and loads 1 once after the join), the
// tutorial setup (retail 1 in EBX, ours -1), DoLoadGame's prologue and
// Draw temporaries, and the tail (retail 0 EDI, -1 EBX, 0x7801 ESI). The
// constant pieces are not fixed before coloring: a deferred piece is
// re-split around what is already colored, so one tie moves them all.
// Color knob best 97.22 (k=58->EBX). Priority knob: handle a4 (k=51,
// DoLoadGame's backdrop Draw, one of a run of priority-192 Draw
// temporaries ordered only by their tie keys) at 191 gives 98.82 with the
// whole tail retail's; with that, k=57->EBX 99.35, and nothing single
// beyond (best 99.38). What is left there is the menu loop's zero and the
// two Draw prologues. So retail colors DoLoadGame's Draw temporaries
// after DoNewGame's (or with a lower priority), although both expansions
// sit at depth 2 with equal reference counts; the source cause is open.
// Flat: the case LOAD_GAME braces (Dreamcast's 1449 at scope depth 5,
// an unbraced case there), the intro as nested ifs.
// 2026-12-11 lane OM6: with the goto, SoD's arm order (restart right
// after load, then high scores, credits, quit) is retail's: VC6 still
// emits the high-score and credits arms first (they loop back to
// mainMenu), so the layout is unchanged, but the source order moves the
// inline decisions: 93.59 -> 96.75, the state the DrawProgressCount guard
// lever and `--with cb=2950` used to force, which are no longer needed.
// The /Od body now differs from SoD's only by Complete's intro
// playFramedVideo, NewMap's const (game.h) and `gbInCampaign = gbGameOver`
// (SoD's char store; with Complete's bool the bytes are the same, root
// cost +5, flat). The residue is OM5's register order. Probes at this
// state: all six DoLoadGame backdrop-Draw temporaries (a2/a3/a4/b1/d9/b3)
// at 176, as if their block counted one value fewer, 98.90; DoNewGame's
// six at 208 98.84; DoNewGame's whole expansion at loop depth 3
// (DEPTH_SET on its call line) 98.98. Left at each: the menu loop's zero
// (retail EDI), the tutorial's 1 (retail EBX, ours -1 with the -1 piece of
// DoNewGame's loop at weight 4) and DoLoadGame's prologue (retail 0xa in
// EAX, 1 in ECX through the giSetupGameType store). Not TU state: the
// handles knob at the 98.90 state gives 3 assemblies, none better, and the
// tie keys are block ordinals of oldmain's own walk, so /Od forms of
// kb's other functions (13 done) cannot move them. Swapping the new and
// load arms: 87.76 (the layout follows that order).
// 2026-12-11 lane OM7 (96.75, after kb.h's enums became macros): the
// declared types are natively pinned. Dreamcast's decorated names give
// gbInCampaign `_N`, giSetupGameType `E`, gbInSetupDialog `H`,
// TGameTypeWindow(`_N`), IncProgressBar(`_N`), ShowPointer(`_N`) and
// FadeScreen(int, int, `_N`); retail's store widths fix the rest. SoD
// 3.1's char gbInCampaign with its `gbInCampaign = gbGameOver = 0` is
// flat here (96.75, same bytes) and breaks t_save_game_header::reset
// (100 -> 97.86: m_campaignGame's bool copy then normalizes), so DC's
// bool stays. Mac's callers test DoNewGame/DoLoadGame with `cmpwi` (an
// int return; the callees' `clrlwi` widens the bool comparison). Flat:
// `inline` on both; the handles knob gives at most 96.84. DoLoadGame's
// prologue is two 2-use constant pieces in its first block, the 1 and
// the 10, tied at priority 104 (factor 52 x refs 2) and popped 1 first
// (EAX); in DoNewGame's block the 10 has 96, so 1 first is right there.
// Retail pops the 10 first (EAX), and its 1 in ECX then survives to the
// giSetupGameType byte store (a local reuse, `mov [..], cl`). Storing
// the two 10s first (not Dreamcast's 2060..2071 order) gives 96.46. In
// the tutorial arm the -1 piece over DoNewGame's loop (12 uses, weight
// 4, its second pop at priority -48) takes EBX before any piece of the 1
// there; the 1 is re-split straight after into 2-use pieces (EAX for the
// gConfig stores). Retail needs the -1 piece to weigh <= 0 or the 1's
// tutorial piece to be popped first.
// 2026-12-11 lane OM8 (96.75; traces WEIGHT_TRACE/PIECE_TRACE, regalloc.md
// "Cached constants are split pieces"): there is no pre-coloring cut;
// each constant starts as one record live from its first to its last use
// and is split into connected components inside the coloring loop
// (0x3efe8, 38 calls here). Weights are exact: a use saves 0 (pushes,
// compares with zero) or 1 (dword stores), a load costs 1, each times
// 1 << depth. That -1 piece (b93..b111) has one load, in DoNewGame's loop
// preheader at depth 2 (-4), and one saving use, the EH store after
// TGameTypeWindow (+8); everything else saves 0. With its load at depth 3
// it would weigh 0 and be deferred, which is what OM6's DoNewGame-at-
// depth-3 probe (98.98) does. In the menu loop the backdrop Draw's six
// live temporaries split the zero into [b47..b48], [b49] (its six
// argument zeros, weight -4) and [b52..b76] (weight 0); with literal
// width and height it is one [b47..b89] piece of weight 4, the shape of
// retail's EDI zero (+0x4d5..+0x812). The DoLoadGame 1/10 tie (104,
// tie key 0) follows the split records' list positions, not their keys
// (the two 120 zero pieces go in the opposite key order). Every
// constant use has retail's width and form: the masked diff is
// register-only, and the 0x20 bytes are the caching plus the unmerged
// twin tail (+22); tail merging runs after coloring. `do { } while` for
// DoNewGame's loop is byte-identical. The cause of the coloring order is
// still open.
// 2026-12-11 lane OM9 (definition order): Mac places openCampaignVideo
// first (0x10e810, before DrawProgressCount), ShowCredits between
// CreditsWait and playFramedVideo, DoCampaignWindow(bool, int) between
// LostGame and oldmain (0x10fca0) and DoCampaignWindow() before DoNewGame
// (0x111028); the /Od SoD 3.1 order agrees (its file statics follow their
// first caller: the overload sits in oldmain's batch, before the
// playerData assignment COMDAT and DoNewGame). These definitions now stand
// there: 96.75 -> 96.84, the better of the two assemblies the handles knob
// finds. Definition order reaches oldmain only through data-symbol
// handles (the bucket order of its address-constant pseudos, hence the
// recycled record keys and equal-priority ties): the block dump, the
// constant-pseudo set and every weight are unchanged by any order tried,
// including DoNewGame and DoLoadGame defined before oldmain (same bytes)
// and DC-order InitMainClasses..SetupCDRom ahead of EarlySetup (flat).
// The inlined bodies' IL and block numbering do not depend on where the
// callees are defined. The Draw forwarding overload is a header inline
// (DC Bitmap16.h:162; retail COMDAT 0x4f0010 right after oldmain).
// 2026-12-11 lane OM10 (loop depth): C2's loop tree comes from the CFG and
// the block order at each flow-graph rebuild, not from loop statements
// (regalloc.md, lane OM10): DoNewGame's loop as do/while gives the same
// tree and bytes, and a `for (;;)` or label form with this body's jump
// targets has the same edges. Here the menu is a natural loop (latch the
// credits arm) and the runGame/gameOver cycle two irreducible list ranges
// (the gbGameOver test to the post-MainLoop `unused = 1`, depth 2; the
// gameOver arm to `goto gameOver`, depth 3). A depth-only oracle
// (HOMM3_VC6_DEPTH_ADD by block index) peaks at 99.80: DoNewGame's
// preheader +1 (99.18), its loop -1 (99.54), the restart arm +1 (99.72),
// the lobby-connect test -1. Left there: the menu loop's zero (retail
// `xor edi, edi` inside the backdrop Draw, cached to the gbInSetupDialog
// store) and two 1s (+0xde2, +0x1424; retail immediates). That pattern (a
// preheader deeper than its loop) is not a tree C2 can build from this
// CFG, so it measures weights, not a missing loop statement.
// 2026-12-12 lane OM11 (the backdrop Draw's original form): the header
// overload is SoD's. The /Od SoD 3.1 COMDATs of Draw(..., Bitmap16Bit*,
// ...), GetMap, GetWidth, GetHeight and GetPitch equal ours, Dreamcast
// (Bitmap16.h:162, dc 0x4ca8c) calls the four accessors in that one
// argument list, and retail's out-of-line copies (0x4f0010, 0x4efff0)
// score 100; the menu loop's call is SoD's too. openCampaignVideo with
// literal origins gives the same bytes, with non-const locals 95.50.
// SoD 3.0/3.1/3.2 are optimized VC6 builds whose oldmain has the same
// EDI zero inside the Draw; masking numbers, SoD 3.1's (file offset
// 0xeee90) differs from Complete's only by the intro playFramedVideo, the
// 0x172 origin and the tail's 0/0x7801 in ESI/EDI the other way round.
// Our source with those two edits reverted misses SoD 3.1 exactly where it
// misses Complete, so the cause is shared SoD source or TU state, not
// Complete's edits. Mechanism (regalloc.md, "Def markers cut a constant
// piece"): the zero's component from inside the Draw block forms whole
// (retail's shape), but it reaches through the menu switch into the
// DoLoadGame arm, whose entry has no kill yet; the coloring of DoLoadGame's
// last Draw temporary (or, with those forced first, the 1's piece) leaves
// def markers at the head of the colorCyclingOn arm that cut the Draw's
// six zeros off. Retail needs that arm entry killed before the component
// forms.
// 2026-12-12 lane FX1 (fresh reconstruction from the /Od body, Dreamcast
// and retail): nothing to change. The /Od SoD 3.1 body equals ours but
// for Complete's intro playFramedVideo and the bool gbInCampaign store,
// and retail's 158 frame references use our 37 offsets with equal counts,
// so statements, locals and their lifetimes are settled; what is left is
// invisible at /Od. Correction to OM11: blocks 141..148 and the EBX
// temporary of k=114 belong to the RESTART arm (SetPointer, the expanded
// ShowProgressBar's loadBar Draw at loop depth 1, IncProgressBar), not to
// DoLoadGame, whose first block is 116 (k=49..54) with DoNewGame's at 92
// (k=57..62). After the menu Draw's last temporary (k=78) the zero's
// component runs on from the switch into the three successors that are
// not kill blocks: the high-score arm (138, its Draw fully expanded in
// EAX/ECX/EDX), the restart arm's entry (141) and the common tail (201).
// Retail's pieces all end before the switch: EDI 0 to the gbInSetupDialog
// store, EBX 1 with `push 1`s in the restart arm and `unused = 1` as an
// immediate in the quit arm, ESI -1 in the dialog path; its tail zero is
// loaded after the first Dispose call, inside the block, where ours loads
// at the block's head. Flat or lower: g_gameSelectBack or
// g_runStartEventsOnEntry without `static` (same code), `#pragma
// optimize("p", off)` (same), ("s", on) 36.45, the whole menu loop one
// depth lower 92.33, the restart arm one deeper alone 93.41. Diagnostic
// only: `giTestRead < 11` changes the coloring (97.01) and leaves the
// DoLoadGame prologue; a store of 10 ahead of `command = -1` 96.87, same
// prologue, so the 1/10 order does not follow first appearance.
// 2026-12-12 lane FX3 (Complete-only code; SoD 3.1 as a second target):
// against the /Od SoD 3.1 build, Complete's oldmain adds only the intro
// playFramedVideo and openCampaignVideo's origin (370 -> 0); DoNewGame,
// DoLoadGame, both DoCampaignWindows, LostGame, playFramedVideo,
// ShowCredits, PickLoadGame, DoSinglePlayerWindow, DoMultiPlayerWindow,
// ShowCongrats and the four progress-bar helpers equal their /Od bodies,
// so the restart arm, ShowProgressBar and the tail are SoD's too. Same
// bytes (96.84) for every spelling of the two additions and of the arms
// around them: the intro as nested ifs or unbraced, literal origins or
// one constant, the tail's `campaign` as a pointer, a braced copy loop,
// an unbraced LostGame arm, `unused == 0`, ShowProgressBar's guards
// against NULL. With the origin alone back at 370 the tail's 0 and 0x7801
// change places in ESI/EDI, as they do between SoD 3.1 and Complete.
// Inline sites as a second measure: real C2 gives retail's sites for a
// root cost of 2977..2991 (HOMM3_VC6_CB_SET), in Complete's form (ours
// 2984) and in SoD's (ours 2972, where it misses optimized SoD 3.1's
// DrawProgressCount site). So the body both versions share costs 5..7
// more than ours, in spellings /Od cannot show: three brace pairs (+2
// each; Dreamcast braces the player Init loop, 1021..1024) give SoD 3.1's
// sites and leave Complete's bytes. Not applied: which spellings is open,
// and braces renumber later handles (+1 in SoD's form). `progDots == NULL` in
// DrawProgressCount is not it (Complete 95.50, SoD's sites unchanged).
// One lever holds on both targets: DoNewGame's first-Draw width, height
// and `this` temporaries (h97/h98/h99, ESI/EDI/EBX) one priority above
// DoLoadGame's (ha2..ha4) gives 99.06 here and, in SoD's form at the
// corrected root cost, takes the masked difference to SoD 3.1 from 395
// lines to 203, with the same 44 hunks left in both (the menu zero in
// EDI, DoNewGame's 1 against -1 in EBX, DoLoadGame's 6 against -1 in ESI,
// the restart arm's `push 1`s and the quit arm's `unused = 1`), each tail
// matching its own version's ESI/EDI. One or two of the three change
// nothing; with DoNewGame's EAX/EDX temporaries as well 98.84; ha4 alone
// one lower is 98.82. From there no single priority or color change
// reaches retail (best k=47 -> EBX, 99.33). The VC6 RTM toolchain
// compiles the same oldmain; /G6, /Oa, /Ow and dropping /Op move away,
// /Ox only reorders the tail's -1 and 0x7801.
// 2026-12-12 lane FX2 (the compiler side; regalloc.md "Regions", "Where a
// cached constant is loaded", "Retail closes the menu switch"): forcing
// only the cut of the constant records gives retail's bytes from this IL.
// With the two `switch (command)` blocks made kill blocks for every piece
// split (HOMM3_VC6_KILL_FORCE=82,83) the menu loop is exact (97.73); with
// the common tail's head closed too from the third region event on
// (82,83,193@24-999) the startup, the menu loop and all of DoNewGame are
// exact and the tail's -1 is in EBX (98.63, 134 of 1882 rows left:
// DoLoadGame's 1/10 and 6/0x68/-1, and where the tail's two EDI zero
// pieces are cut; the prologue is the single decision 1 -> ECX, k=119,
// 98.85 with it). So no statement is missing there: retail's 0, 1 and -1
// records end at the switch, ours run through it into the high-score arm,
// the restart arm's entry and the tail. Retail's byte uses pin the pieces
// (a byte use takes the low byte only when the load stands in its block):
// `mov cl, bl` in the tutorial arm means the 1 was loaded in that block
// (piece b106..b110; the loop-wide 1 piece forced ahead of the -1 piece
// loads EBX in the preheader and keeps `mov cl, 1`, 97.20), and
// `mov [giSetupGameType], cl` that DoLoadGame's 1 sat in ECX. C2 cuts
// records that lost their last register along regions of blocks sharing a
// free register; behind the switch such a region ends for every successor
// only if EBX is busy inside the menu loop or the switch blocks are in no
// region, which nothing in this body does before the constants are cut.
// With lane FX3's priority lever (DoNewGame's first-Draw temporaries ahead
// of DoLoadGame's, PRIO_ADD=97:1,98:1,99:1, 99.06) the cut can be narrow:
// the switch closed only while the menu Draw's last temporaries are
// colored (82@76-78,83@76-78) 99.34, and DoNewGame's own jump-table block
// closed too (,90) 99.68: menu loop, restart arm, tail and all of
// DoNewGame exact; left are DoLoadGame's 1/10 tie, 0x68 against -1 in its
// loop (three weight-4 pieces of priority -72 for ESI/EDI) and one address
// operand order. With those ties forced as well (REG_FORCE=118:2,125:2,
// block 127 closed, POP_FIRST=179:6:109:124,180:68:109:124) 99.99: every
// register is retail's, and only the order of the two loads in
// DoLoadGame's preheader and one `[eax + ebx]` operand order differ, both
// record-key order. The SoD form agrees (452 -> 208 masked lines against
// SoD 3.1 with the cut alone). So this IL is the original's, instruction
// for instruction, and retail differs in decision inputs only: the
// jump-table blocks are boundaries for its constant records (the menu
// switch from the menu Draw's splits, DoNewGame's from the first region
// events), DoNewGame's Draw temporaries go before DoLoadGame's, and the
// equal-priority ties fall the other way.
// The two orderings left at 99.99, traced (regalloc.md): the preheader's
// `mov edi, 0x68` before `mov esi, 6` follows the record keys of the two
// loop pieces, which turn round with every split both constants go
// through; unforced (three splits) ours has retail's order, under FX3's
// lever (four) not, so retail wants an even number of common splits
// before DoLoadGame's prologue one. The copy loop's `[eax + ebx]` is the
// operand sort of `pointer + (src - dst)` by the low ten bits of the
// expression keys (ours 0xc01 and 0xc0a; retail needs the pointer in
// 0xbf7..0xbff): in both versions the original value-numbers 2..9
// expressions fewer than our source ahead of the restart arm's copy loop
// (a call result stored to a global counts 1; braces, `== NULL`, a string
// argument, a hoisted loop index 0). Which expressions is open; that count
// is the one input here only source can change.
// Block factors: one value fewer in DoLoadGame's first block (98.90) or
// one more in DoNewGame's (98.84) are the only single steps that move
// blocks 44..120 (b49 +1: 97.01); neither closes the switch, and under the
// forced cut they change nothing.
// 2026-12-12 lane FS (forward from SoD): with Complete's two additions
// reverted and `gbInCampaign = gbGameOver = false;` this body and every
// callee it expands equal the /Od SoD 3.1 build but for the localizer's
// two translated initialization errors. The earlier notes'
// char-typed gbInCampaign is not needed: VC6 (RTM and SP3) truncates
// instead of normalizing when the chained value is a bool constant
// (`mov cl, byte ptr [gbGameOver]; mov byte ptr [gbInCampaign], cl`),
// where `= 0` gives `cmp/setne` and a char type `movsx` at the four
// `if (gbInCampaign)` tests. Byte-flat here (root cost -1).
// The menu switch has no `default:` label. Our `case SAVE_GAME_ID:
// default: break;` was the whole constant-caching residue of lanes OM..FX:
// 96.84 -> 99.99 here, and the SoD form (root cost forced into SoD 3.1's
// window, 2980) went from 395 differing masked lines against optimized SoD
// 3.1 to one instruction, the same one then left against Complete:
// `mov edx, [eax + ebx]` in the restart arm's first playerData array copy
// (+0xf24; ours `[ebx + eax]`). FX2's forced cuts at the jump-table
// blocks, FX3's Draw-order lever and the 1/10 and 6/0x68 ties all follow
// from the label: none is needed. That last instruction is FX2's operand
// sort by expression keys (regalloc.md): the original numbers 3..10 fewer
// expressions ahead of the copy loop, and g_gameSelectBack as an external
// definition instead of a file static is 8 fewer (see its definition):
// 100, and the SoD form equals optimized SoD 3.1 instruction for
// instruction at root cost 2980. Open for SoD's form only: its own root
// cost is 2971 (Complete's 2983, with the Init loop's braces), below
// FX3's 2977..2991 window, where it loses SoD 3.1's DrawProgressCount
// site in the restart arm; so SoD's intro `if (VideoPlay(28))
// VideoPlay(29);` or the shared body costs 6 or more tuples above ours in
// spellings neither build shows (the shared body at most 8). Same bytes
// here: `case SAVE_GAME_ID: break;` without
// the default (+4), braces on the restart arm's ResetGame if/else or its
// copy loop (+2 a pair), uniform and positional handle shifts, the phase
// flag. Not it: `if ((g_lobbyLaunched = TestIfLobbyLaunched()))` (same
// keys, cost -3), g_runStartEventsOnEntry external (same keys), mainBack
// static (8 keys more).
VA(0x004ee3e0, 0x1C04)
DC_ADDRESS(0x0e0158, 0x11b4)
MAC_ADDRESS(0x10fd68, 0x12b8)
DC_LOC(962, 876)
int oldmain()
{
    int command = -1;

    if (gpExec->InitSystem())
        ShutDown("\xb3\xf5\xca\xbc\xbb\xaf\xca\xa7\xb0\xdc\xa3\xa1");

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

    // Dreamcast braces this loop: its body is at scope depth 2 (line
    // 1023) and the back branch has its own row, 1024.
    for (int i = 0; i < kNumPlayers; ++i) {
        gpGame->player[i].Init();
    }

    g_lobbyLaunched = TestIfLobbyLaunched();
    if (g_lobbyLaunched) {
        logFile.Log(DATA_COMPGEN(
            0x0067f738, oldMainLobbyLaunchLog,
            "We were launched by a DirectPlay lobby!!!"));
    } else {
        delete pDPlay;
        pDPlay = NULL;
    }
    chatMan.Init();

    if (gbFirstTimeThrough && !gbNoCDRom) {
        gConfig.PreferBink = 0;
        VideoPlay(27, 0, 0, 800, 600);

        // The /Od SoD 3.1 build keeps one numerator local for the three
        // ratios and the frame-time limit in another.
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

    gpWindowManager->screenBitmap->FillRect(0, 0, 800, 600, 0);
    gpWindowManager->UpdateScreen();

    if (!g_lobbyLaunched) {
        gpMouseManager->HidePointer();
        if (giShowIntro || gbFirstTimeThrough) {
            // Complete plays the framed intro 30 (introrim.pcx) after
            // both videos (version notes).
            if (VideoPlay(28, 0, 0, 800, 600))
                VideoPlay(29, 0, 0, 800, 600);
        }

        if (gbFirstTimeThrough) {
            gbFirstTimeThrough = 0;
            WritePrefs();
        }
    }

    if (gpHighScoreManager->Open(-1))
        ShutDown("\xb3\xf5\xca\xbc\xbb\xaf\xca\xa7\xb0\xdc\xa3\xa1");

    gpMouseManager->ShowPointer(false);

    int unused = 0;
    while (!unused) {
        // The menu arms that return to the menu jump here, past the loop
        // test: /Od SoD 3.1 (0x58ce4f, 0x58ce62, 0x58d310, 0x58d31a ->
        // 0x58cba0), Dreamcast (1442, 1539 -> line 1204) and retail
        // (+0xb5f.. -> +0x462) all bypass `!unused`; the game-over
        // `continue` and the loop end reach the test (+0x457).
    mainMenu:
        if (!mainBack) {
            mainBack = ResourceManager::GetBitmap16(
                DATA_COMPGEN(0x0067f708, oldMainMenuBackground,
                             "mainmenu.pcx"));
            g_gameSelectBack = ResourceManager::GetBitmap16(
                DATA_COMPGEN(0x0067f6f8, oldGameSelectBackground,
                             "GamSelBk.pcx"));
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
                goto mainMenu;
            break;
        }

        case TMainMenu::LOAD_GAME_ID: {
            if (!DoLoadGame())
                goto mainMenu;
            g_runStartEventsOnEntry = 0;
            break;
        }

        // SoD 3.1's arm order (/Od 0x58c710: restart, high scores, credits,
        // quit). Retail emits the high-score and credits arms first: they go
        // back to mainMenu, and VC6 lays the menu loop's blocks out ahead of
        // the restart arm, which leaves it.
        case TMainMenu::RESTART_ID: {
            gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
            ShowProgressBar();
            IncProgressBar(true);

            // The /Od SoD 3.1 build declares alignment ahead of the copy
            // loop's counter.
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
                // Original lifetime defect: retail +0x10dd destroys the
                // returned string before +0x10e9 constructs the header.
                // VC6 normally shares the campaign member's COW buffer,
                // but frozen/saturated copies can leave this pointer dangling.
                // Preserve that source lifetime; the later scoring path
                // intentionally keeps its temporary through construction.
                const char* campaignFilename =
                    gpGame->sCampaign.get_file_name().c_str();
                t_campaign_header campaignBrief(
                    campaignFilename);
                int briefingChoice = gpGame->sCampaign.get_bonus_choice();
                int currentMap = gpGame->sCampaign.get_scenario_id();
                campaignBrief.open();
                gpGame->sCampaign.start_scenario(briefingChoice);
                // Mac +0x980 retains the scenario vector's storage call, as
                // CampaignBriefHandler's getScenario does at Mac 0x67fa4;
                // the /Od SoD 3.1 build asks the header in one call
                // (0x4a2b90), as CampaignBriefHandler does.
                int playerPos =
                    campaignBrief.getStartOptionPlayer(currentMap, briefingChoice);
                gpGame->player[playerPos].isHuman = true;
                gpGame->player[playerPos].isLocal = true;
                giThisGamePos = playerPos;
                IncProgressBar(true);
                gpGame->SetupFirstPlayer();
                campaignBrief.start_scenario(currentMap, briefingChoice);
            } else {
                for (int j = 0; j < kNumPlayers; ++j) {
                    if (gpGame->sMapHeader.PlayerSlotAttributes[j]
                            .legal_alignments
                        & (1 << alignment[j])) {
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
            // Complete repaints the game-selection backdrop (retail 0x4ef10c
            // loads g_gameSelectBack, 0x699518); DC 1530..1535 does not repaint.
            g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                                   g_gameSelectBack->GetHeight(),
                                   gpWindowManager->screenBitmap, 0, 0, false);
            goto mainMenu;

        case TMainMenu::CREDITS_ID:
            ShowCredits();
            goto mainMenu;

        case TMainMenu::QUIT_ID:
            unused = 1;
            break;
            // No `default:` (lane FS, 2026-12-12). The /Od SoD 3.1 table
            // sends 0x6a and the range test straight to the Dispose below
            // (0x58d326) either way; with a `default: break;` label VC6's
            // optimizer keeps the cached 0, 1 and -1 live through the
            // switch (96.84), without it they end there as in retail and
            // optimized SoD 3.1. `case SAVE_GAME_ID: break;` alone gives
            // the same bytes (root cost +4) and has no evidence.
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

            if (gbInCampaign) {
                // The /Od SoD 3.1 build reads both indices through their
                // accessors here and never uses the campaign's.
                int currentCampaign = gpGame->sCampaign.getCurrentCampaign();
                int currentMap = gpGame->sCampaign.get_scenario_id();
                if (gpGame->sCampaign.get_scenario(currentMap).m_completed) {
                    progressCount = 20;
                    ShowProgressBar();
                    giEndSequence = g_gameResultCampaignMapScored;
                    UnloadProgressBar();
                    // DC 1587 jumps straight to the game-over cleanup
                    // (1668), past the gbGameOver test; retail +0x19ae
                    // does the same.
                    goto gameOver;
                }
            }

            if (gpExec->AddManager(gpAdvManager, -1))
                ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
            UnloadProgressBar();

            if (gbRemoteOn) {
                WaitForReadyToPlayMsg();
                gpGame->GetLocalPlayer()->quickCombat = gConfig.QuickCombat;
                TransmitRemoteData(&CCombatTypeMsg(gConfig.QuickCombat),
                                   0x7f, false, true);
            }

            if (command == TMainMenu::NEW_GAME_ID
                || command == TMainMenu::RESTART_ID
                || g_runStartEventsOnEntry) {
                g_runStartEventsOnEntry = 0;
                launch_sample(
                    DATA_COMPGEN(0x00660c80, oldMainNewDaySample,
                                 "newday.wav"),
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
                t_campaign_state& campaign = gpGame->sCampaign;

                if (giEndSequence != g_gameResultCampaignMapScored) {
                    t_campaign_header campaignBrief(
                        campaign.get_file_name().c_str());
                    campaignBrief.open();
                    // Complete reloads gpGame here (+0x1572), after the
                    // header load; the following epilogue keeps cached ESI.
                    gpGame->sCampaign.completeCurrentMap(&campaignBrief);
                    SaveGame(true);
                    campaign.playScenarioEpilogue(&campaignBrief);
                    if ((campaign.getCurrentCampaign() == CAMPAIGN_GOOD3
                         && campaign.CampaignComplete())
                        || (campaign.getCurrentCampaign() == CAMPAIGN_FINAL
                            && campaign.CampaignComplete())) {
                        if (campaign.getCurrentCampaign() == CAMPAIGN_GOOD3)
                            playFramedVideo(
                                32,
                                DATA_COMPGEN(0x0067f6d8,
                                             oldMainCampaignIntroFrame,
                                             "IntroRim.pcx"));
                        ShowCongrats(0);
                        if (gbShowHighScore) {
                            gbShowHighScore = 0;
                            gpHighScoreManager->ViewHiScore();
                        }
                        // SoD 3.1's statement: its /Od build stores the
                        // dword and copies its low byte into the bool
                        // (0x58d704), which is what a `false` gives.
                        gbInCampaign = gbGameOver = false;
                        continue;
                    }
                }

                int campaignSet;
                if (campaign.getCurrentCampaign() < CAMPAIGN_AB)
                    campaignSet = 0;
                else if (campaign.getCurrentCampaign() < CAMPAIGN_CRAG)
                    campaignSet = 1;
                else
                    campaignSet = 2;

                if (campaign.CampaignComplete()
                    && giEndSequence
                           != g_gameResultCampaignMapScored) {
                    ShowCongrats(0);
                    if (gbShowHighScore) {
                        gbShowHighScore = 0;
                        gpHighScoreManager->ViewHiScore();
                    }
                    if (campaign.getCurrentCampaign() != CAMPAIGN_CUSTOM) {
                        if (DoCampaignWindow(false, campaignSet)) {
                            gbGameOver = 0;
                            g_runStartEventsOnEntry = 1;
                            goto runGame;
                        }
                    }
                } else {
                    // DC 1742..1755 and retail +0x184e: only this arm
                    // retries on the dialog result; the congratulations arm
                    // (custom campaigns included) goes straight on.
                    if (giEndSequence == g_gameResultCampaignMapScored
                        && campaign.CampaignComplete()) {
                        if (campaign.getCurrentCampaign() != CAMPAIGN_CUSTOM) {
                            DoCampaignWindow(false, campaignSet);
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
                        DATA_COMPGEN(0x0066c29c, congratsMusicName,
                                     "Win Scenario"),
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

// Mac retains DoCampaignWindow(true, set) in all three campaign-set arms
// (0x111108, 0x111130, 0x111158). Each cancellation reopens the campaign
// video after the helper returns; keep that caller operation separate.
// Retail's set-window object occupies 0x50 bytes: the modal object sits at
// [ebp-0x60], heroWindow's 0x4c bytes end at [ebp-0x15], and the four bytes
// above it ([ebp-0x14..-0x11]) are touched by no instruction. The class
// declares that trailing dword (include/Game/campaign.h); int/bool exitCampaigns
// (99.77/99.89%) and a named switch selector are flat or lower.
// The /Od SoD 3.1 body (0x58e900) is a do/while on exitCampaigns (no test
// at the top, the `je` back to the modal at the bottom) with the cancel arm
// written first; that form is byte-identical at /Od and in retail.
VA(0x004f00a0, 0x3EE)
MAC_ADDRESS(0x111028, 0x264)
OD_ADDRESS(0x58e900, 0x285)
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
        }

        VideoResume();
        VideoRestart();
        g_gameSelectBack->Draw(0, 0, g_gameSelectBack->GetWidth(),
                             g_gameSelectBack->GetHeight(),
                             gpWindowManager->screenBitmap, 0, 0, false);
    } while (!exitCampaigns);

    return false;
}

// Dreamcast proves the source-static helper,
// the one TGameTypeWindow lifetime, all five command arms, and the retry
// loop. Complete expands this body into oldmain at +0x834; retail adds the
// tutorial-player setup below and skips VideoPause before the campaign arm.
DC_ADDRESS(0x0e130c, 0x2a4)
MAC_ADDRESS(0x11128c, 0x490)
DC_LOC(1841, 119)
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
            // DC kb.cpp:1875 and retail oldmain+0x940 retain this call.
            // The old inline pin is unnecessary after the menu/source fixes:
            // ordinary depth is byte-flat (2026-09-07); cb 157 exceeds the
            // measured budget 143. Keep the ordinary helper call.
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
            // INLINE BOUNDARY: DoNewGame -> DoMultiPlayerWindow and
            // DoSinglePlayerWindow. Dreamcast kb.cpp:1896/1898 and retail
            // oldmain+0x933/+0x940 retain both calls. The pin that held this
            // is now a LOSS: removing it is oldmain 77.56300 -> 77.74638,
            // and with the CAMPAIGN_ID load pin out too the pair is 78.01930
            // (2026-09-06, polish lane 50, full 32-subset enumeration over
            // the five candidate pins in this body).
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
                   DATA_COMPGEN(0x006772d0, oldMainMapsDir, "maps"));
            strcpy(gpGame->sSetup.cFilename,
                   DATA_COMPGEN(0x0067f6e8, oldMainTutorialMap,
                                "tutorial.tut"));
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

            if (!gpGame->NewMap(gpGame->sSetup.m_path,
                                gpGame->sSetup.cFilename, NULL, -1)) {
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                NormalDialog((*GameText)[GENERAL_TEXT_TUTORIAL_MAP_MISSING], 1, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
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

// Complete retains this static helper out of line
// at 0x4f0490. Retail independently proves the modal object's 0x1970 size,
// the cancel/okay pair, the map-header refresh, and the final boolean.
// DC 2003 (CANCEL test, then OK test, shared return at 2032) and Mac's
// 0x7802 compare tree support a switch. With an empty CANCEL arm that switch
// scores 94.92%: VC6 drops the empty case and emits cmp, where retail keeps
// sub/je/dec/jne (measured 2026-11-05; a goto out of the arm was the only
// form that kept it). The unoptimized SoD 3.1 body (/Od 0x58ec30) has the
// arm's statement: a dead flag store, which is 100% and replaces the goto.
// Dead in retail (debug build only; SoD 3.1 /Od 0x58ec30, unconfirmed in
// Complete): the OK arm's incompatible-format report. DC's release body
// leaves a 14-line gap (2008..2021) between the arm's test and its strcpy,
// and no release build (SoD 3.1 English, SoD 3.2, Complete) has the strings.
VA(0x004f0490, 0xFB)
DC_ADDRESS(0x0e1630, 0x110)
MAC_ADDRESS(0x11171c, 0xec)
OD_ADDRESS(0x58ec30, 0x1a0)
DC_LOC(1988, 45)
static int DoSinglePlayerWindow()
{
    // Dead in retail (never read; SoD 3.1 /Od 0x58ec30, confirmed in
    // Complete): a flag cleared here and set in both arms that nothing reads
    // (name ours). The CANCEL arm's store is what keeps that case in retail's
    // compare tree.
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

VA(0x004f0590, 0x71)
DC_ADDRESS(0x0e1740, 0x36)
MAC_ADDRESS(0x111808, 0x58)
OD_ADDRESS(0x58ee40, 0xab)
DC_LOC(2036, 20)
static int DoMultiPlayerWindow()
{
    // Dead in retail (never read; SoD 3.1 /Od 0x58ee40, unconfirmed in
    // Complete): DoSinglePlayerWindow's unread flag, set in both arms of a
    // switch (DC's 2037..2039 and 2043..2054 gaps; name ours).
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

// Dreamcast proves the source-static helper, its
// one TGameTypeWindow lifetime, five command arms, retry loop, and final
// cancel/quit predicate. Complete expands it into oldmain at +0xb64; the
// x86 jump table independently fixes each command-to-arm mapping.
DC_ADDRESS(0x0e1778, 0x1d8)
MAC_ADDRESS(0x111860, 0x25c)
DC_LOC(2059, 82)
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
            // DC2096 and retail oldmain+0xc68 retain PickLoadGame.
            // The recovered helper/control flow needs no compiler pin.
            if (PickLoadGame())
                exitLoadGame = true;
            break;

        case TGameTypeWindow::CAMPAIGN_ID:
            // Same proven PickLoadGame boundary, retail oldmain+0xc54.
            if (PickLoadGame()) {
                gbInCampaign = true;
                exitLoadGame = true;
            }
            break;

        case TGameTypeWindow::MULTIPLAYER_ID:
            // DC2110/2112 and retail oldmain+0xc5f/+0xc68 retain both calls.
            if (DoMultiPlayerWindow() && PickLoadGame())
                exitLoadGame = true;
            break;

        case TGameTypeWindow::TUTORIAL_ID:
            gpGame->is_tutorial = true;
            // DC2122 and retail's tutorial-load arm retain PickLoadGame.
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

// DC2153/2159/2162 records the success guard and separate final return.
VA(0x004f0610, 0x77)
DC_ADDRESS(0x0e1950, 0x3e)
MAC_ADDRESS(0x111abc, 0x60)
OD_ADDRESS(0x58f200, 0x90)
DC_LOC(2145, 18)
static int PickLoadGame()
{
    {
        TSingleSelectionWindow single_selection_window(1);
        single_selection_window.DoModal(false);
    }
    // The /Od SoD 3.1 body (0x58f200) switches on the reply: CANCEL leaves
    // the switch for the final return, any other reply returns 1.
    switch (gpWindowManager->dialogReturn) {
    case DIALOG_RETURN_CANCEL:
        break;
    default:
        return 1;
    }
    return 0;
}

// Dead in retail (never called; SoD 3.1 /Od 0x58f2c0, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// Unreferenced in SoD 3.1 (/Od 0x58f2c0, between PickLoadGame and
// InterpretCommandLine) and linked out of Complete: copies a command-line
// token, up to the next space, into gcTCPAddress, the host address
// HandleMPlayerLaunch's client arm connects to; presumably the reader of a
// removed command-line switch. No Dreamcast or Mac body; name ours.
OD_ADDRESS(0x58f2c0, 0x58)
void ReadTCPAddressArgument(const char* argument)
{
    int i = 0;
    while (argument[i] != ' ' && argument[i] != 0) {
        gcTCPAddress[i] = argument[i];
        i++;
    }
    gcTCPAddress[i] = 0;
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
VA(0x004f0690, 0x238)
DC_ADDRESS(0x0e1990, 0x1fe)
MAC_ADDRESS(0x111b1c, 0x84)  // anchor-caller (EarlySetup) + gcCommandLine walk
OD_ADDRESS(0x58f330, 0x2e0)
DC_LOC(2174, 89)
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
            case 'I':
                if (i + 2 < length)
                    giShowIntro = gcCommandLine[i + 2] - '0';
                break;
            // Dead in retail (debug build only; SoD 3.1 /Od 0x58f596,
            // unconfirmed in Complete): the /P debug level and the /K
            // switch that hosts sessions without DirectPlay keep-alives.
            // The English SoD 3.1 release body (file offset 0xf1236) tests
            // I, N and S alone, as Complete does.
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

// The normal-dialog state is private to kb.obj. Dreamcast publishes the
// giNormalDialogMBType/giNormalDialogStart spellings; retail fixes their PC
// cells and independently proves the saved selection/window companions.
// Name fits retail's .bss order; no native spelling.
DATA(0x006993d4)
static int g_normalDialogReturnValue;

// The complete SH4 body returns one. No distinct retail address is claimed.
DC_ADDRESS(0x0e1b90, 0x4)
DC_LOC(2270, 2)  // DC stub
int NullHandler(message& msg)
{
    return 1;
}

// The dialog's forced answer: the default button for the message-box
// type (a coin toss between the two choices of the choose dialogs), then
// standard OK-widget message. Inlined into both of the handler's exits. DC
// records message& and a zero-remainder first arm at kb.cpp:2345/2346.
DC_ADDRESS(0x0e1bf8, 0xd4)
MAC_ADDRESS(0x111c64, 0xd4)
DC_LOC(2332, 28)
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

VA(0x004f08d0, 0x20C)
DC_ADDRESS(0x0e1ccc, 0x118)
MAC_ADDRESS(0x111d38, 0x184)
OD_ADDRESS(0x58f800, 0x14c)
DC_LOC(2367, 47)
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

DC_ADDRESS(0x0e1de4, 0x74)
MAC_ADDRESS(0x111ebc, 0x6c)
DC_LOC(2442, 4)
type_normal_dialog_frame::type_normal_dialog_frame(
    long _x, long _y, long _w, long _h, long _id,
    EGameResource _resource, long _qualifier)
    : coloredBorderFrame(_x, _y, _w, _h, _id, gGamePalette->Palette[45], 0x400)
{
    m_resource = _resource;
    m_qualifier = _qualifier;
}

VA_COMPGEN(0x004f0ae0, 0x21, SCALAR_DELETING_DTOR, type_normal_dialog_frame)

VA_COMPGEN(0x004f0b10, 0x5, IMPLICIT_DTOR, type_normal_dialog_frame)
MAC_COMPGEN_ADDRESS(0x11979c, 0x6c, IMPLICIT_DTOR, type_normal_dialog_frame)

// The dialog picture's click handler: `this` carries an EGameResource at
// +0x38 and a long qualifier at +0x3c, and the switch covers the whole
// EGameResource domain (WOOD=0 .. RES_SMALL_GOLD=0x24), arm for arm as in
// the Dreamcast statement map (kb.cpp:2452..2538).
// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x004f0b20, 0x491)
DC_ADDRESS(0x0e1e58, 0x214)
MAC_ADDRESS(0x111f28, 0x4dc)  // anchor-vtable + jump-table domain
OD_ADDRESS(0x58faa0, 0x415)
DC_LOC(2452, 90)
bool type_normal_dialog_frame::handle_click(bool down_click,
                                                     bool right_click)
{
    if (!down_click)
        return false;
    if (right_click) {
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
            // The Complete resource message packs an artifact ordinal in its low word and scroll payload in its high word; the constructor keeps DC TArtifact.
            // The /Od SoD 3.1 body (0x58faa0) builds an empty artifact and
            // assigns both halves.
            type_artifact artifact(eArtifactNone);
            artifact.type = static_cast<TArtifact>(LOWORD(m_qualifier)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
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
            int skill = m_qualifier / 3 - 1;
            int mastery = m_qualifier % 3;

            NormalDialog(akSSkillTraits[skill].m_levelDescriptions[mastery],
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

VA(0x004f0fc0, 0x1C3)
DC_ADDRESS(0x0e206c, 0x1ee)
MAC_ADDRESS(0x112404, 0x25c)
OD_ADDRESS(0x58ffc0, 0x29a)
DC_LOC(2549, 76)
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
                    GetCurrentNormalDialog()->DrawWindow(
                        true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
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
                    GetCurrentNormalDialog()->DrawWindow(
                        true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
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

VA(0x004f1190, 0x5)
DC_ADDRESS(0x0e225c, 0x10)
MAC_ADDRESS(0x112660, 0x20)
OD_ADDRESS(0x590300, 0x1c)
DC_LOC(2630, 2)
int TrueFalseDialogHandler(message* msg)
{
    return EventWindowHandler(*msg);
}

VA(0x004f11a0, 0x2bc)
DC_ADDRESS(0x0e226c, 0x234)
MAC_ADDRESS(0x112680, 0x36c)
OD_ADDRESS(0x590330, 0x318)
DC_LOC(2636, 79)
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
                hero::HERO_AVAILABILITY_RESERVED)
            gpGame->heroAllocInfo[recruitId] = -1;
    }

    if (gbRemoteOn) {
        if (gpGame->IsHuman(iWhichPlayer)) {
            HandleRemoteDeadPlayerExit(iWhichPlayer, false);
        } else {
            SendMapChange(&CMCDeadPlayer(iWhichPlayer));
        }
    }
}

// DC kb.cpp:2720..2808 names this source-static helper, its three entry
// guards, temporary local control and seat/countdown walk; inlined inside
// CheckEndGame. DC 2750 computes the player-record address before the 2752
// joined heroes/towns predicate and keeps that record through the 2776
// countdown store.
DC_ADDRESS(0x0e24a0, 0x366)
MAC_ADDRESS(0x1129ec, 0x3e8)
DC_LOC(2720, 89)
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
                    NormalDialog((*GameText)[GENERAL_TEXT_LOCAL_PLAYER_DEFEATED], NORMAL_DIALOG_DEFAULT,
                                 -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                } else {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT],
                            gpGame->GetPlayerName(i));
                    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                                 RES_COLOR, i, -1, -1, -1, 5000, -1, 0);
                }
            } else if (player->numTowns == 0) {
                if (player->iDeathCountDown == -1) {
                    if (gpGame->IsLocalHuman(i) && i == giCurPlayer) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_LAST_TOWN_WARNING_FORMAT],
                                gpGame->GetPlayerName(i));
                        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                                     RES_COLOR, i, -1, 0, -1, 0, -1, 0);
                    }
                    player->iDeathCountDown = 7;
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
                    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                                 RES_COLOR, i, -1, 0, -1, 0, -1, 0);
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

VA(0x004f1460, 0x172)
DC_ADDRESS(0x0e2808, 0x128)
MAC_ADDRESS(0x112dd4, 0x294)
OD_ADDRESS(0x590750, 0x188)
DC_LOC(2811, 52)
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
                           DATA_COMPGEN(0x0067f794, twoNameSeparator,
                                        " & "));
                } else if (numPlayersAdded
                           < numPlayers - TEAM_NAMES_PAIR) {
                    strcat(sNames, ", ");
                } else {
                    strcat(sNames,
                           DATA_COMPGEN(0x0067f78c, finalNameSeparator,
                                        ", & "));
                }
            }
        }
    }
    return true;
}

// Dreamcast preserves this source helper and its
// two calls. Complete expands it at every DisplayVCWinLoss site, including
// the nested CPlayerWonMsg constructor. Mac retains the call, matching the
// ordinary SendPlayerLost helper immediately below.
DC_ADDRESS(0x0e2930, 0x3a)
MAC_ADDRESS(0x113068, 0xc4)
DC_LOC(2867, 8)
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

// SendPlayerWon's twin. Dreamcast emits one retained
// global body, Mac calls that body at all three loss arms, and VC6 auto-inlines
// the ordinary visible definition at each arm. The record it builds -
// RS_PLAYER_LOST, 0x3c bytes,
// the losing seat at +0x14 and the map's own loss condition assigned over a
// default-constructed member at +0x18 - is what proves CPlayerLostMsg's
// layout and its constructor's statement order.
DC_ADDRESS(0x0e296c, 0x3a)
MAC_ADDRESS(0x11312c, 0xdc)
DC_LOC(2878, 8)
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

// The DC line program supplies the reference ABI,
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
// the switch exit on DC and Mac either way. In SoD 3.1 the artifact
// victory exits at 0x590e0c. The unfulfilled case skips to the separate
// break at 0x590e11, shared here with eVCNone.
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
DC_LOC(2888, 526)
bool DisplayVCWinLoss(VictoryConditionStruct& VictoryCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck)
{
    // A 512-byte Mac-only buffer matches the target frame size but changes
    // just one compared byte; Dreamcast records 256 and Windows uses 0x168.
    char sNames[256];

    switch (VictoryCondition.Type) {
    // Dreamcast dispatches type+1 over -1..10; Mac Complete uses -1..12.
    // The sentinel exits through the common switch tail on both targets.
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
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            break;
        }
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
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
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
                sprintf(gText, (*GameText)[GENERAL_TEXT_LOCAL_CAPTURE_TOWN_VICTORY_FORMAT],
                        thisTown->cName.c_str());
            } else {
                sprintf(gText, (*GameText)[GENERAL_TEXT_ENEMY_CAPTURE_TOWN_VICTORY_FORMAT],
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
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        break;

    case eVCDefeatAllMonsters:
        if (VictoryCondition.GameWon) {
            bGameWon = 1;
            NormalDialog(
                DATA_COMPGEN(
                    0x0067f7b8, allMonstersDefeatedText,
                    "\xc4\xe3\xcf\xfb\xc3\xf0\xc1\xcb\xd4\xda\xd5\xe2\xc6\xac\xcd\xc1\xb5\xd8\xc9\xcf\xcb\xc1\xc5\xb0\xb5\xc4\xcb\xf9\xd3\xd0\xb9\xd6\xce\xef\xa3\xa1"),
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;

    case eVCSurviveTime:
        if (VictoryCondition.GameWon) {
            bGameWon = 1;
            NormalDialog(
                DATA_COMPGEN(0x0067f798, survivedVictoryText,
                             "\xc4\xe3\xd6\xd5\xd3\xda\xbc\xe1\xb3\xd6\xb5\xbd\xc1\xcb\xd7\xee\xba\xf3\xa3\xa1"),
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

// DC kb.cpp:3419..3436 names this ordinary function and its nested
// GetLocalPlayerGamePos/GetTeamMask calls; inlined in CheckEndGame.
// GetTeamMask's byte return is consumed as int.
DC_ADDRESS(0x0e34c4, 0x92)
MAC_ADDRESS(0x114754, 0x1d0)
DC_LOC(3419, 18)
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

// E:\gamedcs\kb.cpp:3440. Dreamcast proves the reference parameters,
// entry-time GetLocalPlayerGamePos (3442), separate town lookup (3460)
// before formatting (3461), and explicit return branch (3559/3560).
// Complete's three condition arms preserve the network helper boundaries
// and add their retail dialogs.

// The member is default-constructed before the subsequent assignment:
// CPlayerLostMsg's DC netmsg.h:519 calls both base/member ctors, then 520
// stores loser and 521 copies the condition.
// DC 3448/3452 and 3491/3493 record separate nested admission tests; both
// remote game-over arms are braced (DC 3467/3472, 3519/3524), and DC
// 3473..3486 and 3528..3538 each hold an empty braced else of the same-team
// test (zero-length scopes at 0xe3604 and 0xe36c4). CodeView also names
// bShowedEndMessage. Removing either non-ally check makes VC6 emit a call
// to LossConditionStruct::LossConditionStruct; retail expands all three.
// The two scopes and call boundaries support the checks as hypotheses.
VA(0x004f2960, 0x37E)
DC_ADDRESS(0x0e3558, 0x228)
MAC_ADDRESS(0x114924, 0x3b8)  // decorated identity (kb.h) + anchor-caller (CheckEndGame)
OD_ADDRESS(0x592210, 0x2c0)
DC_LOC(3440, 121)
bool DisplayLCWinLoss(LossConditionStruct& LossCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck)
{
    bool bShowedEndMessage = false;
    int localPos = gpGame->GetLocalPlayerGamePos();

    switch (LossCondition.Type) {
    case eLCLoseTown:
        if (LossCondition.GameLost) {
            if (gpGame->OnSameTeam(localPos, LossCondition.playerLoser)) {
                bGameLost = 1;
                bShowedEndMessage = true;
                town* lostTown = gpGame->GetTown(
                    gpGame->GetTownId(LossCondition.TownX,
                                      LossCondition.TownY,
                                      LossCondition.TownZ));
                sprintf(gText, (*GameText)[GENERAL_TEXT_LOSE_TOWN_DEFEAT_FORMAT], lostTown->cName.c_str());
                if (remoteCheck) {
                    gbGameOver = 1;
                } else {
                    SendPlayerLost();
                }
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
            } else {
                HOMM3_RELEASE_VERIFY(localPos != LossCondition.playerLoser);
            }
        }
        break;

    case eLCLoseHero:
        if (LossCondition.GameLost) {
            if (gpGame->OnSameTeam(localPos, LossCondition.playerLoser)) {
                bGameLost = 1;
                bShowedEndMessage = true;
                if (localPos == LossCondition.playerLoser) {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_LOSE_HERO_DEFEAT_FORMAT],
                            gpGame->GetHero(LossCondition.HeroID)->name);
                } else {
                    char* loserName =
                        gpGame->GetPlayerName(LossCondition.playerLoser);
                    if (loserName)
                        sprintf(gText, (*GameText)[GENERAL_TEXT_LOSS_HERO_DEFEATED_FORMAT], loserName,
                                gpGame->GetHero(LossCondition.HeroID)->name);
                }
                if (remoteCheck) {
                    gbGameOver = 1;
                } else {
                    SendPlayerLost();
                }
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
            } else {
                HOMM3_RELEASE_VERIFY(localPos != LossCondition.playerLoser);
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
            bShowedEndMessage = true;
            NormalDialog((*GameText)[GENERAL_TEXT_TIME_LIMIT_DEFEAT], NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;
    }

    if (bGameWon || bGameLost)
        return true;
    return false;
}

void PlayerDead(int gamePos);

// Dead in retail (never read; SoD 3.1 /Od 0x592580, unconfirmed in Complete):
// the unread remoteOn copy of gbRemoteOn. The int handled flag set from both
// checks is /Od's form.
VA(0x004f2ce0, 0x5BA)
DC_ADDRESS(0x0e3780, 0x282)
MAC_ADDRESS(0x114cdc, 0x380)
OD_ADDRESS(0x592580, 0x34d)
DC_LOC(3566, 195)
void CheckEndGame(int bForceWin)
{
    DATA(0x0069958c)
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
    int remoteOn = gbRemoteOn;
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
        NormalDialog((*GameText)[GENERAL_TEXT_TEAM_VICTORY], NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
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

// Source-static and single-call for the same reason
// LoadGameData is: retail expands the whole reset into EarlySetup's tail.
DC_ADDRESS(0x0e3a04, 0x60)
MAC_ADDRESS(0x11505c, 0xe0)
DC_LOC(3763, 33)
static void InitVars()
{
    // The play handle is copied from the resource pointer just cleared:
    // Dreamcast types it void*, which a chained assignment reaches without
    // the cast our typed handle needs (SoD 3.1 /Od 0x592e60 reloads it).
    NULL_SAMPLE2.resSample = NULL;
    NULL_SAMPLE2.playSample =
        reinterpret_cast<ds_memsample*>(NULL_SAMPLE2.resSample);
    gGameCommand = -1;
    gPalette = NULL;
    gpGame->viewFrame = 0;
    strcpy(gpGame->sSetup.cFilename,
           DATA_COMPGEN(0x0067f5c8, defaultScenarioName, "test.h3m"));
    gpGame->sSetup.bThisFileInitialized = 0;
    gbInNewGameSetup = 0;
    for (int i = 0; i < 10; i++)
        glTimers[i] = 0;
    if (gbCheatMenus) {
        gDefaultMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(0x6f));
        gCombatMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(0x71));
    } else {
        gDefaultMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(0x6e));
        gCombatMenu = LoadMenu(hInstApp, MAKEINTRESOURCE(0x70));
    }
    // Mac retains this call inside InitVars at 0x11511c.
    InitializeCampaignMapTraitsTable();
}

VA(0x004f32a0, 0x29c)
DC_ADDRESS(0x0e3a64, 0x11e)
MAC_ADDRESS(0x11513c, 0x1dc)
OD_ADDRESS(0x592f90, 0x1c3)
DC_LOC(3798, 29)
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

VA(0x004f3540, 0x14B)
DC_ADDRESS(0x0e3b84, 0x160)
MAC_ADDRESS(0x115318, 0x130)
OD_ADDRESS(0x5931d0, 0x13a)
DC_LOC(3830, 29)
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

VA(0x004f3690, 0x2A2)
DC_ADDRESS(0x0e3ce4, 0x116)
MAC_ADDRESS(0x115448, 0x1c4)
OD_ADDRESS(0x593360, 0x1bf)
DC_LOC(3867, 85)
void ShutDown(const char* cInExitMessage)
{
    DATA(0x0069958d)
    static bool __inside__ = false;

    // The /Od SoD 3.1 body (0x593360) returns at once when re-entered.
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
                   DATA_COMPGEN(0x0067f7f4, shutDownCaption,
                                "\xb3\xcc\xd0\xf2\xd2\xe2\xcd\xe2\xd6\xd5\xd6\xb9"),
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

// The two compiler-generated destructors DeleteMainClasses instantiates:
// retail retains kb.obj's copies immediately after ShutDown.
VA_COMPGEN(0x004f3940, 0xA9, IMPLICIT_DTOR, combatManager)

VA_COMPGEN(0x004f39f0, 0x6D, IMPLICIT_DTOR, advManager)

VA(0x004f3a60, 0x4D)
DC_ADDRESS(0x0e3dfc, 0x4c)
MAC_ADDRESS(0x11560c, 0x88)
OD_ADDRESS(0x593c00, 0x59)
DC_LOC(3954, 11)
void FileError(const char* cBuf)
{
    char cTemp[500];

    sprintf(cTemp, (*GameText)[GENERAL_TEXT_FILE_OPEN_ERROR_FORMAT], cBuf);
    NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
}

VA(0x004f3ab0, 0x374)
DC_ADDRESS(0x0e3e48, 0x450)
MAC_ADDRESS(0x115694, 0x458)
OD_ADDRESS(0x593c70, 0x48e)
DC_LOC(3970, 102)
void CongratsWait(int mode, char* rank, int iBase, int iScore, int iDayz)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x593c79, unconfirmed in
    // Complete): Dreamcast's smk and a second zeroed local (name ours).
    Smack* smk = NULL;
    int x = 0;
    int i;
    int done = 0;
    char temp[100];
    message msg;
    int color = 281;
    font* currentFont = ResourceManager::GetFont("HiScore.fnt");
    const char* WinText[5] = {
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
            WinText[i], gpWindowManager->screenBitmap, i * 160, 450, 160, 100,
            font::TColor(color),
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        switch (i) {
        case CONGRATS_COLUMN_DAYS:
            sprintf(temp, DATA_COMPGEN(0x00660a1c, dialogDecimalFormat,
                "%d"), iDayz);
            break;
        case CONGRATS_COLUMN_BASE_SCORE:
            sprintf(temp, DATA_COMPGEN(0x00660a1c, dialogDecimalFormat,
                "%d"), iBase);
            break;
        case CONGRATS_COLUMN_DIFFICULTY:
            strcpy(temp, cDifficulty[gpGame->sSetup.difficulty]);
            break;
        case CONGRATS_COLUMN_SCORE:
            sprintf(temp, DATA_COMPGEN(0x00660a1c, dialogDecimalFormat,
                "%d"), iScore);
            break;
        case CONGRATS_COLUMN_RANK:
            strcpy(temp, rank);
            break;
        }
        currentFont->DrawBoundedString(
            temp, gpWindowManager->screenBitmap, i * 160, 540, 160, 50,
            font::TColor(color),
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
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
                    WinText[i], gpWindowManager->screenBitmap, i * 160, 450, 160, 100,
                    font::TColor(color),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                switch (i) {
                case CONGRATS_COLUMN_DAYS:
                    sprintf(temp, DATA_COMPGEN(0x00660a1c, dialogDecimalFormat,
                        "%d"), iDayz);
                    break;
                case CONGRATS_COLUMN_BASE_SCORE:
                    sprintf(temp, DATA_COMPGEN(0x00660a1c, dialogDecimalFormat,
                        "%d"), iBase);
                    break;
                case CONGRATS_COLUMN_DIFFICULTY:
                    strcpy(temp, cDifficulty[gpGame->sSetup.difficulty]);
                    break;
                case CONGRATS_COLUMN_SCORE:
                    sprintf(temp, DATA_COMPGEN(0x00660a1c, dialogDecimalFormat,
                        "%d"), iScore);
                    break;
                case CONGRATS_COLUMN_RANK:
                    strcpy(temp, rank);
                    break;
                }
                currentFont->DrawBoundedString(
                    temp, gpWindowManager->screenBitmap, i * 160, 540, 160, 50,
                    font::TColor(color),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            }
            VideoDrawRects();
        }
    }

    ResourceManager::Dispose(currentFont);
}

VA(0x004f3e30, 0x7A)
DC_ADDRESS(0x0e4298, 0x66)
MAC_ADDRESS(0x115aec, 0xd0)
OD_ADDRESS(0x594230, 0x83)
DC_LOC(4077, 12)
short game::get_base_map_score() const
{
    short turn = get_current_turn();
    playerData* pPlayer = gpGame->GetLocalPlayer();
    int gamePos = gpGame->GetLocalPlayerGamePos();

    short score = 200 - (turn + 10) / (pPlayer->numTowns + 5)
                  + (bDefeatedAllPlayers ? 25 : 0)
                  + (iWhichPlayerFoundGrail == gamePos ? 25 : 0);
    return score;
}

// DC kb.cpp:4096 records the base-score call as its own statement and
// 4097 the float scaling, so the short base score is a named local. VC6
// keeps this body unchanged; ShowCongrats' inline copy now reproduces
// retail's register choice (97.52 -> 100; an int local stays 97.52).
VA(0x004f3eb0, 0xA7)
DC_ADDRESS(0x0e4300, 0x2e)
MAC_ADDRESS(0x115bbc, 0x78)
OD_ADDRESS(0x5942e0, 0x3f)
DC_LOC(4095, 3)
short game::get_map_score() const
{
    short baseScore = get_base_map_score();
    return static_cast<short>(diffPercent[sSetup.difficulty]
                              * static_cast<float>(baseScore));
}

std::string get_campaign_name();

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
// get_map_score's single-expression body; its DC two-statement form matches.
VA(0x004f3f60, 0x357)
DC_ADDRESS(0x0e4330, 0x1be)
MAC_ADDRESS(0x115c34, 0x2a8)  // anchor-callee (CongratsWait/AddScoreToHighScore) + "Win Scenario"
OD_ADDRESS(0x594330, 0x250)
DC_LOC(4102, 55)
static void ShowCongrats(int hsType)
{
    // The /Od SoD 3.1 body (0x594330) declares these in this order.
    char cTemp[30];
    int score;
    int dayz;
    int base_score;
    int rating;
    std::string land_name;

    gpMouseManager->HidePointer();
    gpWindowManager->colorCyclingOn = 0;
    if (hsType == 1) {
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

    int monType = highScoreManager::GetMonType(score, hsType);
    sprintf(cTemp, GetArmyName(monType, 1));
    if (gpGame->bIsCheater)
        strcpy(cTemp, (*GameText)[GENERAL_TEXT_CHEATER]);
    cTemp[0] = static_cast<char>(toupper(cTemp[0]));
    VideoOpen(0x23, 0, 0, 0, 0, 1, false, true);
    gpSoundManager->StartMP3(
        DATA_COMPGEN(0x0066c29c, congratsMusicName, "Win Scenario"), 0, true);
    CongratsWait(hsType, cTemp, base_score, score, dayz);
    VideoClose();
    gpHighScoreManager->AddScoreToHighScore(score, dayz, rating, hsType,
                                           land_name.c_str());
    gpMouseManager->ShowPointer(false);
    gpWindowManager->colorCyclingOn = 1;
    gpWindowManager->FadeScreen(1, 4, false);
}

VA(0x004f42c0, 0x43)
DC_ADDRESS(0x0e44f0, 0x40)
MAC_ADDRESS(0x115edc, 0x8c)
OD_ADDRESS(0x594620, 0x5b)
DC_LOC(4168, 8)
void MemError()
{
    DATA(0x0069958e)
    static bool __inside__ = false;

    if (__inside__)
        return;
    __inside__ = true;
    sprintf(gText,
        DATA_COMPGEN(0x0067f694, memErrorFormat,
            "\n%s\n\n\xc4\xa7\xb7\xa8\xc3\xc5\xd6\xae\xd3\xa2\xd0\xdb\xce\xde\xb5\xd0III\xd3\xf6\xb5\xbd\xd2\xbb\xb8\xf6\xb4\xed\xce\xf3\n\n"),
        (*GameText)[GENERAL_TEXT_OUT_OF_MEMORY]);
    ShutDown(gText);
    __inside__ = false;
}

// Complete's body is empty (see kb.h).
DC_ADDRESS(0x0e4530, 0x78)
MAC_ADDRESS(0x115f68, 0x4)
DC_LOC(4187, 7)
void EarlyShutDownSystem()
{
}

VA(0x004f4310, 0x35)
DC_ADDRESS(0x0e45a8, 0x34)
OD_ADDRESS(0x5946c0, 0x57)
DC_LOC(4197, 9)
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

// Source-static and single-call: retail has no
// standalone body because /Ob2 expands the whole run into EarlySetup, where
// every `return 0` lands on the one ShutDown. The order is retail's; the
// four event/sign/tavern rows genuinely appear TWICE, once before the
// creature tables and once after.
DC_ADDRESS(0x0e45dc, 0x3d4)
MAC_ADDRESS(0x115f6c, 0x484)
DC_LOC(4214, 258)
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
    if (!InitializeCampaignMusicTraitsTable())
        return false;
    return true;
}

// SoD 3.1 /Od 0x594cf0 form: each cheat sets gpGame's cheater byte in place
// and the campaign's through t_campaign_state::setCheater (the chat handlers and
// cheatKillSide do the same; SoD has no free marking helper); one int
// counter serves the resource and spell loops, and the army cheat takes
// GetCurrHero()'s army (DC kb.cpp:4665 too).
VA(0x004f4350, 0x7F2)
DC_ADDRESS(0x0e49b0, 0x79c)
OD_ADDRESS(0x594cf0, 0x999)
DC_LOC(4477, 280)
int HandleAppSpecificMenuCommands(int idItem)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x594cf0, unconfirmed in
    // Complete): a local cleared here that nothing reads (name ours).
    int handled = 0;
    int i;
    hero* currentHero = NULL;
    if (gpCurPlayer && gpGame->GetCurrHeroId() != -1)
        currentHero = gpGame->GetCurrHero();

    switch (idItem) {
    case APP_MENU_EXIT:
        PostMessageA(hwndApp, WM_CLOSE, 0, 0);
        break;

    case APP_MENU_FORCE_VICTORY:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.setCheater(true);
        CheckEndGame(END_GAME_FORCE_VICTORY);
        break;

    case APP_MENU_FORCE_DEFEAT:
        CheckEndGame(END_GAME_FORCE_DEFEAT);
        break;

    case APP_MENU_TOGGLE_VIEW_ALL:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.setCheater(true);
        gpAdvManager->DebugViewAll = !gpAdvManager->DebugViewAll;
        if (gpAdvManager->DebugViewAll)
            CheckMenuItem(hmnuApp, APP_MENU_TOGGLE_VIEW_ALL, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_TOGGLE_VIEW_ALL, MF_UNCHECKED);
        break;

    case APP_MENU_CHEAT_REVEAL: {
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.setCheater(true);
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
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.setCheater(true);
        if (currentHero)
            currentHero->currMobility = APP_MENU_MOVEMENT_BONUS;
        break;

    case APP_MENU_CHEAT_RESOURCES: {
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.setCheater(true);
        for (i = 0; i < NUM_RESOURCES; i++) {
            gpCurPlayer->resources[i] +=
                i == GOLD ? APP_MENU_GOLD_BONUS
                                 : APP_MENU_RESOURCE_BONUS;
        }
        if (gpAdvManager->advWindow)
            gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
        break;
    }

    case APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.setCheater(true);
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
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.setCheater(true);
        gpCombatManager->DebugShowHiddenObjects = !gpCombatManager->DebugShowHiddenObjects;
        if (gpCombatManager->DebugShowHiddenObjects)
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS, MF_UNCHECKED);
        gpCombatManager->DrawFrame(true, false, false, 0, true, false);
        break;

    case APP_MENU_COMBAT_SHOW_BLOCKED_HEXES:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.setCheater(true);
        gpCombatManager->DebugShowBlockedHexes = !gpCombatManager->DebugShowBlockedHexes;
        if (gpCombatManager->DebugShowBlockedHexes)
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_BLOCKED_HEXES, MF_CHECKED);
        else
            CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_BLOCKED_HEXES, MF_UNCHECKED);
        gpCombatManager->bBackgroundDrawn = 0;
        gpCombatManager->DrawFrame(true, false, false, 0, true, false);
        break;

    case APP_MENU_COMBAT_ORDINAL_B79E:
        break;

    case APP_MENU_COMBAT_REBUILD_OBSTACLES:
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.setCheater(true);
        gpCombatManager->PlaceAllObstacles();
        gpCombatManager->DrawFrame(true, false, false, 0, true, false);
        break;

    default:
        if (idItem >= APP_MENU_ARMY_FIRST && idItem < APP_MENU_ARMY_LAST) {
            gpGame->bIsCheater = 1;
            if (gbInCampaign)
                gpGame->sCampaign.setCheater(true);
            if (gpGame->GetCurrHeroId() != -1) {
                gpGame->GiveArmy(&gpGame->GetCurrHero()->heroArmy,
                    idItem - APP_MENU_ARMY_FIRST, APP_MENU_ARMY_QUANTITY, -1);
                gpAdvManager->UpdBottomView(true, true, true);
            }
            break;
        }

        if (idItem >= APP_MENU_SECONDARY_FIRST
                && idItem < APP_MENU_SECONDARY_LAST) {
            gpGame->bIsCheater = 1;
            if (gbInCampaign)
                gpGame->sCampaign.setCheater(true);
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
            gpGame->bIsCheater = 1;
            if (gbInCampaign)
                gpGame->sCampaign.setCheater(true);
            type_artifact artifact(
                TArtifact(idItem - APP_MENU_ARTIFACT_FIRST));
            if (currentHero)
                currentHero->GiveArtifact(artifact, false, false);
        }

        else if (idItem >= APP_MENU_SPELL_ALL
                && idItem < APP_MENU_SPELL_LAST) {
            if (gpCombatManager->status == baseManager::STATUS_ACTIVE)
                currentHero = gpCombatManager->Heroes[gpCombatManager->currControl];
            if (currentHero) {
                type_artifact artifact(eArtifactNone);
                gpGame->bIsCheater = 1;
                if (gbInCampaign)
                    gpGame->sCampaign.setCheater(true);
                if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
                    artifact.type = TArtifact(eArtifactSpellbook);
                    currentHero->GiveArtifact(artifact, true, true);
                }

                switch (idItem) {
                case APP_MENU_SPELL_ALL: {
                    for (i = 0; i < kNumSpells; i++)
                        currentHero->AddSpell(i);
                    break;
                }

                case APP_MENU_SPELL_SCHOOL_FIRST:
                case APP_MENU_SPELL_SCHOOL_SECOND:
                case APP_MENU_SPELL_SCHOOL_THIRD:
                case APP_MENU_SPELL_SCHOOL_FOURTH: {
                    for (i = 0; i < kNumSpells; i++) {
                        if (akSpellTraits[i].m_school
                                & (eSchoolAir << (idItem - APP_MENU_SPELL_SCHOOL_FIRST)))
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
                currentHero->mana = APP_MENU_SPELL_POINTS;
            }
        }
        return 1;
    }

    return 0;
}

VA(0x004f4b50, 0x42)
DC_ADDRESS(0x0e514c, 0x50)
OD_ADDRESS(0x5958f0, 0x5d)
DC_LOC(4761, 17)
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

// DC supplies the public identity and signature.
// The walk is modulo eight, calls IsHuman, honours the disabled flag at
// game+0x1f636 and stops when the scan wraps to its starting seat.
VA(0x004f4ba0, 0x5F)
DC_ADDRESS(0x0e519c, 0x76)
MAC_ADDRESS(0x1163f0, 0xcc)  // anchor-caller (remote 0x556780)
OD_ADDRESS(0x595970, 0x9a)
DC_LOC(4781, 20)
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

VA(0x004f4c00, 0x2AA)
DC_ADDRESS(0x0e5214, 0x94)
MAC_ADDRESS(0x1164bc, 0x2c4)
OD_ADDRESS(0x595a30, 0x2ba)
DC_LOC(4806, 38)
void HandleRemoteDeadPlayerExit(int iDPGamePos, bool showMsg)
{
    if (!gbRemoteOn)
        return;
    if (iDPGamePos == gpGame->GetLocalPlayerGamePos()) {
        int nextPlayer = GetNextHumanPlayer(iDPGamePos);
        if (nextPlayer != -1) {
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
                for (i = 0; i < 2; i++) {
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

// The helper is source-static and only oldmain calls
// it; retail therefore contains these two stores solely in the caller.
DC_ADDRESS(0x0e52a8, 0x10)
MAC_ADDRESS(0x116780, 0x20)
DC_LOC(4855, 3)
static int CheckMem()
{
    giTotalHighMem = 16000;
    giHighMemBuffer = 8000;
    return 1;
}

// Dreamcast supplies the switch order, helper
// boundaries, statement groups and text-wrapping scopes. Retail corroborates
// the Complete-only Conflux enum insertion, every field offset, packed
// qualifier interpretation, table stride, literal, and the final CFG.
VA(0x004f4eb0, 0xEC9)
DC_ADDRESS(0x0e52b8, 0x6a8)
MAC_ADDRESS(0x1167a0, 0xa80)  // linkorder + anchor-callee
OD_ADDRESS(0x595e20, 0xb50)
DC_LOC(4897, 234)
void type_dialog_icon::set(EGameResource _resource, long _qualifier)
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
    // id from m_qualifier again at each GetArmyName call; VC6 folds the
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
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier);
        else if (m_qualifier == 0)
            m_text = DATA_COMPGEN(0x00691210, dialogEmptyText, "");
        else if (m_qualifier < -100000)
            m_text = format_string(
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier + 100000);
        else
            m_text = format_string((*GameText)[GENERAL_TEXT_PER_DAY_FORMAT], -m_qualifier);
        m_spriteName = DATA_COMPGEN(
            0x00660114, dialogResourceSprite, "resour82.def");
        m_spriteFrameIndex = m_resource;
        break;

    case RES_SMALL_GOLD:
        if (m_qualifier > 0)
            m_text = format_string(
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier);
        else if (m_qualifier == 0)
            m_text = DATA_COMPGEN(0x00691210, dialogEmptyText, "");
        else if (m_qualifier < -100000)
            m_text = format_string(
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier + 100000);
        else
            m_text = format_string((*GameText)[GENERAL_TEXT_PER_DAY_FORMAT], -m_qualifier);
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
        m_text = gColors[m_qualifier];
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
            m_text = format_string(
                DATA_COMPGEN(0x006778a4, dialogQuantityFormat, "%d %s"),
                static_cast<unsigned short>(m_qualifier),
                gStatNames[m_spriteFrameIndex]);
        else
            m_text = format_string(
                DATA_COMPGEN(0x00677278, dialogBonusFormat, "+%d %s"),
                m_qualifier, gStatNames[m_spriteFrameIndex]);
        break;

    case RES_MONSTER: {
        unsigned long count = HIWORD(m_qualifier);
        m_spriteFrameIndex = LOWORD(m_qualifier) + 2;
        if (count != 0) {
            m_text = format_string(
                DATA_COMPGEN(0x006778a4, dialogQuantityFormat, "%d %s"),
                count, GetArmyName(LOWORD(m_qualifier), count));
        } else {
            m_text = GetArmyName(LOWORD(m_qualifier), 2);
        }
        m_spriteName = DATA_COMPGEN(
            0x006601e0, dialogCreatureSprite, "twcrport.def");
        break;
    }

    case RES_SECONDARY_SKILL:
        m_text = gSecondarySkillLevels[m_qualifier % 3];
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
            m_text = (*GameText)[GENERAL_TEXT_ONE_LEVEL_BONUS];
        } else if (m_qualifier == 0) {
            m_text = DATA_COMPGEN(0x00691210, dialogEmptyText, "");
        } else {
            m_text = format_string(
                DATA_COMPGEN(0x00660a1c, dialogDecimalFormat, "%d"),
                m_qualifier);
        }
        break;

    case RES_MANA:
        m_spriteName = DATA_COMPGEN(
            0x006601f0, dialogPrimarySkillSprite, "pskill.def");
        m_spriteFrameIndex = 5;
        m_text = format_string(
            DATA_COMPGEN(0x006778a4, dialogQuantityFormat, "%d %s"),
            m_qualifier, (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL]);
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
        // Both retail and the Dreamcast delay slot store the grown width
        // before entering min; the clamp is a second assignment.
        m_textWidth = m_textWidth * 3 / 2;
        m_textWidth = min(m_textWidth, g_dialogIconMaxTextWidth);
        lines = smallFont->LineLength(m_text.c_str(), m_textWidth);
        m_textHeight = lines * smallFont->fs.height;
        if (m_textWidth == g_dialogIconMaxTextWidth)
            break;
    }
}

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
// operands before _cpp_max selects their address (the public-name
// compatibility shim changes that boundary and is lower). Native
// 0x117330..0x117370 selects member/local addresses directly; keep the long
// locals and let each compiler's library resolve them. DC 5317/5319 and
// 5321/5323 scopes support the else-if; retail jumps past the second
// predicate after the popup store. It keeps distinct 5312/5315
// maximum/rounding groups and 5328/5329 base-height/text additions. DC5430
// at 0xe5ea8 advances the current icon inside the placement loop,
// independently of its inner counter; retail's pre-loop ECX += inRow is VC6
// strength reduction of that per-element cursor, not a bulk source step.
// The SoD 3.1 /Od body (0x596c50) gives the locals: i is the icon cursor
// of every walk, the placement included; icons_per_line is also the width
// pass's count and each placement row's count; row serves the height
// sums too; currentFont, boxHeight and lines come in that order before the
// text pass. The Chinese build widens the box (612 by 356, no 40-pixel
// start width, no 60-pixel frame allowance; version notes).
VA(0x004f5d80, 0x51C)
DC_ADDRESS(0x0e5960, 0x574)
MAC_ADDRESS(0x117220, 0xa8c)  // anchor-caller (get_quickview_size/NormalDialog) + dc-order-map
DC_LOC(5206, 229)
void CalculateNormalDialogSize(TNormalDialogInfo& dialog_info)
{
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
        if (dialog_info.icons[i].m_resource != -1)
            numIcons++;
    iconRows = (numIcons + 3) / 4;
    if (iconRows > 0)
        icons_per_line = (numIcons + iconRows - 1) / iconRows;
    for (i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++) {
        if (dialog_info.icons[i].m_resource != -1) {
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

    // Chinese: the box keeps NormalDialog's 612-pixel start width here;
    // Complete and the English builds restart from 40.
    if (numIcons > 0) {
        icons_per_line = (numIcons + iconRows - 1) / iconRows;
        // Mac retail reloads the initialized width for this maximum.
        dialog_info.width = max(dialog_info.width,
                                 icons_per_line * widest_icon
                                     + (icons_per_line - 1) * (spacing + 40)
                                     + 40);
    }

    font* currentFont = medFont;
    // Chinese: no 60-pixel frame allowance (Complete and English: 60).
    int boxHeight = 0;
    int lines;
    dialog_info.m_textExpansion = false;
    // Chinese: the text column and the box are at least 612 pixels wide
    // (Complete and English: 256).
    dialog_info.text_widget_width = max(
        612, currentFont->longest_word_length(dialog_info.dialog_text.c_str()));
    int maximum_width =
        currentFont->LongestLineWidth(dialog_info.dialog_text.c_str());
    // DC 5282 clears this byte; 5300 sets it after growth and 5308 tests it.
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
        && dialog_info.width < 612)
        dialog_info.width = 612;
    dialog_info.text_widget_width = dialog_info.width - 50;

    boxHeight += dialog_info.text_widget_height;
    if (numIcons > 0) {
        boxHeight += 20;
        for (row = 0; row < iconRows; row++)
            boxHeight += icon_height[row] + label_height[row];
        boxHeight += (iconRows - 1) * 20;
    }
    if (dialog_info.iMBType != NORMAL_DIALOG_POPUP)
        boxHeight += 50;
    dialog_info.height = (boxHeight + 63) & ~63;
    // Chinese: at least 356 pixels high (Complete and English: 128).
    dialog_info.height = max(dialog_info.height, 356);
    dialog_info.text_widget_y += (dialog_info.height - boxHeight) / 2;
    // Quirk: the off-screen tests use the last pixel, so a box that ends
    // one pixel short of the edge is re-centred too.
    if (dialog_info.x == -1
        || dialog_info.width + dialog_info.x >= WINDOW_SCREEN_WIDTH - 1)
        dialog_info.x = (WINDOW_SCREEN_WIDTH - dialog_info.width) / 2;
    if (dialog_info.y == -1
        || dialog_info.height + dialog_info.y >= WINDOW_SCREEN_HEIGHT - 1)
        dialog_info.y = (WINDOW_SCREEN_HEIGHT - dialog_info.height) / 2;
    if (numIcons == 0)
        return;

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
            // DC5430 advances the current icon before the inner backedge.
            i++;
        }
        iconY += icon_height[1] + label_height[1] + 20;
    }
}

VA(0x004f62a0, 0x162)
DC_ADDRESS(0x0e5ed4, 0x8c)
MAC_ADDRESS(0x117cac, 0xec)
OD_ADDRESS(0x597640, 0xe4)
DC_LOC(5441, 26)
void get_quickview_size(const char* text, int* width, int* height)
{
    TNormalDialogInfo dialog_info;
    dialog_info.dialog_text = text;
    dialog_info.x = -1;
    dialog_info.y = -1;
    dialog_info.iMBType = NORMAL_DIALOG_POPUP;
    for (int i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        dialog_info.icons[i].set(const_no_resource, 0);
    CalculateNormalDialogSize(dialog_info);
    *width = dialog_info.width;
    *height = dialog_info.height;
}

// The normal dialog NormalDialog builds. Defined with a zero after
// MemError: retail lays it out behind the three __inside__ latches, at the
// end of kb.obj's zero run (definition order; docs/vc6/data-layout.md).
DATA(0x00699590)
static TDialogBox* g_normalDialogWindow = NULL;

// DC kb.cpp:5478..5479 returns gpNormalDialogWindow.
DC_ADDRESS(0x0e5f60, 0x6)
MAC_ADDRESS(0x117eb0, 0x8)
DC_LOC(5478, 2)
TDialogBox* GetCurrentNormalDialog()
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
OD_ADDRESS(0x597980, 0x48)
DC_LOC(5488, 3)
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
VA(0x004f6570, 0x29B)
DC_ADDRESS(0x0e5fbc, 0x120)
MAC_ADDRESS(0x117f10, 0x224)  // anchor-callee
DC_LOC(5499, 30)
void NormalDialog(const char* cText, int iMBType, int x, int y,
    int iResType1, int iResExtra1, int iResType2, int iResExtra2,
    int iSpecial, int iTimeout, int iResType3, int iResExtra3)
{
    TNormalDialogInfo dialog_info;
    dialog_info.dialog_text = cText;
    dialog_info.x = x;
    dialog_info.y = y;
    // Chinese: Complete and the English builds start from 256 by 128.
    dialog_info.width = 612;
    dialog_info.height = 356;
    dialog_info.text_widget_x = 20;
    dialog_info.text_widget_y = 30;
    dialog_info.iMBType = iMBType;
    dialog_info.iSpecial = iSpecial;
    dialog_info.timeout = iTimeout;
    dialog_info.icons[0].set(static_cast<EGameResource>(iResType1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */, iResExtra1);
    dialog_info.icons[1].set(static_cast<EGameResource>(iResType2) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */, iResExtra2);
    dialog_info.icons[2].set(static_cast<EGameResource>(iResType3) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */, iResExtra3);
    for (int i = 3; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; i++)
        dialog_info.icons[i].set(const_no_resource, -1);
    CalculateNormalDialogSize(dialog_info);
    DoNormalDialog(dialog_info);
}

DATA(0x00699254)
static int gbFunctionComplete;

void PollSound();
int NormalDialogHandler(message& msg);
static int WaitHandler(message& msg);

// The implicit copy constructor of type_dialog_icon: DoNormalDialog takes
// its TNormalDialogInfo BY VALUE, and extended_dialog calls this one eight
// times building that by-value argument.
VA_COMPGEN(0x004f6810, 0x179, IMPLICIT_COPY_CTOR, type_dialog_icon)
MAC_COMPGEN_ADDRESS(0x118134, 0xac, IMPLICIT_COPY_CTOR, type_dialog_icon)

VA(0x004f6990, 0xC8C)
DC_ADDRESS(0x0e60dc, 0xc14)
MAC_ADDRESS(0x1181e0, 0x12f8)
DC_LOC(5531, 370)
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

    if (!giDialogTimeout && g_turnDuration.IsClose(15000))
        giDialogTimeout = GameTime::Get() + 15000;

    if (!giDialogTimeout && pDPlay) {
        CNetMsgHandler* pNetMsgHandler = pDPlay->GetNetMsgHandler();
        if (pNetMsgHandler && pNetMsgHandler->GetAbortPopupMsg())
            giDialogTimeout = GameTime::Get() + 15000;
    }

    if (gbGameOver)
        giDialogTimeout = 0;

    TDialogBox* pSaveNormalDialogWindow;
    int SaveNormalDialogType;
    int SaveNormalDialogSelection;
    giNormalDialogStart = GameTime::Get();
    pSaveNormalDialogWindow = g_normalDialogWindow;
    SaveNormalDialogType = giNormalDialogMBType;
    SaveNormalDialogSelection = g_normalDialogReturnValue;
    giNormalDialogMBType = dialog_info.iMBType;
    g_normalDialogReturnValue = -1;

    // The Chinese SoD 3.1 executable fits the dialog and text separately.
    if (dialog_info.x + dialog_info.width >= WINDOW_SCREEN_WIDTH || dialog_info.x < 0) {
        dialog_info.x = 16;
        dialog_info.width = WINDOW_SCREEN_WIDTH - 32;
    }
    if (dialog_info.text_widget_x + dialog_info.text_widget_width >= WINDOW_SCREEN_WIDTH
            || dialog_info.text_widget_x < 0) {
        dialog_info.text_widget_x = 16;
        dialog_info.text_widget_width = WINDOW_SCREEN_WIDTH - 32;
    }

    g_normalDialogWindow = new TDialogBox(
        dialog_info.x, dialog_info.y,
        dialog_info.width, dialog_info.height,
        heroWindow::SAVEBACK | heroWindow::DROP_SHADOW);
    if (!g_normalDialogWindow) {
        MemError();
    }

    // Dead in retail (never read; SoD 3.1 /Od 0x598065, unconfirmed in Complete):
    // The palette broadcast takes the message fields as separate arguments.
    message msg;
    playerData* localPlayer = gpGame->GetLocalPlayer();
    if (localPlayer) {
        for (int id = g_normalDialogWindow->beginID;
             id <= g_normalDialogWindow->endID; ++id) {
            g_normalDialogWindow->BroadcastMessage(
                MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS, id,
                gpGame->GetLocalPlayerGamePos());
        }
    }

    const int textWidgetId = 1;
    std::vector<widget*> widgets;
    textWidget* text;

    if (dialog_info.m_textExpansion) {
        widgets.push_back(new type_text_scroller(
            dialog_info.dialog_text.c_str(),
            dialog_info.text_widget_x, dialog_info.text_widget_y,
            dialog_info.text_widget_width, dialog_info.text_widget_height,
            DATA_COMPGEN(0x0065f2ec, normalDialogMediumFont,
                         "medfont.fnt"),
            font::PRIMARY, slider::BROWN));
    } else {
        text = new textWidget(
            dialog_info.text_widget_x, dialog_info.text_widget_y,
            dialog_info.text_widget_width, dialog_info.text_widget_height,
            dialog_info.dialog_text.c_str(),
            DATA_COMPGEN(0x0065f2ec, normalDialogMediumFont,
                         "medfont.fnt"),
            font::PRIMARY, textWidgetId, font::CENTER_JUSTIFIED, 0, 8);
        widgets.push_back(text);
    }

    int LeftButtonLoc = dialog_info.width / 2 - 74;
    if (LeftButtonLoc < 1)
        LeftButtonLoc = 1;

    int rightButtonLoc = dialog_info.width / 2 + 8;
    if (rightButtonLoc > dialog_info.width - 66)
        rightButtonLoc = dialog_info.width - 66;
    int centerButtonLoc = (dialog_info.width - 66) / 2;
    int buttonY = dialog_info.height - 62;

    button* dialogButton;
    border* frame;
    switch (dialog_info.iMBType) {
    case NORMAL_DIALOG_YESNO: {
        frame = new bitmapBorder(
            LeftButtonLoc, buttonY, 66, 32, 0x7869,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        dialogButton = new button(
            LeftButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_ACCEPT,
            DATA_COMPGEN(0x00670160, normalDialogOkayButton, "iOkay.def"),
            0, 1, false, KEYCODE_ENTER, 2);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);

        frame = new bitmapBorder(
            rightButtonLoc, buttonY, 66, 32, 0x786a,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        dialogButton = new button(
            rightButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_DECLINE,
            DATA_COMPGEN(0x00660b04, normalDialogCancelButton,
                         "iCancel.def"),
            0, 1, false, KEYCODE_ESCAPE, 2);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);
        break;
    }

    case NORMAL_DIALOG_OK_CANCEL:
    case NORMAL_DIALOG_CHOOSE_OPTIONAL: {
        frame = new bitmapBorder(
            rightButtonLoc, buttonY, 66, 32, 0x7865,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        dialogButton = new button(
            rightButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_CANCEL,
            DATA_COMPGEN(0x00660b04, normalDialogCancelButton,
                         "iCancel.def"),
            0, 1, false, KEYCODE_ESCAPE, 2);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);

        frame = new bitmapBorder(
            LeftButtonLoc, buttonY, 66, 32, 0x7866,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        dialogButton = new button(
            LeftButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_OK,
            DATA_COMPGEN(0x00670160, normalDialogOkayButton, "iOkay.def"),
            0, 1, false, KEYCODE_ENTER, 2);
        if (dialog_info.iMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL)
            dialogButton->enable(false);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);
        break;
    }

    case NORMAL_DIALOG_DEFAULT:
    case NORMAL_DIALOG_WAIT_OK: {
        frame = new bitmapBorder(
            centerButtonLoc, buttonY, 66, 32, 0x7866,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        dialogButton = new button(
            centerButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_OK,
            DATA_COMPGEN(0x00670160, normalDialogOkayButton, "iOkay.def"),
            0, 1, false, KEYCODE_ENTER, 2);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);
        break;
    }

    case NORMAL_DIALOG_CHOOSE: {
        frame = new bitmapBorder(
            centerButtonLoc, buttonY, 66, 32, 0x7866,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        dialogButton = new button(
            centerButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_OK,
            DATA_COMPGEN(0x00670160, normalDialogOkayButton, "iOkay.def"),
            0, 1, false, KEYCODE_ENTER, 2);
        dialogButton->enable(false);
        widgets.push_back(frame);
        widgets.push_back(dialogButton);
        break;
    }

    case NORMAL_DIALOG_WAIT_CANCEL: {
        frame = new bitmapBorder(
            centerButtonLoc, buttonY, 66, 32, 0x7865,
            DATA_COMPGEN(0x0067016c, normalDialogButtonBorder,
                         "Box64x30.pcx"), 0x800);
        dialogButton = new button(
            centerButtonLoc + 1, buttonY + 1, 64, 30,
            DIALOG_RETURN_CANCEL,
            DATA_COMPGEN(0x00660b04, normalDialogCancelButton,
                         "iCancel.def"),
            0, 1, false, KEYCODE_ESCAPE, 2);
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
            -1, dialog_info.icons[i].m_spriteName.c_str(),
            dialog_info.icons[i].m_spriteFrameIndex,
            0, false, 0, iconWidget::ICON_STYLE_PLAIN);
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
                DATA_COMPGEN(0x0065f2f8, normalDialogSmallFont,
                             "smalfont.fnt"),
                font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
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
            0x7809 + i,
            dialog_info.icons[i].m_resource,
            dialog_info.icons[i].m_qualifier);
        frame->set_visible(false);
        widgets.push_back(frame);
    }

    if (dialog_info.iSpecial == 1) {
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
            DATA_COMPGEN(0x0065f2ec, normalDialogMediumFont,
                         "medfont.fnt"),
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
        if (!text) {
            MemError();
        }
        widgets.push_back(text);
    }

    for (i = 0; i < widgets.size(); ++i)
        g_normalDialogWindow->AddWidget(widgets[i], -1);

    mouseManager::EPointerSet oldSet = gpMouseManager->GetSet();
    int oldFrame = gpMouseManager->GetFrame();
    gpMouseManager->ShowPointer(true);
    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

    VideoPause();
    if (gbGoSolo)
        giDialogTimeout = GameTime::Get() + 2000;

    if (dialog_info.iMBType == NORMAL_DIALOG_WAIT_CANCEL
            || dialog_info.iMBType == NORMAL_DIALOG_WAIT_OK) {
        gpWindowManager->DoDialog(g_normalDialogWindow, WaitHandler, 0);
    } else if (dialog_info.iMBType == NORMAL_DIALOG_POPUP) {
        g_normalDialogWindow->x = (WINDOW_SCREEN_WIDTH - g_normalDialogWindow->width) / 2;
        gpWindowManager->DoQuickView(g_normalDialogWindow);
    } else {
        gpWindowManager->DoDialog(
            g_normalDialogWindow, NormalDialogHandler, 0);
    }
    VideoResume();

    delete g_normalDialogWindow;
    gpMouseManager->SetPointer(oldFrame, oldSet);
    g_normalDialogWindow = pSaveNormalDialogWindow;

    for (i = 0; i < widgets.size(); ++i)
        delete widgets[i];

    g_normalDialogReturnValue = SaveNormalDialogSelection;
    giNormalDialogMBType = SaveNormalDialogType;
}

VA(0x004f7620, 0x66)
DC_ADDRESS(0x0e1b94, 0x62)
MAC_ADDRESS(0x111ba0, 0xc4)
OD_ADDRESS(0x599520, 0xac)
DC_LOC(2279, 45)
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

// The Dreamcast supplies the identity, the exact
// parameter list and the eight-icon paging shape. Complete uses 256x128 with
// the text widget at 25,30, the NORMAL_DIALOG_DEFAULT type and the -1
// special, and leaves the two text-widget extents and the expansion flag for
// CalculateNormalDialogSize to fill in. DC records the page index as long i,
// separate from the eight-icon slot index; timeout is stored before the
// geometry.
VA(0x004f7690, 0x312)
DC_ADDRESS(0x0e6cf0, 0x13a)
MAC_ADDRESS(0x1194d8, 0x254)  // anchor-global + dc parameter list
DC_LOC(5909, 42)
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
        // Chinese: Complete and the English builds start from 256 by 128.
        dialog_info.width = 612;
        dialog_info.height = 356;
        dialog_info.text_widget_x = 25;
        dialog_info.text_widget_y = 30;
        dialog_info.iMBType = NORMAL_DIALOG_DEFAULT;
        dialog_info.iSpecial = -1;

        for (icon = 0; icon < count; ++icon) {
            dialog_info.icons[icon].set(static_cast<EGameResource>(resources[i].resource) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */, resources[i].qualifier);
            ++i;
        }
        // DC 5943 advances the index before set.
        while (icon < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT)
            dialog_info.icons[icon++].set(const_no_resource, -1);

        // Only the first resource page uses the supplied description.
        text = "";
        CalculateNormalDialogSize(dialog_info);
        DoNormalDialog(dialog_info);
    } while (i < resources.size());
}

VA(0x004f79b0, 0x25)
DC_ADDRESS(0x0e6e2c, 0x24)
MAC_ADDRESS(0x11972c, 0x38)  // decorated identity + map-extents arithmetic
OD_ADDRESS(0x599820, 0x3b)
DC_LOC(5954, 3)
unsigned short GetMapExtra(int x, int y, int z)
{
    return mapExtra[x + y * MAP_WIDTH + z * MAP_WIDTH * MAP_HEIGHT];
}

VA(0x004f79e0, 0x24)
DC_ADDRESS(0x0e6e50, 0x64)
MAC_ADDRESS(0x119764, 0x38)  // decorated identity + map-extents arithmetic
OD_ADDRESS(0x599870, 0x3a)
DC_LOC(5960, 3)
unsigned short* GetMapExtraPtr(int x, int y, int z)
{
    return &mapExtra[x + y * MAP_WIDTH + z * MAP_WIDTH * MAP_HEIGHT];
}
