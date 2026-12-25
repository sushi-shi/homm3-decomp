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

// One hex per grid row. The Fortress moat extends one more hex toward
// the attackers, to the left of the usual moat.
//
// Even rows sit half a hex to the right. Each moat hex is the one left
// of its row's wall hex. In a siege every wall hex starts blocked, and
// a fallen wall section reopens its W. InCastle counts the wall hex and
// the hexes right of it, LeftOfMoat the hexes left of m.
//
//   row  col    7   8   9  10  11  12  13
//     0           .   .   .   o   m   #   .
//     1         .   .   .   o   m   W   .
//     2           .   .   o   m   #   .   .
//     3         .   .   o   m   #   .   .
//     4           .   o   m   W   .   .   .
//     5         .   .   o   m   G   .   .
//     6           .   o   m   #   .   .   .
//     7         .   .   o   m   W   .   .
//     8           .   .   o   m   #   .   .
//     9         .   .   .   o   m   #   .
//    10           .   .   .   o   m   W   .
//
//   o moat2Cell (Fortress only)   m moatCell
//   # wallCell                    W wallCell a wall section reopens
//   G the gate, hex 96
DATA(0x0063bce8) const unsigned char combatManager::moatCell[COMBAT_GRID_ROW_COUNT] = {
    11, 28, 44, 61, 77, COMBAT_HEX_GATE_MOAT, 111, 129, 146, 164, 181
};
DATA(0x0063bcf4) const unsigned char combatManager::moat2Cell[COMBAT_GRID_ROW_COUNT] = {
    10, 27, 43, 60, 76, COMBAT_HEX_OUTER_MOAT, 110, 128, 145, 163, 180
};
DATA(0x0063bd00) const unsigned char combatManager::wallCell[COMBAT_GRID_ROW_COUNT] = {
    12, 29, 45, 62, 78, DOOR_GRIDINDEX, 112, 130, 147, 165, 182
};
// Dead in retail (never read; confirmed in Complete):
// First visible hex of each row.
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
// Where a shot at each wall target lands on the screen, by table index,
// at 11 pixels per column. The gate is the point nearest the attackers
// and the keep stands behind the wall.
//
//   y  48          0
//   y 128        1
//   y 212    2                     7
//   y 296  3
//   y 380    4
//   y 506          5   6
//   x      498                     762
//
//   0 upper tower  2 mid upper wall  4 mid lower wall  6 lower tower
//   1 upper wall   3 gate            5 lower wall      7 keep
DATA(0x0063be60) const combatManager::TWallTarget combatManager::wallTargets[kNumWallTargets] = {
    { combatManager::UPPER_TOWER_GRIDINDEX, -1, 586, 48, eWallSectionUpperTower },
    { 29, 1, 564, 128, eWallSectionUpperWall },
    { 62, 4, 520, 212, eWallSectionMidUpperWall },
    { combatManager::DOOR_GRIDINDEX, combatManager::DRAWBRIDGE_HEX_Y, 498, 296, eWallSectionGate },
    { 130, 7, 520, 380, eWallSectionMidLowerWall },
    { 182, 10, 586, 506, eWallSectionLowerWall },
    { 183, -1, 630, 506, eWallSectionLowerTower },
    { combatManager::MAIN_BUILDING_GRIDINDEX, -1, 762, 212, eWallSectionMainBuilding }
};
// Dead in retail (never read; SoD 3.1 /Od 0x4b3ec0, confirmed in Complete):
// SetupCombat saves the incoming seed but seeds the obstacle generator
// from the map coordinates.
//
// Evidence: In Complete the seed separates the obstacle names from
// the wall names in .data.
DATA(0x0066d840) int giSeed = 1;
// The art and its screen coordinates are fixed. walls.txt supplies the
// section names and hit points.
//
// The third field tells DrawFrame when to draw a section. It draws the
// upper tower before the first row and the lower tower after the last.
// The keep uses hex 135 (row 7, column 16) in the normal sweep. The
// door, moat and back wall are drawn separately.
DATA(0x0066d848) combatManager::TWallTraits combatManager::akWallTraits[kNumTownTypes][combatManager::kNumWallSections] = {
    { // Castle
        { 400, 276, INVALID_HEX_INDEX, { "SgCsDrw3.pcx", "SgCsDrw2.pcx", "SgCsDrw1.pcx" } },
        { 400, 276, INVALID_HEX_INDEX, { NULL, "SgCsDrwC.pcx" } },
        { 410,  90, INVALID_HEX_INDEX, { "SgCsMoat.pcx" } },
        { 403,  80, INVALID_HEX_INDEX, { "SgCsMlip.pcx" } },
        { 600,  49, INVALID_HEX_INDEX, { "SgCsTpWl.pcx" } },
        { 569,  35, UPPER_TOWER_GRIDINDEX,
            { "SgCsTw22.pcx", "SgCsTw21.pcx", "SgCsTw21.pcx", "SgCsTw21.pcx", "SgCsTw21.pcx" } },
        { 524,  32, 45,
            { NULL, "SgCsWa62.pcx", "SgCsWa61.pcx", "SgCsWa61.pcx", "SgCsWa61.pcx" } },
        { 489,  79, 62, { "SgCsWa5.pcx" } },
        { 470, 127, 78,
            { NULL, "SgCsWa42.pcx", "SgCsWa41.pcx", "SgCsWa41.pcx", "SgCsWa41.pcx" } },
        { 477, 238, 112,
            { "SgCsArch.pcx", "SgCsArch.pcx", "SgCsArch.pcx", "SgCsArch.pcx", "SgCsArch.pcx" } },
        { 469, 291, 130,
            { NULL, "SgCsWa32.pcx", "SgCsWa31.pcx", "SgCsWa31.pcx", "SgCsWa31.pcx" } },
        { 512, 347, 165, { "SgCsWa2.pcx" } },
        { 528, 350, 182,
            { NULL, "SgCsWa12.pcx", "SgCsWa11.pcx", "SgCsWa11.pcx", "SgCsWa11.pcx" } },
        { 602, 500, LOWER_TOWER_DRAW_GRIDINDEX,
            { "SgCsTw12.pcx", "SgCsTw11.pcx", "SgCsTw11.pcx", "SgCsTw11.pcx", "SgCsTw11.pcx" } },
        { 720, 158, 135,
            { "SgCsMan2.pcx", "SgCsMan1.pcx", "SgCsMan1.pcx", "SgCsMan1.pcx", "SgCsMan1.pcx" } },
        { 720, 158, 135, { NULL, "SgCsManC.pcx" } },
        { 602, 500, LOWER_TOWER_DRAW_GRIDINDEX, { NULL, "SgCsTw1C.pcx" } },
        { 557,  24, UPPER_TOWER_GRIDINDEX, { NULL, "SgCsTw2C.pcx" } }
    },
    { // Rampart
        { 404, 271, INVALID_HEX_INDEX, { "SgRmDrw3.pcx", "SgRmDrw2.pcx", "SgRmDrw1.pcx" } },
        { 404, 271, INVALID_HEX_INDEX, { NULL, "SgRmDrwC.pcx" } },
        { 410,  77, INVALID_HEX_INDEX, { "SgRmMoat.pcx" } },
        { 410,  97, INVALID_HEX_INDEX, { "SgRmMlip.pcx" } },
        { 608,  46, INVALID_HEX_INDEX, { "SgRmTpW1.pcx" } },
        { 565,  31, UPPER_TOWER_GRIDINDEX,
            { "SgRmTw22.pcx", "SgRmTw21.pcx", "SgRmTw21.pcx", "SgRmTw21.pcx", "SgRmTw21.pcx" } },
        { 530,  57, 45,
            { NULL, "SgRmWa62.pcx", "SgRmWa61.pcx", "SgRmWa61.pcx", "SgRmWa61.pcx" } },
        { 492, 103, 62, { "SgRmWa5.pcx" } },
        { 469, 186, 78,
            { NULL, "SgRmWa42.pcx", "SgRmWa41.pcx", "SgRmWa41.pcx", "SgRmWa41.pcx" } },
        { 460, 220, 112,
            { "SgRmArch.pcx", "SgRmArch.pcx", "SgRmArch.pcx", "SgRmArch.pcx", "SgRmArch.pcx" } },
        { 469, 309, 130,
            { NULL, "SgRmWa32.pcx", "SgRmWa31.pcx", "SgRmWa31.pcx", "SgRmWa31.pcx" } },
        { 510, 364, 165, { "SgRmWa2.pcx" } },
        { 549, 451, 182,
            { NULL, "SgRmWa12.pcx", "SgRmWa11.pcx", "SgRmWa11.pcx", "SgRmWa11.pcx" } },
        { 594, 511, LOWER_TOWER_DRAW_GRIDINDEX,
            { "SgRmTw12.pcx", "SgRmTw11.pcx", "SgRmTw11.pcx", "SgRmTw11.pcx", "SgRmTw11.pcx" } },
        { 724, 189, 135,
            { "SgRmMan2.pcx", "SgRmMan1.pcx", "SgRmMan1.pcx", "SgRmMan1.pcx", "SgRmMan1.pcx" } },
        { 724, 189, 135, { NULL, "SgRmManC.pcx" } },
        { 594, 511, LOWER_TOWER_DRAW_GRIDINDEX, { NULL, "SgRmTw1C.pcx" } },
        { 566,  31, UPPER_TOWER_GRIDINDEX, { NULL, "SgRmTw2C.pcx" } }
    },
    { // Tower
        { 401, 253, INVALID_HEX_INDEX, { "SgTwDrw3.pcx", "SgTwDrw2.pcx", "SgTwDrw1.pcx" } },
        { 401, 253, INVALID_HEX_INDEX, { NULL, "SgTwDrwC.pcx" } },
        { 410,  90, INVALID_HEX_INDEX, { NULL } },
        { 403,  80, INVALID_HEX_INDEX, { NULL } },
        { 615,  57, INVALID_HEX_INDEX, { "SgTwTpWl.pcx" } },
        { 580,  36, UPPER_TOWER_GRIDINDEX,
            { "SgTwTw22.pcx", "SgTwTw21.pcx", "SgTwTw21.pcx", "SgTwTw21.pcx", "SgTwTw21.pcx" } },
        { 547,  66, 45,
            { NULL, "SgTwWa62.pcx", "SgTwWa61.pcx", "SgTwWa61.pcx", "SgTwWa61.pcx" } },
        { 514,  79, 62, { "SgTwWa5.pcx" } },
        { 488, 190, 78,
            { NULL, "SgTwWa42.pcx", "SgTwWa41.pcx", "SgTwWa41.pcx", "SgTwWa41.pcx" } },
        { 471, 187, 112,
            { "SgTwArch.pcx", "SgTwArch.pcx", "SgTwArch.pcx", "SgTwArch.pcx", "SgTwArch.pcx" } },
        { 475, 298, 130,
            { NULL, "SgTwWa32.pcx", "SgTwWa31.pcx", "SgTwWa31.pcx", "SgTwWa31.pcx" } },
        { 517, 365, 165, { "SgTwWa2.pcx" } },
        { 547, 452, 182,
            { NULL, "SgTwWa12.pcx", "SgTwWa11.pcx", "SgTwWa11.pcx", "SgTwWa11.pcx" } },
        { 592, 516, LOWER_TOWER_DRAW_GRIDINDEX,
            { "SgTwTw12.pcx", "SgTwTw11.pcx", "SgTwTw11.pcx", "SgTwTw11.pcx", "SgTwTw11.pcx" } },
        { 726, 148, 135,
            { "SgTwMan2.pcx", "SgTwMan1.pcx", "SgTwMan1.pcx", "SgTwMan1.pcx", "SgTwMan1.pcx" } },
        { 726, 148, 135, { NULL, "SgTwManC.pcx" } },
        { 592, 516, LOWER_TOWER_DRAW_GRIDINDEX, { NULL, "SgTwTw1C.pcx" } },
        { 580,  36, UPPER_TOWER_GRIDINDEX, { NULL, "SgTwTw2C.pcx" } }
    },
    { // Inferno
        { 409, 254, INVALID_HEX_INDEX, { "SgInDrw3.pcx", "SgInDrw2.pcx", "SgInDrw1.pcx" } },
        { 409, 254, INVALID_HEX_INDEX, { NULL, "SgInDrwC.pcx" } },
        { 403,  68, INVALID_HEX_INDEX, { "SgInMoat.pcx" } },
        { 403,  68, INVALID_HEX_INDEX, { "SgInMlip.pcx" } },
        { 606,  52, INVALID_HEX_INDEX, { "SgInTpWl.pcx" } },
        { 569,  27, UPPER_TOWER_GRIDINDEX,
            { "SgInTw22.pcx", "SgInTw21.pcx", "SgInTw21.pcx", "SgInTw21.pcx", "SgInTw21.pcx" } },
        { 532,  71, 45,
            { NULL, "SgInWa62.pcx", "SgInWa61.pcx", "SgInWa61.pcx", "SgInWa61.pcx" } },
        { 502,  92, 62, { "SgInWa5.pcx" } },
        { 480, 151, 78,
            { NULL, "SgInWa42.pcx", "SgInWa41.pcx", "SgInWa41.pcx", "SgInWa41.pcx" } },
        { 477, 221, 112,
            { "SgInArch.pcx", "SgInArch.pcx", "SgInArch.pcx", "SgInArch.pcx", "SgInArch.pcx" } },
        { 485, 316, 130,
            { NULL, "SgInWa32.pcx", "SgInWa31.pcx", "SgInWa31.pcx", "SgInWa31.pcx" } },
        { 522, 376, 165, { "SgInWa2.pcx" } },
        { 561, 451, 182,
            { NULL, "SgInWa12.pcx", "SgInWa11.pcx", "SgInWa11.pcx", "SgInWa11.pcx" } },
        { 595, 514, LOWER_TOWER_DRAW_GRIDINDEX,
            { "SgInTw12.pcx", "SgInTw11.pcx", "SgInTw11.pcx", "SgInTw11.pcx", "SgInTw11.pcx" } },
        { 730, 179, 135,
            { "SgInMan2.pcx", "SgInMan1.pcx", "SgInMan1.pcx", "SgInMan1.pcx", "SgInMan1.pcx" } },
        { 730, 179, 135, { NULL, "SgInManC.pcx" } },
        { 595, 514, LOWER_TOWER_DRAW_GRIDINDEX, { NULL, "SgInTw1C.pcx" } },
        { 569,  27, UPPER_TOWER_GRIDINDEX, { NULL, "SgInTw2C.pcx" } }
    },
    { // Necropolis
        { 402, 262, INVALID_HEX_INDEX, { "SgNcDrw3.pcx", "SgNcDrw2.pcx", "SgNcDrw1.pcx" } },
        { 402, 262, INVALID_HEX_INDEX, { NULL, "SgNcDrwC.pcx" } },
        { 406,  77, INVALID_HEX_INDEX, { "SgNcMoat.pcx" } },
        { 474, 109, INVALID_HEX_INDEX, { "SgNcMlip.pcx" } },
        { 604,  58, INVALID_HEX_INDEX, { "SgNcTpW1.pcx" } },
        { 561,  26, UPPER_TOWER_GRIDINDEX,
            { "SgNcTw22.pcx", "SgNcTw21.pcx", "SgNcTw21.pcx", "SgNcTw21.pcx", "SgNcTw21.pcx" } },
        { 543,  66, 45,
            { NULL, "SgNcWa62.pcx", "SgNcWa61.pcx", "SgNcWa61.pcx", "SgNcWa61.pcx" } },
        { 504,  97, 62, { "SgNcWa5.pcx" } },
        { 487, 164, 78,
            { NULL, "SgNcWa42.pcx", "SgNcWa41.pcx", "SgNcWa41.pcx", "SgNcWa41.pcx" } },
        { 474, 240, 112,
            { "SgNcArch.pcx", "SgNcArch.pcx", "SgNcArch.pcx", "SgNcArch.pcx", "SgNcArch.pcx" } },
        { 478, 323, 130,
            { NULL, "SgNcWa32.pcx", "SgNcWa31.pcx", "SgNcWa31.pcx", "SgNcWa31.pcx" } },
        { 509, 372, 165, { "SgNcWa2.pcx" } },
        { 536, 445, 182,
            { NULL, "SgNcWa12.pcx", "SgNcWa11.pcx", "SgNcWa11.pcx", "SgNcWa11.pcx" } },
        { 592, 512, LOWER_TOWER_DRAW_GRIDINDEX,
            { "SgNcTw12.pcx", "SgNcTw11.pcx", "SgNcTw11.pcx", "SgNcTw11.pcx", "SgNcTw11.pcx" } },
        { 730, 164, 135,
            { "SgNcMan2.pcx", "SgNcMan1.pcx", "SgNcMan1.pcx", "SgNcMan1.pcx", "SgNcMan1.pcx" } },
        { 730, 164, 135, { NULL, "SgNcManC.pcx" } },
        { 592, 512, LOWER_TOWER_DRAW_GRIDINDEX, { NULL, "SgNcTw1C.pcx" } },
        { 561,  26, UPPER_TOWER_GRIDINDEX, { NULL, "SgNcTw2C.pcx" } }
    },
    { // Dungeon
        { 396, 260, INVALID_HEX_INDEX, { "SgDnDrw3.pcx", "SgDnDrw2.pcx", "SgDnDrw1.pcx" } },
        { 396, 260, INVALID_HEX_INDEX, { NULL, "SgDnDrwC.pcx" } },
        { 283,  94, INVALID_HEX_INDEX, { "SgDnMoat.pcx" } },
        { 283,  94, INVALID_HEX_INDEX, { "SgDnMlip.pcx" } },
        { 608,  50, INVALID_HEX_INDEX, { "SgDnTpW1.pcx" } },
        { 565,  15, UPPER_TOWER_GRIDINDEX,
            { "SgDnTw22.pcx", "SgDnTw21.pcx", "SgDnTw21.pcx", "SgDnTw21.pcx", "SgDnTw21.pcx" } },
        { 523,  56, 45,
            { NULL, "SgDnWa62.pcx", "SgDnWa61.pcx", "SgDnWa61.pcx", "SgDnWa61.pcx" } },
        { 494,  53, 62, { "SgDnWa5.pcx" } },
        { 477, 180, 78,
            { NULL, "SgDnWa42.pcx", "SgDnWa41.pcx", "SgDnWa41.pcx", "SgDnWa41.pcx" } },
        { 471, 164, 112,
            { "SgDnArch.pcx", "SgDnArch.pcx", "SgDnArch.pcx", "SgDnArch.pcx", "SgDnArch.pcx" } },
        { 471, 296, 130,
            { NULL, "SgDnWa32.pcx", "SgDnWa31.pcx", "SgDnWa31.pcx", "SgDnWa31.pcx" } },
        { 522, 305, 165, { "SgDnWa2.pcx" } },
        { 559, 448, 182,
            { NULL, "SgDnWa12.pcx", "SgDnWa11.pcx", "SgDnWa11.pcx", "SgDnWa11.pcx" } },
        { 600, 495, LOWER_TOWER_DRAW_GRIDINDEX,
            { "SgDnTw12.pcx", "SgDnTw11.pcx", "SgDnTw11.pcx", "SgDnTw11.pcx", "SgDnTw11.pcx" } },
        { 732, 162, 135,
            { "SgDnMan2.pcx", "SgDnMan1.pcx", "SgDnMan1.pcx", "SgDnMan1.pcx", "SgDnMan1.pcx" } },
        { 732, 162, 135, { NULL, "SgDnManC.pcx" } },
        { 600, 495, LOWER_TOWER_DRAW_GRIDINDEX, { NULL, "SgDnTw1C.pcx" } },
        { 565,  15, UPPER_TOWER_GRIDINDEX, { NULL, "SgDnTw2C.pcx" } }
    },
    { // Stronghold
        { 408, 267, INVALID_HEX_INDEX, { "SgStDrw3.pcx", "SgStDrw2.pcx", "SgStDrw1.pcx" } },
        { 408, 267, INVALID_HEX_INDEX, { NULL, "SgStDrwC.pcx" } },
        { 410,  90, INVALID_HEX_INDEX, { "SgStMoat.pcx" } },
        { 410,  91, INVALID_HEX_INDEX, { "SgStMlip.pcx" } },
        { 617,  62, INVALID_HEX_INDEX, { "SgStTpW1.pcx" } },
        { 568,  30, UPPER_TOWER_GRIDINDEX,
            { "SgStTw22.pcx", "SgStTw21.pcx", "SgStTw21.pcx", "SgStTw21.pcx", "SgStTw21.pcx" } },
        { 534,  69, 45,
            { NULL, "SgStWa62.pcx", "SgStWa61.pcx", "SgStWa61.pcx", "SgStWa61.pcx" } },
        { 499, 107, 62, { "SgStWa5.pcx" } },
        { 476, 189, 78,
            { NULL, "SgStWa42.pcx", "SgStWa41.pcx", "SgStWa41.pcx", "SgStWa41.pcx" } },
        { 478, 235, 112,
            { "SgStArch.pcx", "SgStArch.pcx", "SgStArch.pcx", "SgStArch.pcx", "SgStArch.pcx" } },
        { 483, 304, 130,
            { NULL, "SgStWa32.pcx", "SgStWa31.pcx", "SgStWa31.pcx", "SgStWa31.pcx" } },
        { 511, 380, 165, { "SgStWa2.pcx" } },
        { 553, 440, 182,
            { NULL, "SgStWa12.pcx", "SgStWa11.pcx", "SgStWa11.pcx", "SgStWa11.pcx" } },
        { 586, 508, LOWER_TOWER_DRAW_GRIDINDEX,
            { "SgStTw12.pcx", "SgStTw11.pcx", "SgStTw11.pcx", "SgStTw11.pcx", "SgStTw11.pcx" } },
        { 731, 168, 135,
            { "SgStMan2.pcx", "SgStMan1.pcx", "SgStMan1.pcx", "SgStMan1.pcx", "SgStMan1.pcx" } },
        { 731, 168, 135, { NULL, "SgStManC.pcx" } },
        { 586, 508, LOWER_TOWER_DRAW_GRIDINDEX, { NULL, "SgStTw1C.pcx" } },
        { 568,  30, UPPER_TOWER_GRIDINDEX, { NULL, "SgStTw2C.pcx" } }
    },
    { // Fortress
        { 393, 253, INVALID_HEX_INDEX, { "SgFrDrw3.pcx", "SgFrDrw2.pcx", "SgFrDrw1.pcx" } },
        { 393, 253, INVALID_HEX_INDEX, { NULL, "SgFrDrwC.pcx" } },
        { 383,  95, INVALID_HEX_INDEX, { "SgFrMoat.pcx" } },
        { 376,  70, INVALID_HEX_INDEX, { "SgFrMlip.pcx" } },
        { 599,  62, INVALID_HEX_INDEX, { "SgFrTpWl.pcx" } },
        { 548,  27, UPPER_TOWER_GRIDINDEX,
            { "SgFrTw22.pcx", "SgFrTw21.pcx", "SgFrTw21.pcx", "SgFrTw21.pcx", "SgFrTw21.pcx" } },
        { 526,  80, 45,
            { NULL, "SgFrWa62.pcx", "SgFrWa61.pcx", "SgFrWa61.pcx", "SgFrWa61.pcx" } },
        { 508, 130, 62, { "SgFrWa5.pcx" } },
        { 498, 184, 78,
            { NULL, "SgFrWa42.pcx", "SgFrWa41.pcx", "SgFrWa41.pcx", "SgFrWa41.pcx" } },
        { 483, 236, 112,
            { "SgFrArch.pcx", "SgFrArch.pcx", "SgFrArch.pcx", "SgFrArch.pcx", "SgFrArch.pcx" } },
        { 487, 306, 130,
            { NULL, "SgFrWa32.pcx", "SgFrWa31.pcx", "SgFrWa31.pcx", "SgFrWa31.pcx" } },
        { 522, 382, 165, { "SgFrWa2.pcx" } },
        { 546, 441, 182,
            { NULL, "SgFrWa12.pcx", "SgFrWa11.pcx", "SgFrWa11.pcx", "SgFrWa11.pcx" } },
        { 599, 505, LOWER_TOWER_DRAW_GRIDINDEX,
            { "SgFrTw12.pcx", "SgFrTw11.pcx", "SgFrTw11.pcx", "SgFrTw11.pcx", "SgFrTw11.pcx" } },
        { 721, 178, 135,
            { "SgFrMan2.pcx", "SgFrMan1.pcx", "SgFrMan1.pcx", "SgFrMan1.pcx", "SgFrMan1.pcx" } },
        { 721, 178, 135, { NULL, "SgFrManC.pcx" } },
        { 599, 505, LOWER_TOWER_DRAW_GRIDINDEX, { NULL, "SgFrTw1C.pcx" } },
        { 548,  27, UPPER_TOWER_GRIDINDEX, { NULL, "SgFrTw2C.pcx" } }
    },
    { // Conflux
        { 409, 254, INVALID_HEX_INDEX, { "SgElDrw3.pcx", "SgElDrw2.pcx", "SgElDrw1.pcx" } },
        { 409, 254, INVALID_HEX_INDEX, { NULL, "SgElDrwC.pcx" } },
        { 407,  80, INVALID_HEX_INDEX, { "SgElMoat.pcx" } },
        { 407,  80, INVALID_HEX_INDEX, { "SgElMlip.pcx" } },
        { 600,  50, INVALID_HEX_INDEX, { "SgElTpWl.pcx" } },
        { 576,  28, UPPER_TOWER_GRIDINDEX,
            { "SgElTw22.pcx", "SgElTw21.pcx", "SgElTw21.pcx", "SgElTw22.pcx" } },
        { 521,  41, 45, { NULL, "SgElWa62.pcx", "SgElWa61.pcx", "SgElWa61.pcx" } },
        { 490,  97, 62, { "SgElWa5.pcx" } },
        { 471, 147, 78, { NULL, "SgElWa42.pcx", "SgElWa41.pcx", "SgElWa41.pcx" } },
        { 486, 232, 112,
            { "SgElArch.pcx", "SgElArch.pcx", "SgElArch.pcx", "SgElArch.pcx" } },
        { 468, 299, 130, { NULL, "SgElWa32.pcx", "SgElWa31.pcx", "SgElWa31.pcx" } },
        { 509, 346, 165, { "SgElWa2.pcx" } },
        { 509, 346, 182, { NULL, "SgElWa12.pcx", "SgElWa11.pcx", "SgElWa11.pcx" } },
        { 608, 505, LOWER_TOWER_DRAW_GRIDINDEX,
            { "SgElTw12.pcx", "SgElTw11.pcx", "SgElTw11.pcx", "SGElTw11.pcx" } },
        { 736, 159, 135,
            { "SgElMan2.pcx", "SgElMan1.pcx", "SgElMan1.pcx", "SgElMan1.pcx" } },
        { 736, 159, 135, { NULL, "SgElManC.pcx" } },
        { 608, 505, LOWER_TOWER_DRAW_GRIDINDEX, { NULL, "SgElTw1C.pcx" } },
        { 576,  28, UPPER_TOWER_GRIDINDEX, { NULL, "SgElTw2C.pcx" } }
    }
};

