// Shared game state.
#include "va.h"

#include <bitset>
#include <string>

#include "global.h"

#include "advmgr.h"
#include "cmbtmgr.h"
#include "command.h"
#include "findpath.h"
#include "font.h"
#include "difficulty.h"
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

CTimer GlobalTimer(false);

int gHeroGoldCost = DEFAULT_HERO_GOLD_COST;

// Map step offsets by direction. The origin is the current square.
//
//       7  0  1
//       6  @  2     +x ->
//       5  4  3     +y down
tilePoint normalDirTable[MAP_DIRECTION_COUNT] = {
    { 0, -1, 1 },
    { 1, -1, 1 },
    { 1, 0, 1 },
    { 1, 1, 1 },
    { 0, 1, 1 },
    { -1, 1, 1 },
    { -1, 0, 1 },
    { -1, -1, 1 }
};

// Rows run from Easy to Impossible. The columns are wood, mercury,
// ore, sulfur, crystal, gems and gold.
int gInitResourcesHuman[GAME_DIFFICULTY_COUNT][NUM_RESOURCES] = {
    { 30, 15, 30, 15, 15, 15, 30000 },
    { 20, 10, 20, 10, 10, 10, 20000 },
    { 15, 7, 15, 7, 7, 7, 15000 },
    { 10, 4, 10, 4, 4, 4, 10000 },
    { 0, 0, 0, 0, 0, 0, 0 }
};
int gInitResourcesComputer[GAME_DIFFICULTY_COUNT][NUM_RESOURCES] = {
    { 5, 2, 5, 2, 2, 2, 5000 },
    { 10, 4, 10, 4, 4, 4, 7500 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 }
};

// Daily output per mine, in the same resource order.
int gMineCharacteristics[NUM_RESOURCES] = { 2, 1, 2, 1, 1, 1, 1000 };
int giDebugLevel = 0;
// Base Mage Guild spell counts for levels 1 through 5.
signed char gSpellLimits[MAGE_GUILD_LEVELS] = { 5, 4, 3, 2, 1 };

