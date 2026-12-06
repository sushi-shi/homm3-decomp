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

// Kept local because findpath's narrow include set does not otherwise
// depend on the ai_player class declarations.
long AI_get_ship_cost(const hero* our_hero, type_point point);

bool type_point::is_valid() const
{
    return x >= 0 && x < MAP_WIDTH && y >= 0 && y < MAP_HEIGHT;
}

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

searchArray::~searchArray()
{
    Close();
}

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

void searchArray::Close()
{
    if (cellData)
        delete[] cellData;
    if (bIsMoatSlowed)
        delete[] bIsMoatSlowed;
    cellData = NULL;
    bIsMoatSlowed = NULL;
}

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

// The trailing parameter: GetTerrainCost passes GetCreatureTotal(0x8e)'s
// positive-result byte, and hasNomad names that creature predicate, which
// removes the Sand penalty.
int CalcTerrainCost(const NewmapCell* cell, int dir, int points_left,
                    TSkillMastery iPathfinding, TRoadType end_road,
                    TSkillMastery flying, TSkillMastery water_walking,
                    TTerrainType native_terrain, bool hasNomad)
{
    // Rows 0..9 select ground, rows 10..12 the three road surfaces.
    static const int terrain_cost[13][4] = {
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
    static const int road_terrain_map[kNumRoadTypes] = { 0, 10, 11, 12 };
    static const float diagonalCost = 1.4142135f;
    static int magic_costs[kNumMasteries] = { 140, 140, 120, 100 };

    TTerrainType terrain = cell->GroundSet;
    TRoadType road = cell->RoadSet;
    if (hasNomad && terrain == eTerrainSand)
        terrain = eTerrainDirt;
    TAdventureObjectType special = cell->get_special_terrain();
    long cost;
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
        if (cell->Passable && terrain != eTerrainWater)
            cost = min(cost, magic_costs[flying]);
        else
            cost = magic_costs[flying];
    }
    if (dir & 1) {
        long full = terrain_cost[terrain][iPathfinding];
        if (points_left < full
                || static_cast<float>(points_left)
                        >= static_cast<float>(full) * diagonalCost)
            cost = static_cast<long>(static_cast<float>(cost) * diagonalCost);
    }
    return cost;
}

int MinimumTerrainCost(const NewmapCell* cell, int points_left,
                       TSkillMastery iPathfinding, TSkillMastery flying,
                       TSkillMastery water_walking, bool hasNomad)
{
    return CalcTerrainCost(cell, 0, points_left, iPathfinding,
                           cell->RoadSet, flying, water_walking,
                           cell->GroundSet, hasNomad);
}

int GetTerrainCost(hero* current_hero, type_point start, int direction, int move_left)
{
    const int dest_x = start.x + normalDirTable[direction].m_x;
    const int destY = start.y + normalDirTable[direction].m_y;
    NewmapCell* from = gpGame->get_cell(start);
    type_point to(dest_x, destY, start.z);
    NewmapCell* dest = gpGame->get_cell(to);
    TSkillMastery flying = current_hero->flightLevel;
    TSkillMastery waterWalking = current_hero->waterWalkLevel;
    if (current_hero->IsWieldingArtifact(eArtifactAngelWings))
        flying = eMasteryExpert;
    if (current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation))
        waterWalking = eMasteryExpert;
    if (current_hero->flags & hero::HERO_FLAG_IN_BOAT)
        waterWalking = flying = eMasteryInvalid;
    TSkillMastery mastery = current_hero->get_secondary_skill(eSecSkillPathfinding);
    return CalcTerrainCost(from, direction, move_left, mastery,
                           dest->RoadSet, flying, waterWalking,
                           current_hero->heroArmy.GetNativeTerrain(),
                           current_hero->heroArmy.get_creature_total(
                               eCreatureNomad) > 0);
}

