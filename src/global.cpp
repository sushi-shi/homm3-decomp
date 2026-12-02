// global.cpp - E:\gamedcs\global.cpp
//
// The game's shared globals. Retail links a functionless object between
// gametypewindow and gzinflatebuf: the terrain masks (0x4d5ba0), the
// g_globalTimer (0x4d5f70) and g_puzzlePiecesRemoved (0x4d5f90)
// initializers and the <string> guard (0x4d5fb0); its data is
// .data 0x67814c..0x6783df and .bss 0x6972e8..0x698a3f, between
// gametypewindow's and hero's. Dreamcast's global.obj (sstModule segment
// contributions) owns the same objects in the same order, and its two
// initializers are attributed to global.cpp lines 36 and 971.
//
// Every definition below was moved here from the unit that referenced it;
// a moved comment that reasons "its only reference is here, so this unit
// owns it" predates this evidence. Each address lies in the ranges above.
//
// Order. .data is in definition order, so the initialized objects follow
// their retail addresses. Retail's .bss has two parts: uninitialized
// objects in an order VC6 derives from their decorated names (compiled
// under Dreamcast's names, the 45 objects of the third block come out in
// retail's order exactly, alignment gaps included), then 0x6989c8..0x698a3f
// in definition order: the objects defined with an explicit zero
// initializer, which Dreamcast keeps in .data between the others. The
// second block interleaves the two by Dreamcast's .data order; the third
// is in retail address order, its original definition order being unknown.
#include "va.h"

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

// Dreamcast global.cpp:36; retail's first initializer after the masks.
DATA(0x006985a8) CTimer g_globalTimer(0);