// ShowRoute looks up the turn at each intermediate square. Rows are
// outgoing directions, columns are incoming directions. The diagonal
// gives the eight straight arrows. Route value 1 marks the destination.
// DrawArrow subtracts one to get the sprite frame.
//
//                 +---> next (east, 2)
//                 |
//     arriving    ^     gbArrow[2][0] = 18
//     north (0)   |     route value = 18 + 2
//              previous
//
// Every entry is the outgoing direction plus 8 times the kind of turn:
// 0 for a left turn of 45 to 135 degrees, 1 for straight on (and for a
// reversal), 2 for a right turn of 45 to 135 degrees.
signed char gbArrow[MAP_DIRECTION_COUNT][MAP_DIRECTION_COUNT] = {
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
// Suppress fullscreen mode changes while the video player is active.
int gbInSmackMgr = 0;
int glBottomRefresh = 0;
int gbBothMachinesWin95 = 0;
int gbGotFirstHeartbeat = 0;
HMENU gDefaultMenu = NULL;
HMENU gCombatMenu = NULL;
int gbProcessingCombatAction = 0;
eNetGameType iMPNetProtocol = MP_SINGLE;

// Never read. Legacy secondary
// skill multipliers for no skill, Basic, Advanced and Expert.
//
// Logistics and archery are 1 plus the bonuses hero.cpp still uses
// (0.1, 0.2, 0.3 and 0.1, 0.25, 0.5). The AI archery row is 1 plus 0.4
// times the archery bonus. Navigation adds thirds, written 1.33 and 1.66;
// the live sea movement comes from movement.txt instead.
float gfSSLogisticsMod[kNumMasteries + 1] = { 1.0f, 1.1f, 1.2f, 1.3f };
float gfSSNavigationMod[kNumMasteries + 1] = { 1.0f, 1.33f, 1.66f, 2.0f };
float gfSSArcheryMod[kNumMasteries + 1] = { 1.0f, 1.1f, 1.25f, 1.5f };
float gfSSAIArcheryMod[kNumMasteries + 1] = { 1.0f, 1.04f, 1.1f, 1.2f };

// townManager::Main consumes this cheat request on every pass.
// -1 means no request, 100 builds everything, any other value selects
// one building.
int giDebugBuildingToBuild = -1;
unsigned char giTerrainToMusicTrack[kNumTerrainTypes] = {
    AMBIENT_MUSIC_DIRT, AMBIENT_MUSIC_SAND, AMBIENT_MUSIC_GRASS,
    AMBIENT_MUSIC_SNOW, AMBIENT_MUSIC_SWAMP, AMBIENT_MUSIC_ROUGH,
    AMBIENT_MUSIC_UNDERGROUND, AMBIENT_MUSIC_LAVA, AMBIENT_MUSIC_WATER,
    AMBIENT_MUSIC_UNCHANGED
};
// Never read. Deferred drawing coordinates.
int giDeferObjDrawX = -1;
int giDeferObjDrawY = -1;

// Marketplace count selects the row entry for each kind of trade.
// With n marketplaces, from 1 to 10:
//
//   resources    0.05 * (n + 1), at most 0.5
//   artifacts    0.05 * (n + 3), at most 0.6, the resource rate + 0.1
//   creatures    0.1 * n + 0.2, plus 0.05 when n is even, at most 1.0
//
// The creature rate thus rises by 0.15 and 0.05 in turn.
float fTradingPostEfficency[MARKETPLACE_COUNT_LIMIT + 1] = {
    0.0f, 0.1f, 0.15f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.5f
};
float fArtifactEfficency[MARKETPLACE_COUNT_LIMIT + 1] = {
    0.0f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.55f, 0.6f, 0.6f
};
float fCreatureEfficency[MARKETPLACE_COUNT_LIMIT + 1] = {
    0.0f, 0.3f, 0.45f, 0.5f, 0.65f, 0.7f, 0.85f, 0.9f, 1.0f, 1.0f, 1.0f
};

// PuzzleDraw sets this for the duration of CompleteDraw.
int gbDrawingPuzzle = 0;
int MAP_WIDTH = MAP_DIMENSION_MEDIUM;
int MAP_HEIGHT = MAP_DIMENSION_MEDIUM;
unsigned short* mapExtra = NULL;
int gbClosingApp = 0;
bool gbForegroundApp = true;

unsigned long glMilliCounter = 0;
// oldmain loads the five fonts together.
font* tinyFont = NULL;
font* smallFont = NULL;
font* medFont = NULL;
font* bigFont = NULL;
font* caligFont = NULL;
int gbAllowTextEntryEscape = 1;
int giCycleType = COLOR_CYCLE_NORMAL;
// InterpretCommandLine resets giScreenScroll and gbUseWaveout. Neither setting is read.
int giScreenScroll = 1;
int gbSendMouseMoveMessages = 0;
// Never read. Map widths in tiles, S through XL.
unsigned char giMapSizes[MAP_SIZE_COUNT] = {
    MAP_DIMENSION_SMALL, MAP_DIMENSION_MEDIUM,
    MAP_DIMENSION_LARGE, MAP_DIMENSION_EXTRA_LARGE
};
int gbDontTryRedbook = 0;
int gbDontTryMIDI = 0;
int gbDontTryDigital = 0;
int gbNoCDRom = 0;
int gbLeaveNetBoxAlone = 0;
// The /NWCGRAIL command-line switch.
int gbCheatMenus = 0;
int gbUseWaveout = 0;
int gbShowAllMaps = 0;

// DoNewGame sets this to zero and DoLoadGame sets it to one.
unsigned char giSetupGameType;
// Unused. Neither driver
// override, bSaveMusicPosition, bMusicIsLooping, gLastFilename,
// giTCPType, giTCPNumPlayers, gcTCPName nor gbRemoteGameOpen is read.
char cOverrideMIDIDriver[13];
unsigned char bSaveMusicPosition[60];
char gcBotViewText[150];
void* hMainWindow;
char gText[768];
int gGameCommand;
int giTCPHostStatus;
int giTCPNumPlayers;
__int64 gTownEligibleBuildMask[kNumTownTypes];
int giHeroScreenSrcIndex;
int iCombatControlNetPos[combatManager::NUM_SIDES];
bool gbSurrenderWin;
int giMonthTypeExtra;
bool gbInCampaign;
type_week_type giWeekType;
char gcTCPAddress[21];
int bFreshSave;
int gbHitEvent;
// textEntryWidget::OnKeyPress clears this after editing.
int gbTextEntryEscaped;
// A dialog can end itself when GameTime reaches this deadline.
unsigned long giDialogTimeout;
// True while this machine controls the adventure turn.
int gbThisNetGotAdventureControl;
int giCurWatchPlayer;
int giTCPType;
__int64 gHierarchyMask[kNumTownTypes][MAX_BUILDING_TYPE];
// CheckDoMain sets this while suppressing the cursor on a hidden turn.
int bSpecialHideCursor;
int giWeekTypeExtra;
// Suppress interactive notifications during scenario setup, including
// town claims and hero level-up dialogs.
int gbInNewGameSetup;
unsigned char bMusicIsLooping[60];
char gLastFilename[GAME_PATH_SIZE];
bool gbRetreatWin;
palette* gPalette;
// The kingdom overview returns the requested action and its argument.
int giOverviewReturnAction;
char gcRegAppPath[351];
char cOverrideDigitalDriver[13];
int giOverviewReturnActionExtra;
char gcTCPName[21];
// ReadPrefs zeroes this complete object.
configStruct gConfig;
int gbRemoteGameOpen;
// PerMonth records the effect here and the creature in giMonthTypeExtra.
int giMonthType;
char gcRegCDRomPath[350];
unsigned long glTimers[GLOBAL_TIMER_COUNT];
int bShowIt;

std::bitset<TPuzzleWindow::PUZZLE_PIECE_COUNT> puzzlePiecesRemoved;