// One comparison-key local is shared by the visited-cell check and queue
// search.
void searchArray::PushPoint(const pathCell& old_cell, pathCell& point,
                            int direction, int move_cost, int limit,
                            long barrier_value, type_point monster,
                            int isTrigger)
{
    long cost = old_cell.cost + move_cost;
    long adjusted_cost = point.adjusted_cost - point.cost + cost;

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

    pathCell* pCell = get_cell(point, !point.can_stop);

    bool cheaper = false;
    long key = barrier_value;
    long comparisonKey;
    if (cost > this_turns_movement)
        key = danger + barrier_value;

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
    int middle = (upper + lower) >> 1;
    while (upper > lower) {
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
        middle = (upper + lower) >> 1;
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

// THE BODY IS ONE EIGHT-DIRECTION LOOP over a by-value COPY of
// `*source`; every write in it lands on that copy, and the copy is what
// the three PushPoint calls hand on. The three byte latches the frame
// carries at / / are the three ways a square can be unreachable on foot
// - `blocked` (something stands in the way), `impassable` (the square
// itself is not walkable) and `needs_boat` (open water) - and each one
// has its own spell remedy further down: Fly / Dimension Door for the
// first, Dimension Door for the second, Summon Boat / Water Walk for
// the third.

// THE THREE UNLOCATED CALLEES, all three confirmed against the bytes and
// now declared: searchArray::enter_hostile_trigger,
// check_adjacent_monster and AI_get_ship_cost.

// TWO CHEAPER SHAPE FACTS, both measured on the way
//   * the anchor test is `if (type == ANCHOR_POINT) { ... } else { latch }`,
//     not `if (type != ANCHOR_POINT) { latch } else if (...)`.
//   * `cost = 0` precedes the adjusted_cost add in the rock and
//     dimension-door arms.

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
    bool hasNomad =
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
        bool teleport_required = false;
        bool flying_required = false;
        bool water_walking_required = false;
        dest.can_stop = 1;
        if (source.dimension_door && source.can_stop)
            dest.dimension_door = 0;

        long cost;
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
                    && akAdvObjectTypeTraits[srcCell->get_map_object()].m_enterableFromNorth == 0)
                flying_required = true;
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
                    teleport_required = true;
                }
                if (source_terrain == eTerrainWater
                        && normalDirTable[direction].m_x != 0
                        && normalDirTable[direction].m_y != 0) {
                    // READ-BACK, not a re-read of `source`.
                    type_point corner_1 = source;
                    type_point corner_2 = source;
                    corner_1.x = corner_1.x + normalDirTable[direction].m_x;
                    corner_2.y = corner_2.y + normalDirTable[direction].m_y;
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
                teleport_required = true;
                dest.can_stop = 0;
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
        } else if (!flying_required && !teleport_required
                   && search_type >= const_AI_search
                   && check_adjacent_monster(current_hero, dest,
                                             search_type)) {
            flying_required = true;
            dest.can_stop = 0;
        }

        if (teleport_required && !dest.dimension_door) {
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

        if (flying_required && !dest.flying && !dest.dimension_door) {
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
                                           ? water_walk_level : eMasteryInvalid,
                                       native_terrain, hasNomad);
                dest.move_left = land_movement - cost;
            }
        }

        if (water_walking_required && !dest.flying && !dest.water_walking
                && !dest.dimension_door) {
            if (!source.can_stop)
                continue;
            if (!destCell->is_trigger
                    && ((can_summon_boat && !source.magic_forbidden)
                        || destCell->can_build_ship)) {
                pathCell boat_cell = dest;
                boat_cell.in_boat = 1;
                boat_cell.can_stop = 1;
                long boatCost = CalcTerrainCost(srcCell, direction,
                                                 turn_mobility, iPathfinding,
                                                 eRoadNone, eMasteryInvalid, eMasteryInvalid,
                                                 eTerrainNone, hasNomad);
                boat_cell.adjusted_cost += 500;
                if (!(can_summon_boat && !source.magic_forbidden))
                    boat_cell.barrier_value +=
                        AI_get_ship_cost(current_hero, boat_cell);
                if (pay_transition_costs) {
                    if (source.move_left < boatCost)
                        boatCost = source.move_left + land_movement;
                    else
                        boatCost = source.move_left;
                    boat_cell.move_left = sea_movement;
                    boat_cell.flying = 0;
                    boat_cell.water_walking = 0;
                }
                PushPoint(source, boat_cell, direction, boatCost,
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
                cost = current_hero->get_spell_level(eSpellDimensionDoor) == eMasteryExpert
                    ? 200 : 300;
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

// The two ordinary predicates test reachable, non-moat hexes next to either
// half of an enemy.
bool searchArray::valid_move_adjacent(const army* current_army, int hex)
{
    for (long i = 0; i < COMBAT_DIRECTION_COUNT; i++) {
        int adjacent = gpCombatManager->gAdjacentIndex[hex].adjacent[i];
        if (combatManager::ValidHex(adjacent)
            && gpCombatManager->cell[adjacent].bValidMove
            && !is_moat(adjacent))
            return true;
        if (current_army->Is(creatureDoubleWide)) {
            adjacent -= current_army->OffsetToFront(-1);
            if (combatManager::ValidHex(adjacent)
                && gpCombatManager->cell[adjacent].bValidMove
                && !is_moat(adjacent))
                return true;
        }
    }
    return false;
}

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
            gpCombatManager->cell[i].bValidMove = true;
            if (thisArmy->Is(creatureDoubleWide) && !thisArmy->Is(creatureSiegeWeapon)) {
                long second = i + thisArmy->OffsetToFront(-1);
                if (!gpCombatManager->InInvisibleColumn(second)) {
                    if (in_placement_phase
                            && gpCombatManager->is_outside_placement_boundry(
                                    current_group, second))
                        gpCombatManager->cell[i].bValidMove = false;
                    else
                        gpCombatManager->cell[second].front_move = true;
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
                gpCombatManager->cell[enemy->gridIndex].bValidMove = true;
                if (enemy->Is(creatureDoubleWide))
                    gpCombatManager->cell[enemy->get_second_grid_index()]
                            .bValidMove = true;
            }
        }
    }
}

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
            gpCombatManager->cell[hex].bValidMove = true;
            cell->flight_cost = 0;
            cell->cost = 1;
            cell->visited = 1;
        } else {
            gpCombatManager->cell[hex].bValidMove = false;
            cell->visited = 0;
        }
    }

    long otherGroup = 1 - current_group;
    for (long enemy_group = 0; enemy_group < 2; ++enemy_group) {
        if (enemy_group == current_group)
            continue;
        const army* enemy = &gpCombatManager->Armies[enemy_group][0];
        for (long i = 0;
                i < gpCombatManager->numArmies[otherGroup];
                ++i, ++enemy) {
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

            // Retail bug: a two-hex enemy's front hex is marked a second
            // time; its second hex (get_second_grid_index) never is.
            if (enemy->Is(creatureDoubleWide))
                mark_enemy(enemy->gridIndex, 1);
        }
    }
}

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
        if (gpCombatManager->cell[cell].attributes & hexcell::IS_QUICKSAND) {
            const combatManager::TObstacle* obstacle =
                &gpCombatManager->GetObstacle(gpCombatManager->cell[cell].obstacleIndex);
            if (obstacle->IsVisible(current_army->get_owning_side()))
                bIsMoatSlowed[cell] = true;
        }
    }
    bIsMoatSlowed[current_army->gridIndex] = false;
    if (current_army->Is(creatureDoubleWide))
        bIsMoatSlowed[current_army->get_second_grid_index()] = false;
}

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

