#include "era.h"
#include "era_none.h"
#include "era_arcana.h"
#include "era_system_options.h"
#include "era_settings.h"
#include "era_rounds.h"
#include "era_field.h"
#include "era_magic.h"
#include "era_creatures.h"
#include "era_repairs.h"
#include "era_enhancement.h"
#include "era_relics.h"
#include "era_career.h"
#include "era_modes.h"
#include "era_training.h"
#include "era_machines.h"
#include "era_deploy.h"
#include "era_specialist.h"
#include "era_rematch.h"
#include "era_gear.h"
#include "era_gifts.h"
#include "era_beasts.h"
#include "era_turns.h"
#include "era_actions.h"
#include "era_battle_hooks.h"
#include "era_battle_bars.h"
#include "era_skills.h"
#include "era_talents.h"
#include "era_sites.h"
#include "era_creature_bank.h"
#include "era_wog_text.h"
#include "DC_precompiledheaders.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>

#include "cmbtmgr.h"

#include "advmgr.h"
#include "bitmap816.h"
#include "combatoptionswindow.h"
#include "combatwindow.h"
#include "hdoptions.h"
#include "mainmenu.h"
#include "creaturetype.h"
#include "csprite.h"
#include "drawing.h"
#include "findpath.h"
#include "customcampaign.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mapcell.h"
#include "mirroredmap.h"
#include "misc.h"
#include "era_random.h"
#include "monframeinfo.h"
#include "mousemgr.h"
#include "prefs.h"
#include "redrawcheck.h"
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
#include "canvas.h"
#include "screengeometry.h"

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
const u8 combatManager::moatCell[COMBAT_GRID_ROW_COUNT] = {
    11, 28, 44, 61, 77, COMBAT_HEX_GATE_MOAT, 111, 129, 146, 164, 181
};
const u8 combatManager::moat2Cell[COMBAT_GRID_ROW_COUNT] = {
    10, 27, 43, 60, 76, COMBAT_HEX_OUTER_MOAT, 110, 128, 145, 163, 180
};
const u8 combatManager::wallCell[COMBAT_GRID_ROW_COUNT] = {
    12, 29, 45, 62, 78, DOOR_GRIDINDEX, 112, 130, 147, 165, 182
};
// Never read.
// First visible hex of each row.
const u8 combatManager::leftCell[COMBAT_GRID_ROW_COUNT] = { 1, 18, 35, 52, 69, 86, 103, 120, 137, 154, 171 };
const i32 g_moatDamage[kNumTownTypes] = { 70, 70, 150, 90, 70, 90, 70, 90, 70 };
const combatManager::SCmbtHero combatManager::sCmbtHero[kNumTownTypes][2] = {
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
const combatManager::TWallTarget combatManager::wallTargets[kNumWallTargets] = {
    { combatManager::UPPER_TOWER_GRIDINDEX, -1, 586, 48, eWallSectionUpperTower },
    { 29, 1, 564, 128, eWallSectionUpperWall },
    { 62, 4, 520, 212, eWallSectionMidUpperWall },
    { combatManager::DOOR_GRIDINDEX, combatManager::DRAWBRIDGE_HEX_Y, 498, 296, eWallSectionGate },
    { 130, 7, 520, 380, eWallSectionMidLowerWall },
    { 182, 10, 586, 506, eWallSectionLowerWall },
    { 183, -1, 630, 506, eWallSectionLowerTower },
    { combatManager::MAIN_BUILDING_GRIDINDEX, -1, 762, 212, eWallSectionMainBuilding }
};
// Never read.
// SetupCombat saves the incoming seed but seeds the obstacle generator
// from the map coordinates.
i32 giSeed = 1;
// The art and its screen coordinates are fixed. walls.txt supplies the
// section names and hit points.
//
// The third field tells DrawFrame when to draw a section. It draws the
// upper tower before the first row and the lower tower after the last.
// The keep uses hex 135 (row 7, column 16) in the normal sweep. The
// door, moat and back wall are drawn separately.
combatManager::TWallTraits combatManager::akWallTraits[kNumTownTypes][combatManager::kNumWallSections] = {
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
const combatManager::SElevationOverlay combatManager::sElevationOverlay[] = {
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
const combatManager::TObstacleInfo combatManager::ObstacleInfo[] = {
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
const combatManager::TObstacleInfo combatManager::QuicksandInfo[1] = {
    { 0, 0, 1, 1, 1, true, { 0 }, "C17SPE1.DEF" }
};
const combatManager::TObstacleInfo combatManager::LandMineInfo[1] = {
    { 0, 0, 1, 1, 1, true, { 0 }, "C09spF1.def" }
};
const combatManager::TObstacleInfo combatManager::WallObstacleInfo[5] = {
    { 0, 0, 3, 1, 2, false, { 0, -16 }, "C15spE1.def" },
    { 0, 0, 4, 1, 3, false, { 0, -16, -34 }, "C15spE10.def" },
    { 0, 0, 3, 1, 2, false, { 0, -16 }, "C07spF1.def" },
    { 0, 0, 4, 1, 3, false, { 0, -16, -34 }, "C07spF10.def" },
    { 0, 0, 3, 1, 1, false, { 0 }, "C07spF61.def" }
};
// Combat animation delays are multiplied by this, by the speed setting.
// Each faster setting scales them by about 0.63, the square root of 0.4,
// so two steps give 0.4. The others belong to ERA.
const float combatManager::CombatSpeedMod[COMBAT_SPEED_COUNT] = {
    1.0f, 0.63f, 0.4f, 0.3f, 0.2f, 0.1f, 0.075f, 0.05f, 0.025f, 0.01f
};
const combatManager::TArcherTraits combatManager::ArcherTraits[kNumTownTypes] = {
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
const SLimitData combatManager::CombatAreaLimits(
    0, 0, LAYOUT_WIDTH - 1, COMBAT_AREA_HEIGHT - 1);
const SLimitData combatManager::DrawbridgeLimits(365, 211, 542, 380);
const SLimitData combatManager::LeftHeroLimits(0, 16, 57, 127);
const SLimitData combatManager::RightHeroLimits(
    LAYOUT_WIDTH - 59, 16, LAYOUT_WIDTH - 1, 127);
const SLimitData combatManager::MainBuildingLimits(
    LAYOUT_WIDTH - 58, 160, LAYOUT_WIDTH - 1, 337);
const SLimitData combatManager::UpperTowerLimits(564, 0, 651, 85);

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
    m_replayOffered = false;
    m_replayChosen = false;
}

// The archer owns two sprite handles. Their constructors and destructors
// run for all three positions.

bool combatManager::LoadWallTraitsTable()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "walls.txt");
    if (!sheet)
        return false;
    // Retail bug: The last cover uses row 180. A sheet with only 179
    // or 180 rows passes this check and the final town reads past it.
    if (sheet->GetNumberOfRows() < 179) {
        ResourceManager::Dispose(sheet);
        return false;
    }

    i32 row = 0;
    row++;
    for (i32 townType = 0; townType < kNumTownTypes; townType++) {
        row += 2;
        for (i32 wall = 0; wall < kNumWallSections; wall++) {
            const TSpreadsheetResource::TStringVector& values =
                sheet->GetRow(row);
            TWallTraits& traits = akWallTraits[townType][wall];
            traits.name = values[0];
            traits.hitpoints = static_cast<i16>(atoi(values[1]));
            row++;
        }
    }
    return true;
}

// The opening fanfares are battle00.wav to battle07.wav. The battle's
// music waits for the fanfare at most this long.
static const i32 FANFARE_COUNT = 8;
static const i32 FANFARE_WAIT_MS = 10000;
// How long the hint about the tactics phase stays up.
static const i32 PLACEMENT_HELP_MS = 10000;

// Quick combat skips the visible setup, including the code that restores
// the mouse hex setting and releases the lock on pointer changes.
//
// Retail bug: "Show Combat Mouse Hex" is switched off here and back on only
// in the visible setup, so a quick battle leaves the option off for good,
// and saved so. The HD edition leaves the option alone.
i32 combatManager::Open(i32 newPriority)
{
    m_quickFinish = false;
    m_pointerStack = NULL;
    m_hoverRangeStack = NULL;
    m_rangeKeyHeld = false;
    gpMouseManager->bNoChangePointer = 1;
    const bool keepMouseHex = gHDOptions.active;
    i32 iSaveCombatShowMouseHex = gConfig.bCombatShowMouseHex;
    if (!keepMouseHex)
        gConfig.bCombatShowMouseHex = false;
    bCombatShowIt = 0;
    if (Era::plugins())
        BeginBattleMusic();
    gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);

    // The HD edition keeps the fanfare, to start the battle's music once
    // it has ended, and opens the battle while it plays.
    SAMPLE2 sample2;
    if (!IsQuickCombat()) {
        char tempText[20];
        sprintf(tempText,
                "battle%02d.wav",
                DisplayRandom(1, FANFARE_COUNT) - 1);
        if (SoundsPlayWithoutWaiting())
            sample2 = LoadPlaySampleOn(tempText, SOUND_CHANNEL_EFFECTS);
        else
            sample2 = LoadPlaySample(tempText);
        gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true);
    }

    // The HD layouts make the battle window taller for their panel.
    TCombatWindow::PlaceBattleWindow(TCombatWindow::ChooseLayout());
    SaveScreenPreGrid = new Bitmap16Bit(LAYOUT_WIDTH, COMBAT_AREA_HEIGHT);
    SaveScreenPostGrid = new Bitmap16Bit(LAYOUT_WIDTH, gScreen.battleHeight);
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

    i32 leftTactics = Heroes[COMBAT_ATTACKER]
        ? Heroes[COMBAT_ATTACKER]->SSLevel[eSecSkillBattleTactics] : eMasteryNone;
    i32 rightTactics = Heroes[COMBAT_DEFENDER]
        ? Heroes[COMBAT_DEFENDER]->SSLevel[eSecSkillBattleTactics] : eMasteryNone;
    if (Era::replaceTactics())
        leftTactics = rightTactics = eMasteryNone;
    i32 tacticsSide = rightTactics > leftTactics;
    BattleTacticsAdvantage = leftTactics - rightTactics;
    InPlacementPhase = BattleTacticsAdvantage != 0 && !IsSurrounded
        && !Era::fieldWithoutTactics()
        // At 0x462847 WoG tests the stronger hero's switch even for the
        // computer and in quick combat, before the game's human-only test.
        && (!Era::plugins() || !Heroes[tacticsSide]
            || (Heroes[tacticsSide]->formation & hero::PlacementFormation));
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
    if (InPlacementPhase && !IsQuickCombat()) {
        currControl = BattleTacticsAdvantage <= 0 ? COMBAT_DEFENDER : COMBAT_ATTACKER;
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
        platform::checkMenuItem(hmnuApp, APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT, false);
        platform::checkMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_BLOCKED_HEXES, false);
        platform::checkMenuItem(hmnuApp, APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS, false);
        gpWindowManager->UpdateScreen();
        if (!keepMouseHex)
            gConfig.bCombatShowMouseHex = iSaveCombatShowMouseHex;
        gpMouseManager->bNoChangePointer = 0;
        gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        gpMouseManager->ShowPointer(false);
        gpWindowManager->FadeScreen(FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
        // "game bug fixes extended.dll" (0x462C2B, 0x462C65) starts the battle at once
        // and lets the opening sound play. The music follows it.
        if (!SoundsPlayWithoutWaiting() && !Era::plugins())
            WaitEndSample(sample2, FANFARE_WAIT_MS);

        char tempName[100];
        sprintf(tempName,
                "combat%02d",
                CombatTrackRandom(1, BATTLE_MUSIC_COUNT));
        if (Era::plugins())
            StartMusicAfter(sample2, tempName, FANFARE_WAIT_MS);
        else if (SoundsPlayWithoutWaiting())
            gpSoundManager->QueueMP3AfterSample(sample2, tempName, FANFARE_WAIT_MS);
        else
            gpSoundManager->StartMP3(tempName);
    }
    // The setting also comes back after a quick battle (0x462C6C).
    if (Era::plugins())
        gConfig.bCombatShowMouseHex = iSaveCombatShowMouseHex;

    glTimers[GLOBAL_COMBAT_CYCLE_TIMER_SLOT] = GameTime::Get();
    ResetCycleTimers();
    gpInputManager->Flush();
    ResetMouse();

    combatCommand = SELECT_NULL;
    id = 0x200;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
           "combatManager");

    if (InPlacementPhase
            && gpGame->IsLocalHuman(iPlayer[currControl])
            && gpGame->player[iPlayer[currControl]]
                   .placement_help_enabled
            && !IsQuickCombat()) {
        // A player who skips object messages is not shown the hint
        // either; it is spent all the same. "game bug fixes extended.dll"
        // and gem_fixes.erm (467) jump over the text (0x462D98).
        if (!Era::plugins() && !Era::classicNotice() && !advManager::ObjectMessagesInPanel())
            NormalDialogTimeOut((*GameText)[GENERAL_TEXT_COMBAT_PLACEMENT_HELP],
                                NORMAL_DIALOG_DEFAULT, PLACEMENT_HELP_MS);
        gpGame->player[iPlayer[currControl]].placement_help_enabled = 0;
    }

    chatMan.ResumeTimeOuts();
    netMsgHandlerPause = new CNetMsgHandlerPause();
    if (!InPlacementPhase) {
        // Rules shoot and cast here, so the field has to be on the screen.
        Era::endTactics(*this, false);
        UpdateArmyLuckAndMorale();
    }
    if (Era::plugins() && !InPlacementPhase && !IsQuickCombat()) {
        Era::roundLine(*this, 0);
    }
    NextArmy(false);
    if (!InPlacementPhase)
        Era::firstRound(*this, 0);
    if (mainWindow) {
        mainWindow->UpdateBattleQueue();
        mainWindow->ShowHeroPanels();
    }
    Era::openBattleBars(*this);
    return 0;
}

