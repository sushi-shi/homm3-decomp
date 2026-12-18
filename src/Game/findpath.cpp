#include "va.h"
#include "objnames.h"
#include "includes.h"

#include <stdlib.h>
#include <string.h>

#include "findpath.h"

#include "advmgr.h"
#include "army.h"
#include "cmbtmgr.h"
#include "game.h"
#include "herospec.h"
#include "kb.h"
#include "path.h"
#include "terrain.h"

// ai_player.cpp:4643. Kept local because findpath's narrow include set does
// not otherwise depend on the ai_player class declarations.
long AI_get_ship_cost(const hero* our_hero, type_point point);

VA(0x004b1330, 0x3B)
DC_ADDRESS(0x09ed40, 0x48)
OD_ADDRESS(0x52ce80, 0x84)
DC_LOC(36, 2)
bool type_point::is_valid() const
{
    return x >= 0 && x < MAP_WIDTH && y >= 0 && y < MAP_HEIGHT;
}

VA(0x004b1370, 0x62)
DC_ADDRESS(0x09ed88, 0x80)
MAC_ADDRESS(0x0c4594, 0xc8)
OD_ADDRESS(0x52cf30, 0xe9)
DC_LOC(45, 18)
searchArray::searchArray()
{
    cellData = NULL;
    bIsMoatSlowed = NULL;
    danger_zones = NULL;
    maxQueueCount = 0;
    pay_transition_costs = false;
    this_turns_movement = 0;
    land_movement = 0;
    sea_movement = 0;
    can_summon_boat = false;
    can_cast_teleport = false;
    water_walk_level = eMasteryInvalid;
    flight_level = eMasteryInvalid;
    limit_reached = false;
}

// Dreamcast findpath.cpp:66 calls Close; inlined.
VA(0x004b13e0, 0x78)
DC_ADDRESS(0x09ee08, 0x2c)
MAC_ADDRESS(0x0c465c, 0xa8)
OD_ADDRESS(0x52d060, 0x71)
DC_LOC(65, 3)
searchArray::~searchArray()
{
    Close();
}

// Dreamcast findpath.cpp:72/77 calls Close then game::GetNumMapLevels;
// both inlined.
VA(0x004b1460, 0x9F)
DC_ADDRESS(0x09ee34, 0xb4)
MAC_ADDRESS(0x0c4704, 0x128)
OD_ADDRESS(0x52d0f0, 0xf7)
DC_LOC(71, 9)
void searchArray::Init()
{
    Close();
    valid_rectangle.left = 0;
    valid_rectangle.right = MAP_WIDTH;
    valid_rectangle.top = 0;
    valid_rectangle.bottom = MAP_HEIGHT;
    cellData = new pathCell[MAP_WIDTH * MAP_HEIGHT * 2
            * gpGame->GetNumMapLevels()];
    bIsMoatSlowed = new bool[COMBAT_GRID_CELLS];
}

VA(0x004b1500, 0x2F)
DC_ADDRESS(0x09eee8, 0x36)
MAC_ADDRESS(0x0c4830, 0xb0)
OD_ADDRESS(0x52d280, 0x63)
DC_LOC(82, 10)
void searchArray::Close()
{
    if (cellData)
        delete[] cellData;
    if (bIsMoatSlowed)
        delete[] bIsMoatSlowed;
    cellData = NULL;
    bIsMoatSlowed = NULL;
}

// Dreamcast findpath.cpp:116 calls FindPath.h get_cell; inlined.
VA(0x004b1530, 0x20F)
DC_ADDRESS(0x09ef20, 0x112)
MAC_ADDRESS(0x0c48e0, 0x198)
DC_LOC(95, 24)
void searchArray::Clear(long fly_level, long start_z, long stop_z)
{
    queue.clear();
    result.clear();
    visited_points.clear();

    type_point point;
    long fly;
    long width = valid_rectangle.right - valid_rectangle.left;
    if (width <= 0)
        return;

    point.x = static_cast<short>(valid_rectangle.left);
    for (point.z = static_cast<short>(start_z); point.z < stop_z; point.z++) {
        for (fly = 0; fly <= fly_level; fly++) {
            for (point.y = static_cast<short>(valid_rectangle.top); point.y < valid_rectangle.bottom;
                    point.y++) {
                pathCell* row = get_cell(point, fly != 0);
                memset(row, 0, width * sizeof(pathCell));
            }
        }
    }
}

// DC 0x9f034 names the mastery, road and native-terrain enum parameters.
// The trailing parameter: GetTerrainCost passes GetCreatureTotal(0x8e)'s
// positive-result byte, and hasNomad names that creature predicate, which
// removes the Sand penalty.
VA(0x004b1740, 0x13E)
DC_ADDRESS(0x09f034, 0x11e)
MAC_ADDRESS(0x0c4a78, 0x204)
DC_LOC(131, 83)
int CalcTerrainCost(const NewmapCell* cell, int dir, int points_left,
                    TSkillMastery iPathfinding, TRoadType end_road,
                    TSkillMastery flying, TSkillMastery water_walking,
                    TTerrainType native_terrain, bool hasNomad)
{
    // DC findpath.obj records these three integer tables inside CalcTerrainCost.
    // Rows 0..9 select ground, rows 10..12 the three road surfaces.
    DATA(0x0063e510) static const int terrain_cost[13][4] = {
        { 100, 100, 100, 100 },
        { 150, 125, 100, 100 },
        { 100, 100, 100, 100 },
        { 150, 125, 100, 100 },
        { 175, 150, 125, 100 },
        { 125, 100, 100, 100 },
        { 100, 100, 100, 100 },
        { 100, 100, 100, 100 },
        { 100, 100, 100, 100 },
        {   0,   0,   0,   0 },
        {  75,  75,  75,  75 },
        {  65,  65,  65,  65 },
        { 50,  50,  50,  50 }
    };
    DATA(0x0063e5e0) static const int road_terrain_map[kNumRoadTypes] = { 0, 10, 11, 12 };
    DATA(0x006778ac) static int magic_costs[kNumMasteries] = { 140, 140, 120, 100 };

    TTerrainType terrain = cell->GroundSet;
    TRoadType road = cell->RoadSet;
    // Evidence: SoD 3.1 /Od 0x52d4e0 keeps the diagonal multiplier in this
    // local (0x3fb504f3 stored behind `road`); Complete folds it into the
    // constant behind road_terrain_map (0x63e5f0).
    float diagonalCost = 1.4142135f;
    long cost;
    if (hasNomad && terrain == eTerrainSand)
        terrain = eTerrainDirt;
    TAdventureObjectType special = cell->get_special_terrain();
    if (road != eRoadNone && end_road != eRoadNone)
        cost = terrain_cost[road_terrain_map[road]][iPathfinding];
    else if (terrain == native_terrain && special != CURSED_GROUND)
        cost = 100;
    else
        cost = terrain_cost[terrain][iPathfinding];
    // A third off every sea step. 0xe1 is one of the ten object ids
    // get_special_terrain can answer with and the only one this body
    // reacts to on water; mapcell.h carries the whole answer set.
    if (terrain == eTerrainWater
            && special == FAVORABLE_WINDS)
        cost = cost * 2 / 3;
    if (water_walking >= 0 && terrain == eTerrainWater)
        cost = magic_costs[water_walking];
    if (flying >= 0) {
        if (!cell->Passable || terrain == eTerrainWater)
            cost = magic_costs[flying];
        else
            // dc 0x9f034 row 196 calls `min` [dc 0x2da4], the includes.h
            // by-value wrapper, not the const-ref cppMin.
            cost = min(cost, magic_costs[flying]);
    }
    if (dir & 1) {
        if (points_left < terrain_cost[terrain][iPathfinding]
                || static_cast<float>(points_left)
                        >= static_cast<float>(terrain_cost[terrain][iPathfinding]) * diagonalCost)
            cost = static_cast<long>(static_cast<float>(cost) * diagonalCost);
    }
    return cost;
}

