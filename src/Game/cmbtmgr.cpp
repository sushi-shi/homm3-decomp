// LOCATE SWEEP 2026-08-08 (span 0x62760..0x6a45c, 72 carve rows). Each
// bracket between two already-proven claims was order-mapped onto the
// DC roster and every pairing checked against `ret N` (thiscall, so
// ret N == 4*(params-1) against the DC `params` column, which counts
// `this`), the callee graph and the string pool. The high-confidence
// anchors are the ones that carry their own filename: 0x62990 reads
// walls.txt through ResourceManager::GetSpreadsheet
// (LoadWallTraitsTable), 0x63370 loads CCELLGRD.PCX (LoadIcons),
// 0x646d0 builds CMBKBOAT.PCX (GetBackgroundName), 0x64920 plays
// GOODMRLE.WAV and 0x64b40 BADMRLE.WAV (the two CheckApply*Morale
// bodies, both `ret 8` for their three parameters), 0x65330 plays
// MANADRAI.WAV (SetNextArmy). 0x639f0 is settled outright by arity:
// `ret 0x2c` is eleven stack words plus this, and SetupCombat is the
// compiland's only 12-parameter function.

// Some DC helpers expand in the retained Complete callers; their canonical
// ordinary definitions and source calls are kept below without duplicate RVAs.

#include "va.h"
#include "DC_precompiledheaders.h"

#include <math.h>
#include <stdlib.h>

#include "cmbtmgr.h"

#include "advmgr.h"
#include "bitmap816.h"
#include "combatoptionswindow.h"
#include "combatwindow.h"
#include "creaturetype.h"
#include "csprite.h"
#include "drawing.h"
#include "findpath.h"
#include "forcefeedback.h"
#include "customcampaign.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mapcell.h"
#include "misc.h"
#include "monframeinfo.h"
#include "mousemgr.h"
#include "prefs.h"
#include "remote.h"
#include "remotedlg.h"
#include "resourcemanager.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "town.h"
#include "viewarmywindow.h"
#include "widget.h"
#include "wingraph.h"
#include "winmgr.h"