void searchArray::mark_enemy(long hex, long cost)
{
    hexcell* combatCell = &gpCombatManager->cell[hex];
    pathCell* cell = get_hex(hex);
    if (combatCell->bValidMove && cell->cost <= cost)
        return;
    combatCell->bValidMove = true;
    cell->cost = static_cast<unsigned short>(cost);
}

// Both of FindCombatPath's expansions are here. It answers "the hex
// this enemy stands on IS the destination".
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

bool searchArray::FindCombatPath(const army* current_army,
                                          long current_group, long destination,
                                          bool in_placement_phase,
                                          long limit, long base_speed)
{
    if (current_army == NULL)
        return false;

    bool siegePressure = false;
    if (gpCombatManager->combatTown != NULL
            && gpCombatManager->is_computer_action(current_army)) {
        if (current_group == 1
                || gpCombatManager->iDoorStatus != combatManager::DOOR_UP)
            siegePressure = true;
        if (current_army->get_total_hit_points(false)
                <= g_moatDamage[
                        gpCombatManager->combatTown->townType] * 4)
            siegePressure = true;
        if (siegePressure
                && current_army->get_total_hit_points(false)
                    > g_moatDamage[
                            gpCombatManager->combatTown->townType] * 40)
            siegePressure = false;
    }

    for (long clearHex = 0; clearHex < COMBAT_GRID_CELLS; clearHex++) {
        gpCombatManager->cell[clearHex].bValidMove = false;
        gpCombatManager->cell[clearHex].front_move = false;
    }

    if (in_placement_phase) {
        base_speed = limit = 1000;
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
    int bestHex = -1;
    pathCell pc;
    result.clear();
    queue.clear();
    memset(cellData, 0, COMBAT_GRID_CELLS * sizeof(pathCell));

    PushCombatPoint(start_hex, current_army->facing ? 1 : 4, 0, 0, limit);

    while (queue.size() > 0) {
        pc = queue.back();
        queue.pop_back();

        int move_cost = pc.cost;
        if (move_cost > limit)
            continue;

        if (combatManager::ValidHex(destination)
                && pc.flight_cost == 0) {
            long distance = combatManager::get_distance(pc.x, destination);
            if (distance < best_dist) {
                bestHex = pc.x;
                best_dist = distance;
                if (distance == 0)
                    break;
            }
        }

        int end_hex = pc.x;
        long adjacent;
        long direction;
        for (direction = 0; direction < COMBAT_DIRECTION_COUNT; direction++) {
            adjacent = current_army->GetAdjacentCellIndex(end_hex, direction);
            if (!combatManager::ValidHex(adjacent))
                continue;

            int flight_cost = 0;
            bool in_moat = false;
            if (!current_army->Is(creatureDoubleWide)) {
                in_moat = is_moat(adjacent);
            } else {
                long front = pc.x + current_army->OffsetToFront(-1);
                long tail = adjacent + current_army->OffsetToFront(-1);
                if (is_moat(adjacent) && adjacent != front)
                    in_moat = true;
                if (is_moat(tail) && tail != end_hex)
                    in_moat = true;
            }

            int step = 1;
            if (in_moat && base_speed > 0)
                step = base_speed - move_cost % base_speed;

            if (!current_army->CanFit(adjacent, 0, NULL)
                    || (siegePressure && in_moat)) {
                long enemyCost = pc.cost;
                bool blocked = false;
                if (is_moat(pc.x))
                    enemyCost += base_speed;
                if (limit <= base_speed) {
                    if (is_moat(pc.x))
                        blocked = true;
                    if (current_army->Is(creatureDoubleWide)
                            && is_moat(static_cast<short>(
                                    pc.x
                                    + (current_army->OffsetToFront(-1)))))
                        blocked = true;
                }
                if (enemyCost <= limit && !blocked) {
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
            PushCombatPoint(adjacent, direction, pc.cost + step, flight_cost,
                            limit);
        }

        if (result.size() > 0) {
            bestHex = result[0]->last_point.x;
            break;
        }
    }

    return build_combat_path(current_army, start_hex, bestHex,
                             destination);
}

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
        middle = (first + last) / 2;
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

void searchArray::lower_door()
{
    bIsMoatSlowed[0x5f] = false;
    bIsMoatSlowed[0x5e] = false;
}

long searchArray::get_travel_time(const army* current_army, long hex) const
{
    pathCell* cell = get_hex(hex);
    long speed = current_army->GetSpeed();
    long turns = (cell->cost + speed - 1) / speed;

    if (turns < 1)
        turns = 1;
    return turns;
}