VA(0x004b1880, 0x33)
DC_ADDRESS(0x09f154, 0x30)
MAC_ADDRESS(0x0c4c7c, 0x4c)
OD_ADDRESS(0x52d6d0, 0x4c)
DC_LOC(223, 3)
int MinimumTerrainCost(const NewmapCell* cell, int points_left,
                       TSkillMastery iPathfinding, TSkillMastery flying,
                       TSkillMastery water_walking, bool hasNomad)
{
    return CalcTerrainCost(cell, 0, points_left, iPathfinding,
                           cell->RoadSet, flying, water_walking,
                           cell->GroundSet, hasNomad);
}

// Dreamcast findpath.cpp:237/239 calls game::get_cell twice, then Hero.h
// get_secondary_skill at 259; these header accessors are inlined.
VA(0x004b18c0, 0x1A2)
DC_ADDRESS(0x09f184, 0x120)
MAC_ADDRESS(0x0c4cc8, 0x204)
DC_LOC(233, 27)
int GetTerrainCost(hero* current_hero, type_point start, int direction, int move_left)
{
    const int dest_x = start.x + normalDirTable[direction].m_x;
    const int destY = start.y + normalDirTable[direction].m_y;
    NewmapCell* from = gpGame->get_cell(start);
    NewmapCell* dest = gpGame->get_cell(type_point(dest_x, destY, start.z));
    TSkillMastery flying = current_hero->flightLevel;
    TSkillMastery waterWalking = current_hero->waterWalkLevel;
    if (current_hero->IsWieldingArtifact(eArtifactAngelWings))
        flying = eMasteryExpert;
    if (current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation))
        waterWalking = eMasteryExpert;
    if (current_hero->flags & hero::HERO_FLAG_IN_BOAT) {
        flying = eMasteryInvalid;
        waterWalking = eMasteryInvalid;
    }
    return CalcTerrainCost(from, direction, move_left,
                           current_hero->get_secondary_skill(eSecSkillPathfinding),
                           dest->RoadSet, flying, waterWalking,
                           current_hero->heroArmy.GetNativeTerrain(),
                           current_hero->heroArmy.get_creature_total(
                               eCreatureNomad) > 0);
}

// E:\gamedcs\findpath.cpp:271..447 (). Dreamcast proves
// const pathCell& old_cell, pathCell& point, the local upper/lower binary
// search, and the eight point stores at lines 429..436. Original local
// spellings include adjusted_cost, pCell, move_cost, barrier_value, delta_x
// and delta_y. The queue orders barrier plus danger after this turn's
// movement, with adjusted cost breaking ties. Only after queue/visited
// insertion is the point copied to its grid cell. DC line 396 calls
// pop_back for the 500-entry cap.

// The real game::get_cell accessor remains a canonical game.h inline.

// One comparison-key local is shared by the visited-cell check and queue
// search; the original local name is not recorded.
VA(0x004b1a70, 0x88D)
DC_ADDRESS(0x09f2a4, 0x472)
MAC_ADDRESS(0x0c4ecc, 0x65c)  // anchor-bracket
DC_LOC(271, 177)
void searchArray::PushPoint(const pathCell& old_cell, pathCell& point,
                            int direction, int move_cost, int limit,
                            long barrier_value, type_point monster,
                            int isTrigger)
{
    long cost = move_cost + old_cell.cost;
    long adjusted_cost = cost + point.adjusted_cost - point.cost;

    if (!point.is_valid())
        return;
    if (point.x < valid_rectangle.left || point.x >= valid_rectangle.right
            || point.y < valid_rectangle.top || point.y >= valid_rectangle.bottom)
        return;

    point.last_point = old_cell;
    point.last_can_stop = old_cell.can_stop;
    if (point.dimension_door) {
        if (point.can_stop && isTrigger)
            return;
        if (!old_cell.can_stop) {
            point.last_point = old_cell.last_point;
            point.last_can_stop = 1;
        }
        long deltaX = point.x - point.last_point.x;
        long deltaY = point.y - point.last_point.y;
        if (abs(deltaX) > 9 || abs(deltaY) > 8)
            return;
        point.delta_x = deltaX;
        point.delta_y = deltaY;
    } else {
        point.delta_x = 0;
        point.delta_y = 0;
    }

    long danger = 0;
    if (danger_zones != NULL) {
        danger = get_danger_cell(danger_zones, point);
        if (cost > this_turns_movement) {
            danger = min(old_cell.danger_value, danger);
            // The "unreachable" sentinel the danger map carries; every
            // producer that vetoes a square outright writes a value at or
            // below it.
            if (danger <= -500000000)
                return;
        }
    }

    pathCell* pCell = get_cell(point, !point.can_stop);

    bool cheaper = false;
    long key = barrier_value;
    long comparisonKey;
    if (cost > this_turns_movement)
        key += danger;

    if (pCell->visited) {
        comparisonKey = pCell->barrier_value;
        if (pCell->cost > this_turns_movement)
            comparisonKey += pCell->danger_value;
        if (comparisonKey > key)
            return;
        if (comparisonKey < key)
            cheaper = true;
        else if (adjusted_cost >= pCell->adjusted_cost)
            return;
    }

    if (cost > limit && limit > 0 && !cheaper) {
        limit_reached = true;
        return;
    }

    if (pCell->visited) {
        point.magic_forbidden = pCell->magic_forbidden;
    } else {
        point.magic_forbidden = 0;
        if (can_cast_teleport || can_summon_boat || can_cast_flight
                || can_cast_water_walk) {
            NewmapCell* mapCell = gpGame->get_cell(point);
            TAdventureObjectType special = mapCell->get_special_terrain();
            if (special == CURSED_GROUND || special == GARRISON)
                point.magic_forbidden = 1;
        }
    }

    if (queue.size() >= 500)
        queue.pop_back();

    int upper = queue.size();
    int lower = 0;
    int middle;
    for (;;) {
        middle = (upper + lower) >> 1;
        if (upper <= lower)
            break;
        comparisonKey = queue[middle].barrier_value;
        if (queue[middle].cost > this_turns_movement)
            comparisonKey += queue[middle].danger_value;
        if (comparisonKey < key)
            lower = middle + 1;
        else if (comparisonKey > key)
            upper = middle;
        else if (adjusted_cost < queue[middle].adjusted_cost)
            lower = middle + 1;
        else
            upper = middle;
    }

    point.direction = direction;
    point.cost = static_cast<unsigned short>(cost);
    point.adjusted_cost = static_cast<unsigned short>(adjusted_cost);
    point.barrier_value = barrier_value;
    point.danger_value = danger;
    point.bIsTrigger = isTrigger;
    point.monster = monster;
    point.visited = 1;

    if (middle >= queue.size())
        queue.push_back(point);
    else
        queue.insert(queue.begin() + middle, point);

    if (!pCell->visited && point.can_stop)
        visited_points.push_back(pCell);

    *pCell = point;
}

