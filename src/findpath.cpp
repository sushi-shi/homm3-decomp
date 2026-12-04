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
bool type_point::is_valid() const
{
    return x >= 0 && x < MAP_WIDTH && y >= 0 && y < MAP_HEIGHT;
}

VA(0x004b1370, 0x62)
DC_ADDRESS(0x09ed88, 0x80)
MAC_ADDRESS(0x0c4594, 0xc8)
searchArray::searchArray()
{
    cellData = NULL;
    bIsMoatSlowed = NULL;
    danger_zones = NULL;
    maxQueueCount = 0;
    pay_transition_costs = 0;
    this_turns_movement = 0;
    land_movement = 0;
    sea_movement = 0;
    can_summon_boat = 0;
    can_cast_teleport = 0;
    water_walk_level = eMasteryInvalid;
    flight_level = eMasteryInvalid;
    limit_reached = 0;
}

// Dreamcast findpath.cpp:66 calls Close; inlined.
VA(0x004b13e0, 0x78)
DC_ADDRESS(0x09ee08, 0x2c)
MAC_ADDRESS(0x0c465c, 0xa8)
searchArray::~searchArray()
{
    Close();
}

// Dreamcast findpath.cpp:72/77 calls Close then game::GetNumMapLevels;
// both inlined.
VA(0x004b1460, 0x9F)
DC_ADDRESS(0x09ee34, 0xb4)
MAC_ADDRESS(0x0c4704, 0x128)
void searchArray::Init()
{
    Close();
    valid_rectangle.left = 0;
    valid_rectangle.right = MAP_WIDTH;
    valid_rectangle.top = 0;
    valid_rectangle.bottom = MAP_HEIGHT;
    cellData = new pathCell[gpGame->GetNumMapLevels() * MAP_HEIGHT
            * MAP_WIDTH * 2];
    bIsMoatSlowed = new bool[COMBAT_GRID_CELLS];
}

VA(0x004b1500, 0x2F)
DC_ADDRESS(0x09eee8, 0x36)
MAC_ADDRESS(0x0c4830, 0xb0)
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
void searchArray::Clear(long fly_level, long start_z, long stop_z)
{
    queue.clear();
    result.clear();
    visited_points.clear();

    long width = valid_rectangle.right - valid_rectangle.left;
    if (width <= 0)
        return;

    type_point point;
    point.x = static_cast<short>(valid_rectangle.left);
    for (point.z = static_cast<short>(start_z); point.z < stop_z; point.z++) {
        for (long fly = 0; fly <= fly_level; fly++) {
            for (point.y = static_cast<short>(valid_rectangle.top); point.y < valid_rectangle.bottom;
                    point.y++) {
                pathCell* row = get_cell(point, fly != 0);
                memset(row, 0, width * sizeof(pathCell));
            }
        }
    }
}

// THE TERRAIN COST TABLES, all four in findpath's own .rdata/.data
// run and all four read only from CalcTerrainCost (0x4b1740), which
// is why they are claimed here. Dreamcast declares terrain_cost,
// road_terrain_map and magic_costs as CalcTerrainCost's local statics, and
// g_diagonalCost sits behind them in retail, so it is one too; moved into
// the function they measure neutral (code, data), but their DATA claims
// lose their labels there: clang (the claim tooling's typer) rejects that
// body (its ambiguous `min` call) and so cannot type the declarations. Every read is a scaled index off the
// symbol with a ZERO addend, so each table pairs cleanly.