// A special battlefield selects the second mask instead of the first.
// Large obstacles use absolute grid indices terminated by INVALID_HEX_INDEX.
// The x and y coordinates place the background image in pixels.
DATA(0x0063bec0) const combatManager::SElevationOverlay combatManager::sElevationOverlay[] = {
    { 1 << eTerrainDirt, 0, 124, 254,
      { 80, 94, 95, 96, 97, 105, 106, 107, 108, 109, 110, INVALID_HEX_INDEX },
      "ObDtL04.pcx" },
    { 1 << eTerrainDirt, 0, 256, 254,
      { 73, 91, 108, 109, 110, 111, 112, 113, INVALID_HEX_INDEX },
      "ObDtL06.pcx" },
    { 1 << eTerrainDirt, 0, 168, 212,
      { 60, 61, 62, 63, 64, 72, 73, 74, 75, 76, 140, 141, 142, 143, 144, 145,
        146, 147, 148, 149, INVALID_HEX_INDEX }, "ObDtL10.pcx" },
    { 1 << eTerrainDirt, 0, 124, 254,
      { 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, INVALID_HEX_INDEX },
      "ObDtL02.pcx" },
    { 1 << eTerrainDirt, 0, 146, 254,
      { 76, 77, 78, 79, 80, 89, 90, 91, 92, 93, INVALID_HEX_INDEX },
      "ObDtL03.pcx" },
    { 1 << eTerrainGrass, 0, 173, 221,
      { 55, 56, 57, 58, 75, 76, 77, 95, 112, 113, 131, INVALID_HEX_INDEX },
      "ObGrL01.pcx" },
    { 1 << eTerrainGrass, 0, 180, 264,
      { 81, 91, 92, 93, 94, 95, 96, 97, 98, 106, 107, 123, INVALID_HEX_INDEX },
      "ObGrL02.pcx" },
    { 1 << eTerrainSnow, 0, 166, 255,
      { 76, 77, 78, 79, 91, 92, 93, 97, 98, 106, 107, 108, INVALID_HEX_INDEX },
      "ObSnL01.pcx" },
    { 1 << eTerrainSnow, 0, 302, 172,
      { 41, 42, 43, 58, 75, 92, 108, 126, 143, INVALID_HEX_INDEX },
      "ObSnL14.pcx" },
    { 1 << eTerrainSwamp, 0, 300, 170,
      { 40, 41, 58, 59, 74, 75, 92, 93, 109, 110, 111, 127, 128, 129, 130,
        INVALID_HEX_INDEX }, "ObSwL15.pcx" },
    { 1 << eTerrainSwamp, 0, 278, 171,
      { 43, 60, 61, 77, 93, 94, 95, 109, 110, 126, 127, INVALID_HEX_INDEX },
      "ObSwL14.pcx" },
    { 1 << eTerrainSwamp, 0, 256, 254,
      { 74, 75, 76, 77, 91, 92, 93, 94, 95, 109, 110, 111, 112, INVALID_HEX_INDEX },
      "ObSwL22.pcx" },
    { 1 << eTerrainLava, 0, 124, 254,
      { 77, 78, 79, 80, 81, 91, 92, 93, 94, 105, 106, 107, INVALID_HEX_INDEX },
      "ObLvL01.pcx" },
    { 1 << eTerrainLava, 0, 256, 128,
      { 43, 60, 61, 76, 77, 93, 109, 126, 127, 142, 143, INVALID_HEX_INDEX },
      "OBLvL02.pcx" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 186, 212,
      { 55, 72, 90, 107, 125, 126, 127, 128, 129, 130, 131, 132,
        INVALID_HEX_INDEX }, "ObRgL01.pcx" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 347, 174,
      { 41, 59, 76, 94, 111, 129, 143, 144, 145, INVALID_HEX_INDEX },
      "ObRgL02.pcx" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 294, 169,
      { 40, 41, 42, 43, 58, 75, 93, 110, 128, 145, INVALID_HEX_INDEX },
      "ObRgL03.pcx" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 165, 257,
      { 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 89, 105, INVALID_HEX_INDEX },
      "ObRgL04.pcx" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 208, 268,
      { 72, 73, 74, 75, 76, 77, 78, 79, 80, 90, 91, 92, 93, 94, 95, 96, 97,
        INVALID_HEX_INDEX }, "ObRgL05.pcx" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 252, 254,
      { 73, 74, 75, 76, 77, 78, 91, 92, 93, 94, INVALID_HEX_INDEX },
      "ObRgL06.pcx" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 278, 128,
      { 23, 40, 58, 75, 93, 110, 128, 145, 163, INVALID_HEX_INDEX },
      "ObRgL15.pcx" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 208, 268,
      { 72, 73, 74, 75, 76, 77, 78, 79, 80, 90, 91, 92, 93, 94, 95, 96, 97,
        INVALID_HEX_INDEX }, "ObRgL05.pcx" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 168, 212,
      { 73, 74, 75, 76, 77, 78, 79, 90, 91, 92, 93, 94, 95, 96, 97, 106, 107,
        108, 109, 110, 111, 112, INVALID_HEX_INDEX }, "ObRgL22.pcx" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 147, 264,
      { 72, 73, 74, 75, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98,
        INVALID_HEX_INDEX }, "ObBhL02.pcx" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 178, 262,
      { 71, 72, 73, 74, 75, 76, 77, 78, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98,
        INVALID_HEX_INDEX }, "ObBhL03.pcx" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 173, 257,
      { 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 89, 90, 105, 106,
        INVALID_HEX_INDEX }, "ObBhL05.pcx" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 241, 272,
      { 73, 91, 108, 109, 110, 111, 112, 113, INVALID_HEX_INDEX },
      "ObBhL06.pcx" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 261, 129,
      { 27, 28, 43, 44, 60, 61, 76, 77, 93, 94, 109, 110, 126, 127, 142, 143,
        159, INVALID_HEX_INDEX }, "ObBhL14.pcx" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 180, 154,
      { 22, 38, 39, 40, 44, 45, 46, 55, 56, 57, 62, 63, 123, 124, 125, 130, 131,
        140, 141, 146, 147, 148, INVALID_HEX_INDEX }, "ObBhL16.pcx" },
    { 0, 1 << MAGIC_TERRAIN_CLOVER_FIELD, 304, 264,
      { 76, 77, 92, 93, 94, 95, 109, 110, 111, INVALID_HEX_INDEX },
      "ObCFL00.pcx" },
    { 0, 1 << MAGIC_TERRAIN_LUCID_POOLS, 256, 257,
      { 76, 77, 78, 92, 93, 94, 107, 108, 109, INVALID_HEX_INDEX },
      "ObLPL00.pcx" },
    { 0, 1 << MAGIC_TERRAIN_FIERY_FIELDS, 257, 255,
      { 76, 77, 91, 92, 93, 94, 95, 108, 109, 110, 111, INVALID_HEX_INDEX },
      "ObFFL00.pcx" },
    { 0, 1 << MAGIC_TERRAIN_ROCKLANDS, 277, 218,
      { 60, 61, 75, 76, 77, 91, 92, 93, 94, 95, INVALID_HEX_INDEX },
      "ObRLL00.pcx" },
    { 0, 1 << MAGIC_TERRAIN_MAGIC_CLOUDS, 300, 214,
      { 59, 60, 74, 75, 76, 93, 94, 95, 111, 112, INVALID_HEX_INDEX },
      "ObMCL00.pcx" }
};