// E:\gamedcs\findpath.cpp:461
// `ret 0x24` = nine stack arguments over `this`, the DC count exactly.
// The opening three instructions corroborate the second parameter:
// `mov ebx,[ebp+0xc]; mov eax,[ebx]; call advManager::GetCell` - it
// reads the type_point at pathCell+0 out of `source` and asks the
// adventure manager for that cell.

// RECONSTRUCTED 2026-08-14 from the decoded map banked here on
// 2026-08-13. THE BODY IS ONE EIGHT-DIRECTION LOOP over a by-value COPY
// of `*source`; every write in it lands on that copy, and the copy is
// what the three PushPoint calls hand on. The three byte latches the
// frame carries at [ebp-1] / [ebp-2] / [ebp-3] are the three ways a
// square can be unreachable on foot - `blocked` (something stands in
// the way), `impassable` (the square itself is not walkable) and
// `needs_boat` (open water) - and each one has its own spell remedy
// further down: Fly / Dimension Door for the first, Dimension Door for
// the second, Summon Boat / Water Walk for the third.

// THE CANDIDATE POINT is built in [ebp-0x60]/[ebp-0x5e] with the
// engine-wide read-modify-write bitfield triple (`shl 6 / sar 6` to
// extract, `xor / and 0x3ff / xor word` to insert) and then bound-checked
// by type_point::is_valid, which /Ob2 expands here while still emitting
// its own body at 0x4b1330. When adjacent_monster is set the candidate is
// compared against monster_location field by field (x, then y, then the z
// nibble masked with 0x3c00) and every direction that does NOT land on
// the monster is skipped - the "you may only step onto the thing that is
// blocking you" rule, and the inverse of what the earlier map note said.

// THE THREE UNLOCATED CALLEES, all three confirmed against the bytes and
// now declared (see findpath.h / hero.h for the pairing evidence):
// searchArray::enter_hostile_trigger (0x56aad0), check_adjacent_monster
// (0x56a360) and AI_get_ship_cost (0x431160).

// THE SECOND FOG TEST TAKES ITS POINT BY VALUE, and that is worth 89.0387 ->
// 90.1238 (2026-08-20).  Retail loads `source->point` there as ONE DWORD
// (`mov eax,[edi]` plus a frame copy) and pulls x, y and z out of the
// register; three separate member reads give two 16-bit loads instead.  The
// DC roster names the spelling exactly - AdvMgr.h:1254 (dc 0x1f084) declares
// `int GetMapExtra(type_point point)` beside kb.h's three-argument reader -
// so the by-value overload is a source fact, not a device.  The FIRST fog
// test is byte-FLAT either way (90.1238 both), because `candidate` is already
// a local pathCell copy, and is left in the three-argument form the retail
// bytes show there.

// THE WATER-CROSSING PAIR READS THE MAP THROUGH `NewfullMap::cell`, AND
// THAT IS WORTH 93.0950 -> 98.7182 (2026-08-20).  Retail reloads BOTH
// `worldMap.Size` and `worldMap.cellData` for each of the two subscripts -
// `mov edx,[edi+0x1fc44]` twice and `mov ecx,[edi+0x1fc40]` twice - while
// keeping the `gpGame` load ITSELF in EDI across the whole block and on into
// the hero scan below.  Written longhand as
// `gpGame->worldMap.cellData[(z*Size + y)*Size + x]` our CL does the exact
// inverse: it hoists the two MEMBERS into edx/edi and rematerialises the
// GLOBAL at each block.  Spelling both subscripts as game.h's own
// `worldMap.cell(x, y, z)` header inline gives retail's shape, and the whole
// EBX/EDI transposition that the standing note called a register wall falls
// in behind it - the register story was downstream of the accessor.
// Same edit, same round: `GetTerrainCost` 88.0238 -> 98.6032, and
// `terrain_forbids_magic` (PushPoint's helper) +0.09.

// AND THE READ-BACK IS PART OF THE SAME DOSE.  `across_x.x = across_x.x +
// gStepDeltaX[...]` rather than a second read of `source->point.x` is worth
// 0.17 on its own and 4.75 once the accessor lands (93.9702 against
// 98.7182, measured both ways).  Retail extracts each coordinate from the
// dword it has JUST stored into the copy - `mov ebx,eax / shl ebx,6 / sar
// ebx,6` on across_x and `mov eax,[ebp-0x2e]` on across_y - where re-reading
// the member gives a 16-bit `mov bx,ax / shl bx,6` off its own word
// container.  Note the FIRST candidate at the top of the loop is the
// opposite: retail reads `source->point` there as a word (`mov dx,word ptr
// [ebx]`) and that spelling is already exact, so this is not a blanket rule.

// TWO CHEAPER SHAPE FACTS, both measured on the way (90.1238 -> 93.0950):
//   * the anchor test is `if (type == ANCHOR_POINT) { ... } else { latch }`,
//     not `if (type != ANCHOR_POINT) { latch } else if (...)`.  Retail's
//     `cmp/jne` into a latch it SHARES with the water arm's dimension-door
//     copy - a backward cross-jump - only appears with the equality form;
//     the inequality form emits a THIRD full copy of the latch.  +2.28, and
//     it is the "one extra fall-through copy" the standing note described
//     from the wrong side.
//   * `cost = 0` precedes the adjusted_cost add in the rock and
//     dimension-door arms (retail's `xor esi,esi` before the `add word ptr`).
//     DC lines 504..507 put the rock arm's zero after teleport_required and
//     can_stop; that order is byte-flat now and is adopted.