// gTerrainCost is thirteen four-wide rows because the same table
// serves two index domains: rows 0..8 are the nine TTerrainType
// grounds (row 4 = Swamp is the expensive one, 175/150/125/100 by
// Pathfinding mastery; row 1 = Sand and row 3 = Snow are 150/125,
// row 5 = Rough is 125), row 9 is an unused zero row, and rows 10..12
// are the three ROAD surfaces at a flat 75 / 65 / 50 percent. The
// road rows are reached through gRoadCostRow, which maps a
// NewmapCell::RoadSet id straight onto the row - so the table is one
// array with a road appendix, not two.
DATA(0x0063e510) const long terrain_cost[13][4] = {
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
DATA(0x0063e5e0) const long road_terrain_map[4] = { 0, 10, 11, 12 };
// 0x3fb504f3 exactly - the float nearest sqrt(2), and the multiplier
// every diagonal step pays. Written as a named `const float` because
// it sits in the middle of this TU's own .rdata run rather than in the
// compiler's float pool.
DATA(0x0063e5f0) const float g_diagonalCost = 1.4142135f;
// The .data twin, indexed by TSkillMastery instead of by terrain: what
// a tile costs a hero who is FLYING or WATER-WALKING over it. Expert
// costs the same 100 as flat ground; the lower masteries pay a
// surcharge. Name is a bootstrap invention - no roster reaches it.
DATA(0x006778ac) long magic_costs[kNumMasteries] = { 140, 140, 120, 100 };

// The trailing parameter: GetTerrainCost passes GetCreatureTotal(0x8e)'s
// positive-result byte, and hasNomad names that creature predicate, which
// removes the Sand penalty.
VA(0x004b1740, 0x13E)
DC_ADDRESS(0x09f034, 0x11e)
MAC_ADDRESS(0x0c4a78, 0x204)
int CalcTerrainCost(const NewmapCell* cell, int dir, int pointsLeft,
                    long pathfinding, long endRoad, long flying,
                    long waterWalking, long nativeTerrain,
                    unsigned char hasNomad)
{
    long terrain = cell->GroundSet;
    long road = cell->RoadSet;
    if (hasNomad && terrain == eTerrainSand)
        terrain = eTerrainDirt;
    TAdventureObjectType special = cell->get_special_terrain();
    long cost;
    if (road != 0 && endRoad != 0)
        cost = terrain_cost[road_terrain_map[road]][pathfinding];
    else if (terrain == nativeTerrain && special != CURSED_GROUND)
        cost = 100;
    else
        cost = terrain_cost[terrain][pathfinding];
    // A third off every sea step. 0xe1 is one of the ten object ids
    // get_special_terrain can answer with and the only one this body
    // reacts to on water; mapcell.h carries the whole answer set.
    if (terrain == eTerrainWater
            && special == FAVORABLE_WINDS)
        cost = cost * 2 / 3;
    if (waterWalking >= 0 && terrain == eTerrainWater)
        cost = magic_costs[waterWalking];
    if (flying >= 0) {
        if ((cell->m_flags0011 & 0x40) && terrain != eTerrainWater)
            // dc 0x9f034 row 196 calls `min` [dc 0x2da4], the includes.h
            // by-value wrapper, not the const-ref cppMin.
            cost = min(cost, magic_costs[flying]);
        else
            cost = magic_costs[flying];
    }
    if (dir & 1) {
        long full = terrain_cost[terrain][pathfinding];
        if (pointsLeft < full
                || static_cast<float>(pointsLeft)
                        >= static_cast<float>(full) * g_diagonalCost)
            cost = static_cast<long>(static_cast<float>(cost) * g_diagonalCost);
    }
    return cost;
}

VA(0x004b1880, 0x33)
DC_ADDRESS(0x09f154, 0x30)
MAC_ADDRESS(0x0c4c7c, 0x4c)
int MinimumTerrainCost(const NewmapCell* cell, int pointsLeft,
                       long pathfinding, long flying, long waterWalking,
                       unsigned char hasNomad)
{
    return CalcTerrainCost(cell, 0, pointsLeft, pathfinding, cell->RoadSet,
                           flying, waterWalking,
                           cell->GroundSet, hasNomad);
}

// Dreamcast findpath.cpp:237/239 calls game::get_cell twice, then Hero.h
// get_secondary_skill at 259; these header accessors are inlined.
VA(0x004b18c0, 0x1A2)
DC_ADDRESS(0x09f184, 0x120)
MAC_ADDRESS(0x0c4cc8, 0x204)
int GetTerrainCost(hero* current_hero, type_point start, int direction, int move_left)
{
    const int destX = start.x + normalDirTable[direction].m_x;
    const int destY = start.y + normalDirTable[direction].m_y;
    NewmapCell* from = gpGame->get_cell(start);
    type_point to(destX, destY, start.z);
    NewmapCell* dest = gpGame->get_cell(to);
    long flying = current_hero->flightLevel;
    long waterWalking = current_hero->waterWalkLevel;
    if (current_hero->IsWieldingArtifact(eArtifactAngelWings))
        flying = eMasteryExpert;
    if (current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation))
        waterWalking = eMasteryExpert;
    if (current_hero->flags & hero::HERO_FLAG_IN_BOAT)
        waterWalking = flying = eMasteryInvalid;
    long mastery = current_hero->get_secondary_skill(eSecSkillPathfinding);
    return CalcTerrainCost(from, direction, move_left, mastery,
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
void searchArray::PushPoint(const pathCell& old_cell, pathCell& point,
                            int direction, int move_cost, int limit,
                            long barrier_value, type_point monster,
                            int isTrigger)
{
    long cost = old_cell.cost + move_cost;
    long adjustedCost = point.adjusted_cost - point.cost + cost;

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
        if (abs(deltaX) > 9)
            return;
        if (abs(deltaY) > 8)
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

    pathCell* cell = get_cell(point, !point.can_stop);

    unsigned char cheaper = 0;
    long key = barrier_value;
    long comparisonKey;
    if (cost > this_turns_movement)
        key = danger + barrier_value;

    if (cell->visited) {
        comparisonKey = cell->barrier_value;
        if (cell->cost > this_turns_movement)
            comparisonKey += cell->danger_value;
        if (comparisonKey > key)
            return;
        if (comparisonKey < key)
            cheaper = 1;
        else if (adjustedCost >= cell->adjusted_cost)
            return;
    }

    if (cost > limit && limit > 0 && !cheaper) {
        limit_reached = 1;
        return;
    }

    if (cell->visited) {
        point.magic_forbidden = cell->magic_forbidden;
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
    int middle = (upper + lower) >> 1;
    while (upper > lower) {
        comparisonKey = queue[middle].barrier_value;
        if (queue[middle].cost > this_turns_movement)
            comparisonKey += queue[middle].danger_value;
        if (comparisonKey < key)
            lower = middle + 1;
        else if (comparisonKey > key)
            upper = middle;
        else if (adjustedCost < queue[middle].adjusted_cost)
            lower = middle + 1;
        else
            upper = middle;
        middle = (upper + lower) >> 1;
    }

    point.direction = direction;
    point.cost = static_cast<unsigned short>(cost);
    point.adjusted_cost = static_cast<unsigned short>(adjustedCost);
    point.barrier_value = barrier_value;
    point.danger_value = danger;
    point.bIsTrigger = isTrigger;
    point.monster = monster;
    point.visited = 1;

    if (middle >= queue.size())
        queue.push_back(point);
    else
        queue.insert(queue.begin() + middle, point);

    if (!cell->visited && point.can_stop)
        visited_points.push_back(cell);

    *cell = point;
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
// Restore those lifetimes and semantic names (corner_1/2 -> corner1/2).
// Both the flag-order-only and complete native-local restorations are
// byte-flat at 99.2%; all other findpath Windows/Mac scores are unchanged.
// Mac's extra get_special_terrain calls are nested in getSpellLevel(spell),
// not missing caller operations; its Nomad predicate follows the terrain
// read and uses the retained canonical getCreatureTotal(eCreatureNomad).
// Original TestPossibleDirections public at DC file 0x5e7d0b encodes
// adjacent_monster as _N. Preserve the private bool interface and the
// caller's 0/1 latch, which retail forwards without normalization.
VA(0x004b2300, 0xA94)
DC_ADDRESS(0x09f718, 0xbb0)
MAC_ADDRESS(0x0c552c, 0xf80)  // anchor-callee
void searchArray::TestPossibleDirections(const hero* current_hero, pathCell& source,
                                         long turn_mobility, long maxMobility,
                                         bool adjacent_monster,
                                         type_point monster_location,
                                         TSkillMastery iPathfinding,
                                         type_search_type search_type,
                                         TTerrainType native_terrain)
{
    const NewmapCell* const srcCell = gpAdvManager->GetCell(source);
    TTerrainType sourceTerrain = H3_ENUM_DECODE(TTerrainType, srcCell->GroundSet);
    unsigned char hasNomad =
        current_hero->heroArmy.get_creature_total(eCreatureNomad) > 0;

    pathCell dest;

    for (long direction = 0; direction < MAP_DIRECTION_COUNT; direction++) {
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
        unsigned char teleportRequired = 0;
        unsigned char flyingRequired = 0;
        unsigned char waterWalkingRequired = 0;
        dest.can_stop = 1;
        if (source.dimension_door && source.can_stop)
            dest.dimension_door = 0;

        long cost;
        if (terrain == eTerrainRock) {
            teleportRequired = 1;
            dest.can_stop = 0;
            cost = 0;
            dest.adjusted_cost += 100;
        } else if (dest.dimension_door) {
            cost = 0;
            dest.adjusted_cost += 100;
        } else if (source.in_boat) {
            cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                   iPathfinding, 0, -1, -1, -1, hasNomad);
        } else {
            cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                   iPathfinding, destCell->RoadSet,
                                   dest.flying ? flight_level : -1,
                                   dest.water_walking ? water_walk_level
                                                           : -1,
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
                                       -1, -1, native_terrain, hasNomad);
            dest.flying = 0;
            dest.water_walking = 0;
        }

        if (destCell->m_flags0011 & 0x100) {
            dest.can_stop = 0;
            flyingRequired = 1;
        }

        if (!(GetMapExtra(dest) & giCurPlayerBit)
                && search_type != const_AI_enemy_search) {
            if (gpCurPlayer->IsHuman()
                    || (!(GetMapExtra(source) & giCurPlayerBit)
                        && gpCurPlayer->numTowns > 0)) {
                dest.can_stop = 0;
                flyingRequired = 1;
            }
        }

        if (destCell->type == SANCTUARY && destCell->is_trigger
                && search_type == const_AI_enemy_search) {
            flyingRequired = 1;
            dest.can_stop = 0;
        }

        if ((1 << direction) & 0x83) {
            if (srcCell->cell_is_trigger()
                    && akAdvObjectTypeTraits[srcCell->get_map_object()].m_enterableFromNorth == 0)
                flyingRequired = 1;
        }
        if ((1 << direction) & 0x38) {
            if (destCell->cell_is_trigger()
                    && akAdvObjectTypeTraits[destCell->get_map_object()].m_enterableFromNorth == 0)
                continue;
        }

        if (terrain == eTerrainWater) {
            if (source.in_boat) {
                if (destCell->type == BOAT && destCell->is_trigger) {
                    dest.can_stop = 0;
                    teleportRequired = 1;
                }
                if (sourceTerrain == eTerrainWater
                        && normalDirTable[direction].m_x != 0
                        && normalDirTable[direction].m_y != 0) {
                    // READ-BACK, not a re-read of `source`. Retail extracts
                    // both coordinates from the dword it has just stored into
                    // the copy (`mov ebx,eax / shl ebx,6` on across_x, `mov
                    // eax,[ebp-0x2e]` on across_y), where reading
                    // `source.point.x` again gives a 16-bit `mov bx,ax /
                    // shl bx,6` off the member's own word container.
                    type_point corner1 = source;
                    type_point corner2 = source;
                    corner1.x = corner1.x + normalDirTable[direction].m_x;
                    corner2.y = corner2.y + normalDirTable[direction].m_y;
                    if (gpGame->get_cell(corner1)->GroundSet
                                != eTerrainWater
                            || gpGame->get_cell(corner2)->GroundSet
                                != eTerrainWater)
                        teleportRequired = 1;
                }
            } else {
                if (!(destCell->is_trigger
                        && (destCell->type == HERO || destCell->type == BOAT
                            || destCell->type == SHIPWRECK))) {
                    if (destCell->is_trigger)
                        flyingRequired = 1;
                    else
                        waterWalkingRequired = 1;
                    dest.can_stop = 0;
                }
                if (source.dimension_door) {
                    teleportRequired = 1;
                    dest.can_stop = 0;
                }
            }
        } else if (source.in_boat) {
            if (source.dimension_door) {
                teleportRequired = 1;
                dest.can_stop = 0;
            }
            if (destCell->type == ANCHOR_POINT) {
                if (dest.can_stop
                        && search_type >= const_AI_search) {
                    if (source.move_left < cost)
                        cost = source.move_left + sea_movement;
                    else
                        cost = source.move_left;
                    dest.move_left = land_movement;
                    dest.in_boat = 0;
                    dest.flying = 0;
                    dest.water_walking = 0;
                }
            } else {
                teleportRequired = 1;
                dest.can_stop = 0;
            }
        }

        if (destCell->type == HERO && destCell->is_trigger) {
            hero* other = gpGame->GetHero(destCell->extraInfo);
            if (other->obscured_is_trigger() && other->get_obscured_type() == SANCTUARY
                    && other->playerOwner != current_hero->playerOwner) {
                flyingRequired = 1;
                dest.can_stop = 0;
            }
        }

        if (destCell->is_trigger && search_type >= const_AI_search
                && (destCell->type == HERO || destCell->type == GARRISON
                    || destCell->type == MONSTER)
                && !enter_hostile_trigger(current_hero, dest)) {
            flyingRequired = 1;
            dest.can_stop = 0;
        } else if (!flyingRequired && !teleportRequired
                   && search_type >= const_AI_search
                   && check_adjacent_monster(current_hero, dest,
                                             search_type)) {
            flyingRequired = 1;
            dest.can_stop = 0;
        }

        if (teleportRequired && !dest.dimension_door) {
            if (!can_cast_teleport)
                continue;
            if (!source.can_stop)
                continue;
            if (source.magic_forbidden)
                continue;
            dest.dimension_door = 1;
            dest.adjusted_cost += 500;
            cost = current_hero->get_spell_level(eSpellDimensionDoor) == eMasteryExpert
                ? 200 : 300;
        }

        if (flyingRequired && !dest.flying && !dest.dimension_door) {
            if (!source.can_stop)
                continue;
            if (source.magic_forbidden)
                continue;
            if (!can_cast_flight && !can_cast_teleport)
                continue;
            dest.adjusted_cost += 500;
            if (can_cast_teleport) {
                dest.dimension_door = 1;
                cost = current_hero->get_spell_level(eSpellDimensionDoor) == eMasteryExpert
                    ? 200 : 300;
            } else {
                if (source.in_boat)
                    continue;
                dest.flying = 1;
                cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                       iPathfinding, destCell->RoadSet,
                                       flight_level,
                                       dest.water_walking
                                           ? water_walk_level : -1,
                                       native_terrain, hasNomad);
                dest.move_left = land_movement - cost;
            }
        }

        if (waterWalkingRequired && !dest.flying && !dest.water_walking
                && !dest.dimension_door) {
            if (!source.can_stop)
                continue;
            if (!destCell->is_trigger
                    && ((can_summon_boat && !source.magic_forbidden)
                        || (destCell->m_flags0011 & 0x800))) {
                pathCell boatCell = dest;
                boatCell.in_boat = 1;
                boatCell.can_stop = 1;
                long boatCost = CalcTerrainCost(srcCell, direction,
                                                 turn_mobility, iPathfinding,
                                                 0, -1, -1, -1, hasNomad);
                boatCell.adjusted_cost += 500;
                if (!(can_summon_boat && !source.magic_forbidden))
                    boatCell.barrier_value +=
                        AI_get_ship_cost(current_hero, boatCell);
                if (pay_transition_costs) {
                    if (source.move_left < boatCost)
                        boatCost = source.move_left + land_movement;
                    else
                        boatCost = source.move_left;
                    boatCell.move_left = sea_movement;
                    boatCell.flying = 0;
                    boatCell.water_walking = 0;
                }
                PushPoint(source, boatCell, direction, boatCost,
                          maxMobility, boatCell.barrier_value,
                          boatCell.monster, 0);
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
                cost = current_hero->get_spell_level(eSpellDimensionDoor) == eMasteryExpert
                    ? 200 : 300;
            } else if (flight_level <= water_walk_level) {
                if (!current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation))
                    dest.adjusted_cost += 500;
                dest.water_walking = 1;
                cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                       iPathfinding, destCell->RoadSet,
                                       dest.flying ? flight_level : -1,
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
                                           ? water_walk_level : -1,
                                       native_terrain, hasNomad);
                dest.move_left = land_movement - cost;
            }
        }

        if (source.can_stop || !destCell->is_trigger
                || (akAdvObjectTypeTraits[destCell->type].m_blocksLanding == 0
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

// Original: searchArray::valid_move_adjacent; findpath.cpp:877
// The two ordinary predicates test reachable, non-moat hexes next to either
// half of an enemy; no standalone retail body.
DC_ADDRESS(0x0a02c8, 0xc6)
unsigned char searchArray::valid_move_adjacent(const army* current_army, int hex)
{
    for (long i = 0; i < COMBAT_DIRECTION_COUNT; i++) {
        int adjacent = gpCombatManager->gAdjacentIndex[hex][i];
        if (combatManager::ValidHex(adjacent)
            && gpCombatManager->cell[adjacent].bValidMove
            && !is_moat(adjacent))
            return 1;
        if (current_army->Is(creatureDoubleWide)) {
            adjacent -= current_army->OffsetToFront(-1);
            if (combatManager::ValidHex(adjacent)
                && gpCombatManager->cell[adjacent].bValidMove
                && !is_moat(adjacent))
                return 1;
        }
    }
    return 0;
}

// Original: searchArray::valid_move_adjacent; findpath.cpp:905
DC_ADDRESS(0x0a0390, 0x6c)
unsigned char searchArray::valid_move_adjacent(const army* current_army,
                                            const army& enemy)
{
    if (valid_move_adjacent(current_army, enemy.gridIndex))
        return 1;
    if (enemy.Is(creatureDoubleWide)
        && valid_move_adjacent(current_army, enemy.get_second_grid_index()))
        return 1;
    return 0;
}

// FindCombatPath gets 1000 for BOTH limit and base_speed in the placement
// phase; outside it, base_speed falls back to the stack's own speed when
// the caller passed a negative and the limit collapses to zero for a bound
// stack.

// Dreamcast findpath.cpp:943/952/960/963 calls army::get_spell_time,
// FindPath.h get_hex, army::OffsetToFront and
// combatManager::InInvisibleColumn; inlined.
// Original SeedCombatPosition@@QAAXPBVarmy@@JJ_NJ: placement is bool.
VA(0x004b2da0, 0x24B)
DC_ADDRESS(0x0a03fc, 0x232)
MAC_ADDRESS(0x0c64ac, 0x2c0)  // anchor-global
void searchArray::SeedCombatPosition(const army* thisArmy, long current_group, long limit, bool in_placement_phase, long base_speed)
{
    if (cellData == NULL)
        Init();
    if (in_placement_phase) {
        base_speed = 1000;
        limit = 1000;
    } else {
        if (base_speed < 0)
            base_speed = thisArmy->GetSpeed();
        if (thisArmy->get_spell_time(eSpellBind))
            limit = 0;
    }
    FindCombatPath(thisArmy, current_group, -1, in_placement_phase, limit,
                   base_speed);

    for (long i = 0; i < COMBAT_GRID_CELLS; i++) {
        const pathCell* cell = get_hex(i);
        if (cell->visited && static_cast<long>(cell->cost) <= base_speed
                && cell->flight_cost == 0
                && (!in_placement_phase
                    || !gpCombatManager->is_outside_placement_boundry(
                            current_group, i))) {
            gpCombatManager->cell[i].bValidMove = 1;
            if (thisArmy->Is(creatureDoubleWide) && !thisArmy->Is(creatureSiegeWeapon)) {
                long second = i + thisArmy->OffsetToFront(-1);
                if (!gpCombatManager->InInvisibleColumn(second)) {
                    if (in_placement_phase
                            && gpCombatManager->is_outside_placement_boundry(
                                    current_group, second))
                        gpCombatManager->cell[i].bValidMove = 0;
                    else
                        gpCombatManager->cell[second].front_move = 1;
                }
            }
        }
    }

    if (thisArmy->can_shoot(NULL) && !in_placement_phase
            && thisArmy->armyType != eCreatureCatapult) {
        long other = 1 - current_group;
        const army* enemy = gpCombatManager->Armies[other];
        for (long j = 0; j < gpCombatManager->numArmies[other]; j++, enemy++) {
            if (!enemy->Is(creatureImmobilized)
                    && enemy->armyType != eCreatureArrowTower) {
                gpCombatManager->cell[enemy->gridIndex].bValidMove = 1;
                if (enemy->Is(creatureDoubleWide))
                    gpCombatManager->cell[enemy->get_second_grid_index()]
                            .bValidMove = 1;
            }
        }
    }
}

// Dreamcast findpath.cpp:1013/1060 calls get_hex in both passes; inlined.
VA(0x004b2ff0, 0x298)
DC_ADDRESS(0x0a0630, 0x1d2)
MAC_ADDRESS(0x0c676c, 0x29c)
void searchArray::mark_teleport(const army* current_army, long current_group)
{
    if (cellData == NULL)
        Init();

    for (long hex = 0; hex < COMBAT_GRID_CELLS; ++hex) {
        pathCell* cell = get_hex(hex);
        cell->x = static_cast<short>(hex);
        if (!gpCombatManager->InInvisibleColumn(hex)
                && current_army->CanFit(hex, 0, NULL)
                && gpCombatManager->is_valid_teleport(current_army, hex)) {
            gpCombatManager->cell[hex].bValidMove = 1;
            cell->flight_cost = 0;
            cell->cost = 1;
            cell->visited = 1;
        } else {
            gpCombatManager->cell[hex].bValidMove = 0;
            cell->visited = 0;
        }
    }

    long otherGroup = 1 - current_group;
    for (long enemyGroup = 0; enemyGroup < 2; ++enemyGroup) {
        if (enemyGroup == current_group)
            continue;
        const army* enemy = &gpCombatManager->Armies[enemyGroup][0];
        for (long enemyIndex = 0;
                enemyIndex < gpCombatManager->numArmies[otherGroup];
                ++enemyIndex, ++enemy) {
            if (enemy == current_army
                    || enemy->Is(creatureImmobilized)
                    || enemy->armyType == eCreatureArrowTower)
                continue;

            long direction = enemy->Is(creatureDoubleWide) ? 8 : 6;
            while (direction-- > 0) {
                long adjacent = enemy->get_adjacent_hex(direction);
                if (gpCombatManager->ValidHex(adjacent)) {
                    pathCell* adjacentCell = get_hex(adjacent);
                    if (adjacentCell->visited)
                        break;
                }
            }
            if (direction < 0)
                continue;

            mark_enemy(enemy->gridIndex, 1);

            // Original bug: a two-hex enemy's front hex is marked a second
            // time; its second hex (get_second_grid_index) never is.
            if (enemy->Is(creatureDoubleWide))
                mark_enemy(enemy->gridIndex, 1);
        }
    }
}

// Dreamcast findpath.cpp:1098/1117 calls get_controlling_side,
// get_owning_side and TObstacle::IsVisible; inlined in the drawbridge and
// quicksand checks.
VA(0x004b3290, 0x16F)
DC_ADDRESS(0x0a0804, 0x16a)
MAC_ADDRESS(0x0c6a08, 0x1d0)
void searchArray::set_moat(const army* current_army)
{
    memset(bIsMoatSlowed, 0, COMBAT_GRID_CELLS);
    if (current_army->Is(creatureFlyingArmy))
        return;
    if (current_army->armyType == eCreatureArchDevil)
        return;
    if (current_army->armyType == eCreatureDevil)
        return;
    if (gpCombatManager->bMoatOn) {
        { for (int hex = 0; hex < 11; ++hex) {
            bIsMoatSlowed[combatManager::moatCell[hex]] = true;
            if (gpCombatManager->moatIsWide)
                bIsMoatSlowed[combatManager::moat2Cell[hex]] = true;
        } }
        if (gpCombatManager->iDoorStatus != DOOR_UP
                || current_army->get_controlling_side() == 1) {
            bIsMoatSlowed[combatManager::moatCell[5]] = false;
            if (gpCombatManager->moatIsWide)
                bIsMoatSlowed[combatManager::moat2Cell[5]] = false;
        }
    }
    { for (int cell = 0; cell < COMBAT_GRID_CELLS; ++cell) {
        if (gpCombatManager->cell[cell].attributes & hexcell::IS_QUICKSAND) {
            const combatManager::TObstacle* obstacle =
                &gpCombatManager->GetObstacle(gpCombatManager->cell[cell].obstacleIndex);
            if (obstacle->IsVisible(current_army->get_owning_side()))
                bIsMoatSlowed[cell] = true;
        }
    } }
    bIsMoatSlowed[current_army->gridIndex] = false;
    if (current_army->Is(creatureDoubleWide))
        bIsMoatSlowed[current_army->get_second_grid_index()] = false;
}

// E:\gamedcs\findpath.cpp:1136. DC 1143/1165 test the result vector's own
// size; DC1143 tests an ordinary army's result vector before the side==-1
// destination check at 1147.
DC_ADDRESS(0x0a0970, 0xd4)
MAC_ADDRESS(0x0c6bd8, 0x170)
bool searchArray::build_combat_path(const army* current_army,
                                 int start_hex, int end_hex, int destination)
{
    if (!combatManager::ValidHex(destination))
        return false;
    if (current_army->groupToAttack != -1) {
        if (result.size() == 0)
            return false;
    } else if (end_hex != destination) {
        return false;
    }

    while (end_hex != start_hex) {
        pathCell* pCell = get_hex(end_hex);
        result.push_back(pCell);
        end_hex = current_army->GetAdjacentCellIndex(
            end_hex, OppositeDirection(pCell->direction));
    }
    return result.size() > 0;
}

// E:\gamedcs\findpath.cpp:1172
DC_ADDRESS(0x0a0a44, 0x48)
MAC_ADDRESS(0x0c6d48, 0x58)
void searchArray::mark_enemy(long hex, long cost)
{
    hexcell* combatCell = &gpCombatManager->cell[hex];
    pathCell* cell = get_hex(hex);
    if (combatCell->bValidMove && cell->cost <= cost)
        return;
    combatCell->bValidMove = 1;
    cell->cost = static_cast<unsigned short>(cost);
}

// E:\gamedcs\findpath.cpp:1187
// Both of FindCombatPath's expansions are here; the DC body's own range
// check is not. It answers "the hex this enemy stands on IS the
// destination".
DC_ADDRESS(0x0a0a8c, 0x8c)
MAC_ADDRESS(0x0c6da0, 0xd8)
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

// E:\gamedcs\findpath.cpp:1218
// The siege-pressure preamble is absent from the older DC body. Defending-
// town computer stacks compare HP with moat damage and may press blocked cells.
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
// Original FindCombatPath@@QAA_NPBVarmy@@JJ_NJJ proves bool result/placement.
VA(0x004b3400, 0x787)
DC_ADDRESS(0x0a0b18, 0x43a)
MAC_ADDRESS(0x0c6e78, 0x720)  // anchor-global
bool searchArray::FindCombatPath(const army* current_army,
                                          long current_group, long destination,
                                          bool in_placement_phase,
                                          long limit, long base_speed)
{
    if (current_army == NULL)
        return false;

    unsigned char siegePressure = 0;
    if (gpCombatManager->combatTown != NULL
            && gpCombatManager->is_computer_action(current_army)) {
        if (current_group == 1
                || gpCombatManager->iDoorStatus != DOOR_UP)
            siegePressure = 1;
        if (current_army->get_total_hit_points(false)
                <= g_moatDamage[
                        gpCombatManager->combatTown->townType] * 4)
            siegePressure = 1;
        if (siegePressure
                && current_army->get_total_hit_points(false)
                    > g_moatDamage[
                            gpCombatManager->combatTown->townType] * 40)
            siegePressure = 0;
    }

    for (long clearHex = 0; clearHex < COMBAT_GRID_CELLS; clearHex++) {
        gpCombatManager->cell[clearHex].bValidMove = 0;
        gpCombatManager->cell[clearHex].front_move = 0;
    }

    if (in_placement_phase) {
        base_speed = limit = 1000;
    } else {
        if (base_speed < 0)
            base_speed = current_army->GetSpeed();
        if (base_speed == 0 || current_army->get_spell_time(eSpellBind))
            limit = 0;
    }

    long startHex = current_army->gridIndex;
    if (cellData == NULL)
        Init();
    set_moat(current_army);

    int bestDistance = 800;
    int bestHex = -1;
    // Dreamcast CodeView names function-scope `pathCell pc` and emits its
    // empty constructor before both vector clears; that function-scope
    // lifetime is kept.
    pathCell pc;
    result.clear();
    queue.clear();
    memset(cellData, 0, COMBAT_GRID_CELLS * sizeof(pathCell));

    PushCombatPoint(startHex, current_army->facing ? 1 : 4, 0, 0, limit);

    while (queue.size() > 0) {
        pc = queue.back();
        queue.pop_back();

        long cost = pc.cost;
        if (cost > limit)
            continue;

        if (combatManager::ValidHex(destination)
                && pc.flight_cost == 0) {
            long distance = combatManager::get_distance(pc.x, destination);
            if (distance < bestDistance) {
                bestHex = pc.x;
                bestDistance = distance;
                if (distance == 0)
                    break;
            }
        }

        long hex = pc.x;
        long adjacent;
        long direction;
        for (direction = 0; direction < COMBAT_DIRECTION_COUNT; direction++) {
            adjacent = current_army->GetAdjacentCellIndex(hex, direction);
            if (!combatManager::ValidHex(adjacent))
                continue;

            int flightCost = 0;
            unsigned char moat = 0;
            if (!current_army->Is(creatureDoubleWide)) {
                moat = is_moat(adjacent);
            } else {
                long front = pc.x + current_army->OffsetToFront(-1);
                long tail = adjacent + current_army->OffsetToFront(-1);
                if (is_moat(adjacent) && adjacent != front)
                    moat = 1;
                if (is_moat(tail) && tail != hex)
                    moat = 1;
            }

            int step = 1;
            if (moat && base_speed > 0)
                step = base_speed - cost % base_speed;

            if (!current_army->CanFit(adjacent, 0, NULL)
                    || (siegePressure && moat)) {
                long enemyCost = pc.cost;
                unsigned char blocked = 0;
                if (is_moat(pc.x))
                    enemyCost += base_speed;
                if (limit <= base_speed) {
                    if (is_moat(pc.x))
                        blocked = 1;
                    if (current_army->Is(creatureDoubleWide)
                            && is_moat(static_cast<short>(
                                    pc.x
                                    + (current_army->OffsetToFront(-1)))))
                        blocked = 1;
                }
                if (enemyCost <= limit && !blocked) {
                    if (check_enemy_armies(adjacent, enemyCost, current_group,
                                         destination)
                            || (current_army->Is(creatureDoubleWide)
                                && check_enemy_armies(adjacent
                                    + current_army->OffsetToFront(-1),
                                    enemyCost, current_group, destination))) {
                        pathCell* reached = get_hex(adjacent);
                        reached->x = static_cast<short>(adjacent);
                        reached->direction = direction;
                        reached->last_point = pc;
                        result.push_back(reached);
                        break;
                    }
                }
                if (!(current_army->Is(creatureFlyingArmy)
                        || current_army->armyType == eCreatureDevil
                        || current_army->armyType == eCreatureArchDevil))
                    continue;
                flightCost = pc.flight_cost + 1;
                if (flightCost >= current_army->GetSpeed())
                    continue;
            }
            PushCombatPoint(adjacent, direction, pc.cost + step, flightCost,
                            limit);
        }

        // DC 1358/1360 read the result vector directly here as well.
        if (result.size() > 0) {
            bestHex = result[0]->last_point.x;
            break;
        }
    }

    return build_combat_path(current_army, startHex, bestHex,
                             destination);
}

VA(0x004b3bb0, 0x35C)
DC_ADDRESS(0x0a0f54, 0x15c)
MAC_ADDRESS(0x0c7598, 0x194)
void searchArray::PushCombatPoint(int index, int direction, int cost, int flight_cost, int limit)
{
    if (!combatManager::ValidHex(index))
        return;
    if (cost > limit)
        return;

    pathCell* cell = get_hex(index);
    if (cell->visited && cell->cost <= cost)
        return;
    if (queue.size() >= 500)
        return;

    int last = queue.size();
    int first = 0;
    int middle;
    for (;;) {
        middle = (first + last) / 2;
        if (last <= first)
            break;
        if (cost < queue[middle].cost)
            first = middle + 1;
        else
            last = middle;
    }

    pathCell currentPathCell;
    currentPathCell.x = index;
    currentPathCell.visited = 1;
    currentPathCell.y = 0;
    currentPathCell.direction = direction;
    currentPathCell.cost = cost;
    currentPathCell.flight_cost = flight_cost;

    if (middle < queue.size()) {
        queue.insert(queue.begin() + middle, currentPathCell);
    } else {
        queue.push_back(currentPathCell);
    }
    *cell = currentPathCell;
}

VA(0x004b3f10, 0xF)
DC_ADDRESS(0x0a10b0, 0x12)
MAC_ADDRESS(0x0c772c, 0x18)
void searchArray::lower_door()
{
    bIsMoatSlowed[0x5f] = false;
    bIsMoatSlowed[0x5e] = false;
}

// Dreamcast findpath.cpp:1436 calls get_hex before computing the time.
VA(0x004b3f20, 0x41)
DC_ADDRESS(0x0a10c4, 0x78)
MAC_ADDRESS(0x0c7744, 0x64)
long searchArray::get_travel_time(const army* current_army, long hex) const
{
    pathCell* cell = get_hex(hex);
    long speed = current_army->GetSpeed();
    long turns = (cell->cost + speed - 1) / speed;

    if (turns < 1)
        turns = 1;
    return turns;
}

VA_COMPGEN(0x004b3f70, 0x2F3, VECTOR_INSERT, pathCell)

VA_COMPGEN(0x004b4270, 0x35, STD_COPY, pathCell)

VA_COMPGEN(0x004b42b0, 0x16, STD_CONSTRUCT, pathCell)

VA_COMPGEN(0x00434c30, 0x33, VECTOR_UFILL, pathCell)