// Smaller obstacles use offsets from the chosen anchor. Only numSquares
// offsets count, even where ObBDT01 and ObSnS10 list extra values.
//
//    terrain, special terrain, height, width, numSquares, underlay, offsets, sprite
DATA(0x0063c7c8) const combatManager::TObstacleInfo combatManager::ObstacleInfo[] = {
    { 1 << eTerrainDirt, 0, 1, 2, 2, true, { 0, 1 }, "ObDino1.def" },
    { (1 << eTerrainDirt) | (1 << eTerrainSand)
          | (1 << eTerrainRough) | (1 << eTerrainSubterranean), 1 << MAGIC_TERRAIN_COAST,
      2, 3, 3, false, { 0, 1, 2 }, "ObDino2.def" },
    { 1 << eTerrainDirt, 0, 2, 4, 5, true, { 0, 1, -14, -15, -16 }, "ObDino3.def" },
    { (1 << eTerrainDirt) | (1 << eTerrainRough), 1 << MAGIC_TERRAIN_CURSED_GROUND,
      1, 2, 2, true, { 0, 1 }, "ObSkel1.def" },
    { (1 << eTerrainDirt)
          | (1 << eTerrainRough) | (1 << eTerrainSubterranean),
      (1 << MAGIC_TERRAIN_COAST) | (1 << MAGIC_TERRAIN_CURSED_GROUND),
      1, 2, 2, true, { 0, 1 }, "ObSkel2.def" },
    { 1 << eTerrainDirt, 0, 2, 4, 3, true, { 1, 2, 3, -14, -15, -16 }, "ObBDT01.def" },
    { 1 << eTerrainDirt, 0, 2, 3, 2, true, { -15, -16 }, "ObDRk01.def" },
    { 1 << eTerrainDirt, 0, 2, 2, 2, false, { 0, 1 }, "ObDRk02.def" },
    { 1 << eTerrainDirt, 0, 2, 2, 1, true, { -16 }, "ObDRk03.def" },
    { 1 << eTerrainDirt, 0, 2, 2, 2, false, { 0, 1 }, "ObDRk04.def" },
    { 1 << eTerrainDirt, 0, 2, 2, 2, false, { 0, 1 }, "ObDSh01.def" },
    { 1 << eTerrainDirt, 0, 1, 2, 2, false, { 0, 1 }, "ObDTF03.def" },
    { (1 << eTerrainDirt) | (1 << eTerrainRough), 1 << MAGIC_TERRAIN_CURSED_GROUND,
      3, 3, 4, false, { 0, 1, 2, 3 }, "ObDtS03.def" },
    { (1 << eTerrainDirt) | (1 << eTerrainRough), 1 << MAGIC_TERRAIN_CURSED_GROUND,
      2, 3, 3, true, { 1, 2, -15 }, "ObDtS04.def" },
    { (1 << eTerrainDirt) | (1 << eTerrainRough), 1 << MAGIC_TERRAIN_CURSED_GROUND,
      2, 3, 3, true, { 2, -15, -16 }, "ObDtS14.def" },
    { (1 << eTerrainDirt) | (1 << eTerrainRough), 1 << MAGIC_TERRAIN_CURSED_GROUND,
      3, 3, 3, true, { 1, -16, -33 }, "ObDtS15.def" },
    { 1 << eTerrainSand, 0, 4, 4, 6, true,
      { -15, -16, -32, -33, -48, -49 }, "ObDsM01.def" },
    { 1 << eTerrainSand, 0, 2, 3, 3, true, { 1, -15, -16 }, "ObDsS02.def" },
    { 1 << eTerrainSand, 0, 2, 4, 5, true, { 1, 2, 3, -15, -16 }, "ObDsS17.def" },
    { (1 << eTerrainGrass) | (1 << eTerrainSwamp), 0, 1, 2, 2, true,
      { 0, 1 }, "ObGLg01.def" },
    { (1 << eTerrainGrass) | (1 << eTerrainSwamp), 1 << MAGIC_TERRAIN_MAGIC_PLAINS,
      2, 2, 2, false, { 0, 1 }, "ObGRk01.def" },
    { (1 << eTerrainGrass) | (1 << eTerrainSwamp), 0, 1, 1, 1, true,
      { 0 }, "ObGSt01.def" },
    { 1 << eTerrainGrass, 1 << MAGIC_TERRAIN_MAGIC_PLAINS, 2, 6, 8, true,
      { 1, 2, 3, 4, -13, -14, -15, -16 }, "ObGrS01.def" },
    { 1 << eTerrainGrass, 0, 1, 7, 2, true, { 1, 2 }, "OBGrS02.def" },
    { 1 << eTerrainSnow, 0, 1, 3, 3, true, { 0, 1, 2 }, "ObSnS01.def" },
    { 1 << eTerrainSnow, 0, 1, 5, 4, true, { 1, 2, 3, 4 }, "ObSnS02.def" },
    { 1 << eTerrainSnow, 0, 3, 3, 3, true, { 0, -16, -33 }, "ObSnS03.def" },
    { 1 << eTerrainSnow, 0, 1, 3, 3, true, { 0, 1, 2 }, "ObSnS04.def" },
    { 1 << eTerrainSnow, 0, 1, 3, 1, true, { 1 }, "ObSnS05.def" },
    { 1 << eTerrainSnow, 0, 2, 3, 2, false, { 1, 2 }, "ObSnS06.def" },
    { 1 << eTerrainSnow, 0, 1, 2, 2, true, { 0, 1 }, "ObSnS07.def" },
    { 1 << eTerrainSnow, 0, 2, 3, 3, false, { 0, 1, 2 }, "ObSnS08.def" },
    { 1 << eTerrainSnow, 0, 2, 7, 8, true,
      { 2, 3, 4, 5, -13, -14, -15, -16 }, "ObSnS09.def" },
    { 1 << eTerrainSnow, 0, 5, 5, 7, true,
      { 3, -13, -14, -15, -33, -49, -66, -67 }, "ObSnS10.def" },
    { 1 << eTerrainSwamp, 0, 2, 2, 1, false, { 0 }, "ObSwS01.def" },
    { 1 << eTerrainSwamp, 0, 3, 8, 7, true,
      { -10, -11, -12, -13, -14, -15, -16 }, "ObSwS02.def" },
    { 1 << eTerrainSwamp, 0, 1, 2, 2, false, { 0, 1 }, "ObSwS03.def" },
    { 1 << eTerrainSwamp, 0, 1, 3, 3, false, { 0, 1, 2 }, "ObSwS04.def" },
    { 1 << eTerrainSwamp, 0, 4, 5, 8, true,
      { -13, -14, -15, -16, -30, -31, -32, -33 }, "ObSwS11b.def" },
    { 1 << eTerrainSwamp, 0, 3, 4, 6, true,
      { -16, -17, -31, -32, -33, -34 }, "ObSwS13a.def" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 2, 2, 3, true,
      { 0, 1, -16 }, "ObRgS01.def" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 3, 4, 5, true,
      { -14, -15, -16, -32, -33 }, "ObRgS02.def" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 2, 3, 4, true,
      { 1, 2, -15, -16 }, "ObRgS03.def" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 3, 3, 3, true,
      { -16, -32, -33 }, "ObRgS04.def" },
    { 1 << eTerrainRough, 1 << MAGIC_TERRAIN_CURSED_GROUND, 3, 3, 3, true,
      { -15, -16, -32 }, "ObRgS05.def" },
    { 1 << eTerrainSubterranean, 0, 3, 3, 5, false,
      { 0, 1, 2, -15, -16 }, "ObSuS01.def" },
    { 1 << eTerrainSubterranean, 0, 2, 3, 3, false, { 0, 1, 2 }, "ObSuS02.def" },
    { 1 << eTerrainSubterranean, 0, 3, 4, 7, false,
      { 0, 1, 2, 3, -14, -15, -16 }, "ObSuS11b.def" },
    { 1 << eTerrainLava, 0, 3, 4, 3, true, { -14, -32, -33 }, "ObLvS01.def" },
    { 1 << eTerrainLava, 0, 2, 4, 6, true, { 0, 1, 2, -14, -15, -16 }, "ObLvS02.def" },
    { 1 << eTerrainLava, 0, 3, 5, 7, true,
      { -13, -14, -15, -30, -31, -32, -33 }, "ObLvS03.def" },
    { 1 << eTerrainLava, 0, 2, 3, 3, false, { 0, 1, 2 }, "ObLvS04.def" },
    { 1 << eTerrainLava, 0, 4, 4, 6, true,
      { -14, -15, -32, -33, -49, -50 }, "ObLvS09.def" },
    { 1 << eTerrainLava, 0, 3, 5, 6, true,
      { -13, -14, -15, -16, -30, -31 }, "ObLvS17.def" },
    { 1 << eTerrainLava, 0, 3, 5, 7, true,
      { -13, -14, -15, -16, -31, -32, -33 }, "ObLvS22.def" },
    { 1 << eTerrainWater, 0, 3, 3, 3, true, { -15, -16, -33 }, "ObBtS04.def" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 2, 3, 3, true, { 1, -15, -16 }, "ObBhS02.def" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 2, 3, 3, false, { 0, 1, 2 }, "ObBhS03.def" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 2, 5, 6, true,
      { 1, 2, 3, -14, -15, -16 }, "ObBhS11a.def" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 2, 4, 4, true, { 1, 2, -14, -15 }, "ObBhS12b.def" },
    { 0, 1 << MAGIC_TERRAIN_COAST, 2, 2, 3, true, { 0, 1, -16 }, "ObBhS14b.def" },
    { 0, 1 << MAGIC_TERRAIN_HOLY_GROUND, 1, 1, 1, false, { 0 }, "ObHGs00.def" },
    { 0, 1 << MAGIC_TERRAIN_HOLY_GROUND, 1, 2, 2, false, { 0, 1 }, "ObHGs01.def" },
    { 0, 1 << MAGIC_TERRAIN_HOLY_GROUND, 3, 3, 1, false, { 1 }, "ObHGs02.def" },
    { 0, 1 << MAGIC_TERRAIN_HOLY_GROUND, 2, 3, 3, false, { 0, 1, 2 }, "ObHGs03.def" },
    { 0, 1 << MAGIC_TERRAIN_HOLY_GROUND, 3, 4, 4, false,
      { 0, 1, 2, 3 }, "ObHGs04.def" },
    { 0, 1 << MAGIC_TERRAIN_EVIL_FOG, 1, 1, 1, false, { 0 }, "ObEFs00.def" },
    { 0, 1 << MAGIC_TERRAIN_EVIL_FOG, 1, 2, 2, false, { 0, 1 }, "ObEFs01.def" },
    { 0, 1 << MAGIC_TERRAIN_EVIL_FOG, 2, 3, 3, false, { 0, 1, 2 }, "ObEFs02.def" },
    { 0, 1 << MAGIC_TERRAIN_EVIL_FOG, 2, 4, 2, false, { 1, 2 }, "ObEFs03.def" },
    { 0, 1 << MAGIC_TERRAIN_EVIL_FOG, 2, 6, 5, false,
      { 1, 2, 3, -12, -13 }, "ObEFs04.def" },
    { 0, 1 << MAGIC_TERRAIN_CLOVER_FIELD, 1, 1, 1, true, { 0 }, "ObCFs00.def" },
    { 0, 1 << MAGIC_TERRAIN_CLOVER_FIELD, 1, 3, 3, true, { 0, 1, 2 }, "ObCFs01.def" },
    { 0, 1 << MAGIC_TERRAIN_CLOVER_FIELD, 2, 3, 4, true,
      { 1, 2, -15, -16 }, "ObCFs02.def" },
    { 0, 1 << MAGIC_TERRAIN_CLOVER_FIELD, 2, 4, 6, true,
      { 0, 1, 2, -14, -15, -16 }, "ObCFs03.def" },
    { 0, 1 << MAGIC_TERRAIN_LUCID_POOLS, 1, 1, 1, true, { 0 }, "ObLPs00.def" },
    { 0, 1 << MAGIC_TERRAIN_LUCID_POOLS, 1, 2, 2, true, { 0, 1 }, "ObLPs01.def" },
    { 0, 1 << MAGIC_TERRAIN_LUCID_POOLS, 2, 3, 3, true,
      { 0, -15, -16 }, "ObLPs02.def" },
    { 0, 1 << MAGIC_TERRAIN_LUCID_POOLS, 2, 5, 7, true,
      { 1, 2, 3, -13, -14, -15, -16 }, "ObLPs03.def" },
    { 0, 1 << MAGIC_TERRAIN_FIERY_FIELDS, 1, 1, 1, false, { 0 }, "ObFFs00.def" },
    { 0, 1 << MAGIC_TERRAIN_FIERY_FIELDS, 1, 2, 2, false, { 0, 1 }, "ObFFs01.def" },
    { 0, 1 << MAGIC_TERRAIN_FIERY_FIELDS, 2, 3, 4, false,
      { 0, 1, 2, -15 }, "ObFFs02.def" },
    { 0, 1 << MAGIC_TERRAIN_FIERY_FIELDS, 2, 4, 5, false,
      { 1, 2, 3, -15, -16 }, "ObFFs03.def" },
    { 0, 1 << MAGIC_TERRAIN_FIERY_FIELDS, 3, 3, 7, false,
      { 0, 1, 2, 3, -14, -15, -16 }, "ObFFs04.def" },
    { 0, 1 << MAGIC_TERRAIN_ROCKLANDS, 1, 1, 1, false, { 0 }, "ObRLs00.def" },
    { 0, 1 << MAGIC_TERRAIN_ROCKLANDS, 1, 2, 2, false, { 0, 1 }, "ObRLs01.def" },
    { 0, 1 << MAGIC_TERRAIN_ROCKLANDS, 1, 3, 3, false, { 0, 1, 2 }, "ObRLs02.def" },
    { 0, 1 << MAGIC_TERRAIN_ROCKLANDS, 2, 4, 5, false,
      { 1, 2, 3, -15, -16 }, "ObRLs03.def" },
    { 0, 1 << MAGIC_TERRAIN_MAGIC_CLOUDS, 1, 1, 1, true, { 0 }, "ObMCs00.def" },
    { 0, 1 << MAGIC_TERRAIN_MAGIC_CLOUDS, 2, 2, 2, true, { 1, -16 }, "ObMCs01.def" },
    { 0, 1 << MAGIC_TERRAIN_MAGIC_CLOUDS, 2, 4, 4, true,
      { 0, 1, -14, -15 }, "ObMCs02.def" }
};
DATA(0x0063cee8) const combatManager::TObstacleInfo combatManager::QuicksandInfo[1] = {
    { 0, 0, 1, 1, 1, true, { 0 }, "C17SPE1.DEF" }
};
DATA(0x0063cf00) const combatManager::TObstacleInfo combatManager::LandMineInfo[1] = {
    { 0, 0, 1, 1, 1, true, { 0 }, "C09spF1.def" }
};
DATA(0x0063cf18) const combatManager::TObstacleInfo combatManager::WallObstacleInfo[5] = {
    { 0, 0, 3, 1, 2, false, { 0, -16 }, "C15spE1.def" },
    { 0, 0, 4, 1, 3, false, { 0, -16, -34 }, "C15spE10.def" },
    { 0, 0, 3, 1, 2, false, { 0, -16 }, "C07spF1.def" },
    { 0, 0, 4, 1, 3, false, { 0, -16, -34 }, "C07spF10.def" },
    { 0, 0, 3, 1, 1, false, { 0 }, "C07spF61.def" }
};
// Combat animation delays are multiplied by this, by the speed setting.
// Each faster setting scales them by about 0.63, the square root of 0.4,
// so two steps give 0.4.
DATA(0x0063cf7c) const float combatManager::CombatSpeedMod[COMBAT_SPEED_COUNT] = {
    1.0f, 0.63f, 0.4f
};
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