// DC SCOPE DEPTHS CLOSE THE EBX/EDI SWAP (99.2022 -> 99.2906, 2026-11-23).
// DC 592/595/596 and 600/603/604 sit at depths 3/6/7: each direction-mask
// test is its own `if` enclosing the trigger/traits test, not one `&&` chain.
// Nesting the two mask tests alone moves `destCell` to EBX and the reloaded
// `source` to EDI after the second GetCell, as retail does. DC 569/576/578
// nests the fog/human test the same way (byte-flat, adopted). Also adopted
// byte-flat from DC: can_stop is cleared before the flag at 563/564, 578/579
// and 614/615, and 542/544 spell the refill as if/else, not a conditional.
// The initial Nomad predicate was the last residual (99.29%); the byte-flat
// spellings tried on it then (bool, const, `?1:0`, inline wrappers,
// `register`, declaration moves) are in git history.
// DC-local follow-up: moving candidate and the three path flags to function
// scope/order is byte-flat. DC source_terrain is TTerrainType and terrain
// is const int; the shared enum decoder retains the typed source local.
// Reversing the two diagonal corner
// declarations regresses to 99.19779%. DC's const srcCell was deferred
// until the canonical NewmapCell accessors regained const.
// Dreamcast findpath.cpp:482/635/697 calls point inequality, game::get_cell
// twice, and type_obscuring_object::get_obscured_type. Retail expands these
// header helpers inside the path direction loop.
// DC findpath.cpp:461 proves the const hero pointer, pathCell reference,
// skill/terrain enum parameters and const cell pointer below. The retail
// stack homes remain addresses or 32-bit signed values; SeedPosition already
// carries those same enum domains. Canonical accessors preserve constness.
// DC line 466 constructs dest before the direction loop; line 477 assigns
// source to that existing object. Lines 495/496/497 initialize the original
// teleport_required, flying_required and water_walking_required, in that
// order. Mac 0xc5780/0xc578c initializes the same teleport/flying registers.
// Restore those lifetimes and the native names corner_1/corner_2.
// Both the flag-order-only and complete native-local restorations are
// byte-flat at 99.2%; all other findpath Windows/Mac scores are unchanged.
// Mac's extra get_special_terrain calls are nested in getSpellLevel(spell),
// not missing caller operations; its Nomad predicate follows the terrain
// read and uses the retained canonical get_creature_total(eCreatureNomad).
// Preserve the caller's 0/1 adjacent_monster latch, which retail forwards
// without normalization.
VA(0x004b2300, 0xA94)
DC_ADDRESS(0x09f718, 0xbb0)
MAC_ADDRESS(0x0c552c, 0xf80)  // anchor-callee
DC_LOC(461, 410)
void searchArray::TestPossibleDirections(const hero* current_hero, pathCell& source,
                                         long turn_mobility, long maxMobility,
                                         bool adjacent_monster,
                                         type_point monster_location,
                                         TSkillMastery iPathfinding,
                                         type_search_type search_type,
                                         TTerrainType native_terrain)
{
    const NewmapCell* const srcCell = gpAdvManager->GetCell(source);
    TTerrainType source_terrain = srcCell->GroundSet;
    // Dead in retail (never read; SoD 3.1 /Od 0x52e068, unconfirmed in Complete):
    // The source road is saved along with the source terrain.
    TRoadType sourceRoad = srcCell->RoadSet;
    pathCell dest;
    bool hasNomad =
        current_hero->heroArmy.get_creature_total(eCreatureNomad) > 0;

    for (long direction = 0; direction < MAP_DIRECTION_COUNT; direction++) {
        long cost;
        bool teleport_required;
        bool flying_required;
        bool water_walking_required;

        dest = source;
        dest.x = source.x + normalDirTable[direction].m_x;
        dest.y = source.y + normalDirTable[direction].m_y;
        if (!dest.is_valid())
            continue;
        if (adjacent_monster) {
            if (dest != monster_location)
                continue;
        }

        NewmapCell* destCell = gpAdvManager->GetCell(dest);
        const int terrain = destCell->GroundSet;
        teleport_required = false;
        flying_required = false;
        water_walking_required = false;
        dest.can_stop = 1;
        if (source.dimension_door && source.can_stop)
            dest.dimension_door = 0;

        if (terrain == eTerrainRock) {
            teleport_required = true;
            dest.can_stop = 0;
            cost = 0;
            dest.adjusted_cost += 100;
        } else if (dest.dimension_door) {
            cost = 0;
            dest.adjusted_cost += 100;
        } else if (source.in_boat) {
            cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                   iPathfinding, eRoadNone, eMasteryInvalid,
                                   eMasteryInvalid, eTerrainNone, hasNomad);
        } else {
            cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                   iPathfinding, destCell->RoadSet,
                                   dest.flying ? flight_level : eMasteryInvalid,
                                   dest.water_walking ? water_walk_level
                                                           : eMasteryInvalid,
                                   native_terrain, hasNomad);
        }

        if (cost <= source.move_left) {
            dest.move_left = source.move_left - cost;
        } else {
            if (!source.can_stop)
                continue;
            if (source.in_boat)
                dest.move_left = sea_movement;
            else
                dest.move_left = land_movement;
            if (dest.flying || dest.water_walking)
                cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                       iPathfinding, destCell->RoadSet,
                                       eMasteryInvalid, eMasteryInvalid, native_terrain, hasNomad);
            dest.flying = 0;
            dest.water_walking = 0;
        }

        if (destCell->IsBlocked) {
            dest.can_stop = 0;
            flying_required = true;
        }

        if (!(GetMapExtra(dest) & giCurPlayerBit)
                && search_type != const_AI_enemy_search) {
            if (gpCurPlayer->IsHuman()
                    || (!(GetMapExtra(source) & giCurPlayerBit)
                        && gpCurPlayer->numTowns > 0)) {
                dest.can_stop = 0;
                flying_required = true;
            }
        }

        if (destCell->type == SANCTUARY && destCell->is_trigger
                && search_type == const_AI_enemy_search) {
            flying_required = true;
            dest.can_stop = 0;
        }

        if ((1 << direction) & 0x83) {
            if (srcCell->cell_is_trigger()
                    && akAdvObjectTypeTraits[srcCell->get_map_object()].m_approachFromAnyDirection == 0)
                flying_required = true;
        }
        if ((1 << direction) & 0x38) {
            if (destCell->cell_is_trigger()
                    && akAdvObjectTypeTraits[destCell->get_map_object()].m_approachFromAnyDirection == 0)
                continue;
        }

        if (terrain == eTerrainWater) {
            if (source.in_boat) {
                if (destCell->type == BOAT && destCell->is_trigger) {
                    dest.can_stop = 0;
                    teleport_required = true;
                }
                if (source_terrain == eTerrainWater
                        && normalDirTable[direction].m_x != 0
                        && normalDirTable[direction].m_y != 0) {
                    // READ-BACK, not a re-read of `source`. Retail extracts
                    // both coordinates from the dword it has just stored into
                    // the copy (`mov ebx,eax / shl ebx,6` on across_x, `mov
                    // eax,[ebp-0x2e]` on across_y), where reading
                    // `source.point.x` again gives a 16-bit `mov bx,ax /
                    // shl bx,6` off the member's own word container.
                    type_point corner_1 = source;
                    type_point corner_2 = source;
                    corner_1.x += normalDirTable[direction].m_x;
                    corner_2.y += normalDirTable[direction].m_y;
                    if (gpGame->get_cell(corner_1)->GroundSet
                                != eTerrainWater
                            || gpGame->get_cell(corner_2)->GroundSet
                                != eTerrainWater)
                        teleport_required = true;
                }
            } else {
                if (!(destCell->is_trigger
                        && (destCell->type == HERO || destCell->type == BOAT
                            || destCell->type == SHIPWRECK))) {
                    if (destCell->is_trigger)
                        flying_required = true;
                    else
                        water_walking_required = true;
                    dest.can_stop = 0;
                }
                if (source.dimension_door) {
                    teleport_required = true;
                    dest.can_stop = 0;
                }
            }
        } else if (source.in_boat) {
            if (source.dimension_door) {
                teleport_required = true;
                dest.can_stop = 0;
            }
            if (destCell->type != ANCHOR_POINT) {
                teleport_required = true;
                dest.can_stop = 0;
            } else if (dest.can_stop && search_type >= const_AI_search) {
                if (source.move_left < cost)
                    cost = sea_movement + source.move_left;
                else
                    cost = source.move_left;
                dest.move_left = land_movement;
                dest.flying = 0;
                dest.water_walking = 0;
                dest.in_boat = 0;
            }
        }

        if (destCell->type == HERO && destCell->is_trigger) {
            hero* other = gpGame->GetHero(destCell->extraInfo);
            if (other->obscured_is_trigger() && other->get_obscured_type() == SANCTUARY
                    && other->playerOwner != current_hero->playerOwner) {
                flying_required = true;
                dest.can_stop = 0;
            }
        }

        if (destCell->is_trigger && search_type >= const_AI_search
                && (destCell->type == HERO || destCell->type == GARRISON
                    || destCell->type == MONSTER)
                && !enter_hostile_trigger(current_hero, dest)) {
            flying_required = true;
            dest.can_stop = 0;
        }
        if (!flying_required && !teleport_required
                && search_type >= const_AI_search
                && check_adjacent_monster(current_hero, dest, search_type)) {
            flying_required = true;
            dest.can_stop = 0;
        }

        if (teleport_required && !dest.dimension_door) {
            if (!can_cast_teleport || !source.can_stop || source.magic_forbidden)
                continue;
            dest.dimension_door = 1;
            dest.adjusted_cost += 500;
            if (current_hero->get_spell_level(eSpellDimensionDoor) == eMasteryExpert)
                cost = 200;
            else
                cost = 300;
        }

        if (flying_required && !dest.flying && !dest.dimension_door) {
            if (!source.can_stop || source.magic_forbidden
                    || (!can_cast_flight && !can_cast_teleport))
                continue;
            dest.adjusted_cost += 500;
            if (can_cast_teleport) {
                dest.dimension_door = 1;
                if (current_hero->get_spell_level(eSpellDimensionDoor) == eMasteryExpert)
                    cost = 200;
                else
                    cost = 300;
            } else {
                if (source.in_boat)
                    continue;
                dest.flying = 1;
                cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                       iPathfinding, destCell->RoadSet,
                                       flight_level,
                                       dest.water_walking
                                           ? water_walk_level : eMasteryInvalid,
                                       native_terrain, hasNomad);
                dest.move_left = land_movement - cost;
            }
        }

        if (water_walking_required && !dest.dimension_door
                && !dest.flying && !dest.water_walking) {
            if (!source.can_stop)
                continue;
            if (!destCell->is_trigger
                    && ((can_summon_boat && !source.magic_forbidden)
                        || destCell->can_build_ship)) {
                pathCell boat_cell = dest;
                boat_cell.can_stop = 1;
                boat_cell.in_boat = 1;
                cost = CalcTerrainCost(srcCell, direction,
                                       turn_mobility, iPathfinding,
                                       eRoadNone, eMasteryInvalid, eMasteryInvalid,
                                       eTerrainNone, hasNomad);
                boat_cell.adjusted_cost += 500;
                if (!(can_summon_boat && !source.magic_forbidden))
                    boat_cell.barrier_value +=
                        AI_get_ship_cost(current_hero, boat_cell);
                if (pay_transition_costs) {
                    if (source.move_left < cost)
                        cost = land_movement + source.move_left;
                    else
                        cost = source.move_left;
                    boat_cell.move_left = sea_movement;
                    boat_cell.flying = 0;
                    boat_cell.water_walking = 0;
                }
                PushPoint(source, boat_cell, direction, cost,
                          maxMobility, boat_cell.barrier_value,
                          boat_cell.monster, 0);
            }
            if (source.magic_forbidden)
                continue;
            if (!can_cast_teleport
                    && !(can_cast_flight && !source.in_boat)
                    && !(can_cast_water_walk && !source.in_boat))
                continue;
            if (can_cast_teleport) {
                dest.adjusted_cost += 500;
                dest.dimension_door = 1;
                if (current_hero->get_spell_level(eSpellDimensionDoor) == eMasteryExpert)
                    cost = 200;
                else
                    cost = 300;
            } else if (flight_level <= water_walk_level) {
                if (!current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation))
                    dest.adjusted_cost += 500;
                dest.water_walking = 1;
                cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                       iPathfinding, destCell->RoadSet,
                                       dest.flying ? flight_level : eMasteryInvalid,
                                       water_walk_level, native_terrain,
                                       hasNomad);
                dest.move_left = land_movement - cost;
            } else {
                if (!current_hero->IsWieldingArtifact(eArtifactAngelWings))
                    dest.adjusted_cost += 500;
                dest.flying = 1;
                cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                       iPathfinding, destCell->RoadSet,
                                       flight_level,
                                       dest.water_walking
                                           ? water_walk_level : eMasteryInvalid,
                                       native_terrain, hasNomad);
                dest.move_left = land_movement - cost;
            }
        }

        if (source.can_stop || !destCell->is_trigger
                || (akAdvObjectTypeTraits[destCell->type].m_stopOnTrigger == 0
                    && destCell->type != TOWN))
            PushPoint(source, dest, direction, cost, maxMobility,
                      dest.barrier_value, dest.monster,
                      destCell->is_trigger);
        if ((dest.flying || dest.dimension_door)
                && destCell->is_trigger && dest.can_stop) {
            dest.can_stop = 0;
            PushPoint(source, dest, direction, cost, maxMobility,
                      dest.barrier_value, dest.monster, 0);
        }
    }
}