void combatManager::Close()
{
    Era::closeBattleBars();
    if (Era::plugins())
        CloseBattleMusic();
    // A battle finished with Q gives the quick combat setting back.
    if (m_quickFinish) {
        gConfig.QuickCombat = m_quickCombatBeforeFinish;
        m_quickFinish = false;
    }
    if (!IsQuickCombat())
        gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true,
                                    FADE_ONLY_WITHOUT_HD);

    giCycleType = COLOR_CYCLE_NORMAL;
    gpSoundManager->CancelQueuedMP3();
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
    if (Era::plugins())
        EndBattleMusic();
}

// One of the HD edition's pictures, or NULL when its data folder (or the
// edition) lacks it.
static Bitmap816* LoadHDPicture(const char* name)
{
    if (!gHDOptions.active)
        return NULL;
    std::string bmpName = name;
    const u32 extensionLength = 3;
    bmpName.replace(bmpName.size() - extensionLength, extensionLength, "bmp");
    if (!ResourceManager::FindOverrideFile(name)
        && !ResourceManager::FindOverrideFile(bmpName.c_str()))
        return NULL;
    return ResourceManager::GetBitmap816(name);
}

void combatManager::LoadIcons()
{
    CombatCellGrid = ResourceManager::GetBitmap816(
        "ccellgrd.pcx");
    m_rangeShade = LoadHDPicture("CCNSShd.pcx");
    m_hoverRangeShade = LoadHDPicture("CCNSSh2.pcx");
    CombatCellShaded = ResourceManager::GetBitmap816(
        "ccellshd.pcx");
    NumberWindow = ResourceManager::GetBitmap816(
        "CmNumWin.pcx");

    if (fortificationLevel > eFortificationNone) {
        TWallTraits* traits = akWallTraits[combatTown->townType];
        for (i32 wall = 0; wall < kNumWallSections; wall++) {
            for (i32 icon = 0; icon < MAX_WALL_LEVELS; icon++) {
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

    for (i32 side = 0; side < NUM_SIDES; side++) {
        cmbtHeroFrameType[side] = chs_stand;
        cmbtHeroFrameIndex[side] = 0;
        if (Heroes[side]) {
            cmbtHero[side] = Era::combatPortrait(*Heroes[side]);
            if (!cmbtHero[side])
                cmbtHero[side] = ResourceManager::GetSprite(
                    sCmbtHero[
                        akHeroClassTraits[Heroes[side]->hero_class].m_townType][
                        akHeroTraits[Heroes[side]->id].m_sex].SpriteName);
            cmbtHeroFlag[side] = ResourceManager::GetSprite(side == COMBAT_ATTACKER
                ? "CmFlagL.def"
                : "CmFlagR.def");
            SetPlayerPaletteColors(cmbtHeroFlag[side]->GetPalette16(),
                iPlayer[side]);
        } else {
            cmbtHero[side] = NULL;
            cmbtHeroFlag[side] = NULL;
        }
    }
}

void combatManager::FreeIcons()
{
    ResourceManager::Dispose(m_rangeShade);
    ResourceManager::Dispose(m_hoverRangeShade);
    i32 group;
    for (group = 0; group < kNumWallSections; ++group) {
        for (i32 icon = 0; icon < MAX_WALL_LEVELS; ++icon) {
            if (wallImages[group][icon])
                ResourceManager::Dispose(wallImages[group][icon]);
        }
    }

    for (std::vector<TObstacle>::iterator obstacle = Obstacles.begin();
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
void combatManager::LoadArmies(bool is_surrounded)
{
    Era::castField();
    Era::battleOpens(*this);
    const Era::OpeningFormation formation(*this, is_surrounded);
    i32 i;
    Era::machineStart(*this);
    Era::forgetGifts();
    for (i32 sideIndex = 0; sideIndex < NUM_SIDES; ++sideIndex) {
        const ECombatSide side = ECombatSide(sideIndex);
        for (i = 0; i < MAX_COMBAT_ARMIES; i++) {
            Armies[side][i].numTroops = 0;
            Armies[side][i].armyType = eCreatureNone;
            Armies[side][i].InitClean();
        }
        numArmies[side] = 0;
        hero* combatHero = Heroes[side];
        armyGroup* group = ArmyGroups[side];
        i32 placed = 0;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (ArmyGroups[side]->armies[i] != eCreatureNone) {
                army& thisArmy = Armies[side][placed];
                const i32 hex = formation.hex[side * armyGroup::ARMY_GROUP_SLOT_COUNT + i];
                thisArmy.Init(group->armies[i], group->numTroops[i], combatHero,
                              side, placed, hex, i);
                thisArmy.LoadResources();
                placed++;
            }
        }
        if (combatHero && !is_surrounded && !Era::fieldWithoutMachines()) {
            if (fortificationLevel > eFortificationNone && side == COMBAT_ATTACKER) {
                Armies[side][placed].Init(eCreatureCatapult, 1, combatHero,
                                          side, placed, LEFT_CATAPULT_GRIDINDEX, -1);
                Armies[side][placed].LoadResources();
                placed++;
            }
            // A Ballista, a First Aid Tent and an Ammo Cart. The walls take
            // the place of the defender's Ballista.
            static const struct {
                TArtifact item;
                TCreatureType type;
                i32 hex[NUM_SIDES];
            } machines[] = {
                {eArtifactBallista, eCreatureBallista, {LEFT_BALLISTA_GRIDINDEX, RIGHT_BALLISTA_GRIDINDEX}},
                {eArtifactFirstAidTent, eCreatureFirstAidTent, {LEFT_FIRSTAID_GRIDINDEX, RIGHT_FIRSTAID_GRIDINDEX}},
                {eArtifactAmmoCart, eCreatureAmmoCart, {LEFT_AMMOCART_GRIDINDEX, RIGHT_AMMOCART_GRIDINDEX}},
            };
            enum { BallistaRow, FirstAidTentRow, AmmoCartRow, MachineRows };
            for (i = 0; i < MachineRows; ++i) {
                if ((i == BallistaRow && fortificationLevel != eFortificationNone && side == COMBAT_DEFENDER)
                    || !combatHero->IsWieldingArtifact(machines[i].item))
                    continue;
                Armies[side][placed].Init(machines[i].type, 1, combatHero, side, placed,
                                          machines[i].hex[side], Era::NoSlot);
                Armies[side][placed].LoadResources();
                placed++;
            }
        }
        if (side == COMBAT_DEFENDER && fortificationLevel >= eFortificationCitadel) {
            i32 numArchers;
            i32 archerLevel;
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
    Era::clearRounds();
    // OnSetupBattlefield, from the file with the highest number to those without one.
    Era::armiesFormed(*this);
    Era::towersFree();
    Era::battleSetup(*this);
    // The guards of a creature bank leave no room for more tents.
    if (!is_surrounded && !Era::fieldWithoutMachines())
        Era::pitchTents(*this);
}

// The army's handles release their own resources. Only the sound needs
// to be stopped here.
void combatManager::FreeArmies()
{
    Era::castOver();
    gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);
}

void combatManager::SetupCombat(type_point point, hero* leftHero, armyGroup* leftArmyGroup, i32 right_player, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, i32 x, i32 y, i32 iSeed, bool is_surrounded)
{
    giSeed = iSeed;
    SeedBattleRandom(x * 0x1aed3 + y * 0x28f79 + 0x13ea1);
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
    for (i32 i = 0; i < NUM_SIDES; i++) {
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
    Era::fieldChosen(*this, map_point);
    if (Era::rematchTerrain())
        m_magicTerrain = TSpecialTerrainType(Era::rematchTerrain());
    IsSurrounded = is_surrounded;
    cBkgName = GetBackgroundName();
}

// Save the defender's original stats before applying the town bonuses.
void combatManager::InitNonVisualVars()
{
    in_second_phase = false;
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
        // DoVictory writes this value back. Keep the combat-only equipment bonus out.
        OriginalPowerSkill = Heroes[COMBAT_DEFENDER]->GetAdventurePrimarySkill(ePriSkillPower);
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
                // "game bug fixes extended.dll" (0x4639FE, 0x463A31) exchanges the two.
                if (combatTown->HasBuilding(const_blood_obelisk, true))
                    Heroes[COMBAT_DEFENDER]->AdjustPrimarySkill(
                        Era::plugins() ? ePriSkillDefense : ePriSkillAttack, 2);
                if (combatTown->HasBuilding(const_glyphs_of_fear, true))
                    Heroes[COMBAT_DEFENDER]->AdjustPrimarySkill(
                        Era::plugins() ? ePriSkillAttack : ePriSkillDefense, 2);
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
        Heroes[COMBAT_ATTACKER] ? Heroes[COMBAT_ATTACKER]->GetPrimarySkill(ePriSkillPower) : 0;
    iSideSpellPower[COMBAT_DEFENDER] =
        Heroes[COMBAT_DEFENDER] ? Heroes[COMBAT_DEFENDER]->GetPrimarySkill(ePriSkillPower) : 0;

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
    // Redundant.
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

// One stack gives its side the terrain flag.
void combatManager::CheckNativeTerrain()
{
    for (i32 side = 0; side < NUM_SIDES; side++) {
        OnNativeTerrain[side] = 0;
        for (i32 slot = 0; slot < numArmies[side]; slot++) {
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
void combatManager::SetupAdjacencyArray()
{
    for (i32 hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        const i32 right = RowIsOdd(GridY(hex)) ? 0 : 1;
        const i32 northEast = hex - COMBAT_GRID_ROW_STRIDE + right;
        const i32 southEast = hex + COMBAT_GRID_ROW_STRIDE + right;
        // Clockwise from NE. The two vertical attack positions of a
        // wide creature are resolved by GetAdjacentCellIndex instead.
        const i32 neighbors[COMBAT_DIRECTION_COUNT] = {
            northEast, hex + 1, southEast, southEast - 1, hex - 1, northEast - 1
        };
        const bool leftEdge = GridX(hex) == 0;
        const bool rightEdge = GridX(hex) == COMBAT_GRID_LAST_COLUMN;
        for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST;
             direction < COMBAT_DIRECTION_COUNT; direction = ECombatDirection(direction + 1)) {
            const i32 next = neighbors[direction];
            // A step off either edge would wrap into the next or previous row.
            const bool outward = (leftEdge && direction >= COMBAT_DIRECTION_SOUTHWEST)
                              || (rightEdge && direction <= COMBAT_DIRECTION_SOUTHEAST);
            if (outward || !ValidHex(next) || InInvisibleColumn(next))
                gAdjacentIndex[hex][direction] = INVALID_HEX_INDEX;
            else
                gAdjacentIndex[hex][direction] = static_cast<i16>(next);
        }
    }
}

void combatManager::UpdateArmyGroup(i32 whichSide)
{
    i32 slot;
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
void combatManager::GenerateMap()
{
    i32 y;
    for (y = 0; y < COMBAT_GRID_ROW_COUNT; y++) {
        for (i32 x = 0; x < COMBAT_GRID_ROW_STRIDE; x++) {
            hexcell* tcell = &GetCell(x, y);
            tcell->refX = static_cast<i16>(
                (x - 1) * COMBAT_HEX_WIDTH
                + (RowIsOdd(y) ? COMBAT_HEX_WIDTH / 2 : COMBAT_HEX_WIDTH) + COMBAT_GRID_LEFT);
            tcell->refY = static_cast<i16>((y + 1) * COMBAT_HEX_ROW_STEP + COMBAT_GRID_TOP);
            tcell->hexULX = static_cast<i16>(
                (x - 1) * COMBAT_HEX_WIDTH
                + (RowIsOdd(y) ? 0 : COMBAT_HEX_WIDTH / 2) + COMBAT_GRID_LEFT);
            tcell->hexULY = static_cast<i16>(y * COMBAT_HEX_ROW_STEP + COMBAT_GRID_TOP);
            tcell->hexBRX = static_cast<i16>(tcell->hexULX + COMBAT_HEX_WIDTH);
            tcell->hexBRY = static_cast<i16>(tcell->hexULY + COMBAT_HEX_ROW_STEP);
            tcell->fullHexBRY = static_cast<i16>(tcell->hexULY + COMBAT_HEX_HEIGHT);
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

// WoG asks for this kind of a garrison too, although no gate has it.
enum { UnusedAntiMagicGate = 4 };

void combatManager::DetermineCombatTerrain()
{
    m_magicTerrain = MAGIC_TERRAIN_INVALID;
    OnBoats = false;
    OnAntiMagicGarrison = false;

    TTerrainType terrain;
    if (combatTown) {
        terrain = combatTown->GetNativeTerrain();
    } else if ((Era::waterBattle(Heroes[COMBAT_DEFENDER]) && EventCell->GroundSet==eTerrainWater)
            || (Heroes[COMBAT_ATTACKER] && (Heroes[COMBAT_ATTACKER]->flags & hero::HERO_FLAG_IN_BOAT))
            || (Heroes[COMBAT_DEFENDER] && (Heroes[COMBAT_DEFENDER]->flags & hero::HERO_FLAG_IN_BOAT))
            || (EventCell->get_map_object() == SHIPWRECK
                && EventCell->is_trigger)
            || (EventCell->get_map_object() == DERELICT_SHIP
                && EventCell->is_trigger)) {
        terrain = eTerrainWater;
        OnBoats = true;
    } else if (!Era::plugins() && map_point.z > MAP_LEVEL_SURFACE && !gMirroredMap.active) {
        // The underground of a mirrored map is open land. "game bug fixes
        // extended.dll" (0x464044) goes by the ground there as well.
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
    case GARRISON:
        OnAntiMagicGarrison = EventCell->objectIndex == GARRISON_ANTI_MAGIC || EventCell->objectIndex == UnusedAntiMagicGate;
        break;
    default: {
        // Keep the coastal backdrop when no magic terrain overrides it.
        const TSpecialTerrainType magic = NewmapCell::spellMasteryTerrain(specialTerrain);
        if (magic != MAGIC_TERRAIN_INVALID)
            m_magicTerrain = magic;
        break;
    }
    }
}

const char* combatManager::GetBackgroundName()
{
    // Siege backgrounds take precedence over magic terrain. The coast
    // has its own beach image, so its slot in the magic table is empty.
    static const char* const SiegeBkgNames[kNumTownTypes + 1] = {
        "SgCsBack.pcx", "SgRmBack.pcx", "SgTwBack.pcx", "SgInBack.pcx",
        "SgNcBack.pcx", "SgDnBack.pcx", "SgStBack.pcx", "SgFrBack.pcx",
        "SgElBack.pcx", NULL
    };
    static const char* const magicTerrainBkgNames[] = {
        NULL, "CmBkMag.pcx", "CmBkCur.pcx", "CmBkHG.pcx", "CmBkEF.pcx", "CmBkCF.pcx", "CmBkLP.pcx", "CmBkFF.pcx",
        "CmBkRK.pcx", "CmBkMC.pcx"
    };
    // Water normally uses the boat and deck images above. A water battle
    // that still reaches this table (a hero on water without the boat
    // flag) shows the deck; the original had no name there and the
    // battle screen asked for a null picture. Rock has no background.
    static const char* const CombatBkgNames[kNumTerrainTypes][3] = {
        { "CmBkDrDd.pcx", "CmBkDrMt.pcx", "CmBkDrTr.pcx" },
        { "CmBkDes.pcx", "CmBkDes.pcx", "CmBkDes.pcx" },
        { "CmBkGrTr.pcx", "CmBkGrMt.pcx", "CmBkGrTr.pcx" },
        { "CmBkSnTr.pcx", "CmBkSnMt.pcx", "CmBkSnTr.pcx" },
        { "CmBkSwmp.pcx", "CmBkSwmp.pcx", "CmBkSwmp.pcx" },
        { "CmBkRgh.pcx", "CmBkRgh.pcx", "CmBkRgh.pcx" },
        { "CmBkSub.pcx", "CmBkSub.pcx", "CmBkSub.pcx" },
        { "CmBkLava.pcx", "CmBkLava.pcx", "CmBkLava.pcx" },
        { "CmBkDeck.pcx", "CmBkDeck.pcx", "CmBkDeck.pcx" },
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
        background = "CmBkBoat.pcx";
    } else if (OnBoats) {
        background = "CmBkDeck.pcx";
    } else if (m_magicTerrain == MAGIC_TERRAIN_COAST) {
        background = "CmBkBch.pcx";
    } else {
        i32 sceneryVariant = gpAdvManager->MoreTreesNear(map_point);
        background = CombatBkgNames[combatTerrain][sceneryVariant];
    }

    iCombatCycleType = COLOR_CYCLE_COMBAT;
    combatFringe = -1;
    if (Era::rematchTerrain())
        return background;
    return Era::fieldPicture(background);
}

i32 combatManager::GetGridIndex(i32 x, i32 y) const
{
    if (combatManager::LeftHeroLimits.Contains(x, y))
        return LEFT_GENERAL_GRIDINDEX;
    if (combatManager::RightHeroLimits.Contains(x, y))
        return RIGHT_GENERAL_GRIDINDEX;
    if (combatManager::MainBuildingLimits.Contains(x, y))
        return MAIN_BUILDING_GRIDINDEX;
    if (combatManager::UpperTowerLimits.Contains(x, y))
        return UPPER_TOWER_GRIDINDEX;

    i32 py = y - COMBAT_GRID_TOP;
    i32 px = x - (COMBAT_GRID_LEFT - COMBAT_HEX_WIDTH);
    i32 row = py / COMBAT_HEX_ROW_STEP;
    if (!RowIsOdd(row))
        px -= COMBAT_HEX_WIDTH / 2;
    i32 col = px / COMBAT_HEX_WIDTH;
    if (px >= 0 && px < COMBAT_GRID_FULL_WIDTH
        && py >= 0 && py < COMBAT_GRID_HEIGHT) {
        i32 depth = py % COMBAT_HEX_ROW_STEP;
        if (depth < COMBAT_HEX_OVERLAP) {
            // The top corners belong to the previous row.
            // Across and depth are in pixels.
            //
            //      0         22        44
            //    0 +----------+----------+
            //      | above   / \   above |
            //      |    /           \    |
            //   10 +/     this hex      \+
            i32 across = px % COMBAT_HEX_WIDTH;
            i32 slope = abs(across - COMBAT_HEX_WIDTH / 2) / 2;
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
void combatManager::CombineGroups(armyGroup* src, armyGroup* dest)
{
    if (!src || !dest)
        return;

    i32 i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (dest->IsMember(src->armies[i])) {
            dest->Add(src->armies[i], src->numTroops[i]);
            src->Dismiss(i);
        }
    }

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (src->armies[i] != eCreatureNone) {
            for (i32 j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; ++j) {
                if (dest->armies[j] == eCreatureNone) {
                    dest->Add(src->armies[i], src->numTroops[i], j);
                    src->Dismiss(i);
                }
            }
        }
    }
}

void combatManager::CheckApplyGoodMorale(ECombatSide group, i32 index)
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
    if (!Era::goodMorale(stack->GetMorale(false)))
        return;
    stack->sMonInfo.attributes &= ~creatureDone;
    stack->sMonInfo.attributes |= creatureMorale;
    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample(
            "GoodMrle.wav");
        SpellEffect(eSpellEffectMirth, stack, DEFAULT_FRAME_DELAY, false);
        sprintf(gText, (*GameText)[GENERAL_TEXT_GOOD_MORALE_FORMAT],
            stack->GetName());
        mainWindow->combat_message(gText, true, false);
        WaitEndSample(sample);
    }
    UpdateGrid(0, 1);
    DrawFrame();
}

i32 combatManager::CheckApplyBadMorale(ECombatSide group, i32 index)
{
    if (group < 0 || index < 0)
        return 0;
    army* stack = &Armies[group][index];
    // Each negative point is twice as likely to trigger as a positive one.
    if (!Era::badMorale(stack->GetMorale(false)))
        return 0;
    // Computer players escape one in four bad morale rolls.
    if (!IsHuman[group] && CombatChoiceRandom(1, 4) == 1)
        return 0;
    stack->sMonInfo.attributes |= creatureDone;
    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample("BadMrle.wav");
        sprintf(gText,
            (*GameText)[GENERAL_TEXT_BAD_MORALE_FORMAT],
            stack->GetName());
        mainWindow->combat_message(gText, true, false);
        SpellEffect(eSpellEffectSorrow, stack, DEFAULT_FRAME_DELAY, true);
        WaitEndSample(sample);
    }
    return 1;
}

bool combatManager::check_fear(army* selected)
{
    if (selected->Is(creatureNoMorale) || Era::marked(selected, Era::TraitFearless))
        return false;
    if (selected->armyType == eCreatureAzureDragon)
        return false;

    i32 opposingSide = 1 - selected->get_controlling_side();
    // Retail bug: A clone whose time ran out keeps its numTroops, and
    // nobody asks whether the stack is dead. Gone Azure Dragon clones
    // still frighten the enemy.
    i32 azureDragons = Era::fearsome(*this, opposingSide);
    if (!azureDragons)
        return false;
    if (GameRand() % 10 > 0)
        return false;

    selected->sMonInfo.attributes |= creatureDone;
    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample("Fear.wav");
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_COMBAT_FEAR_FORMAT],
                // "Fear causes the ... to freeze in panic", as others than Azure
                // Dragons can cause it.
                Era::plugins() ? Era::wogText(Era::Wog::Fear) : GetArmyName(eCreatureAzureDragon, azureDragons),
                selected->GetName());
        mainWindow->combat_message(gText, true, false);
        SpellEffect(eSpellEffectFear, selected, DEFAULT_FRAME_DELAY, true);
        WaitEndSample(sample);
    }
    return true;
}

// A catapult on an open field shoots like other creatures (ERA).
static bool StartsSiege(const army* stack)
{
    return stack->armyType == eCreatureCatapult && !Era::fieldCatapult(stack);
}

// Extra morale turns, towers and catapults have priority. Waiting
// reverses speed order. Equal speeds alternate sides when possible.
bool combatManager::moves_first(
    const army* incumbent, const army* candidate)
{
    TTurnOrderKey first = {
        incumbent->Is(creatureMorale), incumbent->armyType, StartsSiege(incumbent),
        incumbent->GetSpeed(), incumbent->group, incumbent->index
    };
    TTurnOrderKey second = {
        candidate->Is(creatureMorale), candidate->armyType, StartsSiege(candidate),
        candidate->GetSpeed(), candidate->group, candidate->index
    };
    return acts_first(first, second, in_second_phase, currArmyGroup);
}

bool combatManager::acts_first(const TTurnOrderKey& incumbent,
                               const TTurnOrderKey& candidate,
                               bool secondPhase, ECombatSide lastGroup)
{
    if (incumbent.morale != candidate.morale)
        return incumbent.morale;

    if ((incumbent.type == eCreatureArrowTower)
        != (candidate.type == eCreatureArrowTower))
        return incumbent.type == eCreatureArrowTower;

    if (incumbent.siege != candidate.siege)
        return incumbent.siege;

    if (incumbent.speed != candidate.speed) {
        if (secondPhase)
            return incumbent.speed < candidate.speed;
        return incumbent.speed > candidate.speed;
    }
    if (incumbent.group != candidate.group)
        return incumbent.group != lastGroup;
    return incumbent.index < candidate.index;
}

// NextArmy run over a copy of each stack's turn flags. The current stack
// has its turn first. A new round clears the flags and counts the spells
// down (GetSpeedInRound and the like). Stacks that NextArmy would pass
// over are left out: the incapacitated, the dead and the ammo cart.
// While the ERA rules run the order is theirs (era_turns.h).
void combatManager::PredictTurnOrder(std::vector<TPredictedTurn>& turns,
                                     u32 count)
{
    // A round in which no stack can act still ends, so give up only
    // well past what a queue can show.
    const i32 lastRound = 2 * static_cast<i32>(count) + 2;
    u32 flags[NUM_SIDES][MAX_COMBAT_ARMIES + 1];
    const u32 turnFlags = creatureDone | creatureWaiting | creatureMorale;
    // A round's two phases: the stacks in their order, then those that waited.
    const i32 orderPhase = 1;
    const i32 waitPhase = 2;
    i32 group;
    i32 i;

    turns.clear();
    if (Era::plugins()) {
        std::vector<Era::BattleTurn> upcoming(count);
        const i32 listed = count ? Era::upcomingTurns(*this, in_second_phase, &upcoming[0], count) : 0;
        for (i = 0; i < listed; i++) {
            TPredictedTurn turn = { upcoming[i].stack, upcoming[i].round };
            turns.push_back(turn);
        }
        return;
    }
    for (group = 0; group < NUM_SIDES; group++) {
        for (i = 0; i < numArmies[group]; i++)
            flags[group][i] = Armies[group][i].sMonInfo.attributes & turnFlags;
    }

    ECombatSide lastGroup = currArmyGroup;
    bool secondPhase = in_second_phase;
    if (currArmyIndex >= 0 && currArmyIndex < numArmies[currArmyGroup]) {
        army* current = get_current_army();
        if (current->IsPresentInRound(TPredictedTurn::THIS_ROUND)) {
            TPredictedTurn turn = { current, TPredictedTurn::THIS_ROUND };
            turns.push_back(turn);
            flags[currArmyGroup][currArmyIndex] |= creatureDone;
        }
        // After the attacker's catapult NextArmy continues as if the
        // defender had acted.
        if (current->armyType == eCreatureCatapult && currArmyGroup == COMBAT_ATTACKER)
            lastGroup = COMBAT_DEFENDER;
    }

    for (i32 roundsAhead = 0; roundsAhead <= lastRound && turns.size() < count; roundsAhead++) {
        if (roundsAhead > 0) {
            secondPhase = false;
            for (group = 0; group < NUM_SIDES; group++) {
                for (i = 0; i < numArmies[group]; i++)
                    flags[group][i] = 0;
            }
        }
        for (i32 phase = secondPhase + orderPhase; phase <= waitPhase && turns.size() < count;
             phase++) {
            for (;;) {
                army* best = NULL;
                TTurnOrderKey bestKey = { false, eCreatureNone, false, 0, COMBAT_ATTACKER, 0 };
                for (group = 0; group < NUM_SIDES; group++) {
                    for (i = 0; i < numArmies[group]; i++) {
                        army* stack = &Armies[group][i];
                        if (flags[group][i] & (creatureDone | creatureWaiting))
                            continue;
                        if (!stack->IsPresentInRound(roundsAhead)
                            || stack->IsIncapacitatedInRound(roundsAhead)
                            || stack->armyType == eCreatureAmmoCart)
                            continue;
                        TTurnOrderKey key = {
                            (flags[group][i] & creatureMorale) != 0, stack->armyType, StartsSiege(stack),
                            stack->GetSpeedInRound(roundsAhead), stack->group, stack->index
                        };
                        if (best && acts_first(bestKey, key, secondPhase, lastGroup))
                            continue;
                        best = stack;
                        bestKey = key;
                    }
                }
                if (!best || turns.size() >= count)
                    break;
                TPredictedTurn turn = { best, roundsAhead };
                turns.push_back(turn);
                flags[best->group][best->index] |= creatureDone;
                lastGroup = best->armyType == eCreatureCatapult
                    && best->group == COMBAT_ATTACKER
                    ? COMBAT_DEFENDER : best->group;
            }
            if (phase == orderPhase) {
                secondPhase = true;
                for (group = 0; group < NUM_SIDES; group++) {
                    for (i = 0; i < numArmies[group]; i++)
                        flags[group][i] &= ~creatureWaiting;
                }
            }
        }
    }
}

// Choose a stack from the first phase before releasing those that waited.
// Fear and bad morale can cost a stack its turn only in the first phase.
bool combatManager::NextArmy(bool checking_for_bad_morale)
{
    Era::restoreMode(*this);
    army* best = NULL;
    army* stack;
    i32 group;
    i32 i;

    if (currArmyIndex >= 0 && currArmyGroup == COMBAT_ATTACKER) {
        stack = get_current_army();
        if (stack->armyType == eCreatureCatapult && !Era::fieldCatapult(stack)) {
            currArmyGroup = COMBAT_DEFENDER;
            currArmyIndex = 0;
        }
    }
    for (i32 phase = (in_second_phase != 0) + 1; phase <= 2; phase++) {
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
                    if (Era::plugins() && stack->sMonInfo.numShots < 1) {
                        if (Era::fieldCatapult(stack))
                            continue;
                        if (IsSiegeWeapon(stack->armyType)) {
                            if (stack->Is(creatureShootingArmy))
                                continue;
                        } else {
                            stack->sMonInfo.attributes &= ~creatureCatapult;
                        }
                    }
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
                best = Era::resumeTurn(best);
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
void combatManager::SetNextArmy(ECombatSide group, i32 index)
{
    army* stack = &Armies[group][index];
    currArmyGroup = group;
    currArmyIndex = index;
    currControl = stack->get_controlling_side();
    if (!InPlacementPhase) {
        Era::regainTurn(*stack);
        // A new shape keeps the actor's slot but loses its spells.
        const TCreatureType before = stack->armyType;
        Era::stackTurn(*this, *stack, in_second_phase || stack->Is(creatureMorale));
        if (stack->armyType != before)
            currControl = stack->get_controlling_side();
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
            if (Era::plugins())
                UpdateArmyLuckAndMorale();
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
                        SAMPLE2 sample = LoadPlaySample("ManaDrai.wav");
                        std::string result;
                        if (stack->numTroops == 1)
                            result = format_string(
                                (*GameText)[
                                    GENERAL_TEXT_COMBAT_MANA_DRAIN_ONE_FORMAT],
                                stack->GetName(),
                                drained->get_name());
                        else
                            result = format_string(
                                (*GameText)[
                                    GENERAL_TEXT_COMBAT_MANA_DRAIN_MANY_FORMAT],
                                stack->GetName(),
                                drained->get_name());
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
        default:
            // Other stacks have no special start-of-turn action here.
            break;
        }
    }
    m_selectorArmy = NULL;
    GetControl();
}

bool combatManager::CombatIsOver() const
{
    for (i32 side = 0; side < NUM_SIDES; side++) {
        if (SideSurrendered[side] || SideRetreated[side])
            return true;
        bool hasArmy = false;
        for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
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

bool combatManager::IsWinner(ECombatSide this_side) const
{
    const ECombatSide other_side = opposite_combat_side(this_side);
    i32 slot;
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

TWallTargetId combatManager::GetTargetWallIndex(i32 grid_index)
{
    for (i32 i = 0; i < kNumWallTargets; i++) {
        if (combatManager::wallTargets[i].target_hex == grid_index)
            return TWallTargetId(i);
    }
    return const_no_wall_target;
}

void combatManager::DamageWall(TWallTargetId target_wall, i32 damage)
{
    if (damage <= 0)
        return;

    i32 strength;
    i32 wallId;
    strength = get_wall_strength(target_wall);
    strength -= damage;
    if (strength < 0)
        strength = 0;

    if (strength == 0) {
        TArcherID destroyed = kNumArchers;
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
            destroyed = eArcherUpperTower;
            break;
        case eTargetLowerTower:
            wallLevel[eWallSectionLowerTowerCover] = 0;
            wall_frame[eWallSectionLowerTowerCover] = 0;
            destroyed = eArcherLowerTower;
            break;
        case eTargetMainBuilding:
            wallLevel[eWallSectionMainBuildingCover] = 0;
            wall_frame[eWallSectionMainBuildingCover] = 0;
            destroyed = eArcherMainBuilding;
            break;
        case const_no_wall_target:
        case kNumWallTargets:
            // Only real targets have a destruction effect.
            break;
        }
        if (destroyed != kNumArchers) {
            // EarthquakeBug (0x465656) leaves the first defending stack
            // alone when the tower has no archer and its slot is still 0.
            army& archer = Armies[COMBAT_DEFENDER][Archers[destroyed].m_armySlot];
            if (!Era::plugins() || archer.index != 0)
                archer.sMonInfo.attributes |= creatureDead;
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
void combatManager::KeepAttack(i32 iTowerPos)
{
    army* tower = get_current_army();
    i32 archerIndex;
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
    i32 sequence;
    i32 ATTACK_PERIOD;

    if (!IsQuickCombat()) {
        i32 destX = target->MidX();
        const i32 destY = target->MidY();
        archer->Facing = destX >= archer->X ? FACING_RIGHT : FACING_LEFT;
        i32 start_x;
        i32 start_y;
        i32 missile_dir;
        GetMissileStartingPosition(archer->type, archer->X,
                                   archer->Y, archer->Facing, destX,
                                   destY, archer->Missile,
                                   &start_x, &start_y, &sequence,
                                   &missile_dir);
        sprintf(gText,
                "%sshot.82m",
                akCreatureTypeTraits[archer->type].cSamplePrefix);
        sample2 = LoadPlaySample(gText);

        const i32 numFrames = info->iAttackFrames > 0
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

    i32 damage = 0;
    i32 iNumArchers = tower->numTroops;
    for (i32 shot = 0; shot < iNumArchers; shot++)
        damage += SRandom(2, 4);
    double scaledDamage = damage;
    damage = static_cast<i32>(
        scaledDamage * target->ComputeDefenderDamageReduction(true));
    if (damage <= 0)
        damage = 1;
    damage = Era::siegeDamage(Heroes[COMBAT_DEFENDER], damage, false);
    Era::towerShot(*target);

    i32 killed = Era::strike(*target, damage);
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

void combatManager::chooseArrowTowerAction()
{
    i32 archerLevel;
    i32 numArchers;
    combatTown->CalcNumLevelArchers(&numArchers, &archerLevel);
    army* tower = get_current_army();
    if (tower->gridIndex != MAIN_BUILDING_GRIDINDEX)
        numArchers = (numArchers + 1) / 2;

    i32 target = ChooseBallistaTarget(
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
i32 combatManager::ExperienceValueOfStack(i32 whichGroup)
{
    i32 total = 0;
    for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; ++slot) {
        const army& a = Armies[whichGroup][slot];
        if (a.armyType != eCreatureNone && !a.Is(creatureSummoned)
            && !a.Is(creatureSiegeWeapon)) {
            // A figure beside the army has its own starting health. Ordinary
            // troops and bank guards still use the standard experience.
            const i32 hp = Heroes[whichGroup] && a.origPos < 0 && Era::Catalog::creatureCommander(a.armyType) && Era::plugins()
                ? a.origHitPoints : akCreatureTypeTraits[a.armyType].hitPoints;
            total += (a.origNumTroops - a.numTroops) * hp;
        }
    }
    if (Heroes[whichGroup])
        total += 500;
    return total;
}

void combatManager::ResetHitByCreature()
{
    for (i32 side = 0; side < NUM_SIDES; side++) {
        for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; slot++)
            Armies[side][slot].hitByCreature = false;
    }
}

static void putObstacle(combatManager& battle, const combatManager::TObstacleInfo* shape, i32 hex)
{
    combatManager::TObstacle new_obstacle;
    new_obstacle.sprite = ResourceManager::GetSprite(shape->FileName);
    new_obstacle.info = shape;
    new_obstacle.grid_index = static_cast<u8>(hex);
    new_obstacle.owner = Era::CatalogSideNone;
    new_obstacle.is_visible = true;
    new_obstacle.damage = 0;
    new_obstacle.duration = 0;
    new_obstacle.dispel_effect = eSpellEffectNone;
    battle.Obstacles.push_back(new_obstacle);
    battle.PlaceObstacle(new_obstacle, battle.Obstacles.size() - 1, hex, hexcell::IS_BLOCKED);
}

// The anchor ranges from hex 18 (row 1, column 1) to hex 168
// (row 9, column 15). The shape itself must leave two playable
// columns clear on each flank.
//
//    column   0  1  2  3 ... 13 14 15 16
//             |  .  .  # ...  #  .  .  |   # allowed, | hidden
bool combatManager::place_obstacle(i32 obstacle_id)
{
    const TObstacleInfo* const shape = &ObstacleInfo[obstacle_id];
    const i32 clearColumns = 2;
    TPickANumber hex_picker(
        GetHexIndex(COMBAT_GRID_FIRST_PLAYABLE_COLUMN, 1),
        GetHexIndex(COMBAT_GRID_LAST_PLAYABLE_COLUMN, COMBAT_GRID_ROW_COUNT - 2));
    i32 hex;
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
        for (i32 i = 0; i < shape->numSquares; i++) {
            i32 cellIndex = hex + shape->sOffsets[i];
            if (base_row_is_odd && !RowIsOdd(GridY(cellIndex)))
                cellIndex--;
            i32 cellColumn = GridX(cellIndex);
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
            i32 wallColumn = wallCell[GridY(hex)];
            if (wallColumn == DOOR_GRIDINDEX)
                wallColumn -= 3;
            if (hex + shape->width >= wallColumn - 2)
                continue;
        }
        break;
    }

    putObstacle(*this, shape, hex);
    return true;
}

// Without a look at what is there already, as the scripts of WoG do it.
bool combatManager::layObstacle(i32 kind, i32 hex)
{
    if (static_cast<u32>(kind) >= sizeof(ObstacleInfo) / sizeof(ObstacleInfo[0]) || !ValidHex(hex))
        return false;
    putObstacle(*this, &ObstacleInfo[kind], hex);
    return true;
}

// A surrounded army gets no obstacles. In sieges before Shadow of Death,
// a Stronghold with at least a Citadel also gets random obstacles.
void combatManager::SetupAndLoadObstacles()
{
    static const i32 blocked_hexes[32] = { 6, 7, 8, 9, 24, 25, 26, 58, 59, 60, 75, 76, 77, 92, 93, 94, 109, 110, 111, 126, 127, 128, 159, 160, 161, 162, 163, 176, 177, 178, 179, 180 };
    ObstacleAnimationFrame = 0;
    iElevationOverlay = -1;
    if (Era::fieldLaid(*this))
        return;
    // BF:C replaces this entire call in PrepareBF, including the seed
    // and discarded draw at the start of the default obstacle generator.
    Era::ObstacleRolls rolls;
    if (IsSurrounded)
        return;

    if (fortificationLevel > eFortificationNone) {
        i32 i;
        for (i = 0; i < kNumWallSections; i++)
            wallLevel[i] = akWallTraits[combatTown->townType][i].hitpoints;
        wallLevel[eWallSectionUpperTowerCover] = 1;
        wallLevel[eWallSectionLowerTowerCover] = 1;
        wallLevel[eWallSectionMainBuildingCover] = 1;
        for (i = 0; i < static_cast<i32>(sizeof(wall_frame) / sizeof(wall_frame[0])); ++i)
            wall_frame[i] = wallLevel[i];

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
            for (i32 row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
                if (row == DRAWBRIDGE_HEX_Y)
                    continue;
                i32 hex = moatCell[row];

                i32 damage;
                if (gpGame->iGameType >= GAME_TYPE_SOD) {
                    damage = g_moatDamage[eTownTower];
                    if (Heroes[COMBAT_DEFENDER]) {
                        i32 cast = ComputeSpellDamage(
                            eSpellLandMine, iSideSpellPower[COMBAT_DEFENDER],
                            Heroes[COMBAT_DEFENDER]->get_spell_level(eSpellLandMine,
                                                       m_magicTerrain),
                            NULL, NULL, NULL, EstimateDamage);
                        if (cast > damage)
                            damage = cast;
                    }
                } else if (Heroes[COMBAT_DEFENDER]) {
                    damage = ComputeSpellDamage(
                        eSpellLandMine, iSideSpellPower[COMBAT_DEFENDER],
                        Heroes[COMBAT_DEFENDER]->get_spell_level(eSpellLandMine,
                                                   m_magicTerrain),
                        NULL, NULL, NULL, EstimateDamage);
                } else {
                    damage = ComputeSpellDamage(eSpellLandMine, 3, eMasteryNone,
                                                NULL, NULL, NULL, EstimateDamage);
                }

                const TObstacleInfo* shape = &LandMineInfo[0];
                TObstacle new_landmine;
                new_landmine.sprite =
                    ResourceManager::GetSprite(shape->FileName);
                new_landmine.info = shape;
                new_landmine.grid_index = static_cast<u8>(hex);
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
        for (i32 i = 0; i < sizeof(blocked_hexes) / sizeof(blocked_hexes[0]);
                i++)
            cell[blocked_hexes[i]].attributes |= hexcell::IS_BLOCKED;
        return;
    }

    i32 budget;
    if (fortificationLevel >= eFortificationCitadel
            && combatTown->townType == eTownStronghold)
        budget = SRandom(10, 16);
    else
        budget = SRandom(5, 12);

    u32 terrainMask = 0;
    u32 specialTerrainMask = 0;
    if (m_magicTerrain != MAGIC_TERRAIN_INVALID)
        specialTerrainMask = 1 << m_magicTerrain;
    else
        terrainMask = 1 << combatTerrain;

    if ((fortificationLevel < eFortificationCitadel
                || combatTown->townType != eTownStronghold)
            && SRandom(1, 100) <= 40) {
        i32 blocked = PlaceLargeObstacle(terrainMask, specialTerrainMask);
        budget -= blocked / 2;
    }

    i32 placed = 0;
    TPickANumber obstacle_picker(0, sizeof(ObstacleInfo) / sizeof(ObstacleInfo[0]) - 1);
    while (placed < budget) {
        i32 obstacleId;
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

i32 combatManager::PlaceLargeObstacle(u32 terrain_mask,
                                      u32 magicTerrainMask)
{
    TPickANumber picker(0, sizeof(sElevationOverlay) / sizeof(sElevationOverlay[0]) - 1);
    i32 obstacleId;
    for (;;) {
        obstacleId = picker.Pick();
        if (obstacleId < 0)
            return 0;
        if ((sElevationOverlay[obstacleId].terrainMask & terrain_mask)
                || (sElevationOverlay[obstacleId].m_specialTerrainMask
                    & magicTerrainMask))
            break;
    }
    i32 count = 0;
    const i32 maxSquares = sizeof(sElevationOverlay[0].blockedSquares)
                         / sizeof(sElevationOverlay[0].blockedSquares[0]);
    for (i32 i = 0; i < maxSquares; i++) {
        if (sElevationOverlay[obstacleId].blockedSquares[i] == INVALID_HEX_INDEX)
            break;
        cell[sElevationOverlay[obstacleId].blockedSquares[i]].attributes |=
            hexcell::IS_BLOCKED;
        count++;
    }
    iElevationOverlay = obstacleId;
    return count;
}

void combatManager::PlaceObstacle(const combatManager::TObstacle& obstacle, i32 id, i32 hex, u32 attributes)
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
    for (i32 i = 0; i < info->numSquares; i++) {
        i32 cellIndex = hex + info->sOffsets[i];
        if (oddRow && !RowIsOdd(GridY(cellIndex)))
            cellIndex--;
        // An obstacle of WoG's battlefields may reach beyond the field, where the original
        // writes to other memory.
        if (Era::plugins() && !ValidHex(cellIndex))
            continue;
        hexcell& tcell = cell[cellIndex];
        tcell.attributes |= attributes;
        tcell.obstacleIndex = id;
    }
    hexcell& anchor = cell[hex];
    anchor.attributes |= hexcell::IS_OBSTACLE_ORIGIN;
    anchor.obstacleIndex = id;
}

void combatManager::PlaceAllObstacles()
{
    u32 terrainMask = 0;
    u32 specialTerrainMask = 0;
    if (m_magicTerrain != MAGIC_TERRAIN_INVALID)
        specialTerrainMask = 1 << m_magicTerrain;
    else
        terrainMask = 1 << combatTerrain;

    TPickANumber obstacle_picker(0, sizeof(ObstacleInfo) / sizeof(ObstacleInfo[0]) - 1);
    while (1) {
        i32 obstacleId;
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

void combatManager::RemoveObstacle(i32 index)
{
    if (index < 0
            || static_cast<u32>(index)
               >= static_cast<u32>(Obstacles.size()))
        return;
    TObstacle* obstacle = &Obstacles[index];
    const TObstacleInfo* shape = obstacle->info;
    bool oddRow = RowIsOdd(GridY(obstacle->grid_index));
    for (i32 i = 0; i < shape->numSquares; i++) {
        i32 cellIndex = obstacle->grid_index + shape->sOffsets[i];
        if (oddRow && !RowIsOdd(GridY(cellIndex)))
            cellIndex--;
        hexcell& tcell = cell[cellIndex];
        tcell.attributes &= ~hexcell::IS_OBSTACLIZED;
        tcell.obstacleIndex = -1;
    }
    hexcell& anchor = cell[obstacle->grid_index];
    anchor.attributes &= ~hexcell::IS_OBSTACLE_ORIGIN;
    anchor.obstacleIndex = -1;
    // Like 0x46681B in Game Bug Fixes Extended, Dispose accepts a missing
    // sprite after clearing the occupied hexes.
    ResourceManager::Dispose(obstacle->sprite);
    obstacle->sprite = NULL;
#if HOMM3_FIX_BUGS
    // The entry stays in the list. Stop its countdown (ResetRound).
    obstacle->duration = 0;
#endif
    // A Fire Wall or Force Field removed by Remove Obstacle kept its
    // duration, so the round countdown removed it a second time, clearing
    // cells another obstacle may hold by then and playing its dispel over
    // an empty spot; the original could crash there. With HD+ a removed
    // obstacle no longer counts down.
    const i32 noCountdown = -1;
    if (gHDOptions.hdPlus)
        obstacle->duration = noCountdown;
}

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
void combatManager::MakeCreaturesVanish()
{
    i32 side;
    i32 index;
    i32 x;
    i32 y;
    i32 width;
    i32 height;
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
        gpWindowManager->SaveFizzleSourceX(OnBattleScreen(x, y, width, height));
        DrawFrame(false, false, true);
        gpWindowManager->FizzleForwardX(
            OnBattleScreen(x, y, width, height),
            static_cast<i32>(
                150.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
    }
}

bool combatManager::should_lower_door(army* this_army, i32 hex) const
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
    i32 second = hex + this_army->OffsetToFront();
    if (second == DOOR_GRIDINDEX || second == COMBAT_HEX_GATE_MOAT
            || second == COMBAT_HEX_OUTER_MOAT)
        return true;
    return false;
}

void combatManager::LowerDoor()
{
    if (IsQuickCombat()) {
        iDoorStatus = DOOR_DOWN;
        return;
    }

    SAMPLE2 sample = LoadPlaySample(
        "drawbrg.82m");
    Extent = combatManager::DrawbridgeLimits;
    for (i32 state = DOOR_UP; state >= DOOR_DOWN; state--) {
        iDoorStatus = state;
        DrawFrame(true, false, true, DEFAULT_FRAME_DELAY, true, true);
    }
    gpSearchArray->lower_door();
    WaitEndSample(sample);
}

void combatManager::RaiseDoor()
{
    if (IsQuickCombat()) {
        iDoorStatus = DOOR_UP;
        return;
    }

    SAMPLE2 sample = LoadPlaySample("drawbrg.82m");
    Extent = combatManager::DrawbridgeLimits;
    for (i32 state = DOOR_DOWN; state <= DOOR_UP; state++) {
        iDoorStatus = state;
        DrawFrame(true, false, true, DEFAULT_FRAME_DELAY, true, true);
    }
    WaitEndSample(sample);
}

// Living stacks and bodies both hold the bridge down. A Fortress
// also needs the outer moat hex clear.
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

bool combatManager::InCastle(i32 index)
{
    i32 row = GridY(index);
    return index >= wallCell[row];
}

bool combatManager::LeftOfMoat(i32 index)
{
    i32 row = GridY(index);
    return index < moatCell[row];
}

bool combatManager::is_adjacent(i32 first, i32 second) const
{
    if (!ValidHex(first) || !ValidHex(second))
        return false;
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST;
         direction < COMBAT_DIRECTION_COUNT; direction = ECombatDirection(direction + 1)) {
        if (gAdjacentIndex[first][direction] == second)
            return true;
    }
    return false;
}

bool combatManager::ShotIsThroughWall(const army* shooter, i32 sourceIndex,
                                      i32 destIndex) const
{
    i32 side = shooter->get_controlling_side();
    TCreatureType shooterType = shooter->armyType;
    if (shooterType == eCreatureMage
            || shooterType == eCreatureArchMage
            || shooterType == eCreatureEnchanter
            || Era::sharpshooter(shooterType) || Era::marked(shooter, Era::TraitOverWalls)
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
bool combatManager::ShotIsNotOptimal(const army* attacker, const army* defender) const
{
    const i32 maxShotRange = Era::stackNumber(*attacker, Era::NumberRange,
        10 + Era::volleyRange(attacker->get_controller()), defender, true);
    i32 side = attacker->get_controlling_side();
    if (Heroes[side]
            && (Heroes[side]->IsWieldingArtifact(eArtifactGoldenBow)
                || Heroes[side]->IsWieldingArtifact(
                    eArtifactBowOfTheSharpshooter)))
        return false;
    if (attacker->armyType == eCreatureArrowTower
            || Era::sharpshooter(attacker->armyType) || Era::marked(attacker, Era::TraitFarShot))
        return false;

    i32 source = attacker->gridIndex;
    i32 dest = defender->gridIndex;
    if (attacker->Is(creatureDoubleWide))
        source = attacker->get_second_grid_index();
    if (get_distance(source, dest) <= maxShotRange)
        return false;
    if (!defender->Is(creatureDoubleWide))
        return true;
    dest = defender->get_second_grid_index();
    return get_distance(source, dest) > maxShotRange;
}

bool combatManager::InLineOfSight(i32 sourceIndex, i32 destIndex) const
{
    if (fortificationLevel == eFortificationNone)
        return true;

    i32 sourceX = GridX(sourceIndex);
    i32 sourceY = GridY(sourceIndex);
    i32 destX = GridX(destIndex);
    i32 destY = GridY(destIndex);
    i32 deltaX = destX - sourceX;
    i32 deltaY = destY - sourceY;
    if (deltaY == 0 && deltaX == 0)
        return true;
    i32 distance;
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
    for (i32 sample = 0; sample < distance * 17; sample++) {
        x += stepX;
        y += stepY;
        i32 hex = GetHexIndex(static_cast<i32>(x), static_cast<i32>(y));
        if (hex == DOOR_GRIDINDEX) {
            if (iDoorStatus == DOOR_UP)
                return false;
        } else {
            for (i32 wall = 0; wall < COMBAT_GRID_ROW_COUNT; wall++) {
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
void combatManager::ShootBallisticMissile(i32 startX, i32 startY, i32 destX,
                                          i32 destY, const CSprite* missile)
{
    TBattleView field;
    if (IsQuickCombat())
        return;

    const i32 ARROW_TRAVEL_DIST = 20;
    const i32 deltaX = destX - startX;
    const i32 deltaY = destY - startY;
    const i32 distance = static_cast<i32>(sqrt(static_cast<double>(
        deltaX * deltaX + deltaY * deltaY)));
    const i32 nframes = (distance + ARROW_TRAVEL_DIST / 2) / ARROW_TRAVEL_DIST;
    // At halfway the sprite is half the horizontal span above the
    // straight line from the launch point to the target.
    const double flatness = 2.0 * abs(deltaX) / nframes;

    i32 width = missile->GetWidth();
    i32 height = missile->GetHeight();
    startX -= width / 2;
    startY -= height / 2;
    i32 x = startX;
    i32 y = startY;

    Bitmap16Bit saved(width, height);
    SLimitData update_area = heroWindowManager::NullLimits;
    const i32 MISSILE_PERIOD = static_cast<i32>(
        100.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);

    i32 frame = 0;
    for (i32 step = 0; step < nframes; step++) {
        u32 next_frame_time = GameTime::Get() + MISSILE_PERIOD;
        if (step != 0) {
            update_area = SLimitData(
                x, y, x + width - 1, y + height - 1);
            x = startX + step * deltaX / nframes;
            y = static_cast<i32>(
                startY + step * (deltaY - (nframes - step) * flatness)
                / nframes);
        }
        saved.Grab(&field, x, y);
        missile->Draw(0, frame, 0, 0, width, height,
                      &field, x, y, false, true);
        update_area.Include(SLimitData(x, y, x + width - 1, y + height - 1));
        update_area.Clip(combatManager::CombatAreaLimits);
        UpdateBattle(update_area);
        redraw_check::buffer("missile", true);
        saved.Draw(0, 0, width, height,
                   &field, x, y, false);
        ++frame;
        if (frame >= missile->GetNumFrames())
            frame = 0;
        GameTime::DelayTil(next_frame_time);
    }
}

// Select one sprite by angle and cycle its frames during the flight.
void combatManager::ShootAnimatedMissile(i32 startX, i32 startY, i32 destX,
                                         i32 destY, i32 nsprites,
                                         const float* angles,
                                         const char* const* file_names)
{
    TBattleView field;
    if (IsQuickCombat())
        return;

    const i32 deltaX = destX - startX;
    i32 deltaY = destY - startY;
    bool flipped = deltaX < 0;
    const i32 distance = static_cast<i32>(sqrt(static_cast<double>(
        deltaX * deltaX + deltaY * deltaY)));
    const i32 ARROW_TRAVEL_DIST = 31;
    const i32 nframes = (distance + ARROW_TRAVEL_DIST / 2) / ARROW_TRAVEL_DIST;
    i32 addX;
    i32 addY;
    if (nframes > 0) {
        addX = deltaX / nframes;
        addY = deltaY / nframes;
    } else {
        addX = deltaX;
        addY = deltaY;
    }

    i32 spriteIndex;
    if (deltaX == 0) {
        spriteIndex = deltaY > 0 ? nsprites - 1 : 0;
    } else {
        const float RADIANS_TO_DEGREES = 57.2957763671875f;
        float angle = flipped
            ? atan(static_cast<double>(deltaY) / deltaX) * RADIANS_TO_DEGREES
            : atan(static_cast<double>(deltaY) / -deltaX) * RADIANS_TO_DEGREES;
        i32 index;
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
    i32 width = missile->GetWidth();
    i32 height = missile->GetHeight();
    i32 x = startX - width / 2;
    i32 y = startY - height / 2;

    Bitmap16Bit saved(width, height);
    SLimitData update_area = heroWindowManager::NullLimits;
    DrawFrame(false);
    const i32 ARROW_DELAY = static_cast<i32>(
        33.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);

    i32 frame = 0;
    for (i32 step = 0; step < nframes; step++) {
        u32 next_frame_time = GameTime::Get() + ARROW_DELAY;
        if (step != 0) {
            saved.Draw(0, 0, width, height,
                       &field, x, y, false);
            update_area = SLimitData(
                x, y, x + width - 1, y + height - 1);
            x += addX;
            y += addY;
        }
        saved.Grab(&field, x, y);
        missile->Draw(0, frame, 0, 0, width, height,
                      &field, x, y, flipped, true);
        update_area.Include(SLimitData(
            x, y, x + width - 1, y + height - 1));
        update_area.Clip(combatManager::CombatAreaLimits);
        UpdateBattle(update_area);
        redraw_check::buffer("missile", true);
        ++frame;
        if (frame >= missile->GetNumFrames())
            frame = 0;
        GameTime::DelayTil(next_frame_time);
    }

    // Retail bug: a target nearer than half a step has no frame, and the
    // original draws the memory of a background that it never saved.
    if (nframes > 0)
        saved.Draw(0, 0, width, height,
                   &field, x, y, false);
    UpdateBattle(x, y, width, height);
    redraw_check::combatScreen("missile");
    ResourceManager::Dispose(missile);
}

// The angle selects a single frame of this sprite for the whole flight.
void combatManager::ShootMissile(i32 startX, i32 startY, i32 destX, i32 destY,
                                 const float* angles, const CSprite* missile)
{
    TBattleView field;
    if (IsQuickCombat())
        return;

    const i32 deltaX = destX - startX;
    i32 deltaY = destY - startY;
    bool flipped = deltaX < 0;
    i32 distance = static_cast<i32>(sqrt(static_cast<double>(
                       deltaX * deltaX + deltaY * deltaY)));
    const i32 nframes = (distance + ARROW_STEP / 2) / ARROW_STEP;
    i32 addX;
    i32 addY;
    if (nframes > 0) {
        addX = deltaX / nframes;
        addY = deltaY / nframes;
    } else {
        addX = deltaX;
        addY = deltaY;
    }

    i32 width = missile->GetWidth();
    i32 height = missile->GetHeight();
    i32 x = startX - width / 2;
    i32 y = startY - height / 2;

    i32 frame;
    if (deltaX == 0) {
        frame = deltaY > 0 ? missile->GetNumFrames() - 1 : 0;
    } else {
        const float RADIANS_TO_DEGREES = 57.2957763671875f;
        float angle = flipped
            ? atan(static_cast<double>(deltaY) / deltaX) * RADIANS_TO_DEGREES
            : atan(static_cast<double>(deltaY) / -deltaX) * RADIANS_TO_DEGREES;
        i32 index;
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
    const i32 ARROW_DELAY = static_cast<i32>(
        33.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);

    for (i32 step = 0; step < nframes; step++) {
        u32 next_frame_time = GameTime::Get() + ARROW_DELAY;
        if (step != 0) {
            saved.Draw(0, 0, width, height,
                       &field, x, y, false);
            update_area = SLimitData(x, y, x + width - 1, y + height - 1);
            x += addX;
            y += addY;
        }
        saved.Grab(&field, x, y);
        missile->Draw(0, frame, 0, 0, width, height,
                      &field, x, y, flipped, true);
        update_area.Include(SLimitData(x, y, x + width - 1, y + height - 1));
        update_area.Clip(combatManager::CombatAreaLimits);
        UpdateBattle(update_area);
        redraw_check::buffer("missile", true);
        GameTime::DelayTil(next_frame_time);
    }

    // Retail bug: a target nearer than half a step has no frame, and the
    // original draws the memory of a background that it never saved.
    if (nframes > 0)
        saved.Draw(0, 0, width, height,
                   &field, x, y, false);
    UpdateBattle(x, y, width, height);
    redraw_check::combatScreen("missile");
}

void combatManager::CombatSystemOptions()
{
    i32 command = DIALOG_RETURN_OK;
    if (Era::plugins()) {
        const i32 view = gConfig.iCombatViewArmy;
        const i32 expanded = Era::settings().battlePanel;
        command = Era::systemOptions(Era::FromBattle);
        if (mainWindow && !IsQuickCombat() &&
                (expanded != Era::settings().battlePanel || view != gConfig.iCombatViewArmy)) {
            mainWindow->resetCreaturePanels();
            // The pointer can still be over the same stack when the dialog
            // closes. Let the usual hover path fill the new panel once.
            if (ValidHex(lastCellIndex))
                lastCellIndex = INVALID_HEX_INDEX;
            gpInputManager->ForceMouseMove();
        }
    } else {
        TCombatOptionsWindow CSPanel;
        CSPanel.DoModal();
        const i32 choice = gpWindowManager->dialogReturn;
        if (choice == TMainMenu::LOAD_GAME_ID || choice == TMainMenu::RESTART_ID
            || choice == TMainMenu::MAIN_MENU_ID)
            LeaveBattle(choice);
        if (CSPanel.m_queueSwitch && CSPanel.m_queueShown != gHDOptions.battleQueue)
            mainWindow->SetBattleQueueShown(CSPanel.m_queueShown);
    }
    bBackgroundDrawn = 0;
    UpdateGrid(0, 1);
    DrawFrame();
    Era::leaveBattle(command);
}

// The pointer's hex shadow is taken off first: the hexes it covers are
// remembered from one battle to the next.
void combatManager::LeaveBattle(i32 command)
{
    UpdateMouseGrid(INVALID_HEX_INDEX, true);
    throw TLeaveGame(command);
}

void combatManager::RemoveArmyFromGrid(const army& a)
{
    cell[a.gridIndex].armyIndex = NO_COMBAT_STACK;
    cell[a.gridIndex].armyGroup = NO_COMBAT_STACK;
    cell[a.gridIndex].partOfDouble = -1;
    if (a.Is(creatureDoubleWide)) {
        i32 hex = a.gridIndex + a.OffsetToFront();
        cell[hex].armyIndex = NO_COMBAT_STACK;
        cell[hex].armyGroup = NO_COMBAT_STACK;
        cell[hex].partOfDouble = -1;
    }
}

void combatManager::PlaceArmyInGrid(const army& a, i32 hex)
{
    cell[hex].armyGroup = static_cast<i8>(a.group);
    cell[hex].armyIndex = static_cast<i8>(a.index);
    cell[hex].partOfDouble = -1;
    if (a.Is(creatureDoubleWide)) {
        cell[hex].partOfDouble = a.facing == FACING_LEFT ? 1 : 0;
        i32 front_cell = hex + a.OffsetToFront();
        cell[front_cell].armyGroup = static_cast<i8>(a.group);
        cell[front_cell].armyIndex = static_cast<i8>(a.index);
        cell[front_cell].partOfDouble = a.facing != FACING_LEFT ? 1 : 0;
    }
}

// The combat popup still uses a height of 281 pixels for positioning.
// Its 311-pixel window can cover the top 30 pixels of the controls.
//
// An arrow tower stands off the hex grid. A defending hero with Artillery
// controls the towers, so T in battle can ask for one. It shows the
// castle's tower report, as a right click on the keep does. The original
// placed a creature window by a hex looked up past the end of the grid.
void combatManager::ViewArmy(army* thisArmy, i32 isQuickView)
{
    if (!thisArmy)
        return;
    if (thisArmy->armyType == eCreatureArrowTower) {
        ViewCastleBallista(isQuickView);
        return;
    }
    const i32 width = 298;
    const i32 height = 281;
    i32 x = cell[thisArmy->gridIndex].refX;
    i32 y = cell[thisArmy->gridIndex].refY;
    x -= width / 2;
    y -= height / 2;
    // The window is placed on the canvas. The high-resolution layout
    // lets it reach into the screen round the canvas, as far as the
    // battlefield's limits reach beyond its edges.
    i32 margin_x = 0;
    i32 margin_y = 0;
    if (gScreen.highResolutionLayout) {
        margin_x = gScreen.originX;
        margin_y = gScreen.originY;
    }
    if (x < -margin_x)
        x = -margin_x;
    if (x > LAYOUT_WIDTH - width + margin_x)
        x = LAYOUT_WIDTH - width + margin_x;
    if (y < -margin_y)
        y = -margin_y;
    if (y > COMBAT_AREA_HEIGHT - height + margin_y)
        y = COMBAT_AREA_HEIGHT - height + margin_y;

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
void combatManager::PowEffect(TSpellEffectID spellEffect, i32 bResetLimitCreature)
{
    i32 slot;
    i32 side;
    army* stack;
    const i32 wince_start_offset = 1;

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
                    current.iRemainingFramesToPlay = static_cast<i8>(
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
            for (i32 i = 0; i < NUM_SIDES; i++) {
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

        i32 numFrames = 0;
        if (bShowSomePowEffect)
            numFrames = gCurLoadedSpellIcon->GetNumFrames();

        i32 attack_frames = 0;
        i32 wince_frames = 0;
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

        // A four-frame attack and a three-frame wince share the impact.
        //
        //     frame    0  1  2  3  4  5
        //     attack   x  x  x  X
        //     wince             X  x  x
        const i32 impactFrame = attack_frames - wince_start_offset;
        for (i32 frameCount = 0; frameCount < numFrames; frameCount++) {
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
                    const i32 framesLeft = numFrames - frameCount - 1;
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
            UpdateBattle(Extent);
            redraw_check::combatScreen("PowEffect");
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
        i32 bFramesChanged = 1;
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
                if (stack->Is(creatureSiegeWeapon) && Heroes[side] && Era::deployedMachine(*stack))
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

void combatManager::kill_side(ECombatSide side)
{
    gpGame->bIsCheater = 1;
    if (gbInCampaign)
        gpGame->sCampaign.set_cheated(true);
    TurnOffHighlighter(true);

    army* stack = &Armies[side][0];
    for (i32 slot = 0; slot < numArmies[side]; slot++, stack++) {
        if (stack->armyType != eCreatureNone
                && stack->armyType != eCreatureArrowTower) {
            stack->numTroops = 0;
            stack->ProcessDeath(0);
        }
    }
}

void combatManager::checkRebirth()
{
    army* stack;
    i32 side;
    i32 slot;
    i32 rolls;
    i32 resurrected = 0;
    for (side = 0; side < NUM_SIDES; side++) {
        stack = &Armies[side][0];
        for (slot = 0; slot < numArmies[side]; slot++, stack++) {
            // The minimum of one belongs only to a Sacred Phoenix.
            const bool certain = stack->armyType == eCreatureSacredPhoenix && Era::plugins();
            if (!certain && stack->armyType != eCreaturePhoenix && !Era::marked(stack, Era::TraitReborn))
                continue;
            if (!stack->Is(creatureDead))
                continue;
            if (stack->sMonInfo.m_numSpells <= 0)
                continue;
            if (stack->Is(creatureClone))
                continue;
            // In ERA summoned, sacrificed and devoured phoenixes stay dead.
            if (Era::plugins()
                && (stack->Is(creatureSummoned) || stack->Is(creatureSacrificed)))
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
                // ERA's SequentialRand uses all 31 bits before the remainder.
                i32 roll = Era::plugins() ? Random(0, INT_MAX) : GameRand();
                if (roll % 5 == 0)
                    resurrected++;
            }
            if (!resurrected && certain)
                resurrected = 1;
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

bool combatManager::enemy_is_adjacent(const army* current_army, i32 grid_index,
                                    const army* excluded) const
{
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST;
         direction < COMBAT_DIRECTION_COUNT; direction = ECombatDirection(direction + 1)) {
        i32 hex = gAdjacentIndex[grid_index][direction];
        if (hex >= 0) {
            army* a = cell[hex].get_army();
            if (current_army->is_enemy(a) && a != excluded)
                return true;
        }
    }
    return false;
}

i32 combatManager::get_distance(i32 start, i32 stop)
{
    i32 sx = GridX(start);
    i32 sy = GridY(start);
    i32 tx = GridX(stop);
    i32 ty = GridY(stop);
    // The staggered rows become two diagonal axes. An east or west
    // step changes both coordinates at once. Each pair is a step.
    //
    //            ( 0,-1)   (+1, 0)
    //        (-1,-1)   (0,0)   (+1,+1)
    //            (-1, 0)   ( 0,+1)
    i32 a = (tx - (ty + 1) / 2) - (sx - (sy + 1) / 2);
    i32 b = (tx + ty / 2) - (sx + sy / 2);
    if ((a < 0) == (b < 0))
        return max(abs(a), abs(b));
    return abs(a) + abs(b);
}

void combatManager::UpdateArmyLuckAndMorale()
{
    for (i32 side = 0; side < NUM_SIDES; side++) {
        for (i32 slot = 0; slot < numArmies[side]; slot++) {
            army& stack = Armies[side][slot];
            i32 controllingSide = stack.get_controlling_side();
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
void combatManager::GetMissileStartingPosition(TCreatureType army_type, i32 x, i32 y, EFacing facing,
                                i32 dest_x, i32 dest_y,
                                const CSprite* missile, i32* start_x,
                                i32* start_y, i32* army_dir,
                                i32* missile_frame)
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
    i32 deltaX = dest_x - *start_x;
    i32 deltaY = dest_y - *start_y;
    float angle;
    double radiansToDegrees =
        57.29577951471995;
    if (!deltaX) {
        // Retail bug: For a vertical shot, a target below the shooter
        // selects the upward animation and a target above selects downward.
        angle = deltaY > 0 ? 90.0 : -90.0;
    } else {
        angle = atan(-static_cast<double>(deltaY) / fabs(static_cast<double>(deltaX)))
                * radiansToDegrees;
    }

    if (missile) {
        i32 frames = missile->GetNumFrames();
        i32 frame;
        for (frame = 1; frame < frames; frame++) {
            if ((sMonFrameInfo.fArrowAngle[frame] + sMonFrameInfo.fArrowAngle[frame - 1]) / 2.0f
                    < angle)
                break;
        }
        *missile_frame = frame - 1;
    } else {
        *missile_frame = 0;
    }

    EMissilePose offset;
    if (angle > 25.0) {
        *army_dir = cs_range_ur;
        offset = MISSILE_POSE_UP;
    } else if (angle > -25.0) {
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

bool combatManager::HexIsBlocked(i32 index) const
{
    if (fortificationLevel > eFortificationNone
            && (index == DOOR_GRIDINDEX || index == COMBAT_HEX_GATE_MOAT)) {
        // Retail bug: only the state of the gate counts here. A Force Field
        // in front of the gate does not stop the defenders, and stops nobody
        // once the gate is down or destroyed.
        if (iDoorStatus == DOOR_UP && !DoorCanBeLowered())
            return true;
    } else if (cell[index].attributes & hexcell::IS_BLOCKED)
        return true;
    return false;
}

void combatManager::damage_message(const char* attacker, i32 attacker_qty, i32 damage, const army* defender, i32 deaths)
{
    if (Era::blockedReport(defender) || IsQuickCombat())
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

bool combatManager::IsInMoat(i32 hex, i32* index)
{
    if (bMoatOn) {
        for (i32 row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
            if (moatCell[row] == hex) {
                if (iDoorStatus != DOOR_UP && hex == COMBAT_HEX_GATE_MOAT)
                    continue;
                if (index)
                    *index = row;
                return true;
            }
        }
        if (combatTown->townType == eTownFortress) {
            for (i32 row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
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

bool combatManager::check_moat_damage(
    i32 hex, army* stack, bool isWalking)
{
    if (gpGame->iGameType < GAME_TYPE_SOD)
        return false;
    if (!stack->numTroops || !IsInMoat(hex, NULL))
        return false;
    if (isWalking)
        stack->stop_sample(army::WALK_SAMPLE);

    i32 damage = g_moatDamage[combatTown->townType];
    damage = Era::siegeDamage(Heroes[COMBAT_DEFENDER], damage, true);
    if (!damage)
        return false;
    i32 killed = Era::strike(*stack, damage);
    damage_message(g_moatAttackMessages[combatTown->townType], 1,
                   damage, stack, killed);
    PowEffect(eSpellEffectNone, 1);
    if (stack->numTroops > 0 && isWalking)
        stack->play_sample(army::WALK_SAMPLE);
    checkRebirth();
    return true;
}

void combatManager::RaiseUndead(i32 side)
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

void combatManager::LearnSpellFromEagleEye(i32 side)
{
    for (std::set<SpellID>::iterator x = EagleEyeSpellLearned[side].begin();
         x != EagleEyeSpellLearned[side].end(); x++) {
        SpellID spell = *x;
        if (Heroes[side]->IsWieldingArtifact(eArtifactSpellbook)
            && akSpellTraits[spell].m_level
                <= Heroes[side]->SSLevel[eSecSkillWisdom] + MAX_SPELL_LEVEL_WITHOUT_WISDOM) {
            Heroes[side]->AddSpell(spell);
        }
    }
}

// Transfer equipped artifacts first. Walk the backpack backwards because
// removing an item shifts the remaining entries down.
void combatManager::LootDeadHero(i32 side,
                                 std::vector<type_artifact>& looted_artifacts)
{
    if (gbRetreatWin || gbSurrenderWin || !Heroes[1 - side])
        return;
    hero* winningHero = Heroes[side];
    hero* dead = Heroes[1 - side];
    Era::BattleGear loot(Era::BattleGear::Loot);
    for (i32 slot = 0; slot < kNumArtifactSlots; slot++) {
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
    for (i32 index = HERO_BACKPACK_CAPACITY - 1; index >= 0; index--) {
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

void combatManager::CalculateGainedExperience(i32 side, i32* experience_gained)
{
    i32 total = ExperienceValueOfStack(1 - side);
    if (gbRetreatWin || gbSurrenderWin)
        total -= 500;
    if (combatTown && side == COMBAT_ATTACKER)
        total += 500;
    if (Heroes[side])
        total = static_cast<i32>(
            static_cast<float>(total) * Heroes[side]->GetExperienceBonusFactor());
    *experience_gained = total;
}

void combatManager::markTowerForEffect(const army* tower)
{
    i32 hex = tower->gridIndex;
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
void combatManager::init_move(army* stack)
{
    memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
    i32 hex = stack->gridIndex;
    m_obstacleAttackVisited[hex] = 1;
    if (!stack->Is(creatureDoubleWide))
        return;
    hex = stack->get_second_grid_index();
    m_obstacleAttackVisited[hex] = 1;
}

// Fire walls and land mines trigger per newly entered hex. A wide stack
// takes moat damage only once when both hexes enter together.
bool combatManager::check_obstacle_attacks(army* thisArmy, bool isWalking)
{
    bool attacked = false;
    bool moatAttacked = false;
    i32 hex = thisArmy->gridIndex;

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
        i32 secondHex = thisArmy->get_second_grid_index();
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