// These clipping rectangles include their right and bottom edges.
//
// Evidence: Dreamcast 0x5d28c sets the grid to x=53..735. The hero
// and main building boxes are independent. At 0x5d310 and 0x5d344
// their right edges use SCREEN_WIDTH - 1 and the left edges subtract
// 59 and 58 from SCREEN_WIDTH.
DATA(0x00694f18) const SLimitData combatManager::CombatAreaLimits(
    0, 0, SCREEN_WIDTH - 1, COMBAT_AREA_HEIGHT - 1);
DATA(0x00694ec8) const SLimitData combatManager::GridAreaLimits(
    COMBAT_GRID_LEFT, COMBAT_GRID_TOP,
    COMBAT_GRID_LEFT + COMBAT_GRID_VISIBLE_WIDTH - 1,
    COMBAT_GRID_TOP + COMBAT_GRID_HEIGHT - 1);
DATA(0x00694f30) const SLimitData combatManager::DrawbridgeLimits(365, 211, 542, 380);
DATA(0x00694f08) const SLimitData combatManager::LeftHeroLimits(0, 16, 57, 127);
DATA(0x00694ef0) const SLimitData combatManager::RightHeroLimits(
    SCREEN_WIDTH - 59, 16, SCREEN_WIDTH - 1, 127);
DATA(0x00694ea8) const SLimitData combatManager::MainBuildingLimits(
    SCREEN_WIDTH - 58, 160, SCREEN_WIDTH - 1, 337);
DATA(0x00694ed8) const SLimitData combatManager::UpperTowerLimits(564, 0, 651, 85);

// Dead in retail (never read; confirmed in Complete):
// One word between the grass and sand masks.
//
// Evidence: Dreamcast has the same gap. The name is fitted to the
// observed .bss order. See docs/reference/link-layout.md.
//
// FLAGGED FOR CLEANUP (accepted for 100%): g_combatUnreadTime is a
// placeholder whose spelling only places the word in its .bss bucket;
// nothing reads it, so "Time" is not a known meaning.
DATA(0x00694f44) static int g_combatUnreadTime;
// Dead in retail (never read; confirmed in Complete):
// An additional zero word follows the sand mask.
//
// Evidence: The matching Dreamcast section has no corresponding word.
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
    currArmyGroup = COMBAT_DEFENDER;
    currArmyIndex = NO_COMBAT_STACK;
    currControl = COMBAT_DEFENDER;
    m_selectorArmy = NULL;
    highlighterIndex = INVALID_HEX_INDEX;
    highlighterOn = false;
    combatCommand = SELECT_NULL;
    fortificationLevel = eFortificationNone;
    bCombatShowIt = 0;
    netMsgHandlerPause = NULL;
}

VA_COMPGEN(0x00462890, 0x15, DEFAULT_CTOR_CLOSURE, set)

VA_COMPGEN(0x004628b0, 0x6E, IMPLICIT_DTOR, set)

// The archer owns two sprite handles. Their constructors and destructors
// run for all three positions.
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
    // Retail bug: The last cover uses row 180. A sheet with only 179
    // or 180 rows passes this check and the final town reads past it.
    //
    // Evidence: The supplied walls.txt has 181 rows. Complete 0x4629ba
    // and SoD 3.1 /Od 0x4b246e accept 179.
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

