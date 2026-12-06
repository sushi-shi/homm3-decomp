// The game's shared globals.
//
// Every definition below was moved here from the unit that referenced it.
// Each address lies in the ranges above.
//
// Names. Two names that collide in that order are placed in reverse order
// of first declaration (docs/vc6/data-layout.md).

#include <bitset>
#include <string>

#include "global.h"

#include "advmgr.h"
#include "cmbtmgr.h"
#include "command.h"
#include "findpath.h"
#include "font.h"
#include "game.h"
#include "gametypewindow.h"
#include "hero.h"
#include "herospec.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "netgame.h"
#include "newgame.h"
#include "palette.h"
#include "philai.h"
#include "prefs.h"
#include "puzzlewindow.h"
#include "remote.h"
#include "singleselectionwindow.h"
#include "soundmgr.h"
#include "terrain.h"
#include "timer.h"
#include "town.h"
#include "tradpost.h"
#include "wingraph.h"
#include "winmgr.h"

CTimer GlobalTimer(0);

int gHeroGoldCost = 2500;
tilePoint normalDirTable[MAP_DIRECTION_COUNT] = {
    { 0, -1, 16 },
    { 1, -1, 16 },
    { 1, 0, 16 },
    { 1, 1, 16 },
    { 0, 1, 16 },
    { -1, 1, 16 },
    { -1, 0, 16 },
    { -1, -1, 16 }
};
int gInitResourcesHuman[5][NUM_RESOURCES] = {
    { 30, 15, 30, 15, 15, 15, 30000 },
    { 20, 10, 20, 10, 10, 10, 20000 },
    { 15, 7, 15, 7, 7, 7, 15000 },
    { 10, 4, 10, 4, 4, 4, 10000 },
    { 0, 0, 0, 0, 0, 0, 0 }
};
int gInitResourcesComputer[5][NUM_RESOURCES] = {
    { 5, 2, 5, 2, 2, 2, 5000 },
    { 10, 4, 10, 4, 4, 4, 7500 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 }
};
int gMineCharacteristics[NUM_RESOURCES] = { 2, 1, 2, 1, 1, 1, 1000 };
// InterpretCommandLine and StartLocalPlayerTurn.
int giDebugLevel = 0;
signed char gSpellLimits[5] = { 5, 4, 3, 2, 1 };
signed char gbArrow[8][8] = {
    { 8, 0, 0, 0, 8, 16, 16, 16 },
    { 17, 9, 1, 1, 1, 9, 17, 17 },
    { 18, 18, 10, 2, 2, 2, 10, 18 },
    { 19, 19, 19, 11, 3, 3, 3, 11 },
    { 12, 20, 20, 20, 12, 4, 4, 4 },
    { 5, 13, 21, 21, 21, 13, 5, 5 },
    { 6, 6, 14, 22, 22, 22, 14, 6 },
    { 7, 7, 7, 15, 23, 23, 23, 15 }
};
int gbInDialog = 0;
int gbInSetupDialog = 0;
int gbInSmackMgr = 0;
int glBottomRefresh = 0;
int gbBothMachinesWin95 = 0;
int gbGotFirstHeartbeat = 0;
HMENU gDefaultMenu = NULL;
HMENU gCombatMenu = NULL;
int gbProcessingCombatAction = 0;
eNetGameType iMPNetProtocol = MP_SINGLE;
float gfSSLogisticsMod[kNumMasteries] = { 1.0f, 1.1f, 1.2f, 1.3f };
float gfSSNavigationMod[kNumMasteries] = { 1.0f, 1.33f, 1.66f, 2.0f };
float gfSSArcheryMod[kNumMasteries] = { 1.0f, 1.1f, 1.25f, 1.5f };
float gfSSAIArcheryMod[kNumMasteries] = { 1.0f, 1.04f, 1.1f, 1.2f };
// The build-cheat latch: townManager::Main drains it every pass (-1 =
// empty, 100 = build everything, else one building id).
int giDebugBuildingToBuild = -1;
unsigned char giTerrainToMusicTrack[9] = { 8, 7, 3, 4, 5, 9, 10, 6, 2 };
// Both int, -1 in both builds.
int giDeferObjDrawX = -1;
int giDeferObjDrawY = -1;
// The three consecutive eleven-float market-efficiency rows.
float fTradingPostEfficency[11] = {
    0.0f, 0.1f, 0.15f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.5f
};
float fArtifactEfficency[11] = {
    0.0f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.55f, 0.6f, 0.6f
};
float fCreatureEfficency[11] = {
    0.0f, 0.3f, 0.45f, 0.5f, 0.65f, 0.7f, 0.85f, 0.9f, 1.0f, 1.0f, 1.0f
};
// PuzzleDraw brackets CompleteDraw with this flag.
int gbDrawingPuzzle = 0;
int MAP_WIDTH = 72;
int MAP_HEIGHT = 72;
unsigned short* mapExtra = NULL;
int gbClosingApp = 0;
bool gbForegroundApp = true;
unsigned long glMilliCounter = 0;
// InitVars loads these five font resources; smallFont was also declared
// under the g_unnamed698a08 name.
font* tinyFont = NULL;
font* smallFont = NULL;
font* medFont = NULL;
font* bigFont = NULL;
font* caligFont = NULL;
int gbAllowTextEntryEscape = 1;
int giCycleType = 0;
int giScreenScroll = 1;
int gbSendMouseMoveMessages = 0;
// No Windows code reads it.
unsigned char giMapSizes[4] = { 36, 72, 108, 144 };
int gbDontTryRedbook = 0;
int gbDontTryMIDI = 0;
int gbDontTryDigital = 0;
int gbNoCDRom = 0;
int gbLeaveNetBoxAlone = 0;
// The /NWCGRAIL command-line switch.
int gbCheatMenus = 0;
int gbUseWaveout = 0;
int gbShowAllMaps = 0;