// The two ordinary predicates test reachable, non-moat hexes next to either
// half of an enemy; no standalone retail body.
DC_ADDRESS(0x0a02c8, 0xc6)
DC_LOC(877, 22)
bool searchArray::valid_move_adjacent(const army* current_army, int hex)
{
    for (long i = 0; i < COMBAT_DIRECTION_COUNT; i++) {
        int adjacent = gpCombatManager->gAdjacentIndex[hex].adjacent[i];
        if (combatManager::ValidHex(adjacent)
            && gpCombatManager->cell[adjacent].bValidMove
            && !bIsMoatSlowed[adjacent])
            return true;
        if (current_army->Is(creatureDoubleWide)) {
            adjacent -= current_army->OffsetToFront(-1);
            if (combatManager::ValidHex(adjacent)
                && gpCombatManager->cell[adjacent].bValidMove
                && !bIsMoatSlowed[adjacent])
                return true;
        }
    }
    return false;
}

DC_ADDRESS(0x0a0390, 0x6c)
DC_LOC(905, 7)
bool searchArray::valid_move_adjacent(const army* current_army,
                                      const army& enemy)
{
    if (valid_move_adjacent(current_army, enemy.gridIndex))
        return true;
    if (enemy.Is(creatureDoubleWide)
        && valid_move_adjacent(current_army, enemy.get_second_grid_index()))
        return true;
    return false;
}