// Quick combat skips the visible setup, including the code that restores
// the mouse hex setting and releases the lock on pointer changes.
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
    gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);

    SAMPLE2 sample2;
    if (!IsQuickCombat()) {
        char tempText[20];
        sprintf(tempText,
                DATA_COMPGEN(0x0066fee8, battleSampleFormat,
                             "battle%02d.wav"),
                Random(1, 8) - 1);
        sample2 = LoadPlaySample(tempText);
        gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true);
    }

    SaveScreenPreGrid = new Bitmap16Bit(COMBAT_GRID_VISIBLE_WIDTH, COMBAT_GRID_HEIGHT);
    SaveScreenPostGrid = new Bitmap16Bit(SCREEN_WIDTH, SCREEN_HEIGHT);
    combatMouseBackground = new Bitmap16Bit(
        COMBAT_MOUSE_HEX_COUNT * (COMBAT_HEX_WIDTH + 1), COMBAT_HEX_HEIGHT);

    LoadIcons();
    InitializeArchers();
    InitNonVisualVars();
    SetupAndLoadObstacles();

    memset(iLastDrawGridShade, 0, COMBAT_GRID_CELLS);
    memset(iCurDrawGridShade, 0, COMBAT_GRID_CELLS);

    bBackgroundDrawn = 0;
    giCycleType = iCombatCycleType;
    gCurLoadedSpellIcon = NULL;
    gCurLoadedSpellEffect = eSpellEffectNone;

    // Evidence: SoD 3.1 /Od 0x4b282c and 0x4b2863 read SSLevel directly.
    int leftTactics = Heroes[COMBAT_ATTACKER]
        ? Heroes[COMBAT_ATTACKER]->SSLevel[eSecSkillBattleTactics] : eMasteryNone;
    int rightTactics = Heroes[COMBAT_DEFENDER]
        ? Heroes[COMBAT_DEFENDER]->SSLevel[eSecSkillBattleTactics] : eMasteryNone;
    int tacticsSide = rightTactics > leftTactics;
    BattleTacticsAdvantage = leftTactics - rightTactics;
    InPlacementPhase = BattleTacticsAdvantage != 0 && !IsSurrounded;
    if (InPlacementPhase && !IsQuickCombat() && IsHuman[tacticsSide]
            && !(Heroes[tacticsSide]->formation & hero::PlacementFormation))
        InPlacementPhase = false;

    turn_number = 0;
    currControl = COMBAT_DEFENDER;
    currArmyGroup = COMBAT_DEFENDER;
    currArmyIndex = 0;
    chatMan.PauseTimeOuts();
    bCombatShowIt = 1;

    if (IsQuickCombat()) {
        mainWindow = NULL;
    } else {
        mainWindow = new TCombatWindow(InPlacementPhase);
        if (!mainWindow)
            MemError();
        gpWindowManager->AddWindow(mainWindow, APPEND_PRIORITY, true);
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
        DrawFrame();
        mainWindow->DrawWindow(true);
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::Get();
        KBChangeMenu(gCombatMenu);
        CheckMenuItem(hmnuApp, APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT, MF_UNCHECKED);
        CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_BLOCKED_HEXES, MF_UNCHECKED);
        CheckMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS, MF_UNCHECKED);
        gpWindowManager->UpdateScreen();
        gConfig.bCombatShowMouseHex = iSaveCombatShowMouseHex;
        gpMouseManager->bNoChangePointer = 0;
        gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        gpMouseManager->ShowPointer(false);
        gpWindowManager->FadeScreen(FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
        WaitEndSample(sample2, 10000);

        char tempName[100];
        sprintf(tempName,
                DATA_COMPGEN(0x0066fedc, combatMusicFormat, "combat%02d"),
                SRandom(1, 4));
        gpSoundManager->StartMP3(tempName);
    }

    glTimers[GLOBAL_COMBAT_CYCLE_TIMER_SLOT] = GameTime::Get();
    ResetCycleTimers();
    gpInputManager->Flush();
    ResetMouse();

    combatCommand = SELECT_NULL;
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
        NormalDialogTimeOut((*GameText)[GENERAL_TEXT_COMBAT_PLACEMENT_HELP],
                            NORMAL_DIALOG_DEFAULT, 10000);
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
        gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true);

    giCycleType = COLOR_CYCLE_NORMAL;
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
    status = STATUS_INACTIVE;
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

    if (fortificationLevel > eFortificationNone) {
        TWallTraits* traits = akWallTraits[combatTown->townType];
        for (int wall = 0; wall < kNumWallSections; wall++) {
            for (int icon = 0; icon < MAX_WALL_LEVELS; icon++) {
                if ((gpGame->iGameType >= GAME_TYPE_SOD
                        || combatTown->townType != eTownStronghold
                        || wall != eWallSectionMoat)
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
            cmbtHeroFlag[side] = ResourceManager::GetSprite(side == COMBAT_ATTACKER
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

    LoadSpellEffect(eSpellEffectNone);
    ResourceManager::Dispose(NumberWindow);
    ResourceManager::Dispose(CombatCellGrid);
    ResourceManager::Dispose(CombatCellShaded);
}

// Only the attackers bring a catapult. A fortified town uses its own
// defenses in place of a ballista. A Citadel adds the keep and a Castle
// adds two towers with half as many archers each, rounded up.
//
// Evidence: SoD 3.1 /Od 0x4b3730 reuses the clearing index for deployment.
// Dreamcast names the four local tables below.
VA(0x00463600, 0x3D8)
DC_ADDRESS(0x05e09c, 0x33a)
MAC_ADDRESS(0x06ec6c, 0x420)  // anchor-callee
DC_LOC(1004, 138)
void combatManager::LoadArmies(bool is_surrounded)
{
    // A formation maps the occupied slots to starting rows.
    // A surrounded army uses fixed hexes instead. With seven stacks,
    // the attackers A start inside the defenders D.
    //
    //          row   normal      surrounded (15 visible columns)
    //           0    A0  D0       .D.....D......D
    //           1                ...............
    //           2    A1  D1       ...............
    //           3                .....A...A.....
    //           4    A2  D2       ...............
    //           5    A3  D3      .D..A..A..A...D
    //           6    A4  D4       ...............
    //           7                .....A...A.....
    //           8    A5  D5       ...............
    //           9                ...............
    //          10    A6  D6       .D............D
    DATA(0x0063d0a8) static const int initial_positions[NUM_SIDES][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 1, 35, 69, 86, 103, 137, 171 },
        { 15, 49, 83, 100, 117, 151, 185 }
    };
    DATA(0x0063d0e0) static const int surrounded_positions[NUM_SIDES][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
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
            if (fortificationLevel > eFortificationNone && side == COMBAT_ATTACKER) {
                Armies[side][placed].Init(eCreatureCatapult, 1, combatHero,
                                          side, placed, LEFT_CATAPULT_GRIDINDEX, -1);
                Armies[side][placed].LoadResources();
                placed++;
            }
            if (combatHero->IsWieldingArtifact(eArtifactBallista)) {
                if (fortificationLevel == eFortificationNone
                    || side != COMBAT_DEFENDER) {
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
        if (side == COMBAT_DEFENDER && fortificationLevel >= eFortificationCitadel) {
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

// The army's handles release their own resources. Only the sound needs
// to be stopped here.
VA(0x004639e0, 0x0E)
DC_ADDRESS(0x05e3d8, 0x8c)
MAC_ADDRESS(0x06f08c, 0x2c)
OD_ADDRESS(0x4b3e90, 0x20)
DC_LOC(1151, 7)
void combatManager::FreeArmies()
{
    gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);
}

// Dead in retail (never read; SoD 3.1 /Od 0x4b3ec0, unconfirmed in Complete):
// The loop saves the hero of each side in sideHero and never uses it.
VA(0x004639f0, 0x270)
DC_ADDRESS(0x05e464, 0x22a)
MAC_ADDRESS(0x06f0b8, 0x330)
OD_ADDRESS(0x4b3ec0, 0x3be)
DC_LOC(1178, 162)
void combatManager::SetupCombat(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long right_player, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int x, int y, int iSeed, bool is_surrounded)
{
    giSeed = iSeed;
    SRand(x * 0x1aed3 + y * 0x28f79 + 0x13ea1);
    map_point = point;
    EventCell = gpAdvManager->GetCell(point);
    auto_retreat_on = true;
    if (leftHero)
        iPlayer[COMBAT_ATTACKER] = leftHero->playerOwner;
    else
        iPlayer[COMBAT_ATTACKER] = NO_PLAYER;
    iPlayer[COMBAT_DEFENDER] = right_player;
    Heroes[COMBAT_ATTACKER] = leftHero;
    ArmyGroups[COMBAT_ATTACKER] = leftArmyGroup;
    Heroes[COMBAT_DEFENDER] = rightHero;
    ArmyGroups[COMBAT_DEFENDER] = rightArmyGroup;
    for (int i = 0; i < NUM_SIDES; i++) {
        hero* sideHero = Heroes[i];
        if (iPlayer[i] >= 0) {
            IsHuman[i] = gpGame->IsHuman(iPlayer[i]);
            IsLocalHuman[i] = gpGame->IsLocalHuman(iPlayer[i]);
            // Retail bug: This looks at all heroes of the player, but a
            // network battle sends only the two that fight. If another hero
            // has just put on the Angelic Alliance, the two computers
            // disagree about morale and the battle falls out of step.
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
                             || gpGame->iGameType >= GAME_TYPE_SOD);
            moatIsWide = rightTown->townType == eTownFortress;
        } else if (rightTown->HasBuilding(CASTLE_CASTLE_ID, false)) {
            fortificationLevel = eFortificationCastle;
            bMoatOn = rightTown->townType != eTownTower
                         && (rightTown->townType != eTownStronghold
                             || gpGame->iGameType >= GAME_TYPE_SOD);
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

// Save the defender's original stats before applying the town bonuses.
//
// Evidence: Dreamcast names both Eagle Eye clear calls, GetPrimarySkill
// and AdjustPrimarySkill. A generic int clamp widens the byte too early
// and loses three branches in Complete.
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

    if (Heroes[COMBAT_DEFENDER]) {
        OriginalAttackSkill = Heroes[COMBAT_DEFENDER]->GetPrimarySkill(ePriSkillAttack);
        OriginalDefenseSkill = Heroes[COMBAT_DEFENDER]->GetPrimarySkill(ePriSkillDefense);
        OriginalPowerSkill = Heroes[COMBAT_DEFENDER]->GetPrimarySkill(ePriSkillPower);
        original_mana = Heroes[COMBAT_DEFENDER]->mana;

        if (combatTown) {
            switch (combatTown->townType) {
            case eTownTower:
                if (combatTown->HasBuilding(HOLY_GRAIL_ID, false))
                    Heroes[COMBAT_DEFENDER]->mana += 150;
                break;
            case eTownInferno:
                if (combatTown->HasBuilding(const_brimstone_stormclouds, true))
                    Heroes[COMBAT_DEFENDER]->AdjustPrimarySkill(ePriSkillPower, 2);
                break;
            case eTownDungeon:
                if (combatTown->HasBuilding(HOLY_GRAIL_ID, false))
                    Heroes[COMBAT_DEFENDER]->AdjustPrimarySkill(ePriSkillPower, 12);
                break;
            case eTownStronghold:
                if (combatTown->HasBuilding(HOLY_GRAIL_ID, false))
                    Heroes[COMBAT_DEFENDER]->AdjustPrimarySkill(ePriSkillAttack, 20);
                break;
            case eTownFortress:
                // Retail bug: the two bonuses are swapped against the town's
                // own texts. The player reads "Glyphs of Fear, +2 defense"
                // for the first building, but the garrison hero gets +2
                // Attack from it. The second one, "Blood Obelisk, +2
                // attack", gives +2 Defense.
                if (combatTown->HasBuilding(const_blood_obelisk, true))
                    Heroes[COMBAT_DEFENDER]->AdjustPrimarySkill(ePriSkillAttack, 2);
                if (combatTown->HasBuilding(const_glyphs_of_fear, true))
                    Heroes[COMBAT_DEFENDER]->AdjustPrimarySkill(ePriSkillDefense, 2);
                if (combatTown->HasBuilding(HOLY_GRAIL_ID, true)) {
                    Heroes[COMBAT_DEFENDER]->AdjustPrimarySkill(ePriSkillAttack, 10);
                    Heroes[COMBAT_DEFENDER]->AdjustPrimarySkill(ePriSkillDefense, 10);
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

    iSideSpellPower[COMBAT_ATTACKER] =
        Heroes[COMBAT_ATTACKER]
        ? Heroes[COMBAT_ATTACKER]->GetPrimarySkill(ePriSkillPower) : 0;
    iSideSpellPower[COMBAT_DEFENDER] =
        Heroes[COMBAT_DEFENDER]
        ? Heroes[COMBAT_DEFENDER]->GetPrimarySkill(ePriSkillPower) : 0;

    cmbtHeroFlagFrame[COMBAT_ATTACKER] = 0;
    cmbtHeroFlagFrame[COMBAT_DEFENDER] = 3;
    DohPlayedThisRound[COMBAT_ATTACKER] = DohPlayedThisRound[COMBAT_DEFENDER] = 0;
    YeahPlayedThisRound[COMBAT_ATTACKER] = YeahPlayedThisRound[COMBAT_DEFENDER] = 0;
    PlayDoh[COMBAT_ATTACKER] = PlayDoh[COMBAT_DEFENDER] = 0;
    PlayYeah[COMBAT_ATTACKER] = PlayYeah[COMBAT_DEFENDER] = 0;

    EagleEyeSpellLearned[COMBAT_ATTACKER].clear();
    EagleEyeSpellLearned[COMBAT_DEFENDER].clear();

    giNextAction = COMBAT_ACTION_NONE;
    SummonedElemental[COMBAT_ATTACKER] = eCreatureNone;
    SummonedElemental[COMBAT_DEFENDER] = eCreatureNone;
    lastCellIndex = INVALID_HEX_INDEX;
    // Dead in retail (redundant; SoD 3.1 /Od 0x4b473b, unconfirmed in Complete):
    // The selector is cleared again below.
    m_selectorArmy = NULL;
    lastCommand = COMBAT_COMMAND_UNSET;
    currControl = COMBAT_DEFENDER;
    currArmyGroup = COMBAT_DEFENDER;
    currArmyIndex = 0;
    gbRetreatWin = false;
    gbSurrenderWin = false;
    SideSurrendered[COMBAT_ATTACKER] = 0;
    SideSurrendered[COMBAT_DEFENDER] = 0;
    SideRetreated[COMBAT_ATTACKER] = 0;
    SideRetreated[COMBAT_DEFENDER] = 0;
    winner = 3;
    m_selectorArmy = NULL;
    TurnOffHighlighter(false);

    SetupAdjacencyArray();
    GenerateMap();
    LoadArmies(IsSurrounded);

    CheckNativeTerrain();
}

// One native stack gives its side the terrain flag.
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

// Neighbor offsets from hex H. Rows run down the screen, 17 cells
// per row. Even rows start half a hex farther right.
//
//      H on an even row       H on an odd row
//        -17    -16             -18    -17
//     -1     H      +1       -1     H      +1
//        +17    +18             +16    +17
//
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
            if (InInvisibleColumn(hex)) {
                gAdjacentIndex[hex].adjacent[direction] = INVALID_HEX_INDEX;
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
                    adjacent = hex - COMBAT_GRID_ROW_STRIDE;
                else
                    adjacent = hex - COMBAT_GRID_ROW_STRIDE + 1;
                break;
            case COMBAT_DIRECTION_EAST:
                adjacent = hex + 1;
                break;
            case COMBAT_DIRECTION_SOUTHEAST:
                if (RowIsOdd(row))
                    adjacent = hex + COMBAT_GRID_ROW_STRIDE;
                else
                    adjacent = hex + COMBAT_GRID_ROW_STRIDE + 1;
                break;
            case COMBAT_DIRECTION_SOUTHWEST:
                if (RowIsOdd(row))
                    adjacent = hex + COMBAT_GRID_ROW_STRIDE - 1;
                else
                    adjacent = hex + COMBAT_GRID_ROW_STRIDE;
                break;
            case COMBAT_DIRECTION_WEST:
                adjacent = hex - 1;
                break;
            case COMBAT_DIRECTION_NORTHWEST:
                if (RowIsOdd(row))
                    adjacent = hex - COMBAT_GRID_ROW_STRIDE - 1;
                else
                    adjacent = hex - COMBAT_GRID_ROW_STRIDE;
                break;
            }

            if (!ValidHex(adjacent) || InInvisibleColumn(adjacent))
                gAdjacentIndex[hex].adjacent[direction] = INVALID_HEX_INDEX;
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
        if (current.numTroops <= 0 || current.Is(creatureDead))
            continue;
        if (iPlayer[whichSide] != NO_PLAYER && current.Is(creatureSummoned))
            continue;
        if (current.Is(creatureClone) || current.Is(creatureSiegeWeapon))
            continue;
        if (current.origPos < 0 || current.origPos >= armyGroup::ARMY_GROUP_SLOT_COUNT)
            continue;
        ArmyGroups[whichSide]->armies[current.origPos] = current.armyType;
        ArmyGroups[whichSide]->numTroops[current.origPos] = current.numTroops;
    }
}

// Each hex's box in pixels, from its upper left corner. Even rows start
// half a hex to the right. Stacks are drawn at the reference point @,
// which is also where the next row begins.
//
//                   x +0        +22       +44
//                     hexULX    refX      hexBRX
//   y  +0  hexULY     +---------+---------+
//                     |                   |
//     +42  hexBRY     +---------@---------+
//          refY       | overlaps next row |
//     +52  fullHexBRY +-------------------+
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
            tcell->armyGroup = NO_COMBAT_STACK;
            tcell->armyIndex = NO_COMBAT_STACK;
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

    TTerrainType terrain;
    if (combatTown) {
        terrain = combatTown->GetNativeTerrain();
    } else if ((Heroes[COMBAT_ATTACKER]
                && (Heroes[COMBAT_ATTACKER]->flags & hero::HERO_FLAG_IN_BOAT))
            || (Heroes[COMBAT_DEFENDER]
                && (Heroes[COMBAT_DEFENDER]->flags & hero::HERO_FLAG_IN_BOAT))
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
        terrain = static_cast<TTerrainType>(EventCell->GroundSet);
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
        OnAntiMagicGarrison = EventCell->objectIndex == GARRISON_ANTI_MAGIC;
        break;
    }
}

VA(0x004646d0, 0xC5)
DC_ADDRESS(0x05ef54, 0x104)
MAC_ADDRESS(0x06ffc8, 0x110)
DC_LOC(1786, 96)
const char* combatManager::GetBackgroundName()
{
    // Siege backgrounds take precedence over magic terrain. The coast
    // has its own beach image, so its slot in the magic table is empty.
    //
    // Evidence: An extra null pointer follows the nine siege names
    // before magicTerrainBkgNames at 0x63d2c8.
    DATA(0x0063d2a0) static const char* const SiegeBkgNames[kNumTownTypes + 1] = {
        "SgCsBack.pcx", "SgRmBack.pcx", "SgTwBack.pcx", "SgInBack.pcx",
        "SgNcBack.pcx", "SgDnBack.pcx", "SgStBack.pcx", "SgFrBack.pcx",
        "SgElBack.pcx", NULL
    };
    DATA(0x0063d2c8) static const char* const magicTerrainBkgNames[] = {
        NULL, "CmBkMag.pcx", "CmBkCur.pcx", "CmBkHG.pcx", "CmBkEF.pcx", "CmBkCF.pcx", "CmBkLP.pcx", "CmBkFF.pcx",
        "CmBkRK.pcx", "CmBkMC.pcx"
    };
    // Water uses separate boat and deck images. Rock has no background.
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
    if (fortificationLevel > eFortificationNone) {
        background = SiegeBkgNames[combatTown->townType];
    } else if (m_magicTerrain != MAGIC_TERRAIN_INVALID
               && m_magicTerrain != MAGIC_TERRAIN_COAST) {
        // Retail bug: When two boats meet on magical terrain, the open field
        // is drawn instead of the ships. The hexes between the hulls are
        // still blocked, with nothing there to see.
        background = magicTerrainBkgNames[m_magicTerrain];
    } else if (Heroes[COMBAT_ATTACKER]
               && (Heroes[COMBAT_ATTACKER]->flags & hero::HERO_FLAG_IN_BOAT)
               && Heroes[COMBAT_DEFENDER]
               && (Heroes[COMBAT_DEFENDER]->flags & hero::HERO_FLAG_IN_BOAT)) {
        background = DATA_COMPGEN(
            0x0066ff5c, boatCombatBackground, "CmBkBoat.pcx");
    } else if (OnBoats) {
        background = DATA_COMPGEN(
            0x0066ff4c, deckCombatBackground, "CmBkDeck.pcx");
    } else if (m_magicTerrain == MAGIC_TERRAIN_COAST) {
        background = DATA_COMPGEN(
            0x0066ff40, beachCombatBackground, "CmBkBch.pcx");
    } else {
        int sceneryVariant = gpAdvManager->MoreTreesNear(map_point);
        background = CombatBkgNames[combatTerrain][sceneryVariant];
    }

    iCombatCycleType = COLOR_CYCLE_COMBAT;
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
        return LEFT_GENERAL_GRIDINDEX;
    if (combatManager::RightHeroLimits.Contains(x, y))
        return RIGHT_GENERAL_GRIDINDEX;
    if (combatManager::MainBuildingLimits.Contains(x, y))
        return MAIN_BUILDING_GRIDINDEX;
    if (combatManager::UpperTowerLimits.Contains(x, y))
        return UPPER_TOWER_GRIDINDEX;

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
            // The top corners belong to the previous row.
            // Across and depth are in pixels.
            //
            //      0         22        44
            //    0 +----------+----------+
            //      | above   / \   above |
            //      |    /           \    |
            //   10 +/     this hex      \+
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

// First merge matching stacks, then fill open slots with the remaining troops.
DC_ADDRESS(0x05f1d0, 0xde)
DC_LOC(1971, 29)
void combatManager::CombineGroups(armyGroup* src, armyGroup* dest)
{
    if (!src || !dest)
        return;

    int i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (dest->IsMember(src->armies[i])) {
            dest->Add(src->armies[i], src->numTroops[i]);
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
    // Retail bug: A stack that was blinded or turned to stone by the
    // retaliation can still get the good morale message, but NextArmy then
    // skips it.
    if (SRandom(1, GOOD_MORALE_LUCK_ROLL) > stack->GetMorale(true))
        return;
    stack->sMonInfo.attributes &= ~creatureDone;
    stack->sMonInfo.attributes |= creatureMorale;
    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample(
            DATA_COMPGEN(0x0066ff6c, goodMoraleSampleName, "GoodMrle.wav"));
        SpellEffect(eSpellEffectMirth, stack, DEFAULT_FRAME_DELAY, false);
        sprintf(gText, (*GameText)[GENERAL_TEXT_GOOD_MORALE_FORMAT],
            stack->GetName());
        mainWindow->combat_message(gText, true, false);
        WaitEndSample(sample);
    }
    UpdateGrid(0, 1);
    DrawFrame();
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
    // Each negative point is twice as likely to trigger as a positive one.
    if (SRandom(1, 12) > -stack->GetMorale(true))
        return 0;
    // Computer players escape one in four bad morale rolls.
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
        SpellEffect(eSpellEffectSorrow, stack, DEFAULT_FRAME_DELAY, true);
        WaitEndSample(sample);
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
        // Retail bug: A clone whose time ran out keeps its numTroops, and
        // nobody asks whether the stack is dead. Gone Azure Dragon clones
        // still frighten the enemy.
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
        SpellEffect(eSpellEffectFear, selected, DEFAULT_FRAME_DELAY, true);
        WaitEndSample(sample);
    }
    return true;
}

// Extra morale turns, towers and catapults have priority. Waiting
// reverses speed order. Equal speeds alternate sides when possible.
//
// Evidence: moves_first with a bool result fits the SoD 3.1 jump table.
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

// Choose a stack from the first phase before releasing those that waited.
// Fear and bad morale can cost a stack its turn only in the first phase.
//
// Evidence: SoD 3.1 /Od 0x4b6370 reuses both loop counters. Dreamcast's
// CheckCastleAttack call after selection is absent on Windows.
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

    if (currArmyIndex >= 0 && currArmyGroup == COMBAT_ATTACKER) {
        stack = get_current_army();
        if (stack->armyType == eCreatureCatapult) {
            currArmyGroup = COMBAT_DEFENDER;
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
                        && ((BattleTacticsAdvantage > 0 && group != COMBAT_ATTACKER)
                            || (BattleTacticsAdvantage < 0 && group != COMBAT_DEFENDER)))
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
            for (group = 0; group < NUM_SIDES; group++) {
                for (i = 0; i < numArmies[group]; i++)
                    Armies[group][i].sMonInfo.attributes &= ~creatureWaiting;
            }
        }
    }
    return false;
}

// Combination artifacts cast once per side, after placement.
// Creature abilities use the active stack and its controlling hero.
//
// Evidence: Dreamcast records both get_controlling_side calls, the
// string result in the drain block and the GetControl tail.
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
                        CastSpell(eSpellPrayer, INVALID_HEX_INDEX, eCasterArtifact,
                                  INVALID_HEX_INDEX, eMasteryExpert, 10);
                }
                if (castingHero->IsWieldingArtifact(
                        eArtifactArmorOfTheDamned)) {
                    if (HasValidSpellTarget(eSpellMuckAndMire, eMasteryExpert, currControl, true, eCasterArtifact))
                        CastSpell(eSpellMuckAndMire, INVALID_HEX_INDEX, eCasterArtifact,
                                  INVALID_HEX_INDEX, eMasteryExpert, 50);
                    if (HasValidSpellTarget(eSpellCurse, eMasteryExpert, currControl, true, eCasterArtifact))
                        CastSpell(eSpellCurse, INVALID_HEX_INDEX, eCasterArtifact,
                                  INVALID_HEX_INDEX, eMasteryExpert, 50);
                    if (HasValidSpellTarget(eSpellWeakness, eMasteryExpert, currControl, true, eCasterArtifact))
                        CastSpell(eSpellWeakness, INVALID_HEX_INDEX, eCasterArtifact,
                                  INVALID_HEX_INDEX, eMasteryExpert, 50);
                    if (HasValidSpellTarget(eSpellMisfortune, eMasteryExpert, currControl, true, eCasterArtifact))
                        CastSpell(eSpellMisfortune, INVALID_HEX_INDEX, eCasterArtifact,
                                  INVALID_HEX_INDEX, eMasteryExpert, 50);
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
                        SpellEffect(eSpellEffectMagicDrain, stack,
                            DEFAULT_FRAME_DELAY, false);
                        WaitEndSample(sample);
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
        // Retail bug: Earthquake can hit a tower that the town does not
        // have. No stack belongs to it, so m_armySlot is 0 and the
        // defender's first stack is marked dead instead. The other two
        // towers are the same.
        case eTargetUpperTower:
            wallLevel[eWallSectionUpperTowerCover] = 0;
            wall_frame[eWallSectionUpperTowerCover] = 0;
            Armies[COMBAT_DEFENDER][Archers[eArcherUpperTower].m_armySlot]
                .sMonInfo.attributes |= creatureDead;
            break;
        case eTargetLowerTower:
            wallLevel[eWallSectionLowerTowerCover] = 0;
            wall_frame[eWallSectionLowerTowerCover] = 0;
            Armies[COMBAT_DEFENDER][Archers[eArcherLowerTower].m_armySlot]
                .sMonInfo.attributes |= creatureDead;
            break;
        case eTargetMainBuilding:
            wallLevel[eWallSectionMainBuildingCover] = 0;
            wall_frame[eWallSectionMainBuildingCover] = 0;
            Armies[COMBAT_DEFENDER][Archers[eArcherMainBuilding].m_armySlot]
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

// iTowerPos is the target's slot in the attacker's army. The firing
// tower is the active stack. Its grid index selects the archer sprite.
//
// Evidence: army::range_attack passes the target index at 0x4401c3.
// SoD 3.1 /Od 0x4b73e0 uses a copy of numTroops for the shot count.
// Dreamcast names the parameter but uses the earlier TArcherID type.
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
    army* target = &Armies[COMBAT_ATTACKER][iTowerPos];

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
    // Dead in retail (never read; SoD 3.1 /Od 0x4b762e, unconfirmed in Complete):
    // The tower's attack skill no longer affects damage.
    int iSkill;
    int iNumArchers = tower->numTroops;
    iSkill = tower->sMonInfo.attackSkill;
    for (int shot = 0; shot < iNumArchers; shot++)
        damage += SRandom(2, 4);
    // SoD 3.1 (replaced in Complete): SoD and Mac divide by the defense
    // multiplier. Air Shield and Stone Gaze therefore increase the damage
    // from a tower. Complete multiplies and the protection works normally.
    //
    // Evidence: SoD 3.1 /Od 0x4b767a divides. Complete 0x465d63 multiplies
    // after converting the damage before the reduction call.
    double scaledDamage = damage;
#ifdef HOMM3_TARGET_MAC
    damage = static_cast<int>(
        scaledDamage / target->ComputeDefenderDamageReduction(true));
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
    archer->Facing = FACING_LEFT;
    archer->Sequence = cs_wait;
    archer->Frame = 0;
    DrawFrame();

    if (!IsQuickCombat())
        WaitEndSample(sample2);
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

    int target = ChooseBallistaTarget(
        COMBAT_ATTACKER, archerLevel, numArchers * 6 / 2);
    if (target < 0) {
        giNextAction = COMBAT_ACTION_SKIP_TURN;
    } else {
        army* targetArmy = &Armies[COMBAT_ATTACKER][target];
        giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
        giNextActionGridIndex = targetArmy->gridIndex;
    }
}

// Count hit points lost by the defeated army. Defeating a hero earns
// another 500 experience points.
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

// The anchor ranges from hex 18 (row 1, column 1) to hex 168
// (row 9, column 15). The shape itself must leave two playable
// columns clear on each flank.
//
//    column   0  1  2  3 ... 13 14 15 16
//             |  .  .  # ...  #  .  .  |   # allowed, | hidden
VA(0x00466010, 0x243)
DC_ADDRESS(0x060354, 0x1e2)
MAC_ADDRESS(0x071fb0, 0x294)
DC_LOC(2768, 85)
bool combatManager::place_obstacle(int obstacle_id)
{
    const TObstacleInfo* const shape = &ObstacleInfo[obstacle_id];
    const int clearColumns = 2;
    TPickANumber hex_picker(
        GetHexIndex(COMBAT_GRID_FIRST_PLAYABLE_COLUMN, 1),
        GetHexIndex(COMBAT_GRID_LAST_PLAYABLE_COLUMN, COMBAT_GRID_ROW_COUNT - 2));
    int hex;
    while (1) {
        hex = hex_picker.Pick();
        if (hex < GetHexIndex(COMBAT_GRID_FIRST_PLAYABLE_COLUMN, 1))
            return false;
        if (shape->height > GridY(hex))
            continue;
        if (GridX(hex) == 0
                || GridX(hex) + shape->width > COMBAT_GRID_LAST_PLAYABLE_COLUMN
                || (cell[hex].attributes & hexcell::IS_OBSTACLIZED))
            continue;
        bool bOverlap = false;
        const bool base_row_is_odd = RowIsOdd(GridY(hex));
        for (int i = 0; i < shape->numSquares; i++) {
            int cellIndex = hex + shape->sOffsets[i];
            if (base_row_is_odd && !RowIsOdd(GridY(cellIndex)))
                cellIndex--;
            int cellColumn = GridX(cellIndex);
            if (cellColumn <= clearColumns
                    || cellColumn >= COMBAT_GRID_LAST_COLUMN - clearColumns
                    || (cell[cellIndex].attributes & hexcell::IS_OBSTACLIZED)) {
                bOverlap = true;
                break;
            }
        }
        if (bOverlap)
            continue;

        if (gpGame->iGameType < GAME_TYPE_SOD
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

// A surrounded army gets no obstacles. In sieges before Shadow of Death,
// a Stronghold with at least a Citadel also gets random obstacles.
//
// Evidence: SoD 3.1 /Od 0x4b7eb0 shares one index across the wall loops
// and leaves the siege setup through the combined condition.
VA(0x00466290, 0x607)
DC_ADDRESS(0x060538, 0x3e2)
MAC_ADDRESS(0x0722b8, 0x818)  // anchor-callee
DC_LOC(2859, 196)
void combatManager::SetupAndLoadObstacles()
{
    DATA(0x0063d368) static const int blocked_hexes[32] = { 6, 7, 8, 9, 24, 25, 26, 58, 59, 60, 75, 76, 77, 92, 93, 94, 109, 110, 111, 126, 127, 128, 159, 160, 161, 162, 163, 176, 177, 178, 179, 180 };
    ObstacleAnimationFrame = 0;
    iElevationOverlay = -1;
    if (IsSurrounded)
        return;

    if (fortificationLevel > eFortificationNone) {
        int i;
        for (i = 0; i < kNumWallSections; i++)
            wallLevel[i] = akWallTraits[combatTown->townType][i].hitpoints;
        wallLevel[eWallSectionUpperTowerCover] = 1;
        wallLevel[eWallSectionLowerTowerCover] = 1;
        wallLevel[eWallSectionMainBuildingCover] = 1;
        MEMCPY(wall_frame, wallLevel, sizeof(wall_frame), i);

        if (fortificationLevel == eFortificationCastle) {
            wallLevel[eWallSectionUpperWall]++;
            wallLevel[eWallSectionMidUpperWall]++;
            wallLevel[eWallSectionMidLowerWall]++;
            wallLevel[eWallSectionLowerWall]++;
        }

        for (i = 0; i < COMBAT_GRID_ROW_COUNT; i++)
            cell[wallCell[i]].attributes |= hexcell::IS_BLOCKED;

        // Tower uses land mines instead of a moat. Leave the gate clear.
        // Shadow of Death sets a minimum damage even when there is no
        // defending hero. Earlier rules use spell power three in that case.
        if (fortificationLevel >= eFortificationCitadel
                && combatTown->townType == eTownTower) {
            for (int row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
                if (row == DRAWBRIDGE_HEX_Y)
                    continue;
                int hex = moatCell[row];

                long damage;
                if (gpGame->iGameType >= GAME_TYPE_SOD) {
                    damage = g_moatDamage[eTownTower];
                    if (Heroes[COMBAT_DEFENDER]) {
                        long cast = ComputeSpellDamage(
                            eSpellLandMine, iSideSpellPower[COMBAT_DEFENDER],
                            Heroes[COMBAT_DEFENDER]->get_spell_level(eSpellLandMine,
                                                       m_magicTerrain),
                            NULL, NULL, NULL, false);
                        if (cast > damage)
                            damage = cast;
                    }
                } else if (Heroes[COMBAT_DEFENDER]) {
                    damage = ComputeSpellDamage(
                        eSpellLandMine, iSideSpellPower[COMBAT_DEFENDER],
                        Heroes[COMBAT_DEFENDER]->get_spell_level(eSpellLandMine,
                                                   m_magicTerrain),
                        NULL, NULL, NULL, false);
                } else {
                    damage = ComputeSpellDamage(eSpellLandMine, 3, eMasteryNone,
                                                NULL, NULL, NULL, false);
                }

                const TObstacleInfo* shape = &LandMineInfo[0];
                TObstacle new_landmine;
                new_landmine.sprite =
                    ResourceManager::GetSprite(shape->FileName);
                new_landmine.info = shape;
                new_landmine.grid_index = static_cast<unsigned char>(hex);
                new_landmine.owner = COMBAT_DEFENDER;
                new_landmine.is_visible = 0;
                new_landmine.damage = damage;
                new_landmine.duration = 0;
                new_landmine.dispel_effect = eSpellEffectDispelLandMine;
                Obstacles.push_back(new_landmine);
                PlaceObstacle(new_landmine, Obstacles.size() - 1, hex,
                              hexcell::IS_LANDMINE);
            }
        }

        if (gpGame->iGameType >= GAME_TYPE_SOD
                || combatTown->townType != eTownStronghold
                || fortificationLevel < eFortificationCitadel)
            return;
    }

    // Two ships leave only two crossings between the hulls.
    // The 15 playable columns run left to right. # blocks movement.
    //
    //    0    .....####......
    //    1   ......###......
    //    2    ...............
    //    3   ......###......
    //    4    ......###......
    //    5   ......###......
    //    6    ......###......
    //    7   ......###......
    //    8    ...............
    //    9   .....#####.....
    //   10    .....#####.....
    if (combatTerrain == eTerrainWater
            && Heroes[COMBAT_ATTACKER]
            && (Heroes[COMBAT_ATTACKER]->flags & hero::HERO_FLAG_IN_BOAT)
            && Heroes[COMBAT_DEFENDER]
            && (Heroes[COMBAT_DEFENDER]->flags & hero::HERO_FLAG_IN_BOAT)) {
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
    TPickANumber obstacle_picker(0, sizeof(ObstacleInfo) / sizeof(ObstacleInfo[0]) - 1);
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
    TPickANumber picker(0, sizeof(sElevationOverlay) / sizeof(sElevationOverlay[0]) - 1);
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
    const int maxSquares = sizeof(sElevationOverlay[0].blockedSquares)
                         / sizeof(sElevationOverlay[0].blockedSquares[0]);
    for (int i = 0; i < maxSquares; i++) {
        if (sElevationOverlay[obstacleId].blockedSquares[i] == INVALID_HEX_INDEX)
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
    // Offsets assume an even anchor row. An odd anchor shifts each
    // covered hex on an even row one column left.
    //
    //                      even anchor     odd anchor
    //    row above            -16              -17
    //    anchor row         [0]  +1          [0]  +1
    //
    // Each number is added to the anchor's grid index.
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

    TPickANumber obstacle_picker(0, sizeof(ObstacleInfo) / sizeof(ObstacleInfo[0]) - 1);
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
        mainBuilding.Facing = FACING_LEFT;
        mainBuilding.Sequence = cs_wait;
        mainBuilding.Frame = 0;

        if (fortificationLevel == eFortificationCastle) {
            TArcher& lowerTower = Archers[eArcherLowerTower];
            lowerTower.type = info.CreatureType;
            lowerTower.Sprite = ResourceManager::GetSprite(spriteName);
            lowerTower.Missile = ResourceManager::GetSprite(info.MissileName);
            lowerTower.X = info.LowerTowerX;
            lowerTower.Y = info.LowerTowerY;
            lowerTower.Facing = FACING_LEFT;
            lowerTower.Sequence = cs_wait;
            lowerTower.Frame = 0;

            TArcher& upperTower = Archers[eArcherUpperTower];
            upperTower.type = info.CreatureType;
            upperTower.Sprite = ResourceManager::GetSprite(spriteName);
            upperTower.Missile = ResourceManager::GetSprite(info.MissileName);
            upperTower.X = info.UpperTowerX;
            upperTower.Y = info.UpperTowerY;
            upperTower.Facing = FACING_LEFT;
            upperTower.Sequence = cs_wait;
            upperTower.Frame = 0;
        }
    }
}

// Quick combat skips the animation but still vacates the hexes.
//
// Evidence: The effect flags have 20 entries per side, the armies 21.
// ResetLimitCreature clears 40 bytes. MarkCreatureEffect also handles
// the three tower sprites in Complete.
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
                cell[stack.gridIndex].armyGroup = NO_COMBAT_STACK;
                cell[stack.gridIndex].armyIndex = NO_COMBAT_STACK;
                if (stack.sMonInfo.attributes & creatureDoubleWide) {
                    cell[stack.gridIndex + stack.OffsetToFront()].armyGroup = NO_COMBAT_STACK;
                    cell[stack.gridIndex + stack.OffsetToFront()].armyIndex = NO_COMBAT_STACK;
                }
            }
        }
    }

    if (!IsQuickCombat()) {
        gpWindowManager->SaveFizzleSourceX(x, y, width, height);
        DrawFrame(false, false, true);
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
    // Retail bug: The outer hex belongs to the moat only in a Fortress, as
    // TestRaiseDoor knows. In other towns a defender who merely steps there
    // lowers the bridge.
    if (hex == DOOR_GRIDINDEX || hex == COMBAT_HEX_GATE_MOAT
            || hex == COMBAT_HEX_OUTER_MOAT)
        return true;
    if (!this_army->Is(creatureDoubleWide))
        return false;
    long second = hex + this_army->OffsetToFront();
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
        DrawFrame(true, false, true, DEFAULT_FRAME_DELAY, true, true);
    }
    gpSearchArray->lower_door();
    WaitEndSample(sample);
}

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
        DrawFrame(true, false, true, DEFAULT_FRAME_DELAY, true, true);
    }
    WaitEndSample(sample);
}

// Living stacks and bodies both hold the bridge down. A Fortress
// also needs the outer moat hex clear.
VA(0x004672e0, 0x177)
DC_ADDRESS(0x0610e0, 0x7e)
MAC_ADDRESS(0x07357c, 0x94)
DC_LOC(3426, 25)
void combatManager::TestRaiseDoor()
{
    if (!combatTown || iDoorStatus != DOOR_DOWN)
        return;
    if (cell[DOOR_GRIDINDEX].HasArmy()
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

// Evidence: The two Windows callers at 0x43bac3 and 0x443c79 test AL.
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

// A double-wide target is in range if either hex is close enough.
// A double-wide shooter measures from its second hex.
//
// Dead in retail (never read; SoD 3.1 /Od 0x4b9730, unconfirmed in Complete):
// The range checks use the ten-hex limit directly.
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
    if (fortificationLevel == eFortificationNone)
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

// The ballistic shot follows a parabola. Each update covers both the
// last position and the new one. Restore the background between frames.
//
// Evidence: SoD 3.1 /Od 0x4b9b70 uses a local distance, an integer frame
// count and UpdateScreen. All three Windows missile routines omit the
// Dreamcast scroll step.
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
    // At halfway the sprite is half the horizontal span above the
    // straight line from the launch point to the target.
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
        if (frame >= missile->GetNumFrames())
            frame = 0;
        GameTime::DelayTil(next_frame_time);
    }
}

// Select one sprite by angle and cycle its frames during the flight.
//
// Evidence: SoD 3.1 /Od 0x4b9fb0 uses a 31-pixel step and a float angle
// multiplier. The previous frame's rectangle includes its last pixel.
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
    DrawFrame(false);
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
        if (frame >= missile->GetNumFrames())
            frame = 0;
        GameTime::DelayTil(next_frame_time);
    }

    saved.Draw(0, 0, width, height,
               gpWindowManager->screenBitmap, x, y, false);
    gpWindowManager->UpdateScreen(x, y, width, height);
    ResourceManager::Dispose(missile);
}

// The angle selects a single frame of this sprite for the whole flight.
//
// Evidence: SoD 3.1 /Od 0x4ba5a0 uses a 40-pixel step and a float
// multiplier. GetMissileStartingPosition uses a different double constant.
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
    bool flipped = deltaX < 0;
    int distance = static_cast<int>(sqrt(static_cast<double>(
                       deltaX * deltaX + deltaY * deltaY)));
    const int nframes = (distance + ARROW_STEP / 2) / ARROW_STEP;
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
        frame = deltaY > 0 ? missile->GetNumFrames() - 1 : 0;
    } else {
        const float RADIANS_TO_DEGREES = DATA_COMPGEN(
            0x0063b8f0, missileRadiansToDegrees, 57.2957763671875f);
        float angle = flipped
            ? atan(static_cast<double>(deltaY) / deltaX) * RADIANS_TO_DEGREES
            : atan(static_cast<double>(deltaY) / -deltaX) * RADIANS_TO_DEGREES;
        int index;
        for (index = 1; index < missile->GetNumFrames(); ++index) {
            if ((angles[index] + angles[index - 1]) / 2.0f < angle)
                break;
        }
        if (index < missile->GetNumFrames())
            frame = index - 1;
        else
            frame = missile->GetNumFrames() - 1;
    }

    Bitmap16Bit saved(width, height);
    SLimitData update_area = heroWindowManager::NullLimits;
    DrawFrame(false);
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
    DrawFrame();
}

