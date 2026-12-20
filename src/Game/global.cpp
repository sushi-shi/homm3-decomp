// Shared game state.
//
// Evidence: The Windows object between gametypewindow and gzinflatebuf
// contributes initializers for the terrain masks, GlobalTimer and
// puzzlePiecesRemoved. Dreamcast global.obj identifies the shared data
// at 3:0xca64 and 3:0x2c5b4. Windows .data spans 0x67814c..0x6783df,
// and .bss spans 0x6972e8..0x698a3f.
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

DATA(0x006985a8) CTimer GlobalTimer(false);

// Evidence: The initialized definitions follow Dreamcast .data order.
// VC6 places explicit zeros at the end of .bss in definition order,
// starting at 0x6989c8. Their original spelling is unknown.
DATA(0x0067814c) int gHeroGoldCost = DEFAULT_HERO_GOLD_COST;

// Map step offsets by direction. The origin is the current square.
//
//       7  0  1
//       6  @  2     +x ->
//       5  4  3     +y down
DATA(0x00678150) tilePoint normalDirTable[MAP_DIRECTION_COUNT] = {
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
DATA(0x00678170) int gInitResourcesHuman[GAME_DIFFICULTY_COUNT][NUM_RESOURCES] = {
    { 30, 15, 30, 15, 15, 15, 30000 },
    { 20, 10, 20, 10, 10, 10, 20000 },
    { 15, 7, 15, 7, 7, 7, 15000 },
    { 10, 4, 10, 4, 4, 4, 10000 },
    { 0, 0, 0, 0, 0, 0, 0 }
};
DATA(0x006781fc) int gInitResourcesComputer[GAME_DIFFICULTY_COUNT][NUM_RESOURCES] = {
    { 5, 2, 5, 2, 2, 2, 5000 },
    { 10, 4, 10, 4, 4, 4, 7500 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 }
};

// Daily output per mine, in the same resource order.
DATA(0x00678288) int gMineCharacteristics[NUM_RESOURCES] = { 2, 1, 2, 1, 1, 1, 1000 };
DATA(0x006989c8) int giDebugLevel = 0;
// Base Mage Guild spell counts for levels 1 through 5.
DATA(0x006782a4) signed char gSpellLimits[MAGE_GUILD_LEVELS] = { 5, 4, 3, 2, 1 };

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
DATA(0x006782ac) signed char gbArrow[MAP_DIRECTION_COUNT][MAP_DIRECTION_COUNT] = {
    { 8, 0, 0, 0, 8, 16, 16, 16 },
    { 17, 9, 1, 1, 1, 9, 17, 17 },
    { 18, 18, 10, 2, 2, 2, 10, 18 },
    { 19, 19, 19, 11, 3, 3, 3, 11 },
    { 12, 20, 20, 20, 12, 4, 4, 4 },
    { 5, 13, 21, 21, 21, 13, 5, 5 },
    { 6, 6, 14, 22, 22, 22, 14, 6 },
    { 7, 7, 7, 15, 23, 23, 23, 15 }
};
DATA(0x006989cc) int gbInDialog = 0;
DATA(0x006989d0)
int gbInSetupDialog = 0;
// Suppress fullscreen mode changes while the video player is active.
DATA(0x006989d4) int gbInSmackMgr = 0;
DATA(0x006989d8) int glBottomRefresh = 0;
DATA(0x006989dc) int gbBothMachinesWin95 = 0;
DATA(0x006989e0) int gbGotFirstHeartbeat = 0;
DATA(0x006989e4)
HMENU gDefaultMenu = NULL;
DATA(0x006989e8)
HMENU gCombatMenu = NULL;
DATA(0x006989ec) int gbProcessingCombatAction = 0;
DATA(0x006989f0) eNetGameType iMPNetProtocol = MP_SINGLE;

// Dead in retail (never read; confirmed in Complete): Legacy secondary
// skill multipliers for no skill, Basic, Advanced and Expert.
//
// Logistics and archery are 1 plus the bonuses hero.cpp still uses
// (0.1, 0.2, 0.3 and 0.1, 0.25, 0.5). The AI archery row is 1 plus 0.4
// times the archery bonus. Navigation adds thirds, written 1.33 and 1.66;
// the live sea movement comes from movement.txt instead.
//
// Evidence: All four rows match Dreamcast, including the AI archery row.
DATA(0x006782ec) float gfSSLogisticsMod[kNumMasteries + 1] = { 1.0f, 1.1f, 1.2f, 1.3f };
DATA(0x006782fc) float gfSSNavigationMod[kNumMasteries + 1] = { 1.0f, 1.33f, 1.66f, 2.0f };
DATA(0x0067830c) float gfSSArcheryMod[kNumMasteries + 1] = { 1.0f, 1.1f, 1.25f, 1.5f };
DATA(0x0067831c) float gfSSAIArcheryMod[kNumMasteries + 1] = { 1.0f, 1.04f, 1.1f, 1.2f };

// townManager::Main consumes this cheat request on every pass.
// -1 means no request, 100 builds everything, any other value selects
// one building.
DATA(0x0067832c) int giDebugBuildingToBuild = -1;
DATA(0x00678330) unsigned char giTerrainToMusicTrack[kNumTerrainTypes] = {
    AMBIENT_MUSIC_DIRT, AMBIENT_MUSIC_SAND, AMBIENT_MUSIC_GRASS,
    AMBIENT_MUSIC_SNOW, AMBIENT_MUSIC_SWAMP, AMBIENT_MUSIC_ROUGH,
    AMBIENT_MUSIC_UNDERGROUND, AMBIENT_MUSIC_LAVA, AMBIENT_MUSIC_WATER,
    AMBIENT_MUSIC_UNCHANGED
};
// Dead in retail (never read; confirmed in Complete): Deferred drawing coordinates.
DATA(0x0067833c) int giDeferObjDrawX = -1;
DATA(0x00678340) int giDeferObjDrawY = -1;

// Marketplace count selects the row entry for each kind of trade.
// With n marketplaces, from 1 to 10:
//
//   resources    0.05 * (n + 1), at most 0.5
//   artifacts    0.05 * (n + 3), at most 0.6, the resource rate + 0.1
//   creatures    0.1 * n + 0.2, plus 0.05 when n is even, at most 1.0
//
// The creature rate thus rises by 0.15 and 0.05 in turn.
DATA(0x00678344) float fTradingPostEfficency[MARKETPLACE_COUNT_LIMIT + 1] = {
    0.0f, 0.1f, 0.15f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.5f
};
DATA(0x00678370) float fArtifactEfficency[MARKETPLACE_COUNT_LIMIT + 1] = {
    0.0f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.55f, 0.6f, 0.6f
};
DATA(0x0067839c) float fCreatureEfficency[MARKETPLACE_COUNT_LIMIT + 1] = {
    0.0f, 0.3f, 0.45f, 0.5f, 0.65f, 0.7f, 0.85f, 0.9f, 1.0f, 1.0f, 1.0f
};

// PuzzleDraw sets this for the duration of CompleteDraw.
DATA(0x006989f4) int gbDrawingPuzzle = 0;
DATA(0x006783c8) int MAP_WIDTH = MAP_DIMENSION_MEDIUM;
DATA(0x006783cc) int MAP_HEIGHT = MAP_DIMENSION_MEDIUM;
DATA(0x006989f8) unsigned short* mapExtra = NULL;
DATA(0x006989fc)
int gbClosingApp = 0;
DATA(0x006783d0) bool gbForegroundApp = true;

// Evidence: These unreferenced cells follow Dreamcast global.obj in
// position and type. They include glMilliCounter, gbAllowTextEntryEscape,
// gbDontTryRedbook, gbDontTryMIDI and gbShowAllMaps.
DATA(0x00698a00) unsigned long glMilliCounter = 0;
// oldmain loads the five fonts together.
DATA(0x00698a04) font* tinyFont = NULL;
DATA(0x00698a08) font* smallFont = NULL;
DATA(0x00698a0c) font* medFont = NULL;
DATA(0x00698a10) font* bigFont = NULL;
DATA(0x00698a14) font* caligFont = NULL;
DATA(0x006783d4) int gbAllowTextEntryEscape = 1;
DATA(0x00698a18) int giCycleType = COLOR_CYCLE_NORMAL;
// InterpretCommandLine resets giScreenScroll and gbUseWaveout. Neither setting is read.
DATA(0x006783d8)
int giScreenScroll = 1;
DATA(0x00698a1c) int gbSendMouseMoveMessages = 0;
// Dead in retail (never read; confirmed in Complete): Map widths in tiles, S through XL.
DATA(0x006783dc) unsigned char giMapSizes[MAP_SIZE_COUNT] = {
    MAP_DIMENSION_SMALL, MAP_DIMENSION_MEDIUM,
    MAP_DIMENSION_LARGE, MAP_DIMENSION_EXTRA_LARGE
};
DATA(0x00698a20) int gbDontTryRedbook = 0;
DATA(0x00698a24) int gbDontTryMIDI = 0;
DATA(0x00698a28) int gbDontTryDigital = 0;
DATA(0x00698a2c) int gbNoCDRom = 0;
DATA(0x00698a30) int gbLeaveNetBoxAlone = 0;
// The /NWCGRAIL command-line switch.
DATA(0x00698a34) int gbCheatMenus = 0;
DATA(0x00698a38)
int gbUseWaveout = 0;
DATA(0x00698a3c) int gbShowAllMaps = 0;

// DoNewGame sets this to zero and DoLoadGame sets it to one.
//
// Evidence: VC6 orders uninitialized objects by decorated name,
// breaking collisions in reverse order of first declaration. The
// original definition order within this group is unknown.
DATA(0x006972e8)
unsigned char giSetupGameType;
// Dead in retail (never used; confirmed in Complete): Neither driver
// override, bSaveMusicPosition, bMusicIsLooping, gLastFilename,
// giTCPType, giTCPNumPlayers, gcTCPName nor gbRemoteGameOpen is read.
//
// Evidence: Android symbol sizes separate these arrays from Windows
// alignment gaps. Both driver names have 13 bytes, gcBotViewText has
// 150 and gcTCPName has 21, like gcTCPAddress. The byte flag following
// gLastFilename fixes its 351-byte extent independently.
DATA(0x006972f0) char cOverrideMIDIDriver[13];
DATA(0x00697300) unsigned char bSaveMusicPosition[60];
// Evidence: gcBotViewText and hMainWindow collide in VC6 name order.
DATA(0x00697340) char gcBotViewText[150];
DATA(0x0069733c) void* hMainWindow;
DATA(0x006973d8) char gText[768];
DATA(0x006976d8) int gGameCommand;
DATA(0x006976dc) int giTCPHostStatus;
DATA(0x006976e0) int giTCPNumPlayers;
DATA(0x006976f0) __int64 gTownEligibleBuildMask[kNumTownTypes];
DATA(0x00697738) int giHeroScreenSrcIndex;
DATA(0x0069773c) int iCombatControlNetPos[combatManager::NUM_SIDES];
DATA(0x00697744) bool gbSurrenderWin;
DATA(0x00697748) int giMonthTypeExtra;
DATA(0x0069774c) bool gbInCampaign;
DATA(0x00697750) type_week_type giWeekType;
DATA(0x00697758) char gcTCPAddress[21];
DATA(0x00697774) int bFreshSave;
DATA(0x0069777c) int gbHitEvent;
// textEntryWidget::OnKeyPress clears this after editing.
DATA(0x00697780) int gbTextEntryEscaped;
// A dialog can end itself when GameTime reaches this deadline.
DATA(0x00697784) unsigned long giDialogTimeout;
// True while this machine controls the adventure turn.
DATA(0x00697788) int gbThisNetGotAdventureControl;
DATA(0x0069778c) int giCurWatchPlayer;
DATA(0x00697790) int giTCPType;
DATA(0x00697798) __int64 gHierarchyMask[kNumTownTypes][MAX_BUILDING_TYPE];
// CheckDoMain sets this while suppressing the cursor on a hidden turn.
DATA(0x006983f8) int bSpecialHideCursor;
DATA(0x006983fc) int giWeekTypeExtra;
// Suppress interactive notifications during scenario setup, including
// town claims and hero level-up dialogs.
DATA(0x00698400) int gbInNewGameSetup;
DATA(0x00698404) unsigned char bMusicIsLooping[60];
DATA(0x00698444) char gLastFilename[GAME_PATH_SIZE];
DATA(0x006985a3) bool gbRetreatWin;
DATA(0x006985bc)
palette* gPalette;
// The kingdom overview returns the requested action and its argument.
DATA(0x006985c0) int giOverviewReturnAction;
DATA(0x006985c4)
char gcRegAppPath[351];
DATA(0x00698724) char cOverrideDigitalDriver[13];
DATA(0x0069873c) int giOverviewReturnActionExtra;
DATA(0x00698740) char gcTCPName[21];
// ReadPrefs zeroes this complete object.
DATA(0x00698758)
configStruct gConfig;
DATA(0x00698830) int gbRemoteGameOpen;
// PerMonth records the effect here and the creature in giMonthTypeExtra.
DATA(0x00698834) int giMonthType;
DATA(0x00698838)
char gcRegCDRomPath[350];
DATA(0x00698998) unsigned long glTimers[GLOBAL_TIMER_COUNT];
DATA(0x006989c0) int bShowIt;

DATA(0x006976e8) std::bitset<TPuzzleWindow::PUZZLE_PIECE_COUNT> puzzlePiecesRemoved;