// FindCombatPath gets 1000 for BOTH limit and base_speed in the placement
// phase; outside it, base_speed falls back to the stack's own speed when
// the caller passed a negative and the limit collapses to zero for a bound
// stack.

// Dreamcast findpath.cpp:943/952/960/963 calls army::get_spell_time,
// FindPath.h get_hex, army::OffsetToFront and
// combatManager::InInvisibleColumn; inlined.
VA(0x004b2da0, 0x24B)
DC_ADDRESS(0x0a03fc, 0x232)
MAC_ADDRESS(0x0c64ac, 0x2c0)  // anchor-global
DC_LOC(921, 76)
void searchArray::SeedCombatPosition(const army* thisArmy, long current_group, long limit, bool in_placement_phase, long base_speed)
{
    const pathCell* cell;
    long i;
    long second;
    long other;
    const army* enemy;

    if (cellData == NULL)
        Init();
    if (in_placement_phase) {
        limit = 1000;
        base_speed = 1000;
    } else {
        if (base_speed < 0)
            base_speed = thisArmy->GetSpeed();
        if (thisArmy->get_spell_time(eSpellBind))
            limit = 0;
    }
    FindCombatPath(thisArmy, current_group, -1, in_placement_phase, limit,
                   base_speed);

    for (i = 0; i < COMBAT_GRID_CELLS; i++) {
        cell = get_hex(i);
        if (cell->visited && static_cast<long>(cell->cost) <= base_speed
                && cell->flight_cost == 0
                && (!in_placement_phase
                    || !gpCombatManager->is_outside_placement_boundry(
                            current_group, i))) {
            gpCombatManager->cell[i].bValidMove = true;
            if (!thisArmy->Is(creatureDoubleWide) || thisArmy->Is(creatureSiegeWeapon))
                continue;
            second = i + thisArmy->OffsetToFront(-1);
            if (gpCombatManager->InInvisibleColumn(second))
                continue;
            if (in_placement_phase
                    && gpCombatManager->is_outside_placement_boundry(
                            current_group, second)) {
                gpCombatManager->cell[i].bValidMove = false;
                continue;
            }
            gpCombatManager->cell[second].front_move = true;
        }
    }

    if (thisArmy->can_shoot(NULL) && !in_placement_phase
            && thisArmy->armyType != eCreatureCatapult) {
        other = 1 - current_group;
        enemy = gpCombatManager->Armies[other];
        for (i = 0; i < gpCombatManager->numArmies[other]; i++, enemy++) {
            if (enemy->Is(creatureDead)
                    || enemy->armyType == eCreatureArrowTower)
                continue;
            gpCombatManager->cell[enemy->gridIndex].bValidMove = true;
            if (enemy->Is(creatureDoubleWide))
                gpCombatManager->cell[enemy->get_second_grid_index()]
                        .bValidMove = true;
        }
    }
}

// Dreamcast findpath.cpp:1013/1060 calls get_hex in both passes.
// The enemy_group at sp+0x10 holds 1 - current_group (0xa0736).
// The outer side loop uses r10. The get_adjacent_hex result at
// 0xa07a4 goes into hex at sp+0x14.
VA(0x004b2ff0, 0x298)
DC_ADDRESS(0x0a0630, 0x1d2)
MAC_ADDRESS(0x0c676c, 0x29c)
DC_LOC(1004, 67)
void searchArray::mark_teleport(const army* current_army, long current_group)
{
    pathCell* cell;
    long i;
    const army* enemy;
    long enemy_group;
    long direction;
    long hex;
    long group;

    if (cellData == NULL)
        Init();

    for (i = 0; i < COMBAT_GRID_CELLS; i++) {
        cell = get_hex(i);
        cell->x = static_cast<short>(i);
        if (gpCombatManager->InInvisibleColumn(i)
                || !current_army->CanFit(i, 0, NULL)
                || !gpCombatManager->is_valid_teleport(current_army, i)) {
            gpCombatManager->cell[i].bValidMove = false;
            cell->visited = 0;
        } else {
            gpCombatManager->cell[i].bValidMove = true;
            cell->visited = 1;
            cell->cost = 1;
            cell->flight_cost = 0;
        }
    }

    enemy_group = 1 - current_group;
    for (group = 0; group < 2; group++) {
        if (group == current_group)
            continue;
        enemy = gpCombatManager->Armies[group];
        for (i = 0;
                i < gpCombatManager->numArmies[enemy_group];
                i++, enemy++) {
            if (enemy == current_army
                    || enemy->Is(creatureDead)
                    || enemy->armyType == eCreatureArrowTower)
                continue;

            if (enemy->Is(creatureDoubleWide))
                direction = 8;
            else
                direction = 6;
            while (direction-- > 0) {
                hex = enemy->get_adjacent_hex(direction);
                if (gpCombatManager->ValidHex(hex)) {
                    if (get_hex(hex)->visited)
                        break;
                }
            }
            if (direction >= 0) {
                mark_enemy(enemy->gridIndex, 1);

                // Retail bug: a two-hex enemy's front hex is marked a second
                // time; its second hex (get_second_grid_index) never is.
                if (enemy->Is(creatureDoubleWide))
                    mark_enemy(enemy->gridIndex, 1);
            }
        }
    }
}