// Initialized objects (.data 0x67814c..0x6783df) and, between them at
// their Dreamcast positions, the objects of retail's 0x6989c8..0x698a3f.
// Those carry an explicit zero initializer: VC6 keeps such an object in
// .bss but places it behind the object's uninitialized ones in definition
// order, which is retail's layout. That each had an initializer is
// inferred from Dreamcast's .data, which holds every one of them as a
// zero between the nonzero objects; how the source spelled the zero
// (0, NULL, FALSE, an enumerator) is not recoverable.
DATA(0x0067814c) int g_heroGoldCost = 2500;
// Initial contents recovered from the pinned Complete image.
DATA(0x00678150) tilePoint g_normalDirTable[MAP_DIRECTION_COUNT] = {
    { 0, -1, 16 },
    { 1, -1, 16 },
    { 1, 0, 16 },
    { 1, 1, 16 },
    { 0, 1, 16 },
    { -1, 1, 16 },
    { -1, 0, 16 },
    { -1, -1, 16 }
};
DATA(0x00678170) int g_initResourcesHuman[5][NUM_RESOURCES] = {
    { 30, 15, 30, 15, 15, 15, 30000 },
    { 20, 10, 20, 10, 10, 10, 20000 },
    { 15, 7, 15, 7, 7, 7, 15000 },
    { 10, 4, 10, 4, 4, 4, 10000 },
    { 0, 0, 0, 0, 0, 0, 0 }
};
DATA(0x006781fc) int g_initResourcesComputer[5][NUM_RESOURCES] = {
    { 5, 2, 5, 2, 2, 2, 5000 },
    { 10, 4, 10, 4, 4, 4, 7500 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 }
};
// Retail table initializers, in the layouts used by their named consumers.
DATA(0x00678288) int g_mineCharacteristics[NUM_RESOURCES] = { 2, 1, 2, 1, 1, 1, 1000 };
// Original DC name: giDebugLevel; InterpretCommandLine and StartLocalPlayerTurn.
DATA(0x006989c8) int g_debugLevel = 0;
// Retail table initializers, in the layouts used by their named consumers.
DATA(0x006782a4) signed char g_mageGuildBaseSpellCounts[5] = { 5, 4, 3, 2, 1 };
DATA(0x006782ac) signed char g_routeArrowFrames[8][8] = {
    { 8, 0, 0, 0, 8, 16, 16, 16 },
    { 17, 9, 1, 1, 1, 9, 17, 17 },
    { 18, 18, 10, 2, 2, 2, 10, 18 },
    { 19, 19, 19, 11, 3, 3, 3, 11 },
    { 12, 20, 20, 20, 12, 4, 4, 4 },
    { 5, 13, 21, 21, 21, 13, 5, 5 },
    { 6, 6, 14, 22, 22, 22, 14, 6 },
    { 7, 7, 7, 15, 23, 23, 23, 15 }
};
DATA(0x006989cc) int g_inDialog = 0;
DATA(0x006989d0)
int g_inSetupDialog = 0;
// Retail SetFullScreenStatus returns before changing modes when this is set.
// Descriptive name; no original symbol name has been recovered.
DATA(0x006989d4) int g_fullScreenChangesDisabled = 0;
// Original DC names: glBottomRefresh, gbBothMachinesWin95, gbGotFirstHeartbeat.
DATA(0x006989d8) int g_bottomRefresh = 0;
DATA(0x006989dc) int g_bothMachinesWin95 = 0;
DATA(0x006989e0) int g_gotFirstHeartbeat = 0;
DATA(0x006989e4)
HMENU g_dfltMenu = NULL;
DATA(0x006989e8)
HMENU g_gameMenu = NULL;
// NH3API's name crosses to this retail datum by bijective instruction-
// operand correspondence, not by its contradicted address. Retail accesses
// the flag as a full dword in this wrapper and the command-processing sites.
DATA(0x006989ec) int g_processingCombatAction = 0;
DATA(0x006989f0) eNetGameType g_mpNetProtocol = MP_SINGLE;
// Legacy multiplier tables retained in Complete without code references.
// DC names gfSSLogisticsMod/gfSSNavigationMod/gfSSArcheryMod/gfSSAIArcheryMod
// identify the same four mastery rows; all 64 bytes agree between the builds.
DATA(0x006782ec) float g_ssLogisticsMod[kNumMasteries] = { 1.0f, 1.1f, 1.2f, 1.3f };
DATA(0x006782fc) float g_ssNavigationMod[kNumMasteries] = { 1.0f, 1.33f, 1.66f, 2.0f };
DATA(0x0067830c) float g_ssArcheryMod[kNumMasteries] = { 1.0f, 1.1f, 1.25f, 1.5f };
DATA(0x0067831c) float g_ssAIArcheryMod[kNumMasteries] = { 1.0f, 1.04f, 1.1f, 1.2f };
// The build-cheat latch: townManager::main drains it every pass (-1 =
// empty, 100 = build everything, else one building id).
DATA(0x0067832c) int g_pendingTownBuild = -1;
DATA(0x00678330) unsigned char g_terrainMusicIds[9] = { 8, 7, 3, 4, 5, 9, 10, 6, 2 };
// Original DC names: giDeferObjDrawX, giDeferObjDrawY (int, -1 in both
// builds). Dreamcast orders giDebugBuildingToBuild, giTerrainToMusicTrack,
// these two, fTradingPostEfficency at the same offsets as retail's
// 0x67832c..0x678344; no Windows code reads them.
DATA(0x0067833c) int g_deferObjDrawX = -1;
DATA(0x00678340) int g_deferObjDrawY = -1;
// The three consecutive eleven-float market-efficiency rows. The first name
// is retail-public; the latter two preserve the established cross-TU names
// used by philai and the reconstructed artifact/creature sale paths.
DATA(0x00678344) float g_tradingPostEfficency[11] = {
    0.0f, 0.1f, 0.15f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.5f
};
DATA(0x00678370) float g_artifactPurchaseEfficency[11] = {
    0.0f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.55f, 0.6f, 0.6f
};
DATA(0x0067839c) float g_creatureSaleEfficency[11] = {
    0.0f, 0.3f, 0.45f, 0.5f, 0.65f, 0.7f, 0.85f, 0.9f, 1.0f, 1.0f, 1.0f
};
// Original DC name: gbDrawingPuzzle; PuzzleDraw brackets CompleteDraw with this flag.
DATA(0x006989f4) int g_drawingPuzzle = 0;
DATA(0x006783c8) int g_mapWidth = 72;
DATA(0x006783cc) int g_mapHeight = 72;
DATA(0x006989f8) unsigned short* g_mapExtra = NULL;
DATA(0x006989fc)
int g_closingApp = 0;
DATA(0x006783d0) unsigned char g_foregroundApp = 1;
// InitVars loads these five font resources at 0x698a04..0x698a14;
// smallFont was also declared under the provisional g_unnamed698a08 name.
DATA(0x00698a04) font* g_tinyFont = NULL;
DATA(0x00698a08) font* g_smallFont = NULL;
DATA(0x00698a0c) font* g_mediumFont = NULL;
DATA(0x00698a10) font* g_bigFont = NULL;
DATA(0x00698a14) font* g_calligraphicFont = NULL;
DATA(0x00698a18) int g_combatActive = 0;
// Two write-only process cells whose ONLY retail reference in the whole
// image is the reset run below (verified with a reloc census). Dreamcast
// publishes them as the external globals giScreenScroll and gbUseWaveout of
// global.obj (`?giScreenScroll@@3HA`). The .data one ships initialized to 1
// and is re-armed here.
DATA(0x006783d8)
int g_screenScroll = 1;
DATA(0x00698a1c) int g_sendMouseMoveMessages = 0;
// Original DC name: giMapSizes; the S/M/L/XL map widths, byte for byte the
// Dreamcast object. No Windows code reads it.
DATA(0x006783dc) unsigned char g_mapSizes[4] = { 36, 72, 108, 144 };
DATA(0x00698a28) int g_skipDigitalDriverOpen = 0;
// Dreamcast publishes gbNoCDRom, and retail oldmain writes the same address
// from SetupCDRom before both front-end menus consume it.
DATA(0x00698a2c) int g_noCdRom = 0;
// Original DC name: gbLeaveNetBoxAlone.
DATA(0x00698a30) int g_leaveNetBoxAlone = 0;
// Original DC name: gbCheatMenus; the /NWCGRAIL command-line switch.
DATA(0x00698a34) int g_cheatMenus = 0;
DATA(0x00698a38)
int g_useWaveout = 0;