// Uninitialized objects, in address order. Zero for DoNewGame, one for
// DoLoadGame.
unsigned char giSetupGameType;
char cOverrideMIDIDriver[16];
unsigned char bSaveMusicPosition[60];
char gcBotViewText[152];
void* hMainWindow;
char gText[768];
// The exit-command latch: ProcessKeyPress's
// N, L, ESC and I arms, ProcessDeSelect's adventure-options arm and
// DoSystemOptions store the command the front end reads once the adventure
// loop ends.
int gGameCommand;
int giTCPHostStatus;
int giTCPNumPlayers;
__int64 gTownEligibleBuildMask[kNumTownTypes];
int giHeroScreenSrcIndex;
int iCombatControlNetPos[2];
bool gbSurrenderWin;
int giMonthTypeExtra;
bool gbInCampaign;
type_week_type giWeekType;
char gcTCPAddress[21];
int bFreshSave;
int gbHitEvent;
int gbTextEntryEscaped;
// Shared absolute deadline used by dialogs.
unsigned long giDialogTimeout;
// Adventure-turn ownership for this machine.
int gbThisNetGotAdventureControl;
int giCurWatchPlayer;
int giTCPType;
__int64 gHierarchyMask[kNumTownTypes][MAX_BUILDING_TYPE];
// Its cell immediately follows the nine-row town hierarchy table.
int bSpecialHideCursor;
int giWeekTypeExtra;
int gbInNewGameSetup;
unsigned char bMusicIsLooping[60];
char gLastFilename[351];
bool gbRetreatWin;
// InitVars clears it between gGameCommand and the view frame.
palette* gPalette;
int giOverviewReturnAction;
char gcRegAppPath[351];
// The byte before it is padding
// after gcRegAppPath's 351 bytes.
char cOverrideDigitalDriver[16];
int giOverviewReturnActionExtra;
char gcTCPName[24];
// ReadPrefs zeroes this complete object.
configStruct gConfig;
int gbRemoteGameOpen;
int giMonthType;
char gcRegCDRomPath[350];
// gTimers: ten shared deadlines; button::Select writes slot 2.
unsigned long glTimers[10];
int bShowIt;

std::bitset<48> puzzlePiecesRemoved;