// Dreamcast findpath.cpp:1098/1117 calls get_controlling_side,
// get_owning_side and TObstacle::IsVisible; inlined in the drawbridge and
// quicksand checks.
VA(0x004b3290, 0x16F)
DC_ADDRESS(0x0a0804, 0x16a)
MAC_ADDRESS(0x0c6a08, 0x1d0)
DC_LOC(1080, 50)
void searchArray::set_moat(const army* current_army)
{
    memset(bIsMoatSlowed, 0, COMBAT_GRID_CELLS);
    if (current_army->Is(creatureFlyingArmy)
            || current_army->armyType == eCreatureArchDevil
            || current_army->armyType == eCreatureDevil)
        return;
    if (gpCombatManager->bMoatOn) {
        for (int hex = 0; hex < 11; ++hex) {
            bIsMoatSlowed[combatManager::moatCell[hex]] = true;
            if (gpCombatManager->moatIsWide)
                bIsMoatSlowed[combatManager::moat2Cell[hex]] = true;
        }
        if (gpCombatManager->iDoorStatus != combatManager::DOOR_UP
                || current_army->get_controlling_side() == 1) {
            bIsMoatSlowed[combatManager::moatCell[5]] = false;
            if (gpCombatManager->moatIsWide)
                bIsMoatSlowed[combatManager::moat2Cell[5]] = false;
        }
    }
    for (int cell = 0; cell < COMBAT_GRID_CELLS; ++cell) {
        hexcell* combatCell = &gpCombatManager->cell[cell];
        if (combatCell->attributes & hexcell::IS_QUICKSAND) {
            const combatManager::TObstacle* obstacle =
                &gpCombatManager->Obstacles[combatCell->obstacleIndex];
            if (obstacle->IsVisible(current_army->get_owning_side()))
                bIsMoatSlowed[cell] = true;
        }
    }
    bIsMoatSlowed[current_army->gridIndex] = false;
    if (current_army->Is(creatureDoubleWide))
        bIsMoatSlowed[current_army->get_second_grid_index()] = false;
}

// DC 1143/1165 test the result vector's own
// size; DC1143 tests an ordinary army's result vector before the side==-1
// destination check at 1147. SoD 3.1 /Od (0x52fde0) keeps the opposite
// direction in a local before stepping back.
// Evidence: Dreamcast's scopes leave the else-if's return unbraced (one
// scope at 1147, against two for the braced group-attack arm). That keeps
// the body at 174 IL tuples, under the auto-inline save limit of 175, so
// FindCombatPath expands it as the game does (176 and an out-of-line call
// with the braces, 76.40%).
DC_ADDRESS(0x0a0970, 0xd4)
MAC_ADDRESS(0x0c6bd8, 0x170)
DC_LOC(1136, 30)
bool searchArray::build_combat_path(const army* current_army,
                                 int start_hex, int end_hex, int destination)
{
    if (!combatManager::ValidHex(destination))
        return false;
    if (current_army->groupToAttack != -1) {
        if (result.size() == 0)
            return false;
    } else if (end_hex != destination)
        return false;

    while (end_hex != start_hex) {
        pathCell* pCell = get_hex(end_hex);
        result.push_back(pCell);
        int direction = OppositeDirection(pCell->direction);
        end_hex = current_army->GetAdjacentCellIndex(end_hex, direction);
    }
    return result.size() > 0;
}

DC_ADDRESS(0x0a0a44, 0x48)
MAC_ADDRESS(0x0c6d48, 0x58)
DC_LOC(1172, 9)
void searchArray::mark_enemy(long hex, long cost)
{
    hexcell* combatCell = &gpCombatManager->cell[hex];
    pathCell* cell = get_hex(hex);
    if (combatCell->bValidMove && cell->cost <= cost)
        return;
    combatCell->bValidMove = true;
    cell->cost = static_cast<unsigned short>(cost);
}

// Both of FindCombatPath's expansions are here; the DC body's own range
// check is not. It answers "the hex this enemy stands on IS the
// destination".
DC_ADDRESS(0x0a0a8c, 0x8c)
MAC_ADDRESS(0x0c6da0, 0xd8)
DC_LOC(1187, 19)
bool searchArray::check_enemy_armies(long hex, long cost,
                                  long current_group, long destination)
{
    if (!combatManager::ValidHex(hex))
        return false;
    const army* enemy = gpCombatManager->cell[hex].get_army();
    if (enemy == NULL)
        return false;
    if (enemy->get_owning_side() == current_group)
        return false;

    mark_enemy(enemy->gridIndex, cost);
    if (enemy->Is(creatureDoubleWide))
        mark_enemy(enemy->get_second_grid_index(), cost);
    return hex == destination;
}