// Uninitialized objects (.bss 0x6972e8..0x6989c7), in retail address order.
// Original DC name: giSetupGameType; zero for DoNewGame, one for DoLoadGame.
DATA(0x006972e8)
unsigned char g_setupGameType;
// Unreferenced globals of the retail game-globals .bss run (0x6972ec..
// 0x698a3c and 0x699250..0x69961b, each bounded by one TU's ten terrain-mask
// statics). Neither retail nor Dreamcast code reads them. Each identity is
// Dreamcast's public symbol at the same offset from both proven neighbours,
// whose distance matches in both images; the int types are the decorated
// names' own. Character arrays take the slot both images share; VC6 places
// the next object on 4 bytes, so three fewer elements would fit (seven for
// gcTCPName before the 8-aligned g_config; DC's gcTCPAddress is char[21]).
// gLastFilename's 351 is proven: the byte flag at 0x6985a3 follows at once.
// Original DC name: cOverrideMIDIDriver.
DATA(0x006972f0) char g_overrideMidiDriver[16];
// Original DC name: bSaveMusicPosition.
DATA(0x00697300) unsigned char g_saveMusicPosition[60];
// Original DC name: hMainWindow (void*).
DATA(0x0069733c) void* g_mainWindow;
// Original DC name: gcBotViewText.
DATA(0x00697340) char g_botViewText[152];
// Original gText is 768 bytes in DC; retail's next datum starts at +0x300.
DATA(0x006973d8) char g_text[768];
// Original DC name: gGameCommand. The exit-command latch: processKeyPress's
// N, L, ESC and I arms, processDeSelect's adventure-options arm and
// doSystemOptions store the command the front end reads once the adventure
// loop ends.
DATA(0x006976d8) int g_gameCommand;
DATA(0x006976dc) int g_tcpHostStatus;
DATA(0x006976f0) __int64 g_townEligibleBuildMask[TOWN_TYPE_COUNT];
DATA(0x00697738) int g_heroScreenArmySlot;
// Retail table initializers, in the layouts used by their named consumers.
DATA(0x0069773c) int g_combatControlNetPos[2];
DATA(0x00697744) unsigned char g_combatSurrendered;
DATA(0x00697748) int g_monthTypeExtra;
DATA(0x0069774c) bool g_inCampaign;
DATA(0x00697750) WeekType g_weekType;
DATA(0x00697758) char g_tcpAddress[21];
DATA(0x00697774) int g_saveGameRequested;
DATA(0x0069777c) int g_heroMoveTriggeredEvent;
// Retail .bss cell written here and referenced NOWHERE else in the
// image - 0x1bb0fe is the only reloc against it in the whole reloc
// table, and its two neighbours 0x697784/0x697788 are already other
// units' claims, so the cell is textntry.obj's own. Retail retains only
// the reset; the corresponding DC OnKeyPress store supplies its name.
// Original DC name: gbTextEntryEscaped; OnKeyPress clears it after editing.
DATA(0x00697780) int g_textEntryEscaped;
// Shared absolute deadline used by retail dialogs. Its timer role is proven
// by this handler and the other dialog handlers that compare GameTime::Get()
// against it before synthesizing WIDGET_END_DIALOG.
DATA(0x00697784) unsigned long g_dialogDeadline;
// Adventure-turn ownership for this machine. Dreamcast publishes the
// original name; retail fixes the dword at 0x697788 through this routine and
// every remote-turn consumer.
DATA(0x00697788) int g_thisNetGotAdventureControl;
DATA(0x0069778c) int g_curWatchPlayer;
DATA(0x00697798) __int64 g_hierarchyMask[TOWN_TYPE_COUNT][MAX_BUILDING_TYPE];
// Dreamcast names this shared cursor-suppression flag bSpecialHideCursor.
// Its retail cell immediately follows the nine-row town hierarchy table; this
// is its sole retail code reference, so this TU owns the public definition.
DATA(0x006983f8) int g_specialHideCursor;
DATA(0x006983fc) int g_weekTypeExtra;
// Retail .bss 0x698400. 0x4bfe70 sets it for the whole of its
// scenario-setup pass and clears it at the end; every reader treats
// nonzero as "suppress the interactive path" - game::claimTown skips its
// notify call, checkLevel skips the level-up window entirely. Eight
// references image-wide, three in hero::checkLevel. Name unattested.
DATA(0x00698400) int g_inSetup;
// Original DC name: bMusicIsLooping.
DATA(0x00698404) unsigned char g_musicIsLooping[60];
// Original DC name: gLastFilename.
DATA(0x00698444) char g_lastFilename[351];
DATA(0x006985a3) unsigned char g_combatRetreated;
// Original DC name: gPalette; InitVars clears it between gGameCommand and the view frame.
DATA(0x006985bc)
palette* g_palette;
// Dreamcast public symbols give these exact names; Complete's town-selection
// arm proves the two retail cells and the OVERVIEW_EXIT_TOWN value.
DATA(0x006985c0) int g_overviewReturnAction;
DATA(0x006985c4)
char g_regAppPath[351];
// Original DC name: cOverrideDigitalDriver; the byte before it is padding
// after g_regAppPath's 351 bytes.
DATA(0x00698724) char g_overrideDigitalDriver[16];
DATA(0x0069873c) int g_overviewReturnActionExtra;
// Original DC name: gcTCPName.
DATA(0x00698740) char g_tcpName[24];
// Original DC name: gConfig / configStruct; ReadPrefs zeroes this complete object.
DATA(0x00698758)
configStruct g_config;
// Original DC name: gbRemoteGameOpen.
DATA(0x00698830) int g_remoteGameOpen;
// DC PerMonth stores the effect to giMonthType and the creature to
// giMonthTypeExtra; retail perMonth writes the effect to 0x698834.
DATA(0x00698834) int g_monthType;
DATA(0x00698838)
char g_regCdRomPath[350];
// gTimers: ten shared deadlines; button::Select writes slot 2 at 0x6989a0.
DATA(0x00698998) unsigned long g_timers[10];
DATA(0x006989c0) int g_completeDrawEnabled;

// Dreamcast global.cpp:971; retail's second initializer.
DATA(0x006976e8) std::bitset<48> g_puzzlePiecesRemoved;  // PUZZLE_PIECE_COUNT; the Mac DATA contract reads a literal width