// The two eleven-entry moat hex tables searchArray::set_moat (findpath.cpp)
// stamps. Both are read element by element in one 0..10 loop and then
// indexed by the literal 5 (the gate hex) after it, which is why retail addresses
// gMoatHexes[5] and gInnerMoatHexes[5] as folded absolute slots.
// The rows are the two concentric arcs of a Fortress-style moat: the
// second table is the first shifted one hex left on every row.
// Dreamcast's public static members combatManager::moatCell/moat2Cell.
// cmbtmgr.obj's .rdata opens with them (0x63bce8, 0x63bcf4), before the
// wall-column table.
DATA(0x0063bce8) const unsigned char combatManager::moatCell[COMBAT_GRID_ROW_COUNT] = {
    11, 28, 44, 61, 77, 95, 111, 129, 146, 164, 181
};
DATA(0x0063bcf4) const unsigned char combatManager::moat2Cell[COMBAT_GRID_ROW_COUNT] = {
    10, 27, 43, 60, 76, 94, 110, 128, 145, 163, 180
};
// Initial contents recovered from the pinned Complete image, in retail order.
DATA(0x0063bd00) const unsigned char combatManager::wallCell[COMBAT_GRID_ROW_COUNT] = { 12, 29, 45, 62, 78, 96, 112, 130, 147, 165, 182 };
// Retail follows the wall-column table with the eleven column-1 hexes (one
// per grid row, stride 17) at 0x63bd0c. No retail instruction or datum
// references it (external linkage keeps it emitted, as in retail); the name
// is descriptive, not recovered.
// DC combatManager::leftCell contains the same eleven left-edge hex indices.
DATA(0x0063bd0c) const unsigned char combatManager::leftCell[COMBAT_GRID_ROW_COUNT] = { 1, 18, 35, 52, 69, 86, 103, 120, 137, 154, 171 };
DATA(0x0063bd18) const int g_moatDamage[kNumTownTypes] = { 70, 70, 150, 90, 70, 90, 70, 90, 70 };
DATA(0x0063bd40) const combatManager::SCmbtHero combatManager::sCmbtHero[kNumTownTypes][2] = {
    { { "CH00.DEF", 92, 67, 5 }, { "CH01.DEF", 94, 54, 5 } },
    { { "CH02.DEF", 102, 62, 5 }, { "CH03.DEF", 102, 62, 5 } },
    { { "CH05.DEF", 100, 59, 5 }, { "CH04.DEF", 98, 52, 5 } },
    { { "CH06.DEF", 97, 63, 5 }, { "CH07.DEF", 99, 62, 5 } },
    { { "CH08.DEF", 91, 68, 5 }, { "CH09.DEF", 96, 56, 5 } },
    { { "CH010.DEF", 92, 56, 5 }, { "CH11.DEF", 96, 56, 5 } },
    { { "CH013.DEF", 101, 60, 5 }, { "CH012.DEF", 96, 59, 5 } },
    { { "CH014.DEF", 99, 58, 5 }, { "CH015.DEF", 95, 52, 5 } },
    { { "CH16.DEF", 99, 58, 5 }, { "CH17.DEF", 95, 52, 5 } }
};
DATA(0x0063be60) const combatManager::TWallTarget combatManager::wallTargets[kNumWallTargets] = {
    { 255, -1, 586, 48, eWallSectionUpperTower },
    { 29, 1, 564, 128, eWallSectionUpperWall },
    { 62, 4, 520, 212, eWallSectionMidUpperWall },
    { 96, 5, 498, 296, eWallSectionGate },
    { 130, 7, 520, 380, eWallSectionMidLowerWall },
    { 182, 10, 586, 506, eWallSectionLowerWall },
    { 183, -1, 630, 506, eWallSectionLowerTower },
    { 254, -1, 762, 212, eWallSectionMainBuilding }
};
// Defined ahead of the obstacle and overlay tables below: VC6 emits a
// unit's initialized data from its last definition backwards, each table's
// literals as it goes, and retail's .data has those tables' names
// (C07spF61.def .. ObDtL04.pcx, 0x66d1f8..0x66d840) ahead of this
// object's own .data (g_combatSeed 0x66d840) and the wall-traits names
// behind it, followed by sCmbtHero's (CH17.DEF, 0x66fde8).
DATA(0x0066d840) int g_combatSeed = 1;
// LoadIcons computes 0x66d848 + town * 648; LoadWallTraitsTable writes
// name/hitpoints at row + 0x1c/+0x20. Each 36-byte record starts with x/y.
DATA(0x0066d848) combatManager::TWallTraits combatManager::akWallTraits[kNumTownTypes][combatManager::kNumWallSections] = {
    { // Castle
        { 400, 276, -1, { "SgCsDrw3.pcx", "SgCsDrw2.pcx", "SgCsDrw1.pcx", NULL, NULL }, NULL, 0 },
        { 400, 276, -1, { NULL, "SgCsDrwC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 410, 90, -1, { "SgCsMoat.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 403, 80, -1, { "SgCsMlip.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 600, 49, -1, { "SgCsTpWl.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 569, 35, 255, { "SgCsTw22.pcx", "SgCsTw21.pcx", "SgCsTw21.pcx", "SgCsTw21.pcx", "SgCsTw21.pcx" }, NULL, 0 },
        { 524, 32, 45, { NULL, "SgCsWa62.pcx", "SgCsWa61.pcx", "SgCsWa61.pcx", "SgCsWa61.pcx" }, NULL, 0 },
        { 489, 79, 62, { "SgCsWa5.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 470, 127, 78, { NULL, "SgCsWa42.pcx", "SgCsWa41.pcx", "SgCsWa41.pcx", "SgCsWa41.pcx" }, NULL, 0 },
        { 477, 238, 112, { "SgCsArch.pcx", "SgCsArch.pcx", "SgCsArch.pcx", "SgCsArch.pcx", "SgCsArch.pcx" }, NULL, 0 },
        { 469, 291, 130, { NULL, "SgCsWa32.pcx", "SgCsWa31.pcx", "SgCsWa31.pcx", "SgCsWa31.pcx" }, NULL, 0 },
        { 512, 347, 165, { "SgCsWa2.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 528, 350, 182, { NULL, "SgCsWa12.pcx", "SgCsWa11.pcx", "SgCsWa11.pcx", "SgCsWa11.pcx" }, NULL, 0 },
        { 602, 500, 251, { "SgCsTw12.pcx", "SgCsTw11.pcx", "SgCsTw11.pcx", "SgCsTw11.pcx", "SgCsTw11.pcx" }, NULL, 0 },
        { 720, 158, 135, { "SgCsMan2.pcx", "SgCsMan1.pcx", "SgCsMan1.pcx", "SgCsMan1.pcx", "SgCsMan1.pcx" }, NULL, 0 },
        { 720, 158, 135, { NULL, "SgCsManC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 602, 500, 251, { NULL, "SgCsTw1C.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 557, 24, 255, { NULL, "SgCsTw2C.pcx", NULL, NULL, NULL }, NULL, 0 }
    },
    { // Rampart
        { 404, 271, -1, { "SgRmDrw3.pcx", "SgRmDrw2.pcx", "SgRmDrw1.pcx", NULL, NULL }, NULL, 0 },
        { 404, 271, -1, { NULL, "SgRmDrwC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 410, 77, -1, { "SgRmMoat.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 410, 97, -1, { "SgRmMlip.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 608, 46, -1, { "SgRmTpW1.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 565, 31, 255, { "SgRmTw22.pcx", "SgRmTw21.pcx", "SgRmTw21.pcx", "SgRmTw21.pcx", "SgRmTw21.pcx" }, NULL, 0 },
        { 530, 57, 45, { NULL, "SgRmWa62.pcx", "SgRmWa61.pcx", "SgRmWa61.pcx", "SgRmWa61.pcx" }, NULL, 0 },
        { 492, 103, 62, { "SgRmWa5.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 469, 186, 78, { NULL, "SgRmWa42.pcx", "SgRmWa41.pcx", "SgRmWa41.pcx", "SgRmWa41.pcx" }, NULL, 0 },
        { 460, 220, 112, { "SgRmArch.pcx", "SgRmArch.pcx", "SgRmArch.pcx", "SgRmArch.pcx", "SgRmArch.pcx" }, NULL, 0 },
        { 469, 309, 130, { NULL, "SgRmWa32.pcx", "SgRmWa31.pcx", "SgRmWa31.pcx", "SgRmWa31.pcx" }, NULL, 0 },
        { 510, 364, 165, { "SgRmWa2.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 549, 451, 182, { NULL, "SgRmWa12.pcx", "SgRmWa11.pcx", "SgRmWa11.pcx", "SgRmWa11.pcx" }, NULL, 0 },
        { 594, 511, 251, { "SgRmTw12.pcx", "SgRmTw11.pcx", "SgRmTw11.pcx", "SgRmTw11.pcx", "SgRmTw11.pcx" }, NULL, 0 },
        { 724, 189, 135, { "SgRmMan2.pcx", "SgRmMan1.pcx", "SgRmMan1.pcx", "SgRmMan1.pcx", "SgRmMan1.pcx" }, NULL, 0 },
        { 724, 189, 135, { NULL, "SgRmManC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 594, 511, 251, { NULL, "SgRmTw1C.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 566, 31, 255, { NULL, "SgRmTw2C.pcx", NULL, NULL, NULL }, NULL, 0 }
    },
    { // Tower
        { 401, 253, -1, { "SgTwDrw3.pcx", "SgTwDrw2.pcx", "SgTwDrw1.pcx", NULL, NULL }, NULL, 0 },
        { 401, 253, -1, { NULL, "SgTwDrwC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 410, 90, -1, { NULL, NULL, NULL, NULL, NULL }, NULL, 0 },
        { 403, 80, -1, { NULL, NULL, NULL, NULL, NULL }, NULL, 0 },
        { 615, 57, -1, { "SgTwTpWl.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 580, 36, 255, { "SgTwTw22.pcx", "SgTwTw21.pcx", "SgTwTw21.pcx", "SgTwTw21.pcx", "SgTwTw21.pcx" }, NULL, 0 },
        { 547, 66, 45, { NULL, "SgTwWa62.pcx", "SgTwWa61.pcx", "SgTwWa61.pcx", "SgTwWa61.pcx" }, NULL, 0 },
        { 514, 79, 62, { "SgTwWa5.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 488, 190, 78, { NULL, "SgTwWa42.pcx", "SgTwWa41.pcx", "SgTwWa41.pcx", "SgTwWa41.pcx" }, NULL, 0 },
        { 471, 187, 112, { "SgTwArch.pcx", "SgTwArch.pcx", "SgTwArch.pcx", "SgTwArch.pcx", "SgTwArch.pcx" }, NULL, 0 },
        { 475, 298, 130, { NULL, "SgTwWa32.pcx", "SgTwWa31.pcx", "SgTwWa31.pcx", "SgTwWa31.pcx" }, NULL, 0 },
        { 517, 365, 165, { "SgTwWa2.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 547, 452, 182, { NULL, "SgTwWa12.pcx", "SgTwWa11.pcx", "SgTwWa11.pcx", "SgTwWa11.pcx" }, NULL, 0 },
        { 592, 516, 251, { "SgTwTw12.pcx", "SgTwTw11.pcx", "SgTwTw11.pcx", "SgTwTw11.pcx", "SgTwTw11.pcx" }, NULL, 0 },
        { 726, 148, 135, { "SgTwMan2.pcx", "SgTwMan1.pcx", "SgTwMan1.pcx", "SgTwMan1.pcx", "SgTwMan1.pcx" }, NULL, 0 },
        { 726, 148, 135, { NULL, "SgTwManC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 592, 516, 251, { NULL, "SgTwTw1C.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 580, 36, 255, { NULL, "SgTwTw2C.pcx", NULL, NULL, NULL }, NULL, 0 }
    },
    { // Inferno
        { 409, 254, -1, { "SgInDrw3.pcx", "SgInDrw2.pcx", "SgInDrw1.pcx", NULL, NULL }, NULL, 0 },
        { 409, 254, -1, { NULL, "SgInDrwC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 403, 68, -1, { "SgInMoat.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 403, 68, -1, { "SgInMlip.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 606, 52, -1, { "SgInTpWl.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 569, 27, 255, { "SgInTw22.pcx", "SgInTw21.pcx", "SgInTw21.pcx", "SgInTw21.pcx", "SgInTw21.pcx" }, NULL, 0 },
        { 532, 71, 45, { NULL, "SgInWa62.pcx", "SgInWa61.pcx", "SgInWa61.pcx", "SgInWa61.pcx" }, NULL, 0 },
        { 502, 92, 62, { "SgInWa5.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 480, 151, 78, { NULL, "SgInWa42.pcx", "SgInWa41.pcx", "SgInWa41.pcx", "SgInWa41.pcx" }, NULL, 0 },
        { 477, 221, 112, { "SgInArch.pcx", "SgInArch.pcx", "SgInArch.pcx", "SgInArch.pcx", "SgInArch.pcx" }, NULL, 0 },
        { 485, 316, 130, { NULL, "SgInWa32.pcx", "SgInWa31.pcx", "SgInWa31.pcx", "SgInWa31.pcx" }, NULL, 0 },
        { 522, 376, 165, { "SgInWa2.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 561, 451, 182, { NULL, "SgInWa12.pcx", "SgInWa11.pcx", "SgInWa11.pcx", "SgInWa11.pcx" }, NULL, 0 },
        { 595, 514, 251, { "SgInTw12.pcx", "SgInTw11.pcx", "SgInTw11.pcx", "SgInTw11.pcx", "SgInTw11.pcx" }, NULL, 0 },
        { 730, 179, 135, { "SgInMan2.pcx", "SgInMan1.pcx", "SgInMan1.pcx", "SgInMan1.pcx", "SgInMan1.pcx" }, NULL, 0 },
        { 730, 179, 135, { NULL, "SgInManC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 595, 514, 251, { NULL, "SgInTw1C.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 569, 27, 255, { NULL, "SgInTw2C.pcx", NULL, NULL, NULL }, NULL, 0 }
    },
    { // Necropolis
        { 402, 262, -1, { "SgNcDrw3.pcx", "SgNcDrw2.pcx", "SgNcDrw1.pcx", NULL, NULL }, NULL, 0 },
        { 402, 262, -1, { NULL, "SgNcDrwC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 406, 77, -1, { "SgNcMoat.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 474, 109, -1, { "SgNcMlip.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 604, 58, -1, { "SgNcTpW1.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 561, 26, 255, { "SgNcTw22.pcx", "SgNcTw21.pcx", "SgNcTw21.pcx", "SgNcTw21.pcx", "SgNcTw21.pcx" }, NULL, 0 },
        { 543, 66, 45, { NULL, "SgNcWa62.pcx", "SgNcWa61.pcx", "SgNcWa61.pcx", "SgNcWa61.pcx" }, NULL, 0 },
        { 504, 97, 62, { "SgNcWa5.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 487, 164, 78, { NULL, "SgNcWa42.pcx", "SgNcWa41.pcx", "SgNcWa41.pcx", "SgNcWa41.pcx" }, NULL, 0 },
        { 474, 240, 112, { "SgNcArch.pcx", "SgNcArch.pcx", "SgNcArch.pcx", "SgNcArch.pcx", "SgNcArch.pcx" }, NULL, 0 },
        { 478, 323, 130, { NULL, "SgNcWa32.pcx", "SgNcWa31.pcx", "SgNcWa31.pcx", "SgNcWa31.pcx" }, NULL, 0 },
        { 509, 372, 165, { "SgNcWa2.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 536, 445, 182, { NULL, "SgNcWa12.pcx", "SgNcWa11.pcx", "SgNcWa11.pcx", "SgNcWa11.pcx" }, NULL, 0 },
        { 592, 512, 251, { "SgNcTw12.pcx", "SgNcTw11.pcx", "SgNcTw11.pcx", "SgNcTw11.pcx", "SgNcTw11.pcx" }, NULL, 0 },
        { 730, 164, 135, { "SgNcMan2.pcx", "SgNcMan1.pcx", "SgNcMan1.pcx", "SgNcMan1.pcx", "SgNcMan1.pcx" }, NULL, 0 },
        { 730, 164, 135, { NULL, "SgNcManC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 592, 512, 251, { NULL, "SgNcTw1C.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 561, 26, 255, { NULL, "SgNcTw2C.pcx", NULL, NULL, NULL }, NULL, 0 }
    },
    { // Dungeon
        { 396, 260, -1, { "SgDnDrw3.pcx", "SgDnDrw2.pcx", "SgDnDrw1.pcx", NULL, NULL }, NULL, 0 },
        { 396, 260, -1, { NULL, "SgDnDrwC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 283, 94, -1, { "SgDnMoat.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 283, 94, -1, { "SgDnMlip.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 608, 50, -1, { "SgDnTpW1.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 565, 15, 255, { "SgDnTw22.pcx", "SgDnTw21.pcx", "SgDnTw21.pcx", "SgDnTw21.pcx", "SgDnTw21.pcx" }, NULL, 0 },
        { 523, 56, 45, { NULL, "SgDnWa62.pcx", "SgDnWa61.pcx", "SgDnWa61.pcx", "SgDnWa61.pcx" }, NULL, 0 },
        { 494, 53, 62, { "SgDnWa5.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 477, 180, 78, { NULL, "SgDnWa42.pcx", "SgDnWa41.pcx", "SgDnWa41.pcx", "SgDnWa41.pcx" }, NULL, 0 },
        { 471, 164, 112, { "SgDnArch.pcx", "SgDnArch.pcx", "SgDnArch.pcx", "SgDnArch.pcx", "SgDnArch.pcx" }, NULL, 0 },
        { 471, 296, 130, { NULL, "SgDnWa32.pcx", "SgDnWa31.pcx", "SgDnWa31.pcx", "SgDnWa31.pcx" }, NULL, 0 },
        { 522, 305, 165, { "SgDnWa2.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 559, 448, 182, { NULL, "SgDnWa12.pcx", "SgDnWa11.pcx", "SgDnWa11.pcx", "SgDnWa11.pcx" }, NULL, 0 },
        { 600, 495, 251, { "SgDnTw12.pcx", "SgDnTw11.pcx", "SgDnTw11.pcx", "SgDnTw11.pcx", "SgDnTw11.pcx" }, NULL, 0 },
        { 732, 162, 135, { "SgDnMan2.pcx", "SgDnMan1.pcx", "SgDnMan1.pcx", "SgDnMan1.pcx", "SgDnMan1.pcx" }, NULL, 0 },
        { 732, 162, 135, { NULL, "SgDnManC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 600, 495, 251, { NULL, "SgDnTw1C.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 565, 15, 255, { NULL, "SgDnTw2C.pcx", NULL, NULL, NULL }, NULL, 0 }
    },
    { // Stronghold
        { 408, 267, -1, { "SgStDrw3.pcx", "SgStDrw2.pcx", "SgStDrw1.pcx", NULL, NULL }, NULL, 0 },
        { 408, 267, -1, { NULL, "SgStDrwC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 410, 90, -1, { "SgStMoat.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 410, 91, -1, { "SgStMlip.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 617, 62, -1, { "SgStTpW1.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 568, 30, 255, { "SgStTw22.pcx", "SgStTw21.pcx", "SgStTw21.pcx", "SgStTw21.pcx", "SgStTw21.pcx" }, NULL, 0 },
        { 534, 69, 45, { NULL, "SgStWa62.pcx", "SgStWa61.pcx", "SgStWa61.pcx", "SgStWa61.pcx" }, NULL, 0 },
        { 499, 107, 62, { "SgStWa5.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 476, 189, 78, { NULL, "SgStWa42.pcx", "SgStWa41.pcx", "SgStWa41.pcx", "SgStWa41.pcx" }, NULL, 0 },
        { 478, 235, 112, { "SgStArch.pcx", "SgStArch.pcx", "SgStArch.pcx", "SgStArch.pcx", "SgStArch.pcx" }, NULL, 0 },
        { 483, 304, 130, { NULL, "SgStWa32.pcx", "SgStWa31.pcx", "SgStWa31.pcx", "SgStWa31.pcx" }, NULL, 0 },
        { 511, 380, 165, { "SgStWa2.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 553, 440, 182, { NULL, "SgStWa12.pcx", "SgStWa11.pcx", "SgStWa11.pcx", "SgStWa11.pcx" }, NULL, 0 },
        { 586, 508, 251, { "SgStTw12.pcx", "SgStTw11.pcx", "SgStTw11.pcx", "SgStTw11.pcx", "SgStTw11.pcx" }, NULL, 0 },
        { 731, 168, 135, { "SgStMan2.pcx", "SgStMan1.pcx", "SgStMan1.pcx", "SgStMan1.pcx", "SgStMan1.pcx" }, NULL, 0 },
        { 731, 168, 135, { NULL, "SgStManC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 586, 508, 251, { NULL, "SgStTw1C.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 568, 30, 255, { NULL, "SgStTw2C.pcx", NULL, NULL, NULL }, NULL, 0 }
    },
    { // Fortress
        { 393, 253, -1, { "SgFrDrw3.pcx", "SgFrDrw2.pcx", "SgFrDrw1.pcx", NULL, NULL }, NULL, 0 },
        { 393, 253, -1, { NULL, "SgFrDrwC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 383, 95, -1, { "SgFrMoat.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 376, 70, -1, { "SgFrMlip.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 599, 62, -1, { "SgFrTpWl.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 548, 27, 255, { "SgFrTw22.pcx", "SgFrTw21.pcx", "SgFrTw21.pcx", "SgFrTw21.pcx", "SgFrTw21.pcx" }, NULL, 0 },
        { 526, 80, 45, { NULL, "SgFrWa62.pcx", "SgFrWa61.pcx", "SgFrWa61.pcx", "SgFrWa61.pcx" }, NULL, 0 },
        { 508, 130, 62, { "SgFrWa5.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 498, 184, 78, { NULL, "SgFrWa42.pcx", "SgFrWa41.pcx", "SgFrWa41.pcx", "SgFrWa41.pcx" }, NULL, 0 },
        { 483, 236, 112, { "SgFrArch.pcx", "SgFrArch.pcx", "SgFrArch.pcx", "SgFrArch.pcx", "SgFrArch.pcx" }, NULL, 0 },
        { 487, 306, 130, { NULL, "SgFrWa32.pcx", "SgFrWa31.pcx", "SgFrWa31.pcx", "SgFrWa31.pcx" }, NULL, 0 },
        { 522, 382, 165, { "SgFrWa2.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 546, 441, 182, { NULL, "SgFrWa12.pcx", "SgFrWa11.pcx", "SgFrWa11.pcx", "SgFrWa11.pcx" }, NULL, 0 },
        { 599, 505, 251, { "SgFrTw12.pcx", "SgFrTw11.pcx", "SgFrTw11.pcx", "SgFrTw11.pcx", "SgFrTw11.pcx" }, NULL, 0 },
        { 721, 178, 135, { "SgFrMan2.pcx", "SgFrMan1.pcx", "SgFrMan1.pcx", "SgFrMan1.pcx", "SgFrMan1.pcx" }, NULL, 0 },
        { 721, 178, 135, { NULL, "SgFrManC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 599, 505, 251, { NULL, "SgFrTw1C.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 548, 27, 255, { NULL, "SgFrTw2C.pcx", NULL, NULL, NULL }, NULL, 0 }
    },
    { // Conflux
        { 409, 254, -1, { "SgElDrw3.pcx", "SgElDrw2.pcx", "SgElDrw1.pcx", NULL, NULL }, NULL, 0 },
        { 409, 254, -1, { NULL, "SgElDrwC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 407, 80, -1, { "SgElMoat.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 407, 80, -1, { "SgElMlip.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 600, 50, -1, { "SgElTpWl.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 576, 28, 255, { "SgElTw22.pcx", "SgElTw21.pcx", "SgElTw21.pcx", "SgElTw22.pcx", NULL }, NULL, 0 },
        { 521, 41, 45, { NULL, "SgElWa62.pcx", "SgElWa61.pcx", "SgElWa61.pcx", NULL }, NULL, 0 },
        { 490, 97, 62, { "SgElWa5.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 471, 147, 78, { NULL, "SgElWa42.pcx", "SgElWa41.pcx", "SgElWa41.pcx", NULL }, NULL, 0 },
        { 486, 232, 112, { "SgElArch.pcx", "SgElArch.pcx", "SgElArch.pcx", "SgElArch.pcx", NULL }, NULL, 0 },
        { 468, 299, 130, { NULL, "SgElWa32.pcx", "SgElWa31.pcx", "SgElWa31.pcx", NULL }, NULL, 0 },
        { 509, 346, 165, { "SgElWa2.pcx", NULL, NULL, NULL, NULL }, NULL, 0 },
        { 509, 346, 182, { NULL, "SgElWa12.pcx", "SgElWa11.pcx", "SgElWa11.pcx", NULL }, NULL, 0 },
        { 608, 505, 251, { "SgElTw12.pcx", "SgElTw11.pcx", "SgElTw11.pcx", "SGElTw11.pcx", NULL }, NULL, 0 },
        { 736, 159, 135, { "SgElMan2.pcx", "SgElMan1.pcx", "SgElMan1.pcx", "SgElMan1.pcx", NULL }, NULL, 0 },
        { 736, 159, 135, { NULL, "SgElManC.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 608, 505, 251, { NULL, "SgElTw1C.pcx", NULL, NULL, NULL }, NULL, 0 },
        { 576, 28, 255, { NULL, "SgElTw2C.pcx", NULL, NULL, NULL }, NULL, 0 }
    }
};

DATA(0x0063bec0) const combatManager::SElevationOverlay combatManager::sElevationOverlay[34] = {
    { 1, 0, 124, 254, { 80, 94, 95, 96, 97, 105, 106, 107, 108, 109, 110, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObDtL04.pcx" },
    { 1, 0, 256, 254, { 73, 91, 108, 109, 110, 111, 112, 113, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObDtL06.pcx" },
    { 1, 0, 168, 212, { 60, 61, 62, 63, 64, 72, 73, 74, 75, 76, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, -1, 0, 0, 0, 0 }, "ObDtL10.pcx" },
    { 1, 0, 124, 254, { 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObDtL02.pcx" },
    { 1, 0, 146, 254, { 76, 77, 78, 79, 80, 89, 90, 91, 92, 93, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObDtL03.pcx" },
    { 4, 0, 173, 221, { 55, 56, 57, 58, 75, 76, 77, 95, 112, 113, 131, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObGrL01.pcx" },
    { 4, 0, 180, 264, { 81, 91, 92, 93, 94, 95, 96, 97, 98, 106, 107, 123, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObGrL02.pcx" },
    { 8, 0, 166, 255, { 76, 77, 78, 79, 91, 92, 93, 97, 98, 106, 107, 108, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObSnL01.pcx" },
    { 8, 0, 302, 172, { 41, 42, 43, 58, 75, 92, 108, 126, 143, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObSnL14.pcx" },
    { 16, 0, 300, 170, { 40, 41, 58, 59, 74, 75, 92, 93, 109, 110, 111, 127, 128, 129, 130, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObSwL15.pcx" },
    { 16, 0, 278, 171, { 43, 60, 61, 77, 93, 94, 95, 109, 110, 126, 127, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObSwL14.pcx" },
    { 16, 0, 256, 254, { 74, 75, 76, 77, 91, 92, 93, 94, 95, 109, 110, 111, 112, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObSwL22.pcx" },
    { 128, 0, 124, 254, { 77, 78, 79, 80, 81, 91, 92, 93, 94, 105, 106, 107, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObLvL01.pcx" },
    { 128, 0, 256, 128, { 43, 60, 61, 76, 77, 93, 109, 126, 127, 142, 143, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "OBLvL02.pcx" },
    { 32, 4, 186, 212, { 55, 72, 90, 107, 125, 126, 127, 128, 129, 130, 131, 132, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObRgL01.pcx" },
    { 32, 4, 347, 174, { 41, 59, 76, 94, 111, 129, 143, 144, 145, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObRgL02.pcx" },
    { 32, 4, 294, 169, { 40, 41, 42, 43, 58, 75, 93, 110, 128, 145, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObRgL03.pcx" },
    { 32, 4, 165, 257, { 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 89, 105, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObRgL04.pcx" },
    { 32, 4, 208, 268, { 72, 73, 74, 75, 76, 77, 78, 79, 80, 90, 91, 92, 93, 94, 95, 96, 97, -1, 0, 0, 0, 0, 0, 0, 0 }, "ObRgL05.pcx" },
    { 32, 4, 252, 254, { 73, 74, 75, 76, 77, 78, 91, 92, 93, 94, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObRgL06.pcx" },
    { 32, 4, 278, 128, { 23, 40, 58, 75, 93, 110, 128, 145, 163, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObRgL15.pcx" },
    { 32, 4, 208, 268, { 72, 73, 74, 75, 76, 77, 78, 79, 80, 90, 91, 92, 93, 94, 95, 96, 97, -1, 0, 0, 0, 0, 0, 0, 0 }, "ObRgL05.pcx" },
    { 32, 4, 168, 212, { 73, 74, 75, 76, 77, 78, 79, 90, 91, 92, 93, 94, 95, 96, 97, 106, 107, 108, 109, 110, 111, 112, -1, 0, 0 }, "ObRgL22.pcx" },
    { 0, 1, 147, 264, { 72, 73, 74, 75, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObBhL02.pcx" },
    { 0, 1, 178, 262, { 71, 72, 73, 74, 75, 76, 77, 78, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, -1, 0, 0, 0, 0, 0, 0 }, "ObBhL03.pcx" },
    { 0, 1, 173, 257, { 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 89, 90, 105, 106, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObBhL05.pcx" },
    { 0, 1, 241, 272, { 73, 91, 108, 109, 110, 111, 112, 113, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObBhL06.pcx" },
    { 0, 1, 261, 129, { 27, 28, 43, 44, 60, 61, 76, 77, 93, 94, 109, 110, 126, 127, 142, 143, 159, -1, 0, 0, 0, 0, 0, 0, 0 }, "ObBhL14.pcx" },
    { 0, 1, 180, 154, { 22, 38, 39, 40, 44, 45, 46, 55, 56, 57, 62, 63, 123, 124, 125, 130, 131, 140, 141, 146, 147, 148, -1, 0, 0 }, "ObBhL16.pcx" },
    { 0, 32, 304, 264, { 76, 77, 92, 93, 94, 95, 109, 110, 111, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObCFL00.pcx" },
    { 0, 64, 256, 257, { 76, 77, 78, 92, 93, 94, 107, 108, 109, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObLPL00.pcx" },
    { 0, 128, 257, 255, { 76, 77, 91, 92, 93, 94, 95, 108, 109, 110, 111, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObFFL00.pcx" },
    { 0, 256, 277, 218, { 60, 61, 75, 76, 77, 91, 92, 93, 94, 95, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObRLL00.pcx" },
    { 0, 512, 300, 214, { 59, 60, 74, 75, 76, 93, 94, 95, 111, 112, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, "ObMCL00.pcx" }
};
DATA(0x0063c7c8) const combatManager::TObstacleInfo combatManager::ObstacleInfo[91] = {
    { 1, 0, 1, 2, 2, 1, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObDino1.def" },
    { 99, 1, 2, 3, 3, 0, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObDino2.def" },
    { 1, 0, 2, 4, 5, 1, { 0, 1, -14, -15, -16, 0, 0, 0 }, "ObDino3.def" },
    { 33, 4, 1, 2, 2, 1, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObSkel1.def" },
    { 97, 5, 1, 2, 2, 1, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObSkel2.def" },
    { 1, 0, 2, 4, 3, 1, { 1, 2, 3, -14, -15, -16, 0, 0 }, "ObBDT01.def" },
    { 1, 0, 2, 3, 2, 1, { -15, -16, 0, 0, 0, 0, 0, 0 }, "ObDRk01.def" },
    { 1, 0, 2, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObDRk02.def" },
    { 1, 0, 2, 2, 1, 1, { -16, 0, 0, 0, 0, 0, 0, 0 }, "ObDRk03.def" },
    { 1, 0, 2, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObDRk04.def" },
    { 1, 0, 2, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObDSh01.def" },
    { 1, 0, 1, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObDTF03.def" },
    { 33, 4, 3, 3, 4, 0, { 0, 1, 2, 3, 0, 0, 0, 0 }, "ObDtS03.def" },
    { 33, 4, 2, 3, 3, 1, { 1, 2, -15, 0, 0, 0, 0, 0 }, "ObDtS04.def" },
    { 33, 4, 2, 3, 3, 1, { 2, -15, -16, 0, 0, 0, 0, 0 }, "ObDtS14.def" },
    { 33, 4, 3, 3, 3, 1, { 1, -16, -33, 0, 0, 0, 0, 0 }, "ObDtS15.def" },
    { 2, 0, 4, 4, 6, 1, { -15, -16, -32, -33, -48, -49, 0, 0 }, "ObDsM01.def" },
    { 2, 0, 2, 3, 3, 1, { 1, -15, -16, 0, 0, 0, 0, 0 }, "ObDsS02.def" },
    { 2, 0, 2, 4, 5, 1, { 1, 2, 3, -15, -16, 0, 0, 0 }, "ObDsS17.def" },
    { 20, 0, 1, 2, 2, 1, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObGLg01.def" },
    { 20, 2, 2, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObGRk01.def" },
    { 20, 0, 1, 1, 1, 1, { 0, 0, 0, 0, 0, 0, 0, 0 }, "ObGSt01.def" },
    { 4, 2, 2, 6, 8, 1, { 1, 2, 3, 4, -13, -14, -15, -16 }, "ObGrS01.def" },
    { 4, 0, 1, 7, 2, 1, { 1, 2, 0, 0, 0, 0, 0, 0 }, "OBGrS02.def" },
    { 8, 0, 1, 3, 3, 1, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObSnS01.def" },
    { 8, 0, 1, 5, 4, 1, { 1, 2, 3, 4, 0, 0, 0, 0 }, "ObSnS02.def" },
    { 8, 0, 3, 3, 3, 1, { 0, -16, -33, 0, 0, 0, 0, 0 }, "ObSnS03.def" },
    { 8, 0, 1, 3, 3, 1, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObSnS04.def" },
    { 8, 0, 1, 3, 1, 1, { 1, 0, 0, 0, 0, 0, 0, 0 }, "ObSnS05.def" },
    { 8, 0, 2, 3, 2, 0, { 1, 2, 0, 0, 0, 0, 0, 0 }, "ObSnS06.def" },
    { 8, 0, 1, 2, 2, 1, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObSnS07.def" },
    { 8, 0, 2, 3, 3, 0, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObSnS08.def" },
    { 8, 0, 2, 7, 8, 1, { 2, 3, 4, 5, -13, -14, -15, -16 }, "ObSnS09.def" },
    { 8, 0, 5, 5, 7, 1, { 3, -13, -14, -15, -33, -49, -66, -67 }, "ObSnS10.def" },
    { 16, 0, 2, 2, 1, 0, { 0, 0, 0, 0, 0, 0, 0, 0 }, "ObSwS01.def" },
    { 16, 0, 3, 8, 7, 1, { -10, -11, -12, -13, -14, -15, -16, 0 }, "ObSwS02.def" },
    { 16, 0, 1, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObSwS03.def" },
    { 16, 0, 1, 3, 3, 0, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObSwS04.def" },
    { 16, 0, 4, 5, 8, 1, { -13, -14, -15, -16, -30, -31, -32, -33 }, "ObSwS11b.def" },
    { 16, 0, 3, 4, 6, 1, { -16, -17, -31, -32, -33, -34, 0, 0 }, "ObSwS13a.def" },
    { 32, 4, 2, 2, 3, 1, { 0, 1, -16, 0, 0, 0, 0, 0 }, "ObRgS01.def" },
    { 32, 4, 3, 4, 5, 1, { -14, -15, -16, -32, -33, 0, 0, 0 }, "ObRgS02.def" },
    { 32, 4, 2, 3, 4, 1, { 1, 2, -15, -16, 0, 0, 0, 0 }, "ObRgS03.def" },
    { 32, 4, 3, 3, 3, 1, { -16, -32, -33, 0, 0, 0, 0, 0 }, "ObRgS04.def" },
    { 32, 4, 3, 3, 3, 1, { -15, -16, -32, 0, 0, 0, 0, 0 }, "ObRgS05.def" },
    { 64, 0, 3, 3, 5, 0, { 0, 1, 2, -15, -16, 0, 0, 0 }, "ObSuS01.def" },
    { 64, 0, 2, 3, 3, 0, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObSuS02.def" },
    { 64, 0, 3, 4, 7, 0, { 0, 1, 2, 3, -14, -15, -16, 0 }, "ObSuS11b.def" },
    { 128, 0, 3, 4, 3, 1, { -14, -32, -33, 0, 0, 0, 0, 0 }, "ObLvS01.def" },
    { 128, 0, 2, 4, 6, 1, { 0, 1, 2, -14, -15, -16, 0, 0 }, "ObLvS02.def" },
    { 128, 0, 3, 5, 7, 1, { -13, -14, -15, -30, -31, -32, -33, 0 }, "ObLvS03.def" },
    { 128, 0, 2, 3, 3, 0, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObLvS04.def" },
    { 128, 0, 4, 4, 6, 1, { -14, -15, -32, -33, -49, -50, 0, 0 }, "ObLvS09.def" },
    { 128, 0, 3, 5, 6, 1, { -13, -14, -15, -16, -30, -31, 0, 0 }, "ObLvS17.def" },
    { 128, 0, 3, 5, 7, 1, { -13, -14, -15, -16, -31, -32, -33, 0 }, "ObLvS22.def" },
    { 256, 0, 3, 3, 3, 1, { -15, -16, -33, 0, 0, 0, 0, 0 }, "ObBtS04.def" },
    { 0, 1, 2, 3, 3, 1, { 1, -15, -16, 0, 0, 0, 0, 0 }, "ObBhS02.def" },
    { 0, 1, 2, 3, 3, 0, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObBhS03.def" },
    { 0, 1, 2, 5, 6, 1, { 1, 2, 3, -14, -15, -16, 0, 0 }, "ObBhS11a.def" },
    { 0, 1, 2, 4, 4, 1, { 1, 2, -14, -15, 0, 0, 0, 0 }, "ObBhS12b.def" },
    { 0, 1, 2, 2, 3, 1, { 0, 1, -16, 0, 0, 0, 0, 0 }, "ObBhS14b.def" },
    { 0, 8, 1, 1, 1, 0, { 0, 0, 0, 0, 0, 0, 0, 0 }, "ObHGs00.def" },
    { 0, 8, 1, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObHGs01.def" },
    { 0, 8, 3, 3, 1, 0, { 1, 0, 0, 0, 0, 0, 0, 0 }, "ObHGs02.def" },
    { 0, 8, 2, 3, 3, 0, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObHGs03.def" },
    { 0, 8, 3, 4, 4, 0, { 0, 1, 2, 3, 0, 0, 0, 0 }, "ObHGs04.def" },
    { 0, 16, 1, 1, 1, 0, { 0, 0, 0, 0, 0, 0, 0, 0 }, "ObEFs00.def" },
    { 0, 16, 1, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObEFs01.def" },
    { 0, 16, 2, 3, 3, 0, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObEFs02.def" },
    { 0, 16, 2, 4, 2, 0, { 1, 2, 0, 0, 0, 0, 0, 0 }, "ObEFs03.def" },
    { 0, 16, 2, 6, 5, 0, { 1, 2, 3, -12, -13, 0, 0, 0 }, "ObEFs04.def" },
    { 0, 32, 1, 1, 1, 1, { 0, 0, 0, 0, 0, 0, 0, 0 }, "ObCFs00.def" },
    { 0, 32, 1, 3, 3, 1, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObCFs01.def" },
    { 0, 32, 2, 3, 4, 1, { 1, 2, -15, -16, 0, 0, 0, 0 }, "ObCFs02.def" },
    { 0, 32, 2, 4, 6, 1, { 0, 1, 2, -14, -15, -16, 0, 0 }, "ObCFs03.def" },
    { 0, 64, 1, 1, 1, 1, { 0, 0, 0, 0, 0, 0, 0, 0 }, "ObLPs00.def" },
    { 0, 64, 1, 2, 2, 1, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObLPs01.def" },
    { 0, 64, 2, 3, 3, 1, { 0, -15, -16, 0, 0, 0, 0, 0 }, "ObLPs02.def" },
    { 0, 64, 2, 5, 7, 1, { 1, 2, 3, -13, -14, -15, -16, 0 }, "ObLPs03.def" },
    { 0, 128, 1, 1, 1, 0, { 0, 0, 0, 0, 0, 0, 0, 0 }, "ObFFs00.def" },
    { 0, 128, 1, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObFFs01.def" },
    { 0, 128, 2, 3, 4, 0, { 0, 1, 2, -15, 0, 0, 0, 0 }, "ObFFs02.def" },
    { 0, 128, 2, 4, 5, 0, { 1, 2, 3, -15, -16, 0, 0, 0 }, "ObFFs03.def" },
    { 0, 128, 3, 3, 7, 0, { 0, 1, 2, 3, -14, -15, -16, 0 }, "ObFFs04.def" },
    { 0, 256, 1, 1, 1, 0, { 0, 0, 0, 0, 0, 0, 0, 0 }, "ObRLs00.def" },
    { 0, 256, 1, 2, 2, 0, { 0, 1, 0, 0, 0, 0, 0, 0 }, "ObRLs01.def" },
    { 0, 256, 1, 3, 3, 0, { 0, 1, 2, 0, 0, 0, 0, 0 }, "ObRLs02.def" },
    { 0, 256, 2, 4, 5, 0, { 1, 2, 3, -15, -16, 0, 0, 0 }, "ObRLs03.def" },
    { 0, 512, 1, 1, 1, 1, { 0, 0, 0, 0, 0, 0, 0, 0 }, "ObMCs00.def" },
    { 0, 512, 2, 2, 2, 1, { 1, -16, 0, 0, 0, 0, 0, 0 }, "ObMCs01.def" },
    { 0, 512, 2, 4, 4, 1, { 0, 1, -14, -15, 0, 0, 0, 0 }, "ObMCs02.def" }
};
DATA(0x0063cee8) const combatManager::TObstacleInfo combatManager::QuicksandInfo[1] = {
    { 0, 0, 1, 1, 1, 1, { 0, 0, 0, 0, 0, 0, 0, 0 }, "C17SPE1.DEF" }
};
DATA(0x0063cf00) const combatManager::TObstacleInfo combatManager::LandMineInfo[1] = {
    { 0, 0, 1, 1, 1, 1, { 0, 0, 0, 0, 0, 0, 0, 0 }, "C09spF1.def" }
};
DATA(0x0063cf18) const combatManager::TObstacleInfo combatManager::WallObstacleInfo[5] = {
    { 0, 0, 3, 1, 2, 0, { 0, -16, 0, 0, 0, 0, 0, 0 }, "C15spE1.def" },
    { 0, 0, 4, 1, 3, 0, { 0, -16, -34, 0, 0, 0, 0, 0 }, "C15spE10.def" },
    { 0, 0, 3, 1, 2, 0, { 0, -16, 0, 0, 0, 0, 0, 0 }, "C07spF1.def" },
    { 0, 0, 4, 1, 3, 0, { 0, -16, -34, 0, 0, 0, 0, 0 }, "C07spF10.def" },
    { 0, 0, 3, 1, 1, 0, { 0, 0, 0, 0, 0, 0, 0, 0 }, "C07spF61.def" }
};
DATA(0x0063cf7c) const float combatManager::CombatSpeedMod[3] = { 1.0f, 0.6299999952316284f, 0.4000000059604645f };
DATA(0x0063cf88) const combatManager::TArcherTraits combatManager::ArcherTraits[kNumTownTypes] = {
    { eCreatureLightCrossbowman, 780, 238, 648, 566, 596, 80, "plcbowx.def" },
    { eCreatureWoodElf, 786, 240, 625, 563, 595, 81, "pelfx.def" },
    { eCreatureMage, 753, 251, 609, 578, 600, 92, "pmagex.def" },
    { eCreatureGog, 765, 230, 623, 565, 595, 80, "cprgogx.def" },
    { eCreatureLich, 755, 365, 625, 570, 593, 90, "PLICH.def" },
    { eCreatureMedusa, 785, 217, 625, 560, 596, 80, "pmedusx.def" },
    { eCreatureOrc, 785, 222, 615, 557, 596, 80, "porchx.def" },
    { eCreaturePrimitiveLizardman, 795, 230, 626, 575, 580, 85, "pplizax.def" },
    { eCreatureStormElemental, 783, 225, 636, 575, 595, 105, "cprgtix.def" }
};

// Original const class statics CombatAreaLimits/GridAreaLimits/DrawbridgeLimits
// (DC cmbtmgr.cpp:80/83/86). Retail startup 0x462610/0x462640/0x462670
// and the paired clipping/door callers identify each four-word aggregate.
// Complete's grid starts at x=58; the older Dreamcast grid starts at x=53.
DATA(0x00694f18) const SLimitData combatManager::CombatAreaLimits(0, 0, 799, 555);
DATA(0x00694ec8) const SLimitData combatManager::GridAreaLimits(
    COMBAT_GRID_LEFT, COMBAT_GRID_TOP, 740, COMBAT_GRID_TOP + COMBAT_GRID_HEIGHT - 1);
DATA(0x00694f30) const SLimitData combatManager::DrawbridgeLimits(365, 211, 542, 380);
// Retail's initializer table (0x462610..0x462730) runs these in the class's
// declaration order: the hero limits before the building and tower ones.
DATA(0x00694f08) const SLimitData combatManager::LeftHeroLimits(0, 16, 57, 127);
DATA(0x00694ef0) const SLimitData combatManager::RightHeroLimits(741, 16, 799, 127);
DATA(0x00694ea8) const SLimitData combatManager::MainBuildingLimits(742, 160, 799, 337);
DATA(0x00694ed8) const SLimitData combatManager::UpperTowerLimits(564, 0, 651, 85);

// Nothing reads this cell: retail and Dreamcast both keep one unreferenced
// dword between the Grass and Sand masks of cmbtmgr's .bss. Name chosen for
// its .bss bucket; no native spelling.
DATA(0x00694f44) static int g_combatUnreadTime;
// One more, behind the walk: retail's cmbtmgr .bss ends with an
// unreferenced dword after the Sand mask (0x694f4c), ahead of the
// set<SpellID> tree's _Nil; Dreamcast's has no such cell. Defined with a
// zero; no native spelling.
DATA(0x00694f4c) static int g_combatUnreadZero = 0;



VA(0x00462760, 0x127)
DC_ADDRESS(0x05d3e0, 0x158)
MAC_ADDRESS(0x06de48, 0x150)
DC_LOC(510, 29)
combatManager::combatManager()
    : mainWindow(NULL)
{
    SaveBiggestExtent = false;
    LimitToExtent = 0;
    ComputeExtentOnly = 0;
    currArmyGroup = 1;
    currArmyIndex = -1;
    currControl = 1;
    m_selectorArmy = NULL;
    highlighterIndex = -1;
    highlighterOn = false;
    combatCommand = 0;
    fortificationLevel = eFortificationNone;
    bCombatShowIt = 0;
    netMsgHandlerPause = NULL;
}

VA_COMPGEN(0x00462890, 0x15, DEFAULT_CTOR_CLOSURE, set)

VA_COMPGEN(0x004628b0, 0x6E, IMPLICIT_DTOR, set)

// The manager constructor takes these callbacks for three 0x24-byte
// TArcher rows; the two canonical resource handles generate both bodies.
// CodeView's older TArcher uses raw Sprite/Missile pointers and has no
// written constructor.
VA_COMPGEN(0x00462920, 0x0B, CLASS_CTOR, TArcher)
MAC_COMPGEN_ADDRESS(0x06e02c, 0x10, CLASS_CTOR, TArcher)

VA_COMPGEN(0x00462930, 0x54, IMPLICIT_DTOR, TArcher)
MAC_COMPGEN_ADDRESS(0x06df98, 0x94, IMPLICIT_DTOR, TArcher)

VA(0x00462990, 0x8F)
DC_ADDRESS(0x05d538, 0xd4)
MAC_ADDRESS(0x06e140, 0xe0)
DC_LOC(546, 39)
bool combatManager::LoadWallTraitsTable()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x0066fec0, wallsSpreadsheetName, "walls.txt"));
    if (!sheet)
        return false;
    if (sheet->GetNumberOfRows() < 179) {
        ResourceManager::Dispose(sheet);
        return false;
    }

    int row = 0;
    row++;
    for (int townType = 0; townType < kNumTownTypes; townType++) {
        row += 2;
        for (int wall = 0; wall < kNumWallSections; wall++) {
            const TSpreadsheetResource::TStringVector& values =
                sheet->GetRow(row);
            TWallTraits& traits = akWallTraits[townType][wall];
            traits.name = values[0];
            traits.hitpoints = static_cast<short>(atoi(values[1]));
            row++;
        }
    }
    return true;
}

// Two asymmetries in the bytes that are real and not transcription
// slips: showCombatMouseHex is saved and cleared UNCONDITIONALLY at the
// top but restored only inside the last !IsQuickCombat() block, and
// gpMouseManager->field_38 is raised unconditionally and lowered only
// there too. A quick combat therefore leaves both changed.
VA(0x00462a20, 0x83F)
DC_ADDRESS(0x05d60c, 0x662)
MAC_ADDRESS(0x06e220, 0x5c4)
DC_LOC(594, 237)
int combatManager::Open(int newPriority)
{
    gpMouseManager->bNoChangePointer = 1;
    int iSaveCombatShowMouseHex = gConfig.bCombatShowMouseHex;
    gConfig.bCombatShowMouseHex = 0;
    bCombatShowIt = 0;
    gpSoundManager->StopAllSamples(1);

    SAMPLE2 sample2;
    if (!IsQuickCombat()) {
        char tempText[20];
        sprintf(tempText,
                DATA_COMPGEN(0x0066fee8, battleSampleFormat,
                             "battle%02d.wav"),
                Random(1, 8) - 1);
        sample2 = LoadPlaySample(tempText);
        gpWindowManager->FadeScreen(1, 4, true);
    }

    SaveScreenPreGrid = new Bitmap16Bit(683, 472);
    SaveScreenPostGrid = new Bitmap16Bit(800, 600);
    combatMouseBackground = new Bitmap16Bit(855, 52);

    LoadIcons();
    InitializeArchers();
    InitNonVisualVars();
    SetupAndLoadObstacles();

    memset(iLastDrawGridShade, 0, COMBAT_GRID_CELLS);
    memset(iCurDrawGridShade, 0, COMBAT_GRID_CELLS);

    bBackgroundDrawn = 0;
    giCycleType = iCombatCycleType;
    gCurLoadedSpellIcon = NULL;
    gCurLoadedSpellEffect = -1;

    // SoD 3.1 /Od 0x4b282c and 0x4b2863 read the skill byte itself;
    // neither Dreamcast nor Mac calls get_secondary_skill here.
    int leftTactics = Heroes[0]
        ? Heroes[0]->SSLevel[eSecSkillBattleTactics] : 0;
    int rightTactics = Heroes[1]
        ? Heroes[1]->SSLevel[eSecSkillBattleTactics] : 0;
    int tacticsSide = rightTactics > leftTactics;
    BattleTacticsAdvantage = leftTactics - rightTactics;
    InPlacementPhase = BattleTacticsAdvantage != 0 && !IsSurrounded;
    if (InPlacementPhase && !IsQuickCombat() && IsHuman[tacticsSide]
            && !(Heroes[tacticsSide]->formation & hero::PlacementFormation))
        InPlacementPhase = false;

    turn_number = 0;
    currControl = 1;
    currArmyGroup = 1;
    currArmyIndex = 0;
    chatMan.PauseTimeOuts();
    bCombatShowIt = 1;

    if (IsQuickCombat()) {
        mainWindow = NULL;
    } else {
        mainWindow = new TCombatWindow(InPlacementPhase);
        if (!mainWindow)
            MemError();
        gpWindowManager->AddWindow(mainWindow, -1, true);
    }

    UpdateArmyLuckAndMorale();
    in_second_phase = false;
    if (InPlacementPhase && !IsQuickCombat()) {
        currControl = BattleTacticsAdvantage <= 0;
        if (!gpGame->IsLocalHuman(iPlayer[currControl])) {
            mainWindow->WidgetSetStatus(
                TCombatWindow::COMBAT_WAIT_ID,
                widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
            mainWindow->WidgetSetStatus(
                TCombatWindow::COMBAT_END_PLACEMENT_ID,
                widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
        }
    }

    if (!IsQuickCombat()) {
        DrawFrame(true, false, false, 0, true, false);
        mainWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                   heroWindow::MAX_WIDGET_ID);
        glTimers[0] = GameTime::Get();
        KBChangeMenu(gCombatMenu);
        CheckMenuItem(hmnuApp, APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT, MF_UNCHECKED);
        CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_BLOCKED_HEXES, MF_UNCHECKED);
        CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS, MF_UNCHECKED);
        gpWindowManager->UpdateScreen();
        gConfig.bCombatShowMouseHex = iSaveCombatShowMouseHex;
        gpMouseManager->bNoChangePointer = 0;
        gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        gpMouseManager->ShowPointer(false);
        gpWindowManager->FadeScreen(0, 4, false);
        WaitEndSample(sample2, 10000);

        char tempName[100];
        sprintf(tempName,
                DATA_COMPGEN(0x0066fedc, combatMusicFormat, "combat%02d"),
                SRandom(1, 4));
        gpSoundManager->StartMP3(tempName, 0, true);
    }

    glTimers[8] = GameTime::Get();
    ResetCycleTimers();
    gpInputManager->Flush();
    ResetMouse();

    combatCommand = 0;
    id = 0x200;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
           DATA_COMPGEN(0x0066fecc, combatManagerName, "combatManager"));

    if (InPlacementPhase
            && gpGame->IsLocalHuman(iPlayer[currControl])
            && gpGame->player[iPlayer[currControl]]
                   .placement_help_enabled
            && !IsQuickCombat()) {
        NormalDialogTimeOut(
            (*GameText)[GENERAL_TEXT_COMBAT_PLACEMENT_HELP],
            NORMAL_DIALOG_DEFAULT, 10000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
        gpGame->player[iPlayer[currControl]].placement_help_enabled = 0;
    }

    chatMan.ResumeTimeOuts();
    netMsgHandlerPause = new CNetMsgHandlerPause();
    NextArmy(false);
    return 0;
}

VA(0x00463260, 0x105)
DC_ADDRESS(0x05dc70, 0x150)
MAC_ADDRESS(0x06e7e4, 0x154)
DC_LOC(842, 52)
void combatManager::Close()
{
    if (!IsQuickCombat())
        gpWindowManager->FadeScreen(1, 4, true);

    giCycleType = 0;
    delete SaveScreenPreGrid;
    delete SaveScreenPostGrid;
    if (combatMouseBackground)
        delete combatMouseBackground;
    if (mainWindow)
        gpWindowManager->RemoveWindow(mainWindow);
    FreeArmies();
    FreeIcons();
    if (mainWindow) {
        delete mainWindow;
        mainWindow = NULL;
    }
    if (netMsgHandlerPause)
        delete netMsgHandlerPause;
    status = 0;
    bCombatShowIt = 0;
}

VA(0x00463370, 0x18D)
DC_ADDRESS(0x05ddc0, 0x1f2)
MAC_ADDRESS(0x06e938, 0x1d0)
OD_ADDRESS(0x4b3210, 0x294)
DC_LOC(902, 42)
void combatManager::LoadIcons()
{
    CombatCellGrid = ResourceManager::GetBitmap816(
        DATA_COMPGEN(0x0066ff30, combatCellGridName, "ccellgrd.pcx"));
    CombatCellShaded = ResourceManager::GetBitmap816(
        DATA_COMPGEN(0x0066ff20, combatCellShadedName, "ccellshd.pcx"));
    NumberWindow = ResourceManager::GetBitmap816(
        DATA_COMPGEN(0x0066ff10, numberWindowName, "CmNumWin.pcx"));

    if (fortificationLevel > 0) {
        TWallTraits* traits = akWallTraits[combatTown->townType];
        for (int wall = 0; wall < kNumWallSections; wall++) {
            for (int icon = 0; icon < MAX_WALL_LEVELS; icon++) {
                if ((gpGame->iGameType >= 2
                        || combatTown->townType != eTownStronghold
                        || wall != WALL_TRAITS_ROW_MOAT)
                        && traits[wall].filenames[icon] != NULL)
                    wallImages[wall][icon] = ResourceManager::GetBitmap816(
                        traits[wall].filenames[icon]);
                else
                    wallImages[wall][icon] = NULL;
            }
        }
    } else {
        memset(wallImages, 0, sizeof(wallImages));
    }

    for (int side = 0; side < NUM_SIDES; side++) {
        cmbtHeroFrameType[side] = chs_stand;
        cmbtHeroFrameIndex[side] = 0;
        if (Heroes[side]) {
            cmbtHero[side] = ResourceManager::GetSprite(
                sCmbtHero[
                    akHeroClassTraits[Heroes[side]->hero_class].m_townType][
                    akHeroTraits[Heroes[side]->id].m_sex].SpriteName);
            cmbtHeroFlag[side] = ResourceManager::GetSprite(side == 0
                ? DATA_COMPGEN(0x0066ff04, leftFlagSpriteName, "CmFlagL.def")
                : DATA_COMPGEN(0x0066fef8, rightFlagSpriteName, "CmFlagR.def"));
            SetPlayerPaletteColors(cmbtHeroFlag[side]->GetPalette(),
                iPlayer[side]);
        } else {
            cmbtHero[side] = NULL;
            cmbtHeroFlag[side] = NULL;
        }
    }
}

VA(0x00463500, 0xFD)
DC_ADDRESS(0x05dfb4, 0xe6)
MAC_ADDRESS(0x06eb08, 0x164)
DC_LOC(953, 43)
void combatManager::FreeIcons()
{
    int group;
    for (group = 0; group < kNumWallSections; ++group) {
        for (int icon = 0; icon < MAX_WALL_LEVELS; ++icon) {
            if (wallImages[group][icon])
                ResourceManager::Dispose(wallImages[group][icon]);
        }
    }

    for (TObstacle* obstacle = Obstacles.begin();
            obstacle != Obstacles.end(); ++obstacle) {
        if (obstacle->sprite)
            ResourceManager::Dispose(obstacle->sprite);
    }
    Obstacles.clear();

    for (group = 0; group < NUM_SIDES; ++group) {
        if (cmbtHero[group])
            ResourceManager::Dispose(cmbtHero[group]);
        if (cmbtHeroFlag[group])
            ResourceManager::Dispose(cmbtHeroFlag[group]);
    }

    LoadSpellEffect(-1);
    ResourceManager::Dispose(NumberWindow);
    ResourceManager::Dispose(CombatCellGrid);
    ResourceManager::Dispose(CombatCellShaded);
}

// E:\gamedcs\cmbtmgr.cpp:1004
// Deployment: which side may have each war machine, and the hex it lands
// on.
//   * the catapult is gated on `fortification > 0 && side == 0` and goes
//     into armies[0];
//   * the ballista is refused to a DEFENDER of a fortified town
//     (`!fortification || side != 1`), the siege rule;
//   * the three artifact machines' hexes are `side ? A : B` ternaries;
//   * the arrow towers are gated on `side == 1` and address armies[1]. A
//     Citadel installs the keep alone, a Castle adds the two towers with
//     (n+1)/2 shots each.

// `group` is a local for GetNumArmies and Init's two arguments, yet the
// loop's empty-slot test re-reads `armyGroups[side]` from the member; the
// hex lookup is hoisted into a separate `ordinal` after the tight/loose
// arms rejoin.

// NB11 places procedure-scope `side` before the outer loop, then records
// const unsigned-char `grouped` and const-int `layout` in the side scope;
// the occupied-slot scope records `hex` followed by an `army& thisArmy`.
//
// Evidence: SoD 3.1 /Od 0x4b3730 reuses one counter for the clearing and
// the slot walks, declares thisArmy ahead of hex inside a positive slot
// test, picks the ordinal with a conditional expression and places the
// catapult and the arrow towers through Armies[side].
VA(0x00463600, 0x3D8)
DC_ADDRESS(0x05e09c, 0x33a)
MAC_ADDRESS(0x06ec6c, 0x420)  // anchor-callee
DC_LOC(1004, 138)
void combatManager::LoadArmies(bool is_surrounded)
{
    // Dreamcast's four local deployment tables, used as a two-stage lookup:
    // the row tables are indexed [numArmies-1][nth stack placed] and yield a
    // position ordinal, which indexes initial_positions [side][ordinal]; the
    // surrounded table gives the hex directly. Which row table applies turns
    // on each side's own hero: its formation bit, for a human side only.
    DATA(0x0063d0a8) static const int initial_positions[2][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 1, 35, 69, 86, 103, 137, 171 },
        { 15, 49, 83, 100, 117, 151, 185 }
    };
    DATA(0x0063d0e0) static const int surrounded_positions[2][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 57, 61, 90, 93, 96, 125, 129 },
        { 15, 185, 172, 2, 100, 87, 8 }
    };
    DATA(0x0063d118) static const int spread_rows[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 3, 0, 0, 0, 0, 0, 0 },
        { 1, 5, 0, 0, 0, 0, 0 },
        { 1, 3, 5, 0, 0, 0, 0 },
        { 0, 2, 4, 6, 0, 0, 0 },
        { 0, 1, 3, 5, 6, 0, 0 },
        { 0, 1, 2, 4, 5, 6, 0 },
        { 0, 1, 2, 3, 4, 5, 6 }
    };
    DATA(0x0063d1dc) static const int grouped_rows[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 3, 0, 0, 0, 0, 0, 0 },
        { 2, 4, 0, 0, 0, 0, 0 },
        { 2, 3, 4, 0, 0, 0, 0 },
        { 1, 2, 4, 5, 0, 0, 0 },
        { 1, 2, 3, 4, 5, 0, 0 },
        { 0, 1, 2, 4, 5, 6, 0 },
        { 0, 1, 2, 3, 4, 5, 6 }
    };
    int side;
    int i;
    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < MAX_COMBAT_ARMIES; i++) {
            Armies[side][i].numTroops = 0;
            Armies[side][i].armyType = eCreatureNone;
            Armies[side][i].InitClean();
        }
        numArmies[side] = 0;
        hero* combatHero = Heroes[side];
        armyGroup* group = ArmyGroups[side];
        const bool grouped =
            combatHero && (combatHero->formation & hero::GroupedFormation) && IsHuman[side];
        const int layout = group->GetNumArmies() - 1;
        int placed = 0;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (ArmyGroups[side]->armies[i] != eCreatureNone) {
                army& thisArmy = Armies[side][placed];
                int hex;
                if (is_surrounded) {
                    hex = surrounded_positions[side][placed];
                } else {
                    int ordinal = grouped ? grouped_rows[layout][placed]
                                          : spread_rows[layout][placed];
                    hex = initial_positions[side][ordinal];
                }
                thisArmy.Init(group->armies[i], group->numTroops[i], combatHero,
                              side, placed, hex, i);
                thisArmy.LoadResources();
                placed++;
            }
        }
        if (combatHero && !is_surrounded) {
            if (fortificationLevel > 0 && side == 0) {
                Armies[side][placed].Init(eCreatureCatapult, 1, combatHero,
                                          side, placed, LEFT_CATAPULT_GRIDINDEX, -1);
                Armies[side][placed].LoadResources();
                placed++;
            }
            if (combatHero->IsWieldingArtifact(eArtifactBallista)) {
                if (!fortificationLevel || side != 1) {
                    Armies[side][placed].Init(eCreatureBallista, 1,
                                              combatHero, side, placed,
                                              side ? RIGHT_BALLISTA_GRIDINDEX
                                                   : LEFT_BALLISTA_GRIDINDEX,
                                              -1);
                    Armies[side][placed].LoadResources();
                    placed++;
                }
            }
            if (combatHero->IsWieldingArtifact(eArtifactFirstAidTent)) {
                Armies[side][placed].Init(eCreatureFirstAidTent, 1,
                                          combatHero, side, placed,
                                          side ? RIGHT_FIRSTAID_GRIDINDEX
                                               : LEFT_FIRSTAID_GRIDINDEX,
                                          -1);
                Armies[side][placed].LoadResources();
                placed++;
            }
            if (combatHero->IsWieldingArtifact(eArtifactAmmoCart)) {
                Armies[side][placed].Init(eCreatureAmmoCart, 1, combatHero,
                                          side, placed,
                                          side ? RIGHT_AMMOCART_GRIDINDEX
                                               : LEFT_AMMOCART_GRIDINDEX,
                                          -1);
                Armies[side][placed].LoadResources();
                placed++;
            }
        }
        if (side == 1 && fortificationLevel >= eFortificationCitadel) {
            int numArchers;
            int archerLevel;
            combatTown->CalcNumLevelArchers(&numArchers, &archerLevel);
            Armies[side][placed].Init(eCreatureArrowTower, numArchers,
                                      combatHero, side, placed,
                                      MAIN_BUILDING_GRIDINDEX, -1);
            Archers[eArcherMainBuilding].m_armySlot = placed;
            placed++;
            if (fortificationLevel == eFortificationCastle) {
                numArchers = (numArchers + 1) / 2;
                Armies[side][placed].Init(eCreatureArrowTower, numArchers,
                                          combatHero, side, placed,
                                          UPPER_TOWER_GRIDINDEX, -1);
                Archers[eArcherUpperTower].m_armySlot = placed;
                placed++;
                Armies[side][placed].Init(eCreatureArrowTower, numArchers,
                                       combatHero, side, placed,
                                       LOWER_TOWER_DRAW_GRIDINDEX, -1);
                Archers[eArcherLowerTower].m_armySlot = placed;
                placed++;
            }
        }
        numArmies[side] = placed;
    }
}

// DC1152 stops samples, then DC1154..1157 frees each army's raw resource
// pointers; Complete keeps only the audio operation, since its army members
// are reference-counted handles. DoVictory retains this call and Close expands
// it.
VA(0x004639e0, 0x0E)
DC_ADDRESS(0x05e3d8, 0x8c)
MAC_ADDRESS(0x06f08c, 0x2c)
OD_ADDRESS(0x4b3e90, 0x20)
DC_LOC(1151, 7)
void combatManager::FreeArmies()
{
    gpSoundManager->StopAllSamples(1);
}

// Dead in retail (never read; SoD 3.1 /Od 0x4b3ec0, unconfirmed in Complete):
// the unread per-side sideHero read.
VA(0x004639f0, 0x270)
DC_ADDRESS(0x05e464, 0x22a)
MAC_ADDRESS(0x06f0b8, 0x330)
OD_ADDRESS(0x4b3ec0, 0x3be)
DC_LOC(1178, 162)
void combatManager::SetupCombat(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long right_player, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int x, int y, int iSeed, bool is_surrounded)
{
    g_combatSeed = iSeed;
    SRand(x * 0x1aed3 + y * 0x28f79 + 0x13ea1);
    map_point = point;
    EventCell = gpAdvManager->GetCell(point);
    auto_retreat_on = true;
    if (leftHero)
        iPlayer[0] = leftHero->playerOwner;
    else
        iPlayer[0] = -1;
    iPlayer[1] = right_player;
    Heroes[0] = leftHero;
    ArmyGroups[0] = leftArmyGroup;
    Heroes[1] = rightHero;
    ArmyGroups[1] = rightArmyGroup;
    for (int i = 0; i < 2; i++) {
        hero* sideHero = Heroes[i];
        if (iPlayer[i] >= 0) {
            IsHuman[i] = gpGame->IsHuman(iPlayer[i]);
            IsLocalHuman[i] = gpGame->IsLocalHuman(iPlayer[i]);
            m_hasAngelicAlliance[i] =
                gpGame->player[iPlayer[i]].hasGivenArtifact(eArtifactAngelicAlliance);
        } else {
            IsHuman[i] = 0;
            IsLocalHuman[i] = 0;
            m_hasAngelicAlliance[i] = false;
        }
        m_artifactCastPending[i] = 1;
        bSpellsCast[i] = 0;
        m_turnSinceLastEnchanter[i] = 30000;
    }
    if (rightTown) {
        if (rightTown->HasBuilding(CASTLE_FORT_ID, false)) {
            fortificationLevel = eFortificationFort;
            moatIsWide = false;
            bMoatOn = false;
        } else if (rightTown->HasBuilding(CASTLE_CITADEL_ID, false)) {
            fortificationLevel = eFortificationCitadel;
            bMoatOn = rightTown->townType != eTownTower
                         && (rightTown->townType != eTownStronghold
                             || gpGame->iGameType >= 2);
            moatIsWide = rightTown->townType == eTownFortress;
        } else if (rightTown->HasBuilding(CASTLE_CASTLE_ID, false)) {
            fortificationLevel = eFortificationCastle;
            bMoatOn = rightTown->townType != eTownTower
                         && (rightTown->townType != eTownStronghold
                             || gpGame->iGameType >= 2);
            moatIsWide = rightTown->townType == eTownFortress;
        } else {
            fortificationLevel = eFortificationNone;
            moatIsWide = false;
            bMoatOn = false;
        }
        iDoorStatus = DOOR_UP;
        combatTown = rightTown;
    } else {
        fortificationLevel = eFortificationNone;
        moatIsWide = false;
        bMoatOn = false;
        combatTown = NULL;
    }
    DetermineCombatTerrain();
    IsSurrounded = is_surrounded;
    cBkgName = GetBackgroundName();
}

// E:\gamedcs\cmbtmgr.cpp:1348
// Everything about the combat that is NOT a screen object: the two
// heroes' cached combat statistics, the town's own siege bonuses, the
// per-side latches, the grid, the armies.

// The three-argument __cdecl call in the middle, f(&ret, *root, root), is
// the eagle-eye sets' clear(): the hidden return slot, `_Left(_Head)` and
// `_Head` are what VC6's `void clear() { erase(begin(), end()); }` pushes.
// The DC roster names the member (std::set<SpellID>::clear, dc 0x63b98).

// The town arm is a real six-entry JUMP TABLE on `combatTown->type`,
// not a compare chain, and slot 2 (Necropolis) points at the default -
// VC6 built a dense 2..7 table over five live cases.

// Dreamcast names the four clamp sites as hero::GetPrimarySkill and every
// town statistic award as hero::AdjustPrimarySkill. Their Hero.h bodies
// retain the byte load and high-bound-first clamp / byte add that retail
// expands; a generic int clamp instead widens too early and loses three
// conditional branches.
// CheckNativeTerrain advances a pointer across each side's contiguous army
// array; the cursor form preserves that address order when it is expanded here.
VA(0x00463c60, 0x43C)
DC_ADDRESS(0x05e690, 0x2b8)
MAC_ADDRESS(0x06f3e8, 0x484)  // anchor-callee
DC_LOC(1348, 142)
void combatManager::InitNonVisualVars()
{
    DebugNoSpellLimit = false;
    DebugShowHiddenObjects = false;
    DebugShowBlockedHexes = false;
    autoCombatOn = 0;
    bBattleOver = 0;
    any_action_taken = false;
    CastleAttackDone = 0;

    if (Heroes[1]) {
        OriginalAttackSkill = Heroes[1]->GetPrimarySkill(ePriSkillAttack);
        OriginalDefenseSkill = Heroes[1]->GetPrimarySkill(ePriSkillDefense);
        OriginalPowerSkill = Heroes[1]->GetPrimarySkill(ePriSkillPower);
        original_mana = Heroes[1]->mana;

        if (combatTown) {
            switch (combatTown->townType) {
            case eTownTower:
                if (combatTown->HasBuilding(HOLY_GRAIL_ID, false))
                    Heroes[1]->mana += 150;
                break;
            case eTownInferno:
                if (combatTown->HasBuilding(EXTRA_0_ID, true))
                    Heroes[1]->AdjustPrimarySkill(ePriSkillPower, 2);
                break;
            case eTownDungeon:
                if (combatTown->HasBuilding(HOLY_GRAIL_ID, false))
                    Heroes[1]->AdjustPrimarySkill(ePriSkillPower, 12);
                break;
            case eTownStronghold:
                if (combatTown->HasBuilding(HOLY_GRAIL_ID, false))
                    Heroes[1]->AdjustPrimarySkill(ePriSkillAttack, 20);
                break;
            case eTownFortress:
                if (combatTown->HasBuilding(EXTRA_0_ID, true))
                    Heroes[1]->AdjustPrimarySkill(ePriSkillAttack, 2);
                if (combatTown->HasBuilding(EXTRA_1_ID, true))
                    Heroes[1]->AdjustPrimarySkill(ePriSkillDefense, 2);
                if (combatTown->HasBuilding(HOLY_GRAIL_ID, true)) {
                    Heroes[1]->AdjustPrimarySkill(ePriSkillAttack, 10);
                    Heroes[1]->AdjustPrimarySkill(ePriSkillDefense, 10);
                }
                break;
            }
        }
    } else {
        OriginalAttackSkill = 0;
        OriginalDefenseSkill = 0;
        OriginalPowerSkill = 0;
        original_mana = 0;
    }

    iSideSpellPower[0] =
        Heroes[0] ? Heroes[0]->GetPrimarySkill(ePriSkillPower) : 0;
    iSideSpellPower[1] =
        Heroes[1] ? Heroes[1]->GetPrimarySkill(ePriSkillPower) : 0;

    cmbtHeroFlagFrame[0] = 0;
    cmbtHeroFlagFrame[1] = 3;
    DohPlayedThisRound[0] = DohPlayedThisRound[1] = 0;
    YeahPlayedThisRound[0] = YeahPlayedThisRound[1] = 0;
    PlayDoh[0] = PlayDoh[1] = 0;
    PlayYeah[0] = PlayYeah[1] = 0;

    EagleEyeSpellLearned[0].clear();
    EagleEyeSpellLearned[1].clear();

    giNextAction = 0;
    SummonedElemental[0] = eCreatureNone;
    SummonedElemental[1] = eCreatureNone;
    lastCellIndex = INVALID_HEX_INDEX;
    // Dead in retail (redundant; SoD 3.1 /Od 0x4b473b, unconfirmed in
    // Complete): cleared again below; Dreamcast line 1466 resets its
    // selectorIndex here.
    m_selectorArmy = NULL;
    lastCommand = -99;
    currControl = 1;
    currArmyGroup = 1;
    currArmyIndex = 0;
    gbRetreatWin = false;
    gbSurrenderWin = false;
    SideSurrendered[0] = 0;
    SideSurrendered[1] = 0;
    SideRetreated[0] = 0;
    SideRetreated[1] = 0;
    winner = 3;
    m_selectorArmy = NULL;
    TurnOffHighlighter(false);

    SetupAdjacencyArray();
    GenerateMap();
    LoadArmies(IsSurrounded);

    CheckNativeTerrain();
}

// Inlined in InitNonVisualVars after LoadArmies. Each side's summary flag is set
// by the first native-terrain army in that group.
DC_ADDRESS(0x05e948, 0x64)
MAC_ADDRESS(0x06f86c, 0x6c)
DC_LOC(1498, 14)
void combatManager::CheckNativeTerrain()
{
    for (int side = 0; side < NUM_SIDES; side++) {
        OnNativeTerrain[side] = 0;
        for (int slot = 0; slot < numArmies[side]; slot++) {
            if (Armies[side][slot].OnNativeTerrain) {
                OnNativeTerrain[side] = 1;
                break;
            }
        }
    }
}

// Evidence: SoD 3.1 /Od 0x4b4a50 declares the neighbour inside the
// direction loop, picks the odd-row neighbours with if/else and refuses
// an invalid or invisible-column neighbour in one test.
VA(0x004640a0, 0x144)
DC_ADDRESS(0x05e9ac, 0x192)
MAC_ADDRESS(0x06f8d8, 0x1fc)
DC_LOC(1532, 70)
void combatManager::SetupAdjacencyArray()
{
    for (int hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        int row = GridY(hex);
        int iCol = GridX(hex);

        for (int direction = 0; direction < COMBAT_DIRECTION_COUNT;
                direction++) {
            int adjacent;
            // DC cmbtmgr.cpp:1541 names InInvisibleColumn here.
            if (InInvisibleColumn(hex)) {
                gAdjacentIndex[hex].adjacent[direction] = -1;
                if (iCol == 0) {
                    if (direction >= COMBAT_DIRECTION_SOUTHWEST)
                        continue;
                } else if (direction <= COMBAT_DIRECTION_SOUTHEAST) {
                    continue;
                }
            }

            switch (direction) {
            case COMBAT_DIRECTION_NORTHEAST:
                if (RowIsOdd(row))
                    adjacent = hex - 17;
                else
                    adjacent = hex - 16;
                break;
            case COMBAT_DIRECTION_EAST:
                adjacent = hex + 1;
                break;
            case COMBAT_DIRECTION_SOUTHEAST:
                if (RowIsOdd(row))
                    adjacent = hex + 17;
                else
                    adjacent = hex + 18;
                break;
            case COMBAT_DIRECTION_SOUTHWEST:
                if (RowIsOdd(row))
                    adjacent = hex + 16;
                else
                    adjacent = hex + 17;
                break;
            case COMBAT_DIRECTION_WEST:
                adjacent = hex - 1;
                break;
            case COMBAT_DIRECTION_NORTHWEST:
                if (RowIsOdd(row))
                    adjacent = hex - 18;
                else
                    adjacent = hex - 17;
                break;
            }

            if (!ValidHex(adjacent) || InInvisibleColumn(adjacent))
                gAdjacentIndex[hex].adjacent[direction] = -1;
            else
                gAdjacentIndex[hex].adjacent[direction] = adjacent;
        }
    }
}

VA(0x004641f0, 0xDA)
DC_ADDRESS(0x05eb40, 0x166)
MAC_ADDRESS(0x06fad4, 0x128)
DC_LOC(1612, 31)
void combatManager::UpdateArmyGroup(int whichSide)
{
    int slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        ArmyGroups[whichSide]->armies[slot] = eCreatureNone;
        ArmyGroups[whichSide]->numTroops[slot] = 0;
    }

    for (slot = 0; slot < numArmies[whichSide]; slot++) {
        army& current = Armies[whichSide][slot];
        if (current.numTroops > 0 && !current.Is(creatureDead)
            && (iPlayer[whichSide] == -1 || !current.Is(creatureSummoned))
            && !current.Is(creatureClone)
            && !current.Is(creatureSiegeWeapon)) {
            if (current.origPos < 0
                || current.origPos >= armyGroup::ARMY_GROUP_SLOT_COUNT)
                continue;

            ArmyGroups[whichSide]->armies[current.origPos] =
                current.armyType;
            ArmyGroups[whichSide]->numTroops[current.origPos] =
                current.numTroops;
        }
    }
}

VA(0x004642d0, 0xDC)
DC_ADDRESS(0x05eca8, 0xc0)
MAC_ADDRESS(0x06fbfc, 0x108)
DC_LOC(1653, 25)
void combatManager::GenerateMap()
{
    int y;
    for (y = 0; y < COMBAT_GRID_ROW_COUNT; y++) {
        for (int x = 0; x < COMBAT_GRID_ROW_STRIDE; x++) {
            hexcell* tcell = &GetCell(x, y);
            tcell->refX = static_cast<short>(
                (x - 1) * COMBAT_HEX_WIDTH
                + (RowIsOdd(y) ? COMBAT_HEX_WIDTH / 2 : COMBAT_HEX_WIDTH) + COMBAT_GRID_LEFT);
            tcell->refY = static_cast<short>((y + 1) * COMBAT_HEX_ROW_STEP + COMBAT_GRID_TOP);
            tcell->hexULX = static_cast<short>(
                (x - 1) * COMBAT_HEX_WIDTH
                + (RowIsOdd(y) ? 0 : COMBAT_HEX_WIDTH / 2) + COMBAT_GRID_LEFT);
            tcell->hexULY = static_cast<short>(y * COMBAT_HEX_ROW_STEP + COMBAT_GRID_TOP);
            tcell->hexBRX = static_cast<short>(tcell->hexULX + COMBAT_HEX_WIDTH);
            tcell->hexBRY = static_cast<short>(tcell->hexULY + COMBAT_HEX_ROW_STEP);
            tcell->fullHexBRY = static_cast<short>(tcell->hexULY + COMBAT_HEX_HEIGHT);
            tcell->armyGroup = -1;
            tcell->armyIndex = -1;
            tcell->partOfDouble = -1;
            tcell->obstacleIndex = -1;
            tcell->attributes = 0;
            tcell->iBodiesInHex = 0;
            tcell->background_offset = -1;
            tcell->mouse_shaded = 0;
        }
    }
}

VA(0x004643b0, 0x317)
DC_ADDRESS(0x05ed68, 0x1ea)
MAC_ADDRESS(0x06fd04, 0x2c4)
DC_LOC(1688, 91)
void combatManager::DetermineCombatTerrain()
{
    m_magicTerrain = MAGIC_TERRAIN_INVALID;
    OnBoats = false;
    OnAntiMagicGarrison = false;

    int terrain;
    if (combatTown) {
        terrain = combatTown->GetNativeTerrain();
    } else if ((Heroes[0] && (Heroes[0]->flags & hero::HERO_FLAG_IN_BOAT))
            || (Heroes[1] && (Heroes[1]->flags & hero::HERO_FLAG_IN_BOAT))
            || (EventCell->get_map_object() == SHIPWRECK
                && EventCell->is_trigger)
            || (EventCell->get_map_object() == DERELICT_SHIP
                && EventCell->is_trigger)) {
        terrain = eTerrainWater;
        OnBoats = true;
    } else if (map_point.z > 0) {
        terrain = eTerrainSubterranean;
    } else if (EventCell->get_map_object() == MINE
            && EventCell->is_trigger
            && (gpGame->minePool[EventCell->get_map_extraInfo()].type
                    == GOLD
                || gpGame->minePool[EventCell->get_map_extraInfo()].type
                    == CRYSTAL
                || gpGame->minePool[EventCell->get_map_extraInfo()].is_abandoned)) {
        terrain = eTerrainSubterranean;
    } else if (EventCell->IsBeachBorder) {
        m_magicTerrain = MAGIC_TERRAIN_COAST;
        terrain = eTerrainSand;
    } else {
        terrain = EventCell->GroundSet;
    }
    combatTerrain = terrain;

    TAdventureObjectType specialTerrain = EventCell->get_special_terrain();
    switch (specialTerrain) {
    case MAGIC_PLAINS:
        m_magicTerrain = MAGIC_TERRAIN_MAGIC_PLAINS;
        break;
    case CURSED_GROUND:
        m_magicTerrain = MAGIC_TERRAIN_CURSED_GROUND;
        break;
    case HOLY_GROUND:
        m_magicTerrain = MAGIC_TERRAIN_HOLY_GROUND;
        break;
    case EVIL_FOG:
        m_magicTerrain = MAGIC_TERRAIN_EVIL_FOG;
        break;
    case CLOVER_FIELD_2:
        m_magicTerrain = MAGIC_TERRAIN_CLOVER_FIELD;
        break;
    case LUCID_POOLS:
        m_magicTerrain = MAGIC_TERRAIN_LUCID_POOLS;
        break;
    case FIERY_FIELDS:
        m_magicTerrain = MAGIC_TERRAIN_FIERY_FIELDS;
        break;
    case ROCKLANDS:
        m_magicTerrain = MAGIC_TERRAIN_ROCKLANDS;
        break;
    case MAGIC_CLOUDS:
        m_magicTerrain = MAGIC_TERRAIN_MAGIC_CLOUDS;
        break;
    case GARRISON:
        OnAntiMagicGarrison = EventCell->objectIndex == 1;
        break;
    }
}

VA(0x004646d0, 0xC5)
DC_ADDRESS(0x05ef54, 0x104)
MAC_ADDRESS(0x06ffc8, 0x110)
DC_LOC(1786, 96)
const char* combatManager::GetBackgroundName()
{
    // Dreamcast's local statics SiegeBkgNames and CombatBkgNames; Complete
    // adds the magic-terrain row between them (slot zero is null).
    // Ten slots: retail's dword after the nine town rows (0x63d2c4) is zero and
    // the magic-terrain table starts right behind it, while a pointer array
    // sits on 4, so the zero is this table's.
    DATA(0x0063d2a0) static const char* const SiegeBkgNames[10] = { "SgCsBack.pcx", "SgRmBack.pcx", "SgTwBack.pcx", "SgInBack.pcx", "SgNcBack.pcx", "SgDnBack.pcx", "SgStBack.pcx", "SgFrBack.pcx", "SgElBack.pcx", NULL };
    DATA(0x0063d2c8) static const char* const magicTerrainBkgNames[10] = {
        NULL, "CmBkMag.pcx", "CmBkCur.pcx", "CmBkHG.pcx", "CmBkEF.pcx", "CmBkCF.pcx", "CmBkLP.pcx", "CmBkFF.pcx",
        "CmBkRK.pcx", "CmBkMC.pcx"
    };
    // GetBackgroundName indexes the rows with the hero's terrain type, so there
    // is one row per terrain (eTerrainDirt..eTerrainRock, ten): retail's twelve
    // zero bytes after the water row are the rock row.
    DATA(0x0063d2f0) static const char* const CombatBkgNames[kNumTerrainTypes][3] = {
        { "CmBkDrDd.pcx", "CmBkDrMt.pcx", "CmBkDrTr.pcx" },
        { "CmBkDes.pcx", "CmBkDes.pcx", "CmBkDes.pcx" },
        { "CmBkGrTr.pcx", "CmBkGrMt.pcx", "CmBkGrTr.pcx" },
        { "CmBkSnTr.pcx", "CmBkSnMt.pcx", "CmBkSnTr.pcx" },
        { "CmBkSwmp.pcx", "CmBkSwmp.pcx", "CmBkSwmp.pcx" },
        { "CmBkRgh.pcx", "CmBkRgh.pcx", "CmBkRgh.pcx" },
        { "CmBkSub.pcx", "CmBkSub.pcx", "CmBkSub.pcx" },
        { "CmBkLava.pcx", "CmBkLava.pcx", "CmBkLava.pcx" },
        { NULL, NULL, NULL },
        { NULL, NULL, NULL }
    };
    const char* background;
    if (fortificationLevel > 0) {
        background = SiegeBkgNames[combatTown->townType];
    } else if (m_magicTerrain != -1 && m_magicTerrain != 0) {
        background = magicTerrainBkgNames[m_magicTerrain];
    } else if (Heroes[0] && (Heroes[0]->flags & hero::HERO_FLAG_IN_BOAT)
               && Heroes[1] && (Heroes[1]->flags & hero::HERO_FLAG_IN_BOAT)) {
        background = DATA_COMPGEN(
            0x0066ff5c, boatCombatBackground, "CmBkBoat.pcx");
    } else if (OnBoats) {
        background = DATA_COMPGEN(
            0x0066ff4c, deckCombatBackground, "CmBkDeck.pcx");
    } else if (m_magicTerrain == 0) {
        background = DATA_COMPGEN(
            0x0066ff40, beachCombatBackground, "CmBkBch.pcx");
    } else {
        int sceneryVariant = gpAdvManager->MoreTreesNear(map_point);
        background = CombatBkgNames[combatTerrain][sceneryVariant];
    }

    iCombatCycleType = 1;
    combatFringe = -1;
    return background;
}

VA(0x004647a0, 0x17A)
DC_ADDRESS(0x05f058, 0x176)
MAC_ADDRESS(0x0700d8, 0x2fc)
DC_LOC(1891, 71)
int combatManager::GetGridIndex(int x, int y) const
{
    if (combatManager::LeftHeroLimits.Contains(x, y))
        return 252;
    if (combatManager::RightHeroLimits.Contains(x, y))
        return 253;
    if (combatManager::MainBuildingLimits.Contains(x, y))
        return 254;
    if (combatManager::UpperTowerLimits.Contains(x, y))
        return 255;

    int py = y - COMBAT_GRID_TOP;
    int px = x - (COMBAT_GRID_LEFT - COMBAT_HEX_WIDTH);
    int row = py / COMBAT_HEX_ROW_STEP;
    if (!RowIsOdd(row))
        px -= COMBAT_HEX_WIDTH / 2;
    int col = px / COMBAT_HEX_WIDTH;
    if (px >= 0 && px < COMBAT_GRID_FULL_WIDTH
        && py >= 0 && py < COMBAT_GRID_HEIGHT) {
        int depth = py % COMBAT_HEX_ROW_STEP;
        if (depth < COMBAT_HEX_OVERLAP) {
            int across = px % COMBAT_HEX_WIDTH;
            int slope = abs(across - COMBAT_HEX_WIDTH / 2) / 2;
            if (depth < slope) {
                row--;
                if (across < COMBAT_HEX_WIDTH / 2) {
                    if (!RowIsOdd(row))
                        col--;
                } else if (RowIsOdd(row)) {
                    col++;
                }
            }
        }
        if (row >= 0 && row < COMBAT_GRID_ROW_COUNT && col >= 0
            && col < COMBAT_GRID_ROW_STRIDE)
            return GetHexIndex(col, row);
    }
    return INVALID_HEX_INDEX;
}

// First merge matching creature stacks, then move the remaining stacks into
// free destination slots. No retained Complete RVA is assigned to this member.
DC_ADDRESS(0x05f1d0, 0xde)
DC_LOC(1971, 29)
void combatManager::CombineGroups(armyGroup* src, armyGroup* dest)
{
    if (!src || !dest)
        return;

    int i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (dest->IsMember(src->armies[i])) {
            dest->Add(src->armies[i], src->numTroops[i], -1);
            src->Dismiss(i);
        }
    }

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (src->armies[i] != eCreatureNone) {
            for (int j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; ++j) {
                if (dest->armies[j] == eCreatureNone) {
                    dest->Add(src->armies[i], src->numTroops[i], j);
                    src->Dismiss(i);
                }
            }
        }
    }
}

VA(0x00464920, 0x211)
DC_ADDRESS(0x05f2b0, 0x112)
MAC_ADDRESS(0x0703d4, 0x204)
DC_LOC(2035, 52)
void combatManager::CheckApplyGoodMorale(int group, int index)
{
    if (group < 0 || index < 0)
        return;
    army* stack = &Armies[group][index];
    if (InPlacementPhase)
        return;
    if (stack->Is(creatureDefending))
        return;
    if (stack->Is(creatureMorale))
        return;
    if (!stack->numTroops)
        return;
    if (SRandom(1, 24) > stack->GetMorale(true))
        return;
    stack->sMonInfo.attributes &= ~creatureDone;
    stack->sMonInfo.attributes |= creatureMorale;
    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample(
            DATA_COMPGEN(0x0066ff6c, goodMoraleSampleName, "GoodMrle.wav"));
        SpellEffect(20, stack, 100, false);
        sprintf(gText, (*GameText)[GENERAL_TEXT_GOOD_MORALE_FORMAT],
            stack->GetName());
        mainWindow->combat_message(gText, true, false);
        WaitEndSample(sample, -1);
    }
    UpdateGrid(0, 1);
    DrawFrame(true, false, false, 0, true, false);
}

VA(0x00464b40, 0x1FB)
DC_ADDRESS(0x05f3c4, 0x152)
MAC_ADDRESS(0x0705d8, 0x1d8)
DC_LOC(2095, 38)
int combatManager::CheckApplyBadMorale(int group, int index)
{
    if (group < 0 || index < 0)
        return 0;
    army* stack = &Armies[group][index];
    if (SRandom(1, 12) > -stack->GetMorale(true))
        return 0;
    if (!IsHuman[group] && SRandom(1, 4) == 1)
        return 0;
    stack->sMonInfo.attributes |= creatureDone;
    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample(DATA_COMPGEN(
            0x0066ff7c, badMoraleSampleName, "BadMrle.wav"));
        sprintf(gText,
            (*GameText)[GENERAL_TEXT_BAD_MORALE_FORMAT],
            stack->GetName());
        mainWindow->combat_message(gText, true, false);
        SpellEffect(30, stack, 100, true);
        WaitEndSample(sample, -1);
    }
    return 1;
}

VA(0x00464d40, 0x20D)
MAC_ADDRESS(0x0707b0, 0x208)
bool combatManager::check_fear(army* selected)
{
    if (selected->Is(creatureNoMorale))
        return false;
    if (selected->armyType == eCreatureAzureDragon)
        return false;

    int opposingSide = 1 - selected->get_controlling_side();
    int count;
    int azureDragons = 0;
    army* stack = Armies[opposingSide];
    count = numArmies[opposingSide];
    while (count--) {
        if (stack->armyType == eCreatureAzureDragon)
            azureDragons += stack->numTroops;
        stack++;
    }
    if (!azureDragons)
        return false;
    if (rand() % 10 > 0)
        return false;

    selected->sMonInfo.attributes |= creatureDone;
    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample(DATA_COMPGEN(
            0x0066ff88, fearSampleName, "Fear.wav"));
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_COMBAT_FEAR_FORMAT],
                GetArmyName(eCreatureAzureDragon, azureDragons),
                selected->GetName());
        mainWindow->combat_message(gText, true, false);
        SpellEffect(15, selected, 100, true);
        WaitEndSample(sample, -1);
    }
    return true;
}

// Evidence: moves_first and its bool result fit the SoD 3.1 jump table.
VA(0x00464f50, 0x123)
MAC_ADDRESS(0x0709b8, 0x1bc)
OD_ADDRESS(0x4b61b0, 0x163)
bool combatManager::moves_first(
    const army* incumbent, const army* candidate)
{
    if (incumbent->Is(creatureMorale) != (candidate->Is(creatureMorale)))
        return incumbent->Is(creatureMorale);

    if ((incumbent->armyType == eCreatureArrowTower)
        != (candidate->armyType == eCreatureArrowTower))
        return incumbent->armyType == eCreatureArrowTower;

    if ((incumbent->armyType == eCreatureCatapult)
        != (candidate->armyType == eCreatureCatapult))
        return incumbent->armyType == eCreatureCatapult;

    if (incumbent->GetSpeed() != candidate->GetSpeed()) {
        if (in_second_phase)
            return incumbent->GetSpeed() < candidate->GetSpeed();
        return incumbent->GetSpeed() > candidate->GetSpeed();
    }
    if (incumbent->group != candidate->group)
        return incumbent->group != currArmyGroup;
    return incumbent->index < candidate->index;
}

// DC cmbtmgr.cpp:2349 calls CheckCastleAttack after this selection loop;
// Complete does not. The morale check and SetNextArmy take the chosen
// army's side field directly (DC 4071 has no GetOwningSide call).
//
// Evidence: SoD 3.1 /Od 0x4b6370 declares best, stack and the two
// counters ahead of the phase loop, reuses stack for the catapult test,
// reuses both counters to clear the waiting flags and repeats the
// selection while a stack was found (0x4b6654).
VA(0x00465080, 0x2A2)
DC_ADDRESS(0x05f518, 0x41c)
MAC_ADDRESS(0x070b74, 0x328)
DC_LOC(2152, 203)
bool combatManager::NextArmy(bool checking_for_bad_morale)
{
    army* best = NULL;
    army* stack;
    int group;
    int i;

    if (currArmyIndex >= 0 && currArmyGroup == 0) {
        stack = get_current_army();
        if (stack->armyType == eCreatureCatapult) {
            currArmyGroup = 1;
            currArmyIndex = 0;
        }
    }
    for (int phase = (in_second_phase != 0) + 1; phase <= 2; phase++) {
        do {
            best = NULL;
            for (group = 0; group < NUM_SIDES; group++) {
                for (i = 0; i < numArmies[group]; i++) {
                    stack = &Armies[group][i];
                    if (stack->Is(creatureDone) || stack->Is(creatureDead)
                        || stack->Is(creatureWaiting))
                        continue;
                    if (stack->was_reset_this_round() && stack->IsIncapacitated())
                        continue;
                    if (InPlacementPhase && !stack->sMonInfo.speed)
                        continue;
                    if (InPlacementPhase
                        && ((BattleTacticsAdvantage > 0 && group != 0)
                            || (BattleTacticsAdvantage < 0 && group != 1)))
                        continue;
                    if (stack->armyType == eCreatureAmmoCart)
                        continue;
                    if (InPlacementPhase && stack->Is(creatureSiegeWeapon))
                        continue;
                    if (best && moves_first(best, stack))
                        continue;
                    best = stack;
                }
            }
            if (best) {
                if (!in_second_phase)
                    best->new_turn();
                if (best->IsIncapacitated())
                    continue;
                if (checking_for_bad_morale && !InPlacementPhase
                    && !in_second_phase) {
                    if (CheckApplyBadMorale(best->group, best->index))
                        continue;
                    if (check_fear(best))
                        continue;
                }
                SetNextArmy(best->group, best->index);
                return true;
            }
        } while (best);
        if (phase == 1) {
            in_second_phase = true;
            checking_for_bad_morale = false;
            for (group = 0; group < 2; group++) {
                for (i = 0; i < numArmies[group]; i++)
                    Armies[group][i].sMonInfo.attributes &= ~creatureWaiting;
            }
        }
    }
    return false;
}

// E:\gamedcs\cmbtmgr.cpp:2364
// The body is a start-of-turn hook in two halves. The first is the
// combination-artifact auto-cast: while the acting side's m_artifactCastPending
// latch is up and that side HAS a hero, five spells are offered, each
// gated on the spells.obj leaf at 0x5a40d0 and cast through CastSpell
// with a delay. Artifact 0x81 offers one spell and 0x84 offers four,
// and the two spell SETS are what identify both artifacts and both
// ids - Prayer alone is the Angelic Alliance, Slow/Curse/Weakness/
// Misfortune is the Armor of the Damned. The latch is then cleared,
// so the whole block fires once per combat and not once per turn.

// The second half is a three-way compare chain on creatureType, and
// the three ids are the creatures with a start-of-turn ability:
// 0x3d drains two mana off the OTHER side's hero (ManaDrai.wav, the
// wraith), 0x86 rolls the weighted random spell at army 0x447510 (the
// faerie dragon) and 0x88 fires a mass cast gated on a three-round
// counter (the enchanter). Every id is argued on the enumerator in
// army.h rather than here.

// The controlling side is computed twice through Dreamcast's Army.h
// `army::get_controlling_side` boundary, once into the member and once
// inside the wraith arm; the wraith arm's exits are `break`s landing on the
// shared two-statement tail.

// Raw NB11 records `result` as the sole local inside the mana-drain sample
// scope; its xrefs prove two Army.h get_controlling_side calls, two Army.h
// GetName calls and the named GetControl tail.

// DC lines 2399 and 2403 each put format_string, basic_string::operator=
// and the returned temporary's destructor on one statement row.
VA(0x00465330, 0x4F6)
DC_ADDRESS(0x05f934, 0x1de)
MAC_ADDRESS(0x070e9c, 0x508)  // anchor-global
DC_LOC(2364, 53)
void combatManager::SetNextArmy(int group, int index)
{
    army* stack = &Armies[group][index];
    currArmyGroup = group;
    currArmyIndex = index;
    currControl = Armies[group][index].get_controlling_side();
    if (!InPlacementPhase) {
        if (m_artifactCastPending[currControl]) {
            hero* castingHero = Heroes[currControl];
            if (castingHero) {
                if (castingHero->IsWieldingArtifact(
                        eArtifactAngelicAlliance)) {
                    if (HasValidSpellTarget(eSpellPrayer, eMasteryExpert, currControl, true, eCasterArtifact))
                        CastSpell(eSpellPrayer, -1, eCasterArtifact, -1, eMasteryExpert, 10);
                }
                if (castingHero->IsWieldingArtifact(
                        eArtifactArmorOfTheDamned)) {
                    if (HasValidSpellTarget(eSpellMuckAndMire, eMasteryExpert, currControl, true, eCasterArtifact))
                        CastSpell(eSpellMuckAndMire, -1, eCasterArtifact, -1, eMasteryExpert, 50);
                    if (HasValidSpellTarget(eSpellCurse, eMasteryExpert, currControl, true, eCasterArtifact))
                        CastSpell(eSpellCurse, -1, eCasterArtifact, -1, eMasteryExpert, 50);
                    if (HasValidSpellTarget(eSpellWeakness, eMasteryExpert, currControl, true, eCasterArtifact))
                        CastSpell(eSpellWeakness, -1, eCasterArtifact, -1, eMasteryExpert, 50);
                    if (HasValidSpellTarget(eSpellMisfortune, eMasteryExpert, currControl, true, eCasterArtifact))
                        CastSpell(eSpellMisfortune, -1, eCasterArtifact, -1, eMasteryExpert, 50);
                }
            }
            m_artifactCastPending[currControl] = 0;
        }

        switch (stack->armyType) {
        case eCreatureWraith:
            if (!in_second_phase) {
                hero* drained = Heroes[1 - stack->get_controlling_side()];
                if (drained && drained->mana > 0) {
                    drained->mana -= 2;
                    if (drained->mana < 0)
                        drained->mana = 0;
                    if (!IsQuickCombat()) {
                        SAMPLE2 sample = LoadPlaySample(DATA_COMPGEN(
                            0x0066ff94, manaDrainSampleName, "ManaDrai.wav"));
                        std::string result;
                        if (stack->numTroops == 1)
                            result = format_string(
                                (*GameText)[
                                    GENERAL_TEXT_COMBAT_MANA_DRAIN_ONE_FORMAT],
                                stack->GetName(),
                                drained->name);
                        else
                            result = format_string(
                                (*GameText)[
                                    GENERAL_TEXT_COMBAT_MANA_DRAIN_MANY_FORMAT],
                                stack->GetName(),
                                drained->name);
                        if (mainWindow)
                            mainWindow->combat_message(result.c_str(), true,
                                                       false);
                        SpellEffect(77, stack, 100, false);
                        WaitEndSample(sample, -1);
                    }
                }
            }
            break;
        case eCreatureFaerieDragon:
            stack->set_dragon_spell();
            break;
        case eCreatureEnchanter:
            if (m_turnSinceLastEnchanter[currControl] > 2 && stack->cast_enchanter_spell())
                m_turnSinceLastEnchanter[currControl] = 0;
            break;
        }
    }
    m_selectorArmy = NULL;
    GetControl();
}

VA(0x00465830, 0x76)
DC_ADDRESS(0x05fb14, 0xec)
MAC_ADDRESS(0x0713a4, 0x170)
DC_LOC(2425, 30)
bool combatManager::CombatIsOver() const
{
    for (int side = 0; side < NUM_SIDES; side++) {
        if (SideSurrendered[side] || SideRetreated[side])
            return true;
        bool hasArmy = false;
        for (int slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
            const army& currentArmy = Armies[side][slot];
            if (currentArmy.armyType != eCreatureNone
                && !currentArmy.Is(creatureDead)
                && !currentArmy.Is(creatureSiegeWeapon)) {
                hasArmy = true;
                break;
            }
        }
        if (!hasArmy)
            return true;
    }
    return false;
}

VA(0x004658b0, 0xBC)
DC_ADDRESS(0x05fc00, 0xea)
MAC_ADDRESS(0x071514, 0x264)
DC_LOC(2465, 52)
bool combatManager::IsWinner(int this_side) const
{
    const int other_side = 1 - this_side;
    int slot;
    bool noStacks = true;
    for (slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
        const army& a = Armies[this_side][slot];
        if (a.armyType != eCreatureNone && !a.Is(creatureSummoned)
            && !a.Is(creatureSiegeWeapon) && !a.Is(creatureDead)) {
            noStacks = false;
            break;
        }
    }
    if (noStacks)
        return false;
    if (SideSurrendered[other_side] || SideRetreated[other_side])
        return true;
    for (slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
        const army& a = Armies[other_side][slot];
        if (a.armyType != eCreatureNone && !a.Is(creatureDead)
            && !a.Is(creatureSiegeWeapon))
            return false;
    }
    return true;
}

VA(0x00465970, 0x20)
DC_ADDRESS(0x05fcec, 0x24)
MAC_ADDRESS(0x071778, 0xac)
OD_ADDRESS(0x4b70e0, 0x44)
DC_LOC(2521, 8)
TWallTargetId combatManager::GetTargetWallIndex(int grid_index)
{
    for (int i = 0; i < kNumWallTargets; i++) {
        if (combatManager::wallTargets[i].target_hex == grid_index)
            return TWallTargetId(i);
    }
    return const_no_wall_target;
}

VA(0x00465990, 0x140)
DC_ADDRESS(0x05fd10, 0x19c)
MAC_ADDRESS(0x071824, 0x164)
DC_LOC(2532, 64)
void combatManager::DamageWall(TWallTargetId target_wall, int damage)
{
    if (damage <= 0)
        return;

    int strength;
    int wallId;
    strength = get_wall_strength(target_wall);
    strength -= damage;
    if (strength < 0)
        strength = 0;

    if (strength == 0) {
        switch (target_wall) {
        case eTargetUpperWall:
        case eTargetMidUpperWall:
        case eTargetMidLowerWall:
        case eTargetLowerWall:
            cell[wallTargets[target_wall].get_blocked_hex()].attributes &=
                ~hexcell::IS_BLOCKED;
            break;
        case eTargetGate:
            iDoorStatus = DOOR_BROKEN;
            break;
        case eTargetUpperTower:
            wallLevel[17] = 0;
            wall_frame[17] = 0;
            Armies[1][Archers[eArcherUpperTower].m_armySlot]
                .sMonInfo.attributes |= creatureDead;
            break;
        case eTargetLowerTower:
            wallLevel[16] = 0;
            wall_frame[16] = 0;
            Armies[1][Archers[eArcherLowerTower].m_armySlot]
                .sMonInfo.attributes |= creatureDead;
            break;
        case eTargetMainBuilding:
            wallLevel[15] = 0;
            wall_frame[15] = 0;
            Armies[1][Archers[eArcherMainBuilding].m_armySlot]
                .sMonInfo.attributes |= creatureDead;
            break;
        }
    }

    wallId = wallTargets[target_wall].wall;
    wallLevel[wallId] = strength;
    if (strength == 0)
        wall_frame[wallId] = 0;
    else
        wall_frame[wallId] = 1;
}

// E:\gamedcs\cmbtmgr.cpp:2603
// One arrow-tower shot.

// The parameter is NOT combatManager::TArcherID. It is scaled by 169 and
// added to +0x54cc, i.e. `&armies[0][0] + p * sizeof(army)`, with no
// side term at all - retail hardcodes group 0 because an arrow tower is
// always the defender and only ever shoots side 0. The single caller
// (army::range_attack, 0x4401c3) pushes `this->slot`, so the domain is
// 0..20 and the value names the VICTIM, not the tower. The acting tower
// is read separately, from the (actingSide, actingSlot) pair.

// The three-way gridIndex switch has NO default arm - retail leaves the
// archer index uninitialised for any other hex - and its 0xfe -> 0 /
// 0xfb -> 1 / 0xff -> 2 mapping is what proves Archers is an array.

// DC records const numFrames. SoD 3.1 /Od 0x4b73e0 sets the archer's
// facing from the comparison, keeps the missile start inside the drawing
// block and counts the shots up to a copy of numTroops (Complete's /O2
// turns that into its down-counted loop).

// Platform difference: Mac divides tower damage by the reduction, Windows
// multiplies (Complete only; see below).
VA(0x00465ad0, 0x443)
DC_ADDRESS(0x05feac, 0x370)
MAC_ADDRESS(0x071988, 0x408)  // anchor-callee
DC_LOC(2603, 119)
void combatManager::KeepAttack(int iTowerPos)
{
    army* tower = get_current_army();
    int archerIndex;
    switch (tower->gridIndex) {
    case LOWER_TOWER_DRAW_GRIDINDEX:
        archerIndex = eArcherLowerTower;
        break;
    case MAIN_BUILDING_GRIDINDEX:
        archerIndex = eArcherMainBuilding;
        break;
    case UPPER_TOWER_GRIDINDEX:
        archerIndex = eArcherUpperTower;
        break;
    }
    TArcher* archer = &Archers[archerIndex];
    const SMonFrameInfo* info = &gMonFrameInfo[archer->type];
    army* target = &Armies[0][iTowerPos];

    SAMPLE2 sample2;
    int sequence;
    int ATTACK_PERIOD;

    if (!IsQuickCombat()) {
        int destX = target->MidX();
        const int destY = target->MidY();
        archer->Facing = destX >= archer->X;
        int start_x;
        int start_y;
        int missile_dir;
        GetMissileStartingPosition(archer->type, archer->X,
                                   archer->Y, archer->Facing, destX,
                                   destY, archer->Missile,
                                   &start_x, &start_y, &sequence,
                                   &missile_dir);
        sprintf(gText,
                DATA_COMPGEN(0x0066ffa4, towerShotSampleFormat,
                             "%sshot.82m"),
                akCreatureTypeTraits[archer->type].cSamplePrefix);
        sample2 = LoadPlaySample(gText);

        const int numFrames = info->iAttackFrames > 0
            ? info->iAttackFrames
            : archer->Sprite->GetNumFrames(sequence);
        archer->Sequence = sequence;
        ATTACK_PERIOD = info->iAttackStartCycleTime / numFrames;

        ResetLimitCreature();
        bArcherEffect[archerIndex] = 1;
        for (archer->Frame = 0; archer->Frame < numFrames;
                archer->Frame++)
            DrawFrame(true, true, false, ATTACK_PERIOD, true, true);
        if (archer->Frame > 0)
            archer->Frame--;

        ShootMissile(start_x, start_y, destX, destY, info->fArrowAngle,
                     archer->Missile);
    }

    int damage = 0;
    // Dead in retail (never read; SoD 3.1 /Od 0x4b762e, unconfirmed in
    // Complete): the tower's attack skill no longer feeds the damage.
    int iSkill;
    int iNumArchers = tower->numTroops;
    iSkill = tower->sMonInfo.attackSkill;
    for (int shot = 0; shot < iNumArchers; shot++)
        damage += SRandom(2, 4);
    // SoD 3.1 (replaced in Complete): every SoD build divides the summed
    // damage by the target's reduction factor, so a shield or Stone raised
    // the tower's damage; Complete multiplies.
    // Complete names the converted damage, so it is loaded ahead of the
    // reduction call as SoD's left operand was; without the local this
    // compile calls first (98.28%). Platform difference in this caller:
    // Mac divides by that multiplier, Windows multiplies it.
    double scaledDamage = damage;
#ifdef HOMM3_TARGET_MAC
    damage = static_cast<int>(
        scaledDamage / target->ComputeDefenderDamageReduction(1));
#else
    damage = static_cast<int>(
        scaledDamage * target->ComputeDefenderDamageReduction(true));
#endif
    if (damage <= 0)
        damage = 1;

    int killed = target->Damage(damage);
    damage_message(
        (*GameText)[GENERAL_TEXT_COMBAT_ARROW_TOWER_ATTACKER],
        1, damage, target, killed);
    target->CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_DAMAGE);
    PowEffect(eSpellEffectNone, 1);

    if (!IsQuickCombat()) {
        while (archer->Frame
                < archer->Sprite->GetNumFrames(sequence) - 1) {
            archer->Frame++;
            DrawFrame(true, true, false, ATTACK_PERIOD, true, true);
        }
    }
    archer->Facing = 0;
    archer->Sequence = cs_wait;
    archer->Frame = 0;
    DrawFrame(true, false, false, 0, true, false);

    if (!IsQuickCombat())
        WaitEndSample(sample2, -1);
}

VA(0x00465f20, 0xB2)
MAC_ADDRESS(0x071d90, 0xc0)
void combatManager::chooseArrowTowerAction()
{
    int archerLevel;
    int numArchers;
    combatTown->CalcNumLevelArchers(&numArchers, &archerLevel);
    army* tower = get_current_army();
    if (tower->gridIndex != MAIN_BUILDING_GRIDINDEX)
        numArchers = (numArchers + 1) / 2;

    int target = ChooseBallistaTarget(0, archerLevel, numArchers * 6 / 2);
    if (target < 0) {
        giNextAction = COMBAT_ACTION_SKIP_TURN;
    } else {
        army* targetArmy = &Armies[0][target];
        giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
        giNextActionGridIndex = targetArmy->gridIndex;
    }
}

// Dreamcast cmbtmgr.cpp:2738..2752; inlined into CalculateGainedExperience.
// army::Is calls (line 2745), and the defeated-hero bonus (2749/2750).
DC_ADDRESS(0x060220, 0xf8)
MAC_ADDRESS(0x071e50, 0xd8)
DC_LOC(2738, 15)
int combatManager::ExperienceValueOfStack(int whichGroup)
{
    int total = 0;
    for (int slot = 0; slot < MAX_COMBAT_ARMIES; ++slot) {
        const army& a = Armies[whichGroup][slot];
        if (a.armyType != eCreatureNone && !a.Is(creatureSummoned)
            && !a.Is(creatureSiegeWeapon))
            total += (a.origNumTroops - a.numTroops)
                * akCreatureTypeTraits[a.armyType].hitPoints;
    }
    if (Heroes[whichGroup])
        total += 500;
    return total;
}

VA(0x00465fe0, 0x29)
DC_ADDRESS(0x060318, 0x3c)
MAC_ADDRESS(0x071f28, 0x88)
OD_ADDRESS(0x4b7a80, 0x6b)
DC_LOC(2756, 5)
void combatManager::ResetHitByCreature()
{
    for (int side = 0; side < NUM_SIDES; side++) {
        for (int slot = 0; slot < MAX_COMBAT_ARMIES; slot++)
            Armies[side][slot].hitByCreature = false;
    }
}

// DC cmbtmgr.cpp:2797 records two GridX calls on the combined rejection row.
VA(0x00466010, 0x243)
DC_ADDRESS(0x060354, 0x1e2)
MAC_ADDRESS(0x071fb0, 0x294)
DC_LOC(2768, 85)
bool combatManager::place_obstacle(int obstacle_id)
{
    const TObstacleInfo* const shape = &ObstacleInfo[obstacle_id];
    TPickANumber hex_picker(0x12, 0xa8);
    int hex;
    while (1) {
        hex = hex_picker.Pick();
        if (hex < 0x12)
            return false;
        if (shape->height > GridY(hex))
            continue;
        if (GridX(hex) == 0 || GridX(hex) + shape->width > 15
                || (cell[hex].attributes & hexcell::IS_OBSTACLIZED))
            continue;
        bool bOverlap = false;
        const bool base_row_is_odd = RowIsOdd(GridY(hex));
        for (int i = 0; i < shape->numSquares; i++) {
            int cellIndex = hex + shape->sOffsets[i];
            if (base_row_is_odd && !RowIsOdd(GridY(cellIndex)))
                cellIndex--;
            int cellColumn = GridX(cellIndex);
            if (cellColumn <= 2 || cellColumn >= 14
                    || (cell[cellIndex].attributes & hexcell::IS_OBSTACLIZED)) {
                bOverlap = true;
                break;
            }
        }
        if (bOverlap)
            continue;

        if (gpGame->iGameType < 2
                && fortificationLevel >= eFortificationCitadel
                && combatTown->townType == eTownStronghold) {
            int wallColumn = wallCell[GridY(hex)];
            if (wallColumn == DOOR_GRIDINDEX)
                wallColumn -= 3;
            if (hex + shape->width >= wallColumn - 2)
                continue;
        }
        break;
    }

    TObstacle new_obstacle;
    new_obstacle.sprite = ResourceManager::GetSprite(shape->FileName);
    new_obstacle.info = shape;
    new_obstacle.grid_index = static_cast<unsigned char>(hex);
    new_obstacle.owner = -1;
    new_obstacle.is_visible = 1;
    new_obstacle.damage = 0;
    new_obstacle.duration = 0;
    new_obstacle.dispel_effect = eSpellEffectNone;
    Obstacles.push_back(new_obstacle);
    PlaceObstacle(new_obstacle, Obstacles.size() - 1, hex, hexcell::IS_BLOCKED);
    return true;
}

VA_COMPGEN(0x00466260, 0x26, IMPLICIT_DTOR, TPickANumber)  // dc 0x63a18

// E:\gamedcs\cmbtmgr.cpp:2859
// Everything the battlefield carries before the armies land: the wall
// hitpoint tables, the castle wall's blocked column, a Tower's mined
// moat, the two-boat naval blockade, and the random scatter of ordinary
// obstacles. Called only from Open.

// The naval branch has its own `return`; both obstacle-budget arms assign a
// single local that feeds one Random call; the landmine placement passes
// size()-1 directly (Dreamcast records no slot local); the large-obstacle
// guard is the De Morgan form
// `(fort < 2 || type != STRONGHOLD) && Random(1, 100) <= 40`; the placement
// loop is `while (placed < budget)` with `placed` pre-set to 0.
// SoD 3.1 /Od 0x4b7eb0 shares one counter among the three wall loops, names
// the land mine shape and the large obstacle's blocked count, and leaves the
// fortified branch through one combined test.
VA(0x00466290, 0x607)
DC_ADDRESS(0x060538, 0x3e2)
MAC_ADDRESS(0x0722b8, 0x818)  // anchor-callee
DC_LOC(2859, 196)
void combatManager::SetupAndLoadObstacles()
{
    // Dreamcast's local static, walked as a pointer to its end (0x63d3e8);
    // SoD 3.1 /Od 0x4b8295 indexes it against its element count (unsigned).
    DATA(0x0063d368) static const int blocked_hexes[32] = { 6, 7, 8, 9, 24, 25, 26, 58, 59, 60, 75, 76, 77, 92, 93, 94, 109, 110, 111, 126, 127, 128, 159, 160, 161, 162, 163, 176, 177, 178, 179, 180 };
    ObstacleAnimationFrame = 0;
    iElevationOverlay = -1;
    if (IsSurrounded)
        return;

    if (fortificationLevel > eFortificationNone) {
        int i;
        for (i = 0; i < kNumWallSections; i++)
            wallLevel[i] = akWallTraits[combatTown->townType][i].hitpoints;
        wallLevel[17] = 1;
        wallLevel[16] = 1;
        wallLevel[15] = 1;
        MEMCPY(wall_frame, wallLevel, sizeof(wall_frame), i);

        if (fortificationLevel == eFortificationCastle) {
            wallLevel[6]++;
            wallLevel[8]++;
            wallLevel[10]++;
            wallLevel[12]++;
        }

        for (i = 0; i < COMBAT_GRID_ROW_COUNT; i++)
            cell[wallCell[i]].attributes |= hexcell::IS_BLOCKED;

        // A Tower's moat is a minefield. Row 5 is the gate hex and is
        // skipped; every other row gets one obstacle whose damage is the
        // greater of the town's own moat figure and what the defending
        // hero's Land Mine would do.
        if (fortificationLevel >= eFortificationCitadel
                && combatTown->townType == eTownTower) {
            for (int row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
                if (row == DRAWBRIDGE_HEX_Y)
                    continue;
                int hex = moatCell[row];

                long damage;
                if (gpGame->iGameType >= 2) {
                    damage = g_moatDamage[eTownTower];
                    if (Heroes[1]) {
                        long cast = ComputeSpellDamage(
                            eSpellLandMine, iSideSpellPower[1],
                            Heroes[1]->get_spell_level(eSpellLandMine,
                                                       m_magicTerrain),
                            NULL, NULL, NULL, false);
                        if (cast > damage)
                            damage = cast;
                    }
                } else if (Heroes[1]) {
                    damage = ComputeSpellDamage(
                        eSpellLandMine, iSideSpellPower[1],
                        Heroes[1]->get_spell_level(eSpellLandMine,
                                                   m_magicTerrain),
                        NULL, NULL, NULL, false);
                } else {
                    damage = ComputeSpellDamage(eSpellLandMine, 3, 0,
                                                NULL, NULL, NULL, false);
                }

                const TObstacleInfo* shape = &LandMineInfo[0];
                TObstacle new_landmine;
                new_landmine.sprite =
                    ResourceManager::GetSprite(shape->FileName);
                new_landmine.info = shape;
                new_landmine.grid_index = static_cast<unsigned char>(hex);
                new_landmine.owner = 1;
                new_landmine.is_visible = 0;
                new_landmine.damage = damage;
                new_landmine.duration = 0;
                new_landmine.dispel_effect = eSpellEffectDispelLandMine;
                Obstacles.push_back(new_landmine);
                PlaceObstacle(new_landmine, Obstacles.size() - 1, hex,
                              hexcell::IS_LANDMINE);
            }
        }

        if (gpGame->iGameType >= 2
                || combatTown->townType != eTownStronghold
                || fortificationLevel < eFortificationCitadel)
            return;
    }

    // Two boats meeting at sea: the hulls block thirty-two hexes and
    // nothing else is placed at all.
    if (combatTerrain == eTerrainWater
            && Heroes[0] && (Heroes[0]->flags & hero::HERO_FLAG_IN_BOAT)
            && Heroes[1] && (Heroes[1]->flags & hero::HERO_FLAG_IN_BOAT)) {
        for (int i = 0; i < sizeof(blocked_hexes) / sizeof(blocked_hexes[0]);
                i++)
            cell[blocked_hexes[i]].attributes |= hexcell::IS_BLOCKED;
        return;
    }

    int budget;
    if (fortificationLevel >= eFortificationCitadel
            && combatTown->townType == eTownStronghold)
        budget = SRandom(10, 16);
    else
        budget = SRandom(5, 12);

    unsigned int terrainMask = 0;
    unsigned int specialTerrainMask = 0;
    if (m_magicTerrain != MAGIC_TERRAIN_INVALID)
        specialTerrainMask = 1 << m_magicTerrain;
    else
        terrainMask = 1 << combatTerrain;

    if ((fortificationLevel < eFortificationCitadel
                || combatTown->townType != eTownStronghold)
            && SRandom(1, 100) <= 40) {
        int blocked = PlaceLargeObstacle(terrainMask, specialTerrainMask);
        budget -= blocked / 2;
    }

    int placed = 0;
    TPickANumber obstacle_picker(0, 90);
    while (placed < budget) {
        int obstacleId;
        for (;;) {
            obstacleId = obstacle_picker.Pick();
            if (obstacleId < 0)
                break;
            if ((ObstacleInfo[obstacleId].m_terrainMask & terrainMask)
                || (ObstacleInfo[obstacleId].m_specialTerrainMask
                    & specialTerrainMask))
                break;
        }
        if (obstacleId < 0)
            break;
        if (place_obstacle(obstacleId))
            placed += ObstacleInfo[obstacleId].numSquares;
    }
}

VA(0x004668a0, 0x108)
DC_ADDRESS(0x06091c, 0xb4)
MAC_ADDRESS(0x072ad0, 0x1d0)
DC_LOC(3063, 33)
int combatManager::PlaceLargeObstacle(unsigned terrain_mask,
                                      unsigned magicTerrainMask)
{
    TPickANumber picker(0, 0x21);
    int obstacleId;
    for (;;) {
        obstacleId = picker.Pick();
        if (obstacleId < 0)
            return 0;
        if ((sElevationOverlay[obstacleId].terrainMask & terrain_mask)
                || (sElevationOverlay[obstacleId].m_specialTerrainMask
                    & magicTerrainMask))
            break;
    }
    int count = 0;
    for (int i = 0; i < 25; i++) {
        if (sElevationOverlay[obstacleId].blockedSquares[i] == -1)
            break;
        cell[sElevationOverlay[obstacleId].blockedSquares[i]].attributes |=
            hexcell::IS_BLOCKED;
        count++;
    }
    iElevationOverlay = obstacleId;
    return count;
}

VA(0x004669b0, 0xBF)
DC_ADDRESS(0x0609d0, 0xa0)
MAC_ADDRESS(0x072ca0, 0xb8)
DC_LOC(3105, 29)
void combatManager::PlaceObstacle(const combatManager::TObstacle& obstacle, int id, int hex, unsigned attributes)
{
    const TObstacleInfo* const info = obstacle.info;
    bool oddRow = RowIsOdd(GridY(hex));
    for (int i = 0; i < info->numSquares; i++) {
        int cellIndex = hex + info->sOffsets[i];
        if (oddRow && !RowIsOdd(GridY(cellIndex)))
            cellIndex--;
        hexcell& tcell = cell[cellIndex];
        tcell.attributes |= attributes;
        tcell.obstacleIndex = id;
    }
    hexcell& anchor = cell[hex];
    anchor.attributes |= hexcell::IS_OBSTACLE_ORIGIN;
    anchor.obstacleIndex = id;
}

VA(0x00466a70, 0xBD)
DC_ADDRESS(0x060a70, 0xb0)
DC_LOC(3142, 44)
void combatManager::PlaceAllObstacles()
{
    unsigned int terrainMask = 0;
    unsigned int specialTerrainMask = 0;
    if (m_magicTerrain != MAGIC_TERRAIN_INVALID)
        specialTerrainMask = 1 << m_magicTerrain;
    else
        terrainMask = 1 << combatTerrain;

    TPickANumber obstacle_picker(0, 90);
    while (1) {
        int obstacleId;
        for (;;) {
            obstacleId = obstacle_picker.Pick();
            if (obstacleId < 0)
                break;
            if ((ObstacleInfo[obstacleId].m_terrainMask & terrainMask)
                || (ObstacleInfo[obstacleId].m_specialTerrainMask
                    & specialTerrainMask))
                break;
        }
        if (obstacleId < 0)
            break;
        place_obstacle(obstacleId);
    }
}

VA(0x00466b30, 0x11F)
DC_ADDRESS(0x060b20, 0xec)
MAC_ADDRESS(0x072d58, 0x130)
OD_ADDRESS(0x4b8a10, 0x14f)
DC_LOC(3194, 38)
void combatManager::RemoveObstacle(int index)
{
    if (index < 0
            || static_cast<unsigned>(index)
               >= static_cast<unsigned>(Obstacles.size()))
        return;
    TObstacle* obstacle = &Obstacles[index];
    const TObstacleInfo* shape = obstacle->info;
    bool oddRow = RowIsOdd(GridY(obstacle->grid_index));
    for (int i = 0; i < shape->numSquares; i++) {
        int cellIndex = obstacle->grid_index + shape->sOffsets[i];
        if (oddRow && !RowIsOdd(GridY(cellIndex)))
            cellIndex--;
        hexcell& tcell = cell[cellIndex];
        tcell.attributes &= ~hexcell::IS_OBSTACLIZED;
        tcell.obstacleIndex = -1;
    }
    hexcell& anchor = cell[obstacle->grid_index];
    anchor.attributes &= ~hexcell::IS_OBSTACLE_ORIGIN;
    anchor.obstacleIndex = -1;
    ResourceManager::Dispose(obstacle->sprite);
    obstacle->sprite = NULL;
}

VA(0x00466c50, 0x1A1)
DC_ADDRESS(0x060c0c, 0xd4)
MAC_ADDRESS(0x072e88, 0x234)
DC_LOC(3240, 51)
void combatManager::InitializeArchers()
{
    memset(Archers, 0, sizeof(Archers));
    if (fortificationLevel >= eFortificationCitadel) {
        const TArcherTraits& info = ArcherTraits[combatTown->townType];
        const char* spriteName =
            akCreatureTypeTraits[info.CreatureType].m_sprite_name;

        TArcher& mainBuilding = Archers[eArcherMainBuilding];
        mainBuilding.type = info.CreatureType;
        mainBuilding.Sprite = ResourceManager::GetSprite(spriteName);
        mainBuilding.Missile = ResourceManager::GetSprite(info.MissileName);
        mainBuilding.X = info.MainBuildingX;
        mainBuilding.Y = info.MainBuildingY;
        mainBuilding.Facing = 0;
        mainBuilding.Sequence = cs_wait;
        mainBuilding.Frame = 0;

        if (fortificationLevel == eFortificationCastle) {
            TArcher& lowerTower = Archers[eArcherLowerTower];
            lowerTower.type = info.CreatureType;
            lowerTower.Sprite = ResourceManager::GetSprite(spriteName);
            lowerTower.Missile = ResourceManager::GetSprite(info.MissileName);
            lowerTower.X = info.LowerTowerX;
            lowerTower.Y = info.LowerTowerY;
            lowerTower.Facing = 0;
            lowerTower.Sequence = cs_wait;
            lowerTower.Frame = 0;

            TArcher& upperTower = Archers[eArcherUpperTower];
            upperTower.type = info.CreatureType;
            upperTower.Sprite = ResourceManager::GetSprite(spriteName);
            upperTower.Missile = ResourceManager::GetSprite(info.MissileName);
            upperTower.X = info.UpperTowerX;
            upperTower.Y = info.UpperTowerY;
            upperTower.Facing = 0;
            upperTower.Sequence = cs_wait;
            upperTower.Frame = 0;
        }
    }
}

// E:\gamedcs\cmbtmgr.cpp:3299
// Two walks over the same +0x13438 latch: the first raises each marked stack's
// drawing-effect byte (or, for an arrow
// tower, the one of three keep/tower latches its grid index selects),
// the second clears the stack's hexcell occupancy. Only the drawing half
// is quick-combat gated - the occupancy clear runs either way.

// Dreamcast explicitly calls MarkCreatureEffect at cmbtmgr.cpp:3312;
// Complete's inline helper adds the arrow-tower switch.

// The 20-per-side byte arrays against armies[2][21] are retail's own
// asymmetry, not a mis-slice: one loop steps the byte arrays by 20 and
// the army index by 21, and ResetLimitCreature memsets exactly 2x20.
VA(0x00466e00, 0x323)
DC_ADDRESS(0x060ce0, 0x1fe)
MAC_ADDRESS(0x0730bc, 0x26c)  // anchor-global
DC_LOC(3299, 47)
void combatManager::MakeCreaturesVanish()
{
    int side;
    int index;
    int x;
    int y;
    int width;
    int height;
    if (!IsQuickCombat()) {
        ResetLimitCreature();
        for (side = 0; side < NUM_SIDES; side++) {
            for (index = 0; index < numArmies[side]; index++) {
                if (bCreatureVanish[side][index])
                    MarkCreatureEffect(side, index);
            }
        }
        ComputeMaxExtent();
        x = Extent.iMinX;
        y = Extent.iMinY;
        width = Extent.Width();
        height = Extent.Height();
    }

    for (side = 0; side < NUM_SIDES; side++) {
        for (index = 0; index < numArmies[side]; index++) {
            if (bCreatureVanish[side][index]) {
                const army& stack = Armies[side][index];
                cell[stack.gridIndex].armyGroup = -1;
                cell[stack.gridIndex].armyIndex = -1;
                if (stack.sMonInfo.attributes & creatureDoubleWide) {
                    cell[stack.gridIndex + stack.OffsetToFront(-1)].armyGroup = -1;
                    cell[stack.gridIndex + stack.OffsetToFront(-1)].armyIndex = -1;
                }
            }
        }
    }

    if (!IsQuickCombat()) {
        gpWindowManager->SaveFizzleSourceX(x, y, width, height);
        DrawFrame(false, false, true, 0, true, false);
        gpWindowManager->FizzleForwardX(
            x, y, width, height,
            static_cast<int>(
                150.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
    }
}

VA(0x00467130, 0x82)
DC_ADDRESS(0x060ee0, 0xc8)
MAC_ADDRESS(0x073328, 0xa8)
DC_LOC(3351, 23)
bool combatManager::should_lower_door(army* this_army, long hex) const
{
    if (this_army->get_controlling_side() != 1
        || fortificationLevel == eFortificationNone || iDoorStatus != DOOR_UP)
        return false;
    if (hex == DOOR_GRIDINDEX || hex == COMBAT_HEX_GATE_MOAT
            || hex == COMBAT_HEX_OUTER_MOAT)
        return true;
    if (!this_army->Is(creatureDoubleWide))
        return false;
    long second = hex + this_army->OffsetToFront(-1);
    if (second == DOOR_GRIDINDEX || second == COMBAT_HEX_GATE_MOAT
            || second == COMBAT_HEX_OUTER_MOAT)
        return true;
    return false;
}

VA(0x004671c0, 0x113)
DC_ADDRESS(0x060fa8, 0x8a)
MAC_ADDRESS(0x0733d0, 0xdc)
OD_ADDRESS(0x4b91e0, 0xd7)
DC_LOC(3378, 20)
void combatManager::LowerDoor()
{
    if (IsQuickCombat()) {
        iDoorStatus = DOOR_DOWN;
        return;
    }

    SAMPLE2 sample = LoadPlaySample(
        DATA_COMPGEN(0x0066ffb0, drawbridgeSampleName, "drawbrg.82m"));
    Extent = combatManager::DrawbridgeLimits;
    for (int state = DOOR_UP; state >= DOOR_DOWN; state--) {
        iDoorStatus = state;
        DrawFrame(true, false, true, 100, true, true);
    }
    gpSearchArray->lower_door();
    WaitEndSample(sample, -1);
}

// The drawbridge animation alone,
// as in Dreamcast and Mac; inlined into its sole caller below.
DC_ADDRESS(0x061034, 0xac)
MAC_ADDRESS(0x0734ac, 0xd0)
DC_LOC(3400, 18)
void combatManager::RaiseDoor()
{
    if (IsQuickCombat()) {
        iDoorStatus = DOOR_UP;
        return;
    }

    SAMPLE2 sample = LoadPlaySample("drawbrg.82m");
    Extent = combatManager::DrawbridgeLimits;
    for (int state = DOOR_DOWN; state <= DOOR_UP; state++) {
        iDoorStatus = state;
        DrawFrame(true, false, true, 100, true, true);
    }
    WaitEndSample(sample, -1);
}

// The occupancy guards, then the animation;
// WalkTo, FlyTo, TeleportTo and ProcessNextAction all call it.
VA(0x004672e0, 0x177)
DC_ADDRESS(0x0610e0, 0x7e)
MAC_ADDRESS(0x07357c, 0x94)
DC_LOC(3426, 25)
void combatManager::TestRaiseDoor()
{
    if (!combatTown)
        return;
    if (iDoorStatus != DOOR_DOWN
            || cell[DOOR_GRIDINDEX].HasArmy()
            || cell[DOOR_GRIDINDEX].iBodiesInHex
            || cell[COMBAT_HEX_GATE_MOAT].HasArmy()
            || cell[COMBAT_HEX_GATE_MOAT].iBodiesInHex)
        return;
    if (combatTown->townType == eTownFortress
            && (cell[COMBAT_HEX_OUTER_MOAT].HasArmy()
                || cell[COMBAT_HEX_OUTER_MOAT].iBodiesInHex))
        return;

    RaiseDoor();
}

// SoD 3.1 /Od 0x4b94e0 form: the row local.
VA(0x00467460, 0x22)
DC_ADDRESS(0x061160, 0x20)
MAC_ADDRESS(0x073610, 0x34)
OD_ADDRESS(0x4b94e0, 0x32)
DC_LOC(3459, 6)
bool combatManager::InCastle(int index)
{
    int row = GridY(index);
    return index >= wallCell[row];
}

// SoD 3.1 /Od 0x4b9520 form: the row local.
VA(0x00467490, 0x22)
DC_ADDRESS(0x061180, 0x20)
MAC_ADDRESS(0x073644, 0x38)
OD_ADDRESS(0x4b9520, 0x32)
DC_LOC(3475, 6)
bool combatManager::LeftOfMoat(int index)
{
    int row = GridY(index);
    return index < moatCell[row];
}

VA(0x004674c0, 0x4C)
DC_ADDRESS(0x0611a0, 0x84)
MAC_ADDRESS(0x07367c, 0xfc)
DC_LOC(3489, 9)
bool combatManager::is_adjacent(int first, int second) const
{
    if (!ValidHex(first) || !ValidHex(second))
        return false;
    for (int i = 0; i < COMBAT_DIRECTION_COUNT; i++) {
        if (gAdjacentIndex[first].adjacent[i] == second)
            return true;
    }
    return false;
}

// Complete clears AL at 0x004675f3; callers 0x0043bac3 and 0x00443c79 test AL.
// The older Dreamcast interface returns int.
VA(0x00467510, 0xEA)
DC_ADDRESS(0x061224, 0x5e)
MAC_ADDRESS(0x073778, 0x114)
DC_LOC(3509, 11)
bool combatManager::ShotIsThroughWall(const army* shooter, int sourceIndex,
                                      int destIndex) const
{
    int side = shooter->get_controlling_side();
    TCreatureType shooterType = shooter->armyType;
    if (shooterType == eCreatureMage
            || shooterType == eCreatureArchMage
            || shooterType == eCreatureEnchanter
            || shooterType == eCreatureSharpshooter
            || shooterType == eCreatureArrowTower)
        return false;
    if (InCastle(sourceIndex) || !InCastle(destIndex))
        return false;
    if (Heroes[side] != NULL
            && (Heroes[side]->IsWieldingArtifact(eArtifactGoldenBow)
                || Heroes[side]->IsWieldingArtifact(eArtifactBowOfTheSharpshooter)))
        return false;
    return InLineOfSight(sourceIndex, destIndex) == 0;
}

// Dead in retail (never read; SoD 3.1 /Od 0x4b9730, unconfirmed in Complete):
// the maxShotRange constant's own storage; its uses fold.
VA(0x00467600, 0x23A)
DC_ADDRESS(0x061284, 0x92)
MAC_ADDRESS(0x07388c, 0x134)
OD_ADDRESS(0x4b9730, 0x11f)
DC_LOC(3531, 26)
bool combatManager::ShotIsNotOptimal(const army* attacker, const army* defender) const
{
    const int maxShotRange = 10;
    int side = attacker->get_controlling_side();
    if (Heroes[side]
            && (Heroes[side]->IsWieldingArtifact(eArtifactGoldenBow)
                || Heroes[side]->IsWieldingArtifact(
                    eArtifactBowOfTheSharpshooter)))
        return false;
    if (attacker->armyType == eCreatureArrowTower
            || attacker->armyType == eCreatureSharpshooter)
        return false;

    int source = attacker->gridIndex;
    int dest = defender->gridIndex;
    if (attacker->Is(creatureDoubleWide))
        source = attacker->get_second_grid_index();
    if (get_distance(source, dest) <= maxShotRange)
        return false;
    if (!defender->Is(creatureDoubleWide))
        return true;
    dest = defender->get_second_grid_index();
    return get_distance(source, dest) > maxShotRange;
}

VA(0x00467840, 0x1B6)
DC_ADDRESS(0x061318, 0x1d8)
MAC_ADDRESS(0x0739c0, 0x284)
DC_LOC(3566, 65)
bool combatManager::InLineOfSight(int sourceIndex, int destIndex) const
{
    if (!fortificationLevel)
        return true;

    int sourceX = GridX(sourceIndex);
    int sourceY = GridY(sourceIndex);
    int destX = GridX(destIndex);
    int destY = GridY(destIndex);
    int deltaX = destX - sourceX;
    int deltaY = destY - sourceY;
    if (deltaY == 0 && deltaX == 0)
        return true;
    int distance;
    float stepX;
    float stepY;
    if (abs(deltaX) > abs(deltaY)) {
        distance = abs(deltaX);
        stepX = deltaX > 0 ? 1.0 : -1.0;
        stepY = static_cast<float>(deltaY) / abs(deltaX);
    } else {
        distance = abs(deltaY);
        stepY = deltaY > 0 ? 1.0 : -1.0;
        stepX = static_cast<float>(deltaX) / abs(deltaY);
    }

    stepX /= 17.0f;
    stepY /= 17.0f;
    float x = static_cast<float>(sourceX);
    float y = static_cast<float>(sourceY);
    // Seventeen samples per grid step, the same divisor as the steps.
    for (int sample = 0; sample < distance * 17; sample++) {
        x += stepX;
        y += stepY;
        int hex = GetHexIndex(static_cast<int>(x), static_cast<int>(y));
        if (hex == DOOR_GRIDINDEX) {
            if (iDoorStatus == DOOR_UP)
                return false;
        } else {
            for (int wall = 0; wall < COMBAT_GRID_ROW_COUNT; wall++) {
                if (hex == wallCell[wall]) {
                    if (cell[wallCell[wall]].attributes & hexcell::IS_BLOCKED)
                        return false;
                }
            }
        }
    }
    return true;
}

// THE THREE MISSILE ANIMATORS. All three retain the shared bitmap, sprite
// and rectangle helpers; their dirty extents start from
// heroWindowManager::NullLimits and are clipped to
// combatManager::CombatAreaLimits before the window manager presents them.
// The ballistic path computes a parabola, restores its saved bitmap inside
// the loop, and uses a 100ms speed factor; the other two use 33ms, and only
// the animated variant owns its sprite and cycles its frames. Each names
// the pixels a frame covers (ARROW_TRAVEL_DIST: 20, 31 and 40). DC 0x61926,
// 0x61d5c and 0x6223a also scroll to the missile, passing inclusive
// right/bottom endpoints to ScrollTo's width/height parameters; the SoD 3.1
// debug bodies (0x4b9b70, 0x4b9fb0, 0x4ba5a0) have no scroll.

// E:\gamedcs\cmbtmgr.cpp:3640
// The parabolic member of the trio. DC local names again (ARROW_TRAVEL_DIST,
// MISSILE_PERIOD, nframes, flatness,
// saved, deltaX, deltaY, next_frame_time, update_area). DC has NO
// `flipped` row for this one and retail pushes a literal 0 for hflip,
// which agrees: a ballistic missile is never mirrored, and it needs no
// angle search or DrawFrame at all - the trajectory is arithmetic.

// DC records ARROW_TRAVEL_DIST, the 20 pixels a frame covers, first and
// shares its slot with nframes.

// DC 3697 multiplies deltaX by step; 3698 computes nframes - step.

// DC cmbtmgr.cpp:3717/3721 scrolls to the missile and presents through
// UpdateCombatArea(SLimitData); the game calls the window manager directly.
// DC 3703/3707/3725 name the bitmap Grab/Draw and const sprite Draw
// forwarding overloads.
//
// Evidence: SoD 3.1 /Od 0x4b9b70 stores the 20-pixel step first (EBP -
// 0x14), keeps the straight-line distance in its own local, divides the
// arc by the integer frame count (`fidiv`), copies NullLimits into the
// extent and calls heroWindowManager::UpdateScreen (0x4b9e41).
VA(0x00467a00, 0x3AF)
DC_ADDRESS(0x0614f0, 0x4b8)
MAC_ADDRESS(0x073c44, 0x488)  // anchor-global
DC_LOC(3640, 101)
void combatManager::ShootBallisticMissile(int startX, int startY, int destX,
                                          int destY, const CSprite* missile)
{
    if (IsQuickCombat())
        return;

    const int ARROW_TRAVEL_DIST = 20;
    const int deltaX = destX - startX;
    const int deltaY = destY - startY;
    const int distance = static_cast<int>(sqrt(static_cast<double>(
        deltaX * deltaX + deltaY * deltaY)));
    const int nframes = (distance + ARROW_TRAVEL_DIST / 2) / ARROW_TRAVEL_DIST;
    // The arc: half the horizontal span, spread over the flight. The
    // trajectory below subtracts flatness*(nframes - step) from deltaY,
    // so the peak deviation is nframes/4 * flatness = abs(deltaX)/2.
    const double flatness = 2.0 * abs(deltaX) / nframes;

    int width = missile->GetWidth();
    int height = missile->GetHeight();
    startX -= width / 2;
    startY -= height / 2;
    int x = startX;
    int y = startY;

    Bitmap16Bit saved(width, height);
    SLimitData update_area = heroWindowManager::NullLimits;
    const int MISSILE_PERIOD = static_cast<int>(
        100.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);

    int frame = 0;
    for (int step = 0; step < nframes; step++) {
        unsigned long next_frame_time = GameTime::Get() + MISSILE_PERIOD;
        if (step != 0) {
            update_area = SLimitData(
                x, y, x + width - 1, y + height - 1);
            x = startX + step * deltaX / nframes;
            y = static_cast<int>(
                startY + step * (deltaY - (nframes - step) * flatness)
                / nframes);
        }
        saved.Grab(gpWindowManager->screenBitmap, x, y);
        missile->Draw(0, frame, 0, 0, width, height,
                      gpWindowManager->screenBitmap, x, y, false, true);
        update_area.Include(SLimitData(x, y, x + width - 1, y + height - 1));
        update_area.Clip(combatManager::CombatAreaLimits);
        gpWindowManager->UpdateScreen(update_area);
        saved.Draw(0, 0, width, height,
                   gpWindowManager->screenBitmap, x, y, false);
        ++frame;
        if (frame >= missile->GetNumFrames(0))
            frame = 0;
        GameTime::DelayTil(next_frame_time);
    }
}

// DC cmbtmgr.cpp:3846 adds the current x/y to width/height and subtracts one
// before constructing the old bounds. DC 3794/3796 separate the count guard
// from the inner angle break; unordered angles continue that loop.
//
// Evidence: SoD 3.1 /Od 0x4b9fb0 stores the 31-pixel step after the
// distance, selects the vertical sprite and the angle with conditional
// expressions over a float multiplier local and presents through
// heroWindowManager::UpdateScreen (0x4ba3b5).
VA(0x00467db0, 0x46A)
DC_ADDRESS(0x0619a8, 0x4b8)
MAC_ADDRESS(0x0740cc, 0x588)  // MAC_ABSTRACTION_FROM(tokens1:4dc9747a4bbe,49.0113): Windows recovery of the SLimitData/CombatAreaLimits identities and the DC sprite-angle loop; CW reallocates the body (masked 160 -> 109 of 354).
DC_LOC(3749, 145)
void combatManager::ShootAnimatedMissile(int startX, int startY, int destX,
                                         int destY, int nsprites,
                                         const float* angles,
                                         const char* const* file_names)
{
    if (IsQuickCombat())
        return;

    const int deltaX = destX - startX;
    int deltaY = destY - startY;
    // DC records flipped as a lowered byte; it is CSprite's bool parameter.
    bool flipped = deltaX < 0;
    const int distance = static_cast<int>(sqrt(static_cast<double>(
        deltaX * deltaX + deltaY * deltaY)));
    const int ARROW_TRAVEL_DIST = 31;
    const int nframes = (distance + ARROW_TRAVEL_DIST / 2) / ARROW_TRAVEL_DIST;
    int addX;
    int addY;
    if (nframes > 0) {
        addX = deltaX / nframes;
        addY = deltaY / nframes;
    } else {
        addX = deltaX;
        addY = deltaY;
    }

    int spriteIndex;
    if (deltaX == 0) {
        spriteIndex = deltaY > 0 ? nsprites - 1 : 0;
    } else {
        const float RADIANS_TO_DEGREES = DATA_COMPGEN(
            0x0063b8f0, missileRadiansToDegrees, 57.2957763671875f);
        float angle = flipped
            ? atan(static_cast<double>(deltaY) / deltaX) * RADIANS_TO_DEGREES
            : atan(static_cast<double>(deltaY) / -deltaX) * RADIANS_TO_DEGREES;
        int index;
        for (index = 1; index < nsprites; ++index) {
            if ((angles[index] + angles[index - 1]) / 2.0f < angle)
                break;
        }
        if (index < nsprites)
            spriteIndex = index - 1;
        else
            spriteIndex = nsprites - 1;
    }

    CSprite* const missile = ResourceManager::GetSprite(file_names[spriteIndex]);
    int width = missile->GetWidth();
    int height = missile->GetHeight();
    int x = startX - width / 2;
    int y = startY - height / 2;

    Bitmap16Bit saved(width, height);
    SLimitData update_area = heroWindowManager::NullLimits;
    DrawFrame(false, false, false, 0, true, false);
    const int ARROW_DELAY = static_cast<int>(
        33.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);

    int frame = 0;
    for (int step = 0; step < nframes; step++) {
        unsigned long next_frame_time = GameTime::Get() + ARROW_DELAY;
        if (step != 0) {
            saved.Draw(0, 0, width, height,
                       gpWindowManager->screenBitmap, x, y, false);
            update_area = SLimitData(
                x, y, x + width - 1, y + height - 1);
            x += addX;
            y += addY;
        }
        saved.Grab(gpWindowManager->screenBitmap, x, y);
        missile->Draw(0, frame, 0, 0, width, height,
                      gpWindowManager->screenBitmap, x, y, flipped, true);
        update_area.Include(SLimitData(
            x, y, x + width - 1, y + height - 1));
        update_area.Clip(combatManager::CombatAreaLimits);
        gpWindowManager->UpdateScreen(update_area);
        ++frame;
        if (frame >= missile->GetNumFrames(0))
            frame = 0;
        GameTime::DelayTil(next_frame_time);
    }

    saved.Draw(0, 0, width, height,
               gpWindowManager->screenBitmap, x, y, false);
    gpWindowManager->UpdateScreen(x, y, width, height);
    ResourceManager::Dispose(missile);
}

// E:\gamedcs\cmbtmgr.cpp:3902
// Local names are DC's own (NB11 local records): deltaX/deltaY, addX/addY,
// nframes, flipped, saved, frame, next_frame_time, ARROW_DELAY, and
// update_area for the four running limits, one four-int aggregate.

// The multiplier is a float constant (0x63b8f0), the FLOAT rounding of
// 180/PI (57.2957763671875), not the 57.29577951308232
// GetMissileStartingPosition multiplies by further down this TU.

// DC cmbtmgr.cpp:3990/4004/4008/4030 retains the bitmap Draw/Grab and const
// CSprite bitmap Draw overloads. DC 3953/3957 separates the frame-count loop
// from the inner angle break (exit when the average angle is below angle,
// including unordered input). ARROW_DELAY follows DrawFrame (DC
// 3974/3978/3980). DC 4016 scrolls to the missile and 4022/4033 present
// through UpdateCombatArea; the game calls the window manager directly.
//
// Evidence: SoD 3.1 /Od 0x4ba5a0 stores the 40-pixel step and the float
// multiplier in locals, selects the angle and the vertical frame with
// conditional expressions and calls heroWindowManager::UpdateScreen
// (0x47c450, 0x4ba9fa) with no scroll.
VA(0x00468220, 0x48F)
DC_ADDRESS(0x061e60, 0x45c)
MAC_ADDRESS(0x074654, 0x5c4)  // anchor-global; MAC_ABSTRACTION_FROM(tokens1:b764eb463ab5,65.8784): Windows recovery of the SLimitData/CombatAreaLimits identities and DC 4016's scrollTo extent; CW reallocates the body (masked 214 -> 149 of 369).
DC_LOC(3902, 133)
void combatManager::ShootMissile(int startX, int startY, int destX, int destY,
                                 const float* angles, const CSprite* missile)
{
    if (IsQuickCombat())
        return;

    const int deltaX = destX - startX;
    int deltaY = destY - startY;
    // DC records flipped as a lowered byte; it is CSprite's bool parameter.
    bool flipped = deltaX < 0;
    int distance = static_cast<int>(sqrt(static_cast<double>(
                       deltaX * deltaX + deltaY * deltaY)));
    const int ARROW_TRAVEL_DIST = 40;
    const int nframes = (distance + ARROW_TRAVEL_DIST / 2) / ARROW_TRAVEL_DIST;
    int addX;
    int addY;
    if (nframes > 0) {
        addX = deltaX / nframes;
        addY = deltaY / nframes;
    } else {
        addX = deltaX;
        addY = deltaY;
    }

    int width = missile->GetWidth();
    int height = missile->GetHeight();
    int x = startX - width / 2;
    int y = startY - height / 2;

    int frame;
    if (deltaX == 0) {
        frame = deltaY > 0 ? missile->GetNumFrames(0) - 1 : 0;
    } else {
        const float RADIANS_TO_DEGREES = DATA_COMPGEN(
            0x0063b8f0, missileRadiansToDegrees, 57.2957763671875f);
        float angle = flipped
            ? atan(static_cast<double>(deltaY) / deltaX) * RADIANS_TO_DEGREES
            : atan(static_cast<double>(deltaY) / -deltaX) * RADIANS_TO_DEGREES;
        int index;
        for (index = 1; index < missile->GetNumFrames(0); ++index) {
            if ((angles[index] + angles[index - 1]) / 2.0f < angle)
                break;
        }
        if (index < missile->GetNumFrames(0))
            frame = index - 1;
        else
            frame = missile->GetNumFrames(0) - 1;
    }

    Bitmap16Bit saved(width, height);
    SLimitData update_area = heroWindowManager::NullLimits;
    DrawFrame(false, false, false, 0, true, false);
    const int ARROW_DELAY = static_cast<int>(
        33.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);

    for (int step = 0; step < nframes; step++) {
        unsigned long next_frame_time = GameTime::Get() + ARROW_DELAY;
        if (step != 0) {
            saved.Draw(0, 0, width, height,
                       gpWindowManager->screenBitmap, x, y, false);
            update_area = SLimitData(x, y, x + width - 1, y + height - 1);
            x += addX;
            y += addY;
        }
        saved.Grab(gpWindowManager->screenBitmap, x, y);
        // DC cmbtmgr.cpp:4008 calls the const bitmap-forwarding overload.
        missile->Draw(0, frame, 0, 0, width, height,
                      gpWindowManager->screenBitmap, x, y, flipped, true);
        update_area.Include(SLimitData(x, y, x + width - 1, y + height - 1));
        update_area.Clip(combatManager::CombatAreaLimits);
        gpWindowManager->UpdateScreen(update_area);
        GameTime::DelayTil(next_frame_time);
    }

    saved.Draw(0, 0, width, height,
               gpWindowManager->screenBitmap, x, y, false);
    gpWindowManager->UpdateScreen(x, y, width, height);
}

VA(0x004686b0, 0x7B)
DC_ADDRESS(0x0622bc, 0x9c)
MAC_ADDRESS(0x074c18, 0x7c)
OD_ADDRESS(0x4bab50, 0x88)
DC_LOC(4041, 11)
void combatManager::CombatSystemOptions()
{
    TCombatOptionsWindow CSPanel;
    CSPanel.DoModal();
    bBackgroundDrawn = 0;
    UpdateGrid(0, 1);
    DrawFrame(true, false, false, 0, true, false);
}

VA(0x00468730, 0x8E)
DC_ADDRESS(0x062358, 0x74)
MAC_ADDRESS(0x074c94, 0x7c)
OD_ADDRESS(0x4bac00, 0xac)
DC_LOC(4055, 13)
void combatManager::RemoveArmyFromGrid(const army& a)
{
    cell[a.gridIndex].armyIndex = -1;
    cell[a.gridIndex].armyGroup = -1;
    cell[a.gridIndex].partOfDouble = -1;
    if (a.Is(creatureDoubleWide)) {
        int hex = a.gridIndex + a.OffsetToFront(-1);
        cell[hex].armyIndex = -1;
        cell[hex].armyGroup = -1;
        cell[hex].partOfDouble = -1;
    }
}

// DC 4071 reads the side field without a GetOwningSide call.
VA(0x004687c0, 0x99)
DC_ADDRESS(0x0623cc, 0xac)
MAC_ADDRESS(0x074d10, 0xbc)
DC_LOC(4071, 15)
void combatManager::PlaceArmyInGrid(const army& a, int hex)
{
    cell[hex].armyGroup = static_cast<signed char>(a.group);
    cell[hex].armyIndex = static_cast<signed char>(a.index);
    cell[hex].partOfDouble = -1;
    if (a.Is(creatureDoubleWide)) {
        cell[hex].partOfDouble = a.facing == 0 ? 1 : 0;
        int front_cell = hex + a.OffsetToFront(-1);
        cell[front_cell].armyGroup = static_cast<signed char>(a.group);
        cell[front_cell].armyIndex = static_cast<signed char>(a.index);
        cell[front_cell].partOfDouble = a.facing != 0 ? 1 : 0;
    }
}

// DC's older tail draws and updates the combat area after DoModal; Complete
// instead tests the dialog result, casts the Faerie Dragon spell and adjusts
// nextAction.
// Dead in retail (never read; SoD 3.1 /Od 0x4bae00, unconfirmed in Complete):
// the unread window width and height. The early return, separate clamps and
// guarded delete are /Od's form.
VA(0x00468860, 0x124)
DC_ADDRESS(0x062478, 0xe8)
MAC_ADDRESS(0x074dcc, 0x120)
OD_ADDRESS(0x4bae00, 0x1a3)
DC_LOC(4090, 60)
void combatManager::ViewArmy(army* thisArmy, int isQuickView)
{
    if (!thisArmy)
        return;
    int width = 298;
    int height = 281;
    int x = cell[thisArmy->gridIndex].refX;
    int y = cell[thisArmy->gridIndex].refY;
    x -= 149;
    y -= 140;
    if (x < 0)
        x = 0;
    if (x > 502)
        x = 502;
    if (y < 0)
        y = 0;
    if (y > 275)
        y = 275;

    TViewArmyWindow* view = new TViewArmyWindow(
        thisArmy, x, y, static_cast<unsigned char>(!isQuickView));
    if (isQuickView) {
        view->QuickView();
    } else {
        view->DoModal();
        if (gpWindowManager->dialogReturn == TViewArmyWindow::CAST_SPELL_ID) {
            InitiateSpell(thisArmy->get_dragon_spell(), eCasterCreature);
            if (giNextAction == COMBAT_ACTION_CAST_SPELL)
                giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
        }
    }
    if (view)
        delete view;
}

// TSpellEffectID is a source-proven enum;
// the walks select, advance and finish animations for armies[2][21].
// DC4234/4236 put the nested effect-loading guard after effect selection;
// DC4277 keeps the first two max calls together; DC4292/4293 retain the
// marking condition and MarkCreatureEffect helper (Complete adds the
// arrow-tower case inside it); DC4321/4337 enclose advancement in the
// positive next-frame/readiness guards; DC4389 presents through
// UpdateCombatArea, where the game calls the window manager directly;
// DC4410/4411 finish with a while loop whose progress flag is set in each
// advancing branch (DC4425/4433).
//
// Evidence: SoD 0x4bb01c stores one after the slot, side and stack locals
// and before the quick-combat test. Dreamcast names the function-scope
// const int wince_start_offset. The duration and the start of the wince
// both subtract one (DC 0x62846 and 0x629ae, Mac 0x752f0 and 0x753e4).
// VC6 folds both uses even at /Od. The first and marking walks keep their
// own stack, and the effect search has its own side counter.
VA(0x00468990, 0xA08)
DC_ADDRESS(0x062560, 0x856)
MAC_ADDRESS(0x074eec, 0xb30)  // anchor-global
DC_LOC(4158, 332)
void combatManager::PowEffect(TSpellEffectID spellEffect, int bResetLimitCreature)
{
    int slot;
    int side;
    army* stack;
    // The defender starts to wince on the final attack frame.
    const int wince_start_offset = 1;

    if (!IsQuickCombat()) {
        for (side = 0; side < NUM_SIDES; side++) {
            for (slot = 0; slot < numArmies[side]; slot++) {
                army& current = Armies[side][slot];
                if (current.currFrameType == cs_range_ur
                    || current.currFrameType == cs_range_r
                    || current.currFrameType == cs_range_dr)
                    current.bShowRangeFrames = true;
                else
                    current.bShowRangeFrames = false;
                current.iNextFrameType = -1;
                if (current.bSomeUnitsDamaged || current.bShowAttackFrames) {
                    if (current.bShowAttackFrames)
                        current.iNextFrameType = current.iShowAttackFrameType;
                    else if (current.bAllUnitsKilled)
                        current.iNextFrameType = cs_death;
                    else if (current.Is(creatureDefending))
                        current.iNextFrameType = cs_defend;
                    else
                        current.iNextFrameType = cs_wince;
                    current.iRemainingFramesToPlay = static_cast<signed char>(
                        current.stdIcon->GetNumFrames(current.iNextFrameType));
                    if (current.iNextFrameType == current.currFrameType)
                        current.iRemainingFramesToPlay--;
                    if (current.iDrawPriority < DP_WINCING)
                        current.iDrawPriority = DP_WINCING;
                }
                current.bPowSequenceComplete = 0;
            }
        }

        bool bShowSomePowEffect = false;
        if (spellEffect != eSpellEffectNone) {
            for (int i = 0; i < NUM_SIDES; i++) {
                for (slot = 0; slot < numArmies[i]; slot++) {
                    if (Armies[i][slot].bShowPowEffect) {
                        bShowSomePowEffect = true;
                        break;
                    }
                }
            }
        }
        if (bShowSomePowEffect) {
            if (!LoadSpellEffect(spellEffect))
                bShowSomePowEffect = false;
        }

        int numFrames = 0;
        if (bShowSomePowEffect)
            numFrames = gCurLoadedSpellIcon->GetNumFrames(0);

        int attack_frames = 0;
        int wince_frames = 0;
        for (side = 0; side < NUM_SIDES; side++) {
            for (slot = 0; slot < numArmies[side]; slot++) {
                stack = &Armies[side][slot];
                if (stack->bShowAttackFrames)
                    attack_frames = max(attack_frames,
                        stack->stdIcon->GetNumFrames(
                            stack->iShowAttackFrameType));
                else if (stack->bAllUnitsKilled)
                    wince_frames = max(wince_frames,
                        stack->stdIcon->GetNumFrames(cs_death));
                else if (stack->bSomeUnitsDamaged)
                    wince_frames = max(wince_frames,
                        stack->stdIcon->GetNumFrames(cs_wince));
            }
        }
        numFrames = max(numFrames, wince_frames);
        numFrames = max(numFrames, attack_frames);
        numFrames = max(numFrames,
                        attack_frames + wince_frames - wince_start_offset);

        if (bResetLimitCreature)
            this->ResetLimitCreature();

        for (side = 0; side < NUM_SIDES; side++) {
            for (slot = 0; slot < numArmies[side]; slot++) {
                army& marked = Armies[side][slot];
                if (!marked.Is(creatureDead)
                        && (marked.bSomeUnitsDamaged || marked.bShowAttackFrames
                            || marked.bShowRangeFrames))
                    MarkCreatureEffect(side, slot);
            }
        }

        ComputeMaxExtent();
        if (spellEffect != eSpellEffectNone)
            force_feedback::start_effect(akSpellEffectTraits[spellEffect].m_immName, 1);

        for (int frameCount = 0; frameCount < numFrames; frameCount++) {
            for (side = 0; side < NUM_SIDES; side++) {
                for (slot = 0; slot < numArmies[side]; slot++) {
                    stack = &Armies[side][slot];

                    if (stack->bShowRangeFrames
                            && stack->currFrameType != cs_wait) {
                        if (stack->currFrameIndex
                                < stack->stdIcon->GetNumFrames(
                                    stack->currFrameType) - 1) {
                            stack->currFrameIndex++;
                        } else {
                            stack->currFrameType = cs_wait;
                            stack->currFrameIndex = 0;
                        }
                    }
                    if (stack->iNextFrameType != -1
                            && !stack->bPowSequenceComplete
                            && (stack->bShowAttackFrames
                                || numFrames - frameCount - 1
                                    <= stack->iRemainingFramesToPlay
                                || (attack_frames && frameCount >=
                                    attack_frames - wince_start_offset)
                                || (!attack_frames
                                    && (stack->currFrameType != cs_wince
                                        || stack->currFrameIndex
                                            < stack->stdIcon->GetNumFrames(
                                                stack->currFrameType) - 1)))) {
                        if (stack->currFrameType != stack->iNextFrameType) {
                            if (!IsQuickCombat()) {
                                if (stack->bShowAttackFrames)
                                    stack->play_sample(army::ATTACK_SAMPLE);
                                else if (stack->iNextFrameType == cs_wince)
                                    stack->play_sample(army::WINCE_SAMPLE);
                                else if (stack->iNextFrameType == cs_death)
                                    stack->play_sample(army::DIE_SAMPLE);
                                else if (stack->iNextFrameType == cs_defend)
                                    stack->play_sample(army::DEFEND_SAMPLE);
                            }
                            stack->currFrameType = stack->iNextFrameType;
                            stack->currFrameIndex = 0;
                        } else if (stack->currFrameIndex
                                < stack->stdIcon->GetNumFrames(
                                    stack->currFrameType) - 1) {
                            stack->currFrameIndex++;
                        } else if (stack->currFrameType != cs_wait
                                && stack->currFrameType != cs_death) {
                            stack->currFrameType = cs_wait;
                            stack->currFrameIndex = 0;
                            stack->bPowSequenceComplete = 1;
                        }
                    }
                }
            }

            if (bShowSomePowEffect
                    && frameCount < gCurLoadedSpellIcon->GetNumFrames(0))
                gCurSpellEffectFrame = frameCount;

            DrawFrame(false, true, false, 100, true, true);
            gpWindowManager->UpdateScreen(Extent);
        }
    }

    for (side = 0; side < NUM_SIDES; side++) {
        for (slot = 0; slot < numArmies[side]; slot++) {
            stack = &Armies[side][slot];
            if (stack->iPostPowSpellToCast != eSpellNone) {
                if (stack->numTroops > 0)
                    CastSpell(stack->iPostPowSpellToCast, stack->gridIndex,
                              eCasterCreature, -1, eMasteryNone, 3);
                stack->iPostPowSpellToCast = eSpellNone;
            }
        }
    }

    if (!IsQuickCombat()) {
        int bFramesChanged = 1;
        while (bFramesChanged) {
            bFramesChanged = 0;
            for (side = 0; side < NUM_SIDES; side++) {
                for (slot = 0; slot < numArmies[side]; slot++) {
                    stack = &Armies[side][slot];
                    if (stack->currFrameType != cs_wait) {
                        if (stack->currFrameIndex
                                < stack->stdIcon->GetNumFrames(
                                    stack->currFrameType) - 1) {
                            stack->currFrameIndex++;
                            bFramesChanged = 1;
                        } else if (stack->currFrameType != cs_death) {
                            stack->currFrameType = cs_wait;
                            stack->currFrameIndex = 0;
                            bFramesChanged = 1;
                        }
                    }
                }
            }
            if (bFramesChanged)
                DrawFrame(true, true, false, 100, true, true);
        }
        if (bResetLimitCreature)
            this->ResetLimitCreature();
    }

    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = false;
    for (side = 0; side < NUM_SIDES; side++) {
        for (slot = 0; slot < numArmies[side]; slot++) {
            stack = &Armies[side][slot];
            if (stack->bAllUnitsKilled) {
                stack->ProcessDeath(0);
                if (stack->Is(creatureSiegeWeapon))
                    Heroes[side]->DestroySiegeWeaponArtifact(
                        stack->armyType);
            }
        }
    }
    if (bSomeCreaturesVanish)
        MakeCreaturesVanish();

    for (side = 0; side < NUM_SIDES; side++) {
        for (slot = 0; slot < numArmies[side]; slot++) {
            stack = &Armies[side][slot];
            stack->bShowPowEffect = false;
            stack->bSomeUnitsDamaged = false;
            stack->iDrawPriority = DP_NORMAL;
            stack->bShowAttackFrames = false;
            stack->numTroopsToShowOverride = -1;
        }
    }
    DrawFrame(true, false, false, 0, true, false);
}

VA(0x004693a0, 0x9F)
MAC_ADDRESS(0x075a1c, 0xc0)
OD_ADDRESS(0x4bbdd0, 0xba)
void combatManager::kill_side(int side)
{
    gpGame->bIsCheater = 1;
    if (gbInCampaign)
        gpGame->sCampaign.set_cheated(true);
    TurnOffHighlighter(true);

    army* stack = &Armies[side][0];
    for (int slot = 0; slot < numArmies[side]; slot++, stack++) {
        if (stack->armyType != eCreatureNone
                && stack->armyType != eCreatureArrowTower) {
            stack->numTroops = 0;
            stack->ProcessDeath(0);
        }
    }
}

VA(0x00469440, 0x1B2)
MAC_ADDRESS(0x075adc, 0x160)
void combatManager::checkRebirth()
{
    army* stack;
    int side;
    int slot;
    int rolls;
    int resurrected = 0;
    for (side = 0; side < NUM_SIDES; side++) {
        stack = &Armies[side][0];
        for (slot = 0; slot < numArmies[side]; slot++, stack++) {
            if (stack->armyType != eCreaturePhoenix)
                continue;
            if (!stack->Is(creatureDead))
                continue;
            if (stack->sMonInfo.m_numSpells <= 0)
                continue;
            if (stack->Is(creatureClone))
                continue;

            stack->sMonInfo.m_numSpells--;
            stack->numTroops = 0;
            stack->residualDamage = 0;
            rolls = stack->origNumTroops;
            resurrected = rolls / 5;
            rolls %= 5;
            while (rolls--) {
                if (rand() % 5 == 0)
                    resurrected++;
            }
            if (!resurrected)
                continue;

            stack->sMonInfo.attributes |= creatureDone;
            if (!IsQuickCombat())
                launch_sample(akSpellTraits[eSpellResurrection].m_sample,
                              -1, 3);
            Resurrect(stack, resurrected * stack->sMonInfo.hitPoints, false);
        }
    }
}

VA(0x00469600, 0x6E)
DC_ADDRESS(0x062db8, 0x94)
MAC_ADDRESS(0x075c3c, 0x9c)
OD_ADDRESS(0x4bc0f0, 0x8a)
DC_LOC(4497, 16)
bool combatManager::enemy_is_adjacent(const army* current_army, int grid_index,
                                    const army* excluded) const
{
    for (int i = 0; i < COMBAT_DIRECTION_COUNT; i++) {
        int hex = gAdjacentIndex[grid_index].adjacent[i];
        if (hex >= 0) {
            army* a = cell[hex].get_army();
            if (current_army->is_enemy(a) && a != excluded)
                return true;
        }
    }
    return false;
}

VA(0x00469670, 0xD2)
DC_ADDRESS(0x062e4c, 0xb4)
MAC_ADDRESS(0x075cd8, 0x138)
DC_LOC(4519, 22)
long combatManager::get_distance(long start, long stop)
{
    int sx = GridX(start);
    int sy = GridY(start);
    int tx = GridX(stop);
    int ty = GridY(stop);
    long a = (tx - (ty + 1) / 2) - (sx - (sy + 1) / 2);
    long b = (tx + ty / 2) - (sx + sy / 2);
    if ((a < 0) == (b < 0))
        return max(abs(a), abs(b));  // DC 0x62ed8: includes.h wrapper.
    return abs(a) + abs(b);
}

VA(0x00469750, 0x12B)
DC_ADDRESS(0x062f00, 0xe4)
MAC_ADDRESS(0x075e10, 0x108)
DC_LOC(4546, 23)
void combatManager::UpdateArmyLuckAndMorale()
{
    for (int side = 0; side < NUM_SIDES; side++) {
        for (int slot = 0; slot < numArmies[side]; slot++) {
            army& stack = Armies[side][slot];
            int controllingSide = stack.get_controlling_side();
            town* this_town = !controllingSide ? NULL : combatTown;
            stack.SetLuck(Heroes[controllingSide], ArmyGroups[controllingSide],
                          this_town, Heroes[1 - controllingSide],
                          ArmyGroups[1 - controllingSide], m_magicTerrain);
            stack.SetMorale(Heroes[controllingSide], ArmyGroups[controllingSide],
                            this_town, Heroes[1 - controllingSide],
                            ArmyGroups[1 - controllingSide], m_magicTerrain,
                            m_hasAngelicAlliance[controllingSide]);
        }
    }
}

// DC cmbtmgr.cpp:4584 names const SMonFrameInfo& sMonFrameInfo.
// SoD 3.1 /Od 0x4bc490 form: the degrees factor in a double local (retail
// folds it back to the .rdata constant) and the frame search as a for loop
// with a break, its two angles summed in SoD's order.
VA(0x00469880, 0x190)
DC_ADDRESS(0x062fe4, 0x282)
MAC_ADDRESS(0x075f18, 0x214)
OD_ADDRESS(0x4bc490, 0x1e6)
DC_LOC(4583, 78)
void combatManager::GetMissileStartingPosition(int army_type, int x, int y, int facing,
                                int dest_x, int dest_y,
                                const CSprite* missile, int* start_x,
                                int* start_y, int* army_dir,
                                int* missile_frame)
{
    const SMonFrameInfo& sMonFrameInfo = gMonFrameInfo[army_type];
    if (!facing)
        *start_x = x - sMonFrameInfo.iMissileOffset[1][0];
    else
        *start_x = x + sMonFrameInfo.iMissileOffset[1][0];
    *start_y = y + sMonFrameInfo.iMissileOffset[1][1];

    int deltaX = dest_x - *start_x;
    int deltaY = dest_y - *start_y;
    float angle;
    // Retail's double is 180/3.1415926535, not 180/PI.
    double radiansToDegrees =
        DATA_COMPGEN(0x0063d408, radiansToDegrees, 57.29577951471995);
    if (!deltaX) {
        angle = deltaY > 0 ? 90.0 : -90.0;
    } else {
        angle = atan(-static_cast<double>(deltaY) / fabs(deltaX))
                * radiansToDegrees;
    }

    if (missile) {
        int frames = missile->GetNumFrames(0);
        int frame;
        for (frame = 1; frame < frames; frame++) {
            if ((sMonFrameInfo.fArrowAngle[frame] + sMonFrameInfo.fArrowAngle[frame - 1]) / 2.0f
                    < angle)
                break;
        }
        *missile_frame = frame - 1;
    } else {
        *missile_frame = 0;
    }

    int offset;
    if (angle > DATA_COMPGEN(0x0063d400, upperMissileAngle, 25.0)) {
        *army_dir = cs_range_ur;
        offset = 0;
    } else if (angle > DATA_COMPGEN(0x0063d3f8, lowerMissileAngle, -25.0)) {
        *army_dir = cs_range_r;
        offset = 1;
    } else {
        *army_dir = cs_range_dr;
        offset = 2;
    }

    if (!facing)
        *start_x = x - sMonFrameInfo.iMissileOffset[offset][0];
    else
        *start_x = x + sMonFrameInfo.iMissileOffset[offset][0];
    *start_y = y + sMonFrameInfo.iMissileOffset[offset][1];
}

// DC's const-this record and lines 4675/4680/4686 prove the side check and
// both canonical HasArmy calls; inlined in HexIsBlocked.
DC_ADDRESS(0x063268, 0x5a)
MAC_ADDRESS(0x07612c, 0x60)
DC_LOC(4669, 20)
bool combatManager::DoorCanBeLowered() const
{
    if (currControl != 1)
        return false;
    if (cell[COMBAT_HEX_GATE_MOAT].HasArmy()
        || cell[COMBAT_HEX_GATE_MOAT].iBodiesInHex)
        return false;
    if (cell[COMBAT_HEX_OUTER_MOAT].HasArmy()
        || cell[COMBAT_HEX_OUTER_MOAT].iBodiesInHex)
        return false;
    return true;
}

VA(0x00469a10, 0x80)
DC_ADDRESS(0x0632c4, 0x98)
MAC_ADDRESS(0x07618c, 0x78)
OD_ADDRESS(0x4bc780, 0x6d)
DC_LOC(4701, 22)
bool combatManager::HexIsBlocked(int index) const
{
    if (fortificationLevel > 0
            && (index == DOOR_GRIDINDEX || index == COMBAT_HEX_GATE_MOAT)) {
        if (iDoorStatus == DOOR_UP && !DoorCanBeLowered())
            return true;
    } else if (cell[index].attributes & hexcell::IS_BLOCKED)
        return true;
    return false;
}

VA(0x00469a90, 0x324)
DC_ADDRESS(0x06335c, 0x1c0)
MAC_ADDRESS(0x076204, 0x2c0)
DC_LOC(4731, 38)
void combatManager::damage_message(const char* attacker, long attacker_qty, long damage, const army* defender, long deaths)
{
    if (IsQuickCombat())
        return;

    std::string result;
    if (attacker_qty == 1)
        result = format_string(
            (*GameText)[GENERAL_TEXT_COMBAT_DAMAGE_ONE_ATTACKER_FORMAT],
            attacker, damage);
    else
        result = format_string(
            (*GameText)[GENERAL_TEXT_COMBAT_DAMAGE_MANY_ATTACKERS_FORMAT],
            attacker, damage);

    if (deaths > 0) {
        std::string death_text;
        const char* name;
        if (defender)
            name = defender->GetName(deaths);
        else if (deaths == 1)
            name = (*GameText)[GENERAL_TEXT_GENERIC_CREATURE_SINGULAR];
        else
            name = (*GameText)[GENERAL_TEXT_GENERIC_CREATURE_PLURAL];
        if (defender && defender->Is(creatureSiegeWeapon))
            death_text = format_string(
                (*GameText)[GENERAL_TEXT_COMBAT_STACK_WIPED_OUT_FORMAT],
                name);
        else if (deaths == 1)
            death_text = format_string(
                (*GameText)[GENERAL_TEXT_COMBAT_ONE_DEATH_FORMAT], name);
        else
            death_text = format_string(
                (*GameText)[GENERAL_TEXT_COMBAT_MANY_DEATHS_FORMAT],
                deaths, name);
        result += death_text;
    }

    mainWindow->combat_message(result.c_str(), true, false);
}

VA(0x00469dc0, 0x8D)
DC_ADDRESS(0x06351c, 0x7e)
MAC_ADDRESS(0x0764c4, 0xd4)
DC_LOC(4776, 41)
bool combatManager::IsInMoat(int hex, int* index)
{
    if (bMoatOn) {
        for (int row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
            if (moatCell[row] == hex) {
                if (iDoorStatus != DOOR_UP && hex == COMBAT_HEX_GATE_MOAT)
                    continue;
                if (index)
                    *index = row;
                return true;
            }
        }
        if (combatTown->townType == eTownFortress) {
            for (int row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
                if (moat2Cell[row] == hex) {
                    if (iDoorStatus != DOOR_UP && hex == COMBAT_HEX_OUTER_MOAT)
                        continue;
                    if (index)
                        *index = row;
                    return true;
                }
            }
        }
    }
    if (index)
        *index = -1;
    return false;
}

// Evidence: check_moat_damage, private with a long hex, fits the SoD 3.1 jump
// table.
VA(0x00469e50, 0xC1)
MAC_ADDRESS(0x076598, 0x144)
bool combatManager::check_moat_damage(
    long hex, army* stack, bool isWalking)
{
    if (gpGame->iGameType < 2)
        return false;
    if (!stack->numTroops || !IsInMoat(hex, NULL))
        return false;
    if (isWalking)
        stack->stop_sample(army::WALK_SAMPLE);

    int damage = g_moatDamage[combatTown->townType];
    if (!damage)
        return false;
    int killed = stack->Damage(damage);
    damage_message(g_moatAttackMessages[combatTown->townType], 1,
                   damage, stack, killed);
    PowEffect(eSpellEffectNone, 1);
    if (stack->numTroops > 0 && isWalking)
        stack->play_sample(army::WALK_SAMPLE);
    checkRebirth();
    return true;
}

// Evidence: Dreamcast spells it RaiseSkeletons; RaiseUndead fits the SoD 3.1
// jump table.
VA(0x00469f20, 0xBA)
DC_ADDRESS(0x06359c, 0xac)
MAC_ADDRESS(0x0766dc, 0x114)
DC_LOC(4826, 29)
void combatManager::RaiseUndead(int side)
{
    if (SkeletonsCreated <= 0) {
        SkeletonsCreated = 0;
        return;
    }
    bool added = ArmyGroups[side]->Add(skeleton_type, SkeletonsCreated, -1);
    if (!added) {
        skeleton_type = gpGame->get_upgraded_creature_type(skeleton_type);
        SkeletonsCreated = (SkeletonsCreated * 2 + 2) / 3;
        added = ArmyGroups[side]->Add(skeleton_type, SkeletonsCreated, -1);
    }
    if (!added)
        SkeletonsCreated = 0;
}

VA(0x00469fe0, 0x88)
DC_ADDRESS(0x063648, 0xbc)
MAC_ADDRESS(0x0767f0, 0xf0)
OD_ADDRESS(0x4bcfb0, 0xde)
DC_LOC(4863, 13)
void combatManager::LearnSpellFromEagleEye(int side)
{
    for (std::set<SpellID>::iterator x = EagleEyeSpellLearned[side].begin();
         x != EagleEyeSpellLearned[side].end(); x++) {
        SpellID spell = *x;
        if (Heroes[side]->IsWieldingArtifact(eArtifactSpellbook)
            && akSpellTraits[spell].m_level
                <= Heroes[side]->SSLevel[eSecSkillWisdom] + 2)
            Heroes[side]->AddSpell(spell);
    }
}

// DC owns both artifact loops and their local artifact copies. Lines
// 4900/4922 call hero::get_artifact/get_backpack; lines 4914/4936 call
// vector::push_back.
VA(0x0046a070, 0x2D3)
DC_ADDRESS(0x063704, 0x188)
MAC_ADDRESS(0x0768f0, 0x1a4)
DC_LOC(4886, 53)
void combatManager::LootDeadHero(int side,
                                 std::vector<type_artifact>& looted_artifacts)
{
    if (gbRetreatWin || gbSurrenderWin || !Heroes[1 - side])
        return;
    hero* winningHero = Heroes[side];
    hero* dead = Heroes[1 - side];
    for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
        // Complete walks 19 equipped ordinals; getArtifact retains DC's TArtifactSlot argument (Hero.h:18 positions).
        type_artifact artifact = dead->get_artifact(static_cast<TArtifactSlot>(slot) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
        if (artifact.type != eArtifactNone
            && artifact.type != eArtifactHolyGrail
            && artifact.type != eArtifactSpellbook
            && artifact.type != eArtifactCatapult
            && artifact.type != eArtifactBallista
            && artifact.type != eArtifactAmmoCart
            && artifact.type != eArtifactFirstAidTent) {
            if (!winningHero->GiveArtifact(artifact, true, false))
                return;
            dead->remove_artifact(TArtifactSlot(slot));
            looted_artifacts.push_back(artifact);
        }
    }
    for (int index = HERO_BACKPACK_CAPACITY - 1; index >= 0; index--) {
        type_artifact artifact = dead->get_backpack(index);
        if (artifact.type != eArtifactNone
            && artifact.type != eArtifactHolyGrail
            && artifact.type != eArtifactSpellbook
            && artifact.type != eArtifactCatapult
            && artifact.type != eArtifactBallista
            && artifact.type != eArtifactAmmoCart
            && artifact.type != eArtifactFirstAidTent) {
            if (!winningHero->GiveArtifact(artifact, true, false))
                return;
            dead->remove_backpack_artifact(index);
            looted_artifacts.push_back(artifact);
        }
    }
}

VA(0x0046a350, 0x10C)
DC_ADDRESS(0x06388c, 0x74)
MAC_ADDRESS(0x076a94, 0xdc)
DC_LOC(4948, 18)
void combatManager::CalculateGainedExperience(int side, int* experience_gained)
{
    int total = ExperienceValueOfStack(1 - side);
    if (gbRetreatWin || gbSurrenderWin)
        total -= 500;
    if (combatTown && side == 0)
        total += 500;
    if (Heroes[side])
        total = static_cast<int>(
            total * Heroes[side]->GetExperienceBonusFactor());
    *experience_gained = total;
}

VA(0x0046a460, 0x39)
MAC_ADDRESS(0x076b70, 0x58)
void combatManager::markTowerForEffect(const army* tower)
{
    int hex = tower->gridIndex;
    switch (hex) {
    case LOWER_TOWER_DRAW_GRIDINDEX:
        bArcherEffect[eArcherLowerTower] = 1;
        break;
    case MAIN_BUILDING_GRIDINDEX:
        bArcherEffect[eArcherMainBuilding] = 1;
        break;
    case UPPER_TOWER_GRIDINDEX:
        bArcherEffect[eArcherUpperTower] = 1;
        break;
    }
}

// DC4970/4973 return the tutorial/local policy before the two player
// references at 4976, with explicit true/false returns.
VA(0x0046a4a0, 0x71)
DC_ADDRESS(0x063900, 0xc4)
MAC_ADDRESS(0x076bc8, 0xac)
OD_ADDRESS(0x4bd420, 0xbb)
DC_LOC(4969, 11)
bool combatManager::IsQuickCombat() const
{
    if (gpGame->is_tutorial)
        return false;
    if (!gbRemoteOn || !IsHuman[0] || !IsHuman[1])
        return gConfig.QuickCombat != 0;

    const playerData& firstPlayer = gpGame->player[iPlayer[0]];
    const playerData& secondPlayer = gpGame->player[iPlayer[1]];
    if (firstPlayer.quickCombat && secondPlayer.quickCombat)
        return true;
    return false;
}

// Evidence: init_move fits the SoD 3.1 jump table as protected, one of eight
// protected retry fits (about one such fit is expected by chance); public,
// it does not fit.
VA(0x0046a520, 0x44)
MAC_ADDRESS(0x076c74, 0x7c)
void combatManager::init_move(army* stack)
{
    memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
    int hex = stack->gridIndex;
    m_obstacleAttackVisited[hex] = 1;
    if (!stack->Is(creatureDoubleWide))
        return;
    hex = stack->get_second_grid_index();
    m_obstacleAttackVisited[hex] = 1;
}

// Complete manager interface is inferred: the original bool army wrapper
// forwards its result unchanged in retail, and this body returns only 0/1.
VA(0x0046a570, 0xE0)
MAC_ADDRESS(0x076cf0, 0x15c)
bool combatManager::check_obstacle_attacks(army* thisArmy, bool isWalking)
{
    bool attacked = false;
    bool moatAttacked = false;
    int hex = thisArmy->gridIndex;

    if (!m_obstacleAttackVisited[hex]) {
        m_obstacleAttackVisited[hex] = 1;
        if (check_fire_wall(hex, thisArmy, isWalking))
            attacked = true;
        if (check_landmine(hex, thisArmy, isWalking))
            attacked = true;
        if (check_moat_damage(hex, thisArmy, isWalking)) {
            attacked = true;
            moatAttacked = true;
        }
    }

    if (thisArmy->Is(creatureDoubleWide)) {
        int secondHex = thisArmy->get_second_grid_index();
        if (!m_obstacleAttackVisited[secondHex]) {
            m_obstacleAttackVisited[secondHex] = 1;
            if (check_fire_wall(secondHex, thisArmy, isWalking))
                attacked = true;
            if (check_landmine(secondHex, thisArmy, isWalking))
                attacked = true;
            if (!moatAttacked
                    && check_moat_damage(secondHex, thisArmy, isWalking))
                attacked = true;
        }
    }
    return attacked;
}

VA_COMPGEN(0x0046aeb0, 0x2E4, VECTOR_INSERT_COUNT, TObstacle)

VA_COMPGEN(0x0046b1a0, 0x3B, VECTOR_UCOPY, TObstacle)

VA_COMPGEN(0x0046b1e0, 0x31, VECTOR_UFILL, TObstacle)

VA_COMPGEN(0x0046A680, 0xBE, CLASS_CTOR, set)

// erase(iterator, iterator) - the range form.
VA_COMPGEN(0x0046a740, 0x121, TREE_ERASE_RANGE, SpellID_set)

// erase(iterator) - the single-iterator form.
VA_COMPGEN(0x0046a870, 0x50F, TREE_ERASE_ITERATOR, SpellID_set)

VA_COMPGEN(0x0046ad80, 0x7E, TREE_ERASE, SpellID_set)

VA_COMPGEN(0x0046ae00, 0xA3, TREE_CONST_ITERATOR_INC, SpellID_set)