// The moat-avoidance preamble is absent from the older DC body. In a siege
// a computer-controlled stack that defends, meets a gate not up, or is too
// frail for the moat (HP at most 4x its damage) treats moat hexes as
// occupied - it may attack there but never walks in - unless its HP is
// above 40x the moat damage.
// Preserve the repeated town/type and get_total_hit_points reads.
//
// DC1325..1333 share a successful enemy condition, update the reached
// pathCell inside it, then break the direction loop; there is no post-loop
// direction test. The canonical mark_enemy calls use the combined
// early-return guard recorded on DC1176..1177. DC1304..1307 initializes the
// blocked state before testing the moat, and DC1304/1313/1355 read pc's
// cost and current point directly.
//
// DC best_dist/end_hex/move_cost are int; move_cost is the one-step
// increment, not pc.cost. Mac computes the current front before the
// adjacent front.
VA(0x004b3400, 0x787)
DC_ADDRESS(0x0a0b18, 0x43a)
MAC_ADDRESS(0x0c6e78, 0x720)  // anchor-global
DC_LOC(1218, 149)
bool searchArray::FindCombatPath(const army* current_army,
                                          long current_group, long destination,
                                          bool in_placement_phase,
                                          long limit, long base_speed)
{
    long clearHex;

    if (current_army == NULL)
        return false;

    bool avoidMoat = false;
    if (gpCombatManager->combatTown != NULL
            && gpCombatManager->is_computer_action(current_army)) {
        if (current_group == 1
                || gpCombatManager->iDoorStatus != combatManager::DOOR_UP)
            avoidMoat = true;
        if (current_army->get_total_hit_points(false)
                <= g_moatDamage[
                        gpCombatManager->combatTown->townType] * 4)
            avoidMoat = true;
        if (avoidMoat
                && current_army->get_total_hit_points(false)
                    > g_moatDamage[
                            gpCombatManager->combatTown->townType] * 40)
            avoidMoat = false;
    }

    for (clearHex = 0; clearHex < COMBAT_GRID_CELLS; clearHex++) {
        gpCombatManager->cell[clearHex].bValidMove = false;
        gpCombatManager->cell[clearHex].front_move = false;
    }

    if (in_placement_phase) {
        limit = 1000;
        base_speed = 1000;
    } else {
        if (base_speed < 0)
            base_speed = current_army->GetSpeed();
        if (base_speed == 0 || current_army->get_spell_time(eSpellBind))
            limit = 0;
    }

    long start_hex = current_army->gridIndex;
    if (cellData == NULL)
        Init();
    set_moat(current_army);

    int best_dist = 800;
    int end_hex = -1;
    // Dreamcast CodeView names function-scope `pathCell pc` and emits its
    // empty constructor before both vector clears; that function-scope
    // lifetime is kept.
    pathCell pc;
    long direction;
    long distance;
    long adjacent;
    int move_cost;
    int flight_cost;
    bool in_moat;
    long currentSecond;
    long adjacentSecond;
    long enemyCost;

    result.clear();
    queue.clear();
    memset(cellData, 0, COMBAT_GRID_CELLS * sizeof(pathCell));

    PushCombatPoint(start_hex, current_army->facing ? 1 : 4, 0, 0, limit);

    while (queue.size() > 0) {
        pc = queue.back();
        queue.pop_back();
        if (pc.cost > limit)
            continue;

        if (combatManager::ValidHex(destination)
                && pc.flight_cost == 0) {
            distance = combatManager::get_distance(pc.x, destination);
            if (distance < best_dist) {
                end_hex = pc.x;
                best_dist = distance;
                if (distance == 0)
                    break;
            }
        }

        for (direction = 0; direction < COMBAT_DIRECTION_COUNT; direction++) {
            adjacent = current_army->GetAdjacentCellIndex(pc.x, direction);
            if (!combatManager::ValidHex(adjacent))
                continue;

            flight_cost = 0;
            in_moat = false;
            if (!current_army->Is(creatureDoubleWide)) {
                in_moat = is_moat(adjacent);
            } else {
                currentSecond = pc.x + current_army->OffsetToFront(-1);
                adjacentSecond = adjacent + current_army->OffsetToFront(-1);
                if (is_moat(adjacent) && adjacent != currentSecond)
                    in_moat = true;
                if (is_moat(adjacentSecond) && adjacentSecond != pc.x)
                    in_moat = true;
            }

            move_cost = 1;
            if (in_moat && base_speed > 0)
                move_cost = base_speed - pc.cost % base_speed;

            if (!current_army->CanFit(adjacent, 0, NULL)
                    || (avoidMoat && in_moat)) {
                // in_moat now records whether the moat holds this stack back.
                enemyCost = pc.cost;
                in_moat = false;
                if (is_moat(pc.x))
                    enemyCost += base_speed;
                if (limit <= base_speed) {
                    if (is_moat(pc.x))
                        in_moat = true;
                    if (current_army->Is(creatureDoubleWide)
                            && is_moat(pc.x + current_army->OffsetToFront(-1)))
                        in_moat = true;
                }
                if (enemyCost <= limit && !in_moat) {
                    if (check_enemy_armies(adjacent, enemyCost, current_group,
                                         destination)
                            || (current_army->Is(creatureDoubleWide)
                                && check_enemy_armies(adjacent
                                    + current_army->OffsetToFront(-1),
                                    enemyCost, current_group, destination))) {
                        pathCell* path_cell = get_hex(adjacent);
                        path_cell->x = static_cast<short>(adjacent);
                        path_cell->direction = direction;
                        path_cell->last_point = pc;
                        result.push_back(path_cell);
                        break;
                    }
                }
                if (!(current_army->Is(creatureFlyingArmy)
                        || current_army->armyType == eCreatureDevil
                        || current_army->armyType == eCreatureArchDevil))
                    continue;
                flight_cost = pc.flight_cost + 1;
                if (flight_cost >= current_army->GetSpeed())
                    continue;
            }
            PushCombatPoint(adjacent, direction, pc.cost + move_cost,
                            flight_cost, limit);
        }

        // DC 1358/1360 read the result vector directly here as well.
        if (result.size() > 0) {
            end_hex = result[0]->last_point.x;
            break;
        }
    }

    return build_combat_path(current_army, start_hex, end_hex,
                             destination);
}

VA(0x004b3bb0, 0x35C)
DC_ADDRESS(0x0a0f54, 0x15c)
MAC_ADDRESS(0x0c7598, 0x194)
OD_ADDRESS(0x530840, 0x197)
DC_LOC(1372, 53)
void searchArray::PushCombatPoint(int index, int direction, int cost, int flight_cost, int limit)
{
    if (!combatManager::ValidHex(index))
        return;
    if (cost > limit)
        return;

    pathCell* pCell = get_hex(index);
    if (pCell->visited && pCell->cost <= cost)
        return;
    if (queue.size() >= 500)
        return;

    int last = queue.size();
    int first = 0;
    int middle;
    for (;;) {
        middle = (last + first) / 2;
        if (last <= first)
            break;
        if (cost < queue[middle].cost)
            first = middle + 1;
        else
            last = middle;
    }

    pathCell path_cell;
    path_cell.x = index;
    path_cell.visited = 1;
    path_cell.y = 0;
    path_cell.direction = direction;
    path_cell.cost = cost;
    path_cell.flight_cost = flight_cost;

    if (middle < queue.size()) {
        queue.insert(queue.begin() + middle, path_cell);
    } else {
        queue.push_back(path_cell);
    }
    *pCell = path_cell;
}

VA(0x004b3f10, 0xF)
DC_ADDRESS(0x0a10b0, 0x12)
MAC_ADDRESS(0x0c772c, 0x18)
OD_ADDRESS(0x530a40, 0x27)
DC_LOC(1427, 3)
void searchArray::lower_door()
{
    bIsMoatSlowed[0x5f] = false;
    bIsMoatSlowed[0x5e] = false;
}

// Dreamcast findpath.cpp:1436 calls get_hex before computing the time.
VA(0x004b3f20, 0x41)
DC_ADDRESS(0x0a10c4, 0x78)
MAC_ADDRESS(0x0c7744, 0x64)
OD_ADDRESS(0x530a70, 0x56)
DC_LOC(1434, 9)
long searchArray::get_travel_time(const army* current_army, long hex) const
{
    long turns;
    pathCell* cell = get_hex(hex);
    long speed = current_army->GetSpeed();
    turns = (cell->cost + speed - 1) / speed;

    if (turns < 1)
        turns = 1;
    return turns;
}

VA_COMPGEN(0x004b3f70, 0x2F3, VECTOR_INSERT, pathCell)

VA_COMPGEN(0x004b4270, 0x35, STD_COPY, pathCell)

VA_COMPGEN(0x004b42b0, 0x16, STD_CONSTRUCT, pathCell)

VA_COMPGEN(0x00434c30, 0x33, VECTOR_UFILL, pathCell)