VA(0x00468730, 0x8E)
DC_ADDRESS(0x062358, 0x74)
MAC_ADDRESS(0x074c94, 0x7c)
OD_ADDRESS(0x4bac00, 0xac)
DC_LOC(4055, 13)
void combatManager::RemoveArmyFromGrid(const army& a)
{
    cell[a.gridIndex].armyIndex = NO_COMBAT_STACK;
    cell[a.gridIndex].armyGroup = NO_COMBAT_STACK;
    cell[a.gridIndex].partOfDouble = -1;
    if (a.Is(creatureDoubleWide)) {
        int hex = a.gridIndex + a.OffsetToFront();
        cell[hex].armyIndex = NO_COMBAT_STACK;
        cell[hex].armyGroup = NO_COMBAT_STACK;
        cell[hex].partOfDouble = -1;
    }
}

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
        cell[hex].partOfDouble = a.facing == FACING_LEFT ? 1 : 0;
        int front_cell = hex + a.OffsetToFront();
        cell[front_cell].armyGroup = static_cast<signed char>(a.group);
        cell[front_cell].armyIndex = static_cast<signed char>(a.index);
        cell[front_cell].partOfDouble = a.facing != FACING_LEFT ? 1 : 0;
    }
}

// The combat popup still uses a height of 281 pixels for positioning.
// Its 311-pixel window can cover the top 30 pixels of the controls.
//
// Evidence: SoD 3.1 /Od 0x4bae2c initializes both dimensions. VC6 folds
// their halves and the limits of 502 and 275 even without optimization.
VA(0x00468860, 0x124)
DC_ADDRESS(0x062478, 0xe8)
MAC_ADDRESS(0x074dcc, 0x120)
OD_ADDRESS(0x4bae00, 0x1a3)
DC_LOC(4090, 60)
void combatManager::ViewArmy(army* thisArmy, int isQuickView)
{
    if (!thisArmy)
        return;
    const int width = 298;
    const int height = 281;
    int x = cell[thisArmy->gridIndex].refX;
    int y = cell[thisArmy->gridIndex].refY;
    x -= width / 2;
    y -= height / 2;
    if (x < 0)
        x = 0;
    if (x > SCREEN_WIDTH - width)
        x = SCREEN_WIDTH - width;
    if (y < 0)
        y = 0;
    if (y > COMBAT_AREA_HEIGHT - height)
        y = COMBAT_AREA_HEIGHT - height;

    TViewArmyWindow* view = new TViewArmyWindow(
        thisArmy, x, y, !isQuickView);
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

// Plan the attack and reaction frames together. Quick combat still
// resolves queued spells, deaths and disappearing stacks.
//
// Evidence: Dreamcast names wince_start_offset. SoD 3.1 /Od 0x4bb01c
// initializes it before testing quick combat. Both uses fold even at /Od.
VA(0x00468990, 0xA08)
DC_ADDRESS(0x062560, 0x856)
MAC_ADDRESS(0x074eec, 0xb30)  // anchor-global
DC_LOC(4158, 332)
void combatManager::PowEffect(TSpellEffectID spellEffect, int bResetLimitCreature)
{
    int slot;
    int side;
    army* stack;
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
            numFrames = gCurLoadedSpellIcon->GetNumFrames();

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

        // A four-frame attack and a three-frame wince share the impact.
        //
        //     frame    0  1  2  3  4  5
        //     attack   x  x  x  X
        //     wince             X  x  x
        const int impactFrame = attack_frames - wince_start_offset;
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

                    // Start a long reaction early enough to finish in time.
                    const int framesLeft = numFrames - frameCount - 1;
                    if (stack->iNextFrameType != -1
                            && !stack->bPowSequenceComplete
                            && (stack->bShowAttackFrames
                                || framesLeft <= stack->iRemainingFramesToPlay
                                || (attack_frames && frameCount >= impactFrame)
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
                    && frameCount < gCurLoadedSpellIcon->GetNumFrames())
                gCurSpellEffectFrame = frameCount;

            DrawFrame(false, true, false, DEFAULT_FRAME_DELAY, true, true);
            gpWindowManager->UpdateScreen(Extent);
        }
    }

    for (side = 0; side < NUM_SIDES; side++) {
        for (slot = 0; slot < numArmies[side]; slot++) {
            stack = &Armies[side][slot];
            if (stack->iPostPowSpellToCast != eSpellNone) {
                if (stack->numTroops > 0)
                    CastSpell(stack->iPostPowSpellToCast, stack->gridIndex,
                              eCasterCreature, INVALID_HEX_INDEX,
                              eMasteryNone, 3);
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
                DrawFrame(true, true, false, DEFAULT_FRAME_DELAY, true, true);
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
            stack->numTroopsToShowOverride = army::NO_TROOP_COUNT_OVERRIDE;
        }
    }
    DrawFrame();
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
            // One certain rebirth per five original phoenixes. Each
            // leftover phoenix gets an independent one-in-five chance.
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
                launch_sample(akSpellTraits[eSpellResurrection].m_sample);
            // Retail bug: nothing checks that there is a body. Phoenixes
            // given up in a Sacrifice come back too, and the count of
            // bodies on their hex goes wrong.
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
    // The staggered rows become two diagonal axes. An east or west
    // step changes both coordinates at once. Each pair is a step.
    //
    //            ( 0,-1)   (+1, 0)
    //        (-1,-1)   (0,0)   (+1,+1)
    //            (-1, 0)   ( 0,+1)
    long a = (tx - (ty + 1) / 2) - (sx - (sy + 1) / 2);
    long b = (tx + ty / 2) - (sx + sy / 2);
    if ((a < 0) == (b < 0))
        return max(abs(a), abs(b));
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

// Aim from the horizontal launch point, then adjust the origin for the
// selected firing animation.
//
// Evidence: SoD 3.1 /Od 0x4bc490 keeps the degrees factor as a double.
// Dreamcast names the sMonFrameInfo reference.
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
    if (facing == FACING_LEFT)
        *start_x = x - sMonFrameInfo.iMissileOffset[MISSILE_POSE_LEVEL][0];
    else
        *start_x = x + sMonFrameInfo.iMissileOffset[MISSILE_POSE_LEVEL][0];
    *start_y = y + sMonFrameInfo.iMissileOffset[MISSILE_POSE_LEVEL][1];

    // The angle selects a launch offset. Screen y increases downward.
    // Facing left mirrors the x coordinates.
    //
    //                         /  up       angle > 25
    //            origin  o---+   level    -25 < angle <= 25
    //                         \  down     angle <= -25
    int deltaX = dest_x - *start_x;
    int deltaY = dest_y - *start_y;
    float angle;
    // Evidence: The factor at 0x63d408 equals 180 / 3.1415926535.
    double radiansToDegrees =
        DATA_COMPGEN(0x0063d408, radiansToDegrees, 57.29577951471995);
    if (!deltaX) {
        // Retail bug: For a vertical shot, a target below the shooter
        // selects the upward animation and a target above selects downward.
        //
        // Evidence: Complete 0x4698ef and SoD 3.1 /Od 0x4bc51c use +90
        // for increasing screen y. The angled path negates deltaY.
        angle = deltaY > 0 ? 90.0 : -90.0;
    } else {
        angle = atan(-static_cast<double>(deltaY) / fabs(deltaX))
                * radiansToDegrees;
    }

    if (missile) {
        int frames = missile->GetNumFrames();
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
        offset = MISSILE_POSE_UP;
    } else if (angle > DATA_COMPGEN(0x0063d3f8, lowerMissileAngle, -25.0)) {
        *army_dir = cs_range_r;
        offset = MISSILE_POSE_LEVEL;
    } else {
        *army_dir = cs_range_dr;
        offset = MISSILE_POSE_DOWN;
    }

    if (facing == FACING_LEFT)
        *start_x = x - sMonFrameInfo.iMissileOffset[offset][0];
    else
        *start_x = x + sMonFrameInfo.iMissileOffset[offset][0];
    *start_y = y + sMonFrameInfo.iMissileOffset[offset][1];
}

// Only the defender can lower the bridge. Both moat hexes must be clear.
DC_ADDRESS(0x063268, 0x5a)
MAC_ADDRESS(0x07612c, 0x60)
DC_LOC(4669, 20)
bool combatManager::DoorCanBeLowered() const
{
    if (currControl != COMBAT_DEFENDER)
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
    if (fortificationLevel > eFortificationNone
            && (index == DOOR_GRIDINDEX || index == COMBAT_HEX_GATE_MOAT)) {
        // Retail bug: only the state of the gate counts here. A Force Field
        // in the gateway or in front of it does not stop the defenders, and
        // stops nobody once the gate is down or destroyed.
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

// Evidence: SoD 3.1 supports a private check_moat_damage with a long hex.
VA(0x00469e50, 0xC1)
MAC_ADDRESS(0x076598, 0x144)
bool combatManager::check_moat_damage(
    long hex, army* stack, bool isWalking)
{
    if (gpGame->iGameType < GAME_TYPE_SOD)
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

// If the original type will not fit, try its upgrade at two thirds of
// the number, rounded up.
//
// Evidence: Dreamcast calls this combatManager::RaiseSkeletons.
// RaiseUndead fits the SoD 3.1 jump table and the expanded choice of
// creatures.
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
    bool added = ArmyGroups[side]->Add(skeleton_type, SkeletonsCreated);
    if (!added) {
        skeleton_type = gpGame->get_upgraded_creature_type(skeleton_type);
        SkeletonsCreated = (SkeletonsCreated * 2 + 2) / 3;
        added = ArmyGroups[side]->Add(skeleton_type, SkeletonsCreated);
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
                <= Heroes[side]->SSLevel[eSecSkillWisdom]
                    + MAX_SPELL_LEVEL_WITHOUT_WISDOM)
            Heroes[side]->AddSpell(spell);
    }
}

// Transfer equipped artifacts first. Walk the backpack backwards because
// removing an item shifts the remaining entries down.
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
    for (int slot = 0; slot < kNumArtifactSlots; slot++) {
        type_artifact artifact = dead->get_artifact(TArtifactSlot(slot));
        if (artifact.type == eArtifactNone || artifact.type == eArtifactHolyGrail
            || artifact.type == eArtifactSpellbook)
            continue;
        if (artifact.type == eArtifactCatapult || artifact.type == eArtifactBallista
            || artifact.type == eArtifactAmmoCart || artifact.type == eArtifactFirstAidTent)
            continue;
        if (!winningHero->GiveArtifact(artifact, true, false))
            return;
        dead->remove_artifact(TArtifactSlot(slot));
        looted_artifacts.push_back(artifact);
    }
    for (int index = HERO_BACKPACK_CAPACITY - 1; index >= 0; index--) {
        type_artifact artifact = dead->get_backpack(index);
        if (artifact.type == eArtifactNone || artifact.type == eArtifactHolyGrail
            || artifact.type == eArtifactSpellbook)
            continue;
        if (artifact.type == eArtifactCatapult || artifact.type == eArtifactBallista
            || artifact.type == eArtifactAmmoCart || artifact.type == eArtifactFirstAidTent)
            continue;
        if (!winningHero->GiveArtifact(artifact, true, false))
            return;
        dead->remove_backpack_artifact(index);
        looted_artifacts.push_back(artifact);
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
    if (combatTown && side == COMBAT_ATTACKER)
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

// The tutorial always shows the battle. Two human players in a remote
// game must both choose quick combat.
VA(0x0046a4a0, 0x71)
DC_ADDRESS(0x063900, 0xc4)
MAC_ADDRESS(0x076bc8, 0xac)
OD_ADDRESS(0x4bd420, 0xbb)
DC_LOC(4969, 11)
bool combatManager::IsQuickCombat() const
{
    if (gpGame->is_tutorial)
        return false;
    if (!gbRemoteOn || !IsHuman[COMBAT_ATTACKER] || !IsHuman[COMBAT_DEFENDER])
        return gConfig.QuickCombat != 0;

    const playerData& firstPlayer = gpGame->player[iPlayer[COMBAT_ATTACKER]];
    const playerData& secondPlayer = gpGame->player[iPlayer[COMBAT_DEFENDER]];
    if (firstPlayer.quickCombat && secondPlayer.quickCombat)
        return true;
    return false;
}

// A stack starts the move already occupying one or two hexes. Do not
// trigger their obstacles again if it returns.
//
// Evidence: init_move fits the SoD 3.1 jump table with protected access.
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

// Fire walls and land mines trigger per newly entered hex. A wide stack
// takes moat damage only once when both hexes enter together.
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

VA_COMPGEN(0x0046a740, 0x121, TREE_ERASE_RANGE, SpellID_set)

VA_COMPGEN(0x0046a870, 0x50F, TREE_ERASE_ITERATOR, SpellID_set)

VA_COMPGEN(0x0046ad80, 0x7E, TREE_ERASE, SpellID_set)

VA_COMPGEN(0x0046ae00, 0xA3, TREE_CONST_ITERATOR_INC, SpellID_set)
