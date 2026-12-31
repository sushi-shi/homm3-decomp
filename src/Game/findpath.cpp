#include "era.h"
#include "era_creatures.h"
#include "era_hooks.h"
#include "era_machines.h"
#include "era_sites.h"
#include "objnames.h"
#include "includes.h"

#include <stdlib.h>
#include <string.h>

#include "findpath.h"

#include "advmgr.h"
#include "ai_player.h"
#include "army.h"
#include "cmbtmgr.h"
#include "game.h"
#include "hdoptions.h"
#include "herospec.h"
#include "kb.h"
#include "path.h"
#include "philai.h"
#include "terrain.h"

// At capacity the adventure search evicts the last entry. The combat
// search refuses the new entry instead.
const i32 g_searchQueueLimit = 500;

// Added to the route score only. A cast or boat has its own cost.
const i32 g_travelPenalty = 500;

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
    cellData = new pathCell[MAP_WIDTH * MAP_HEIGHT * PATH_PLANES_PER_LEVEL
            * gpGame->GetNumMapLevels()];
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

void searchArray::Clear(i32 fly_level, i32 start_z, i32 stop_z)
{
    queue.clear();
    result.clear();
    visited_points.clear();

    type_point point;
    i32 fly;
    i32 width = valid_rectangle.right - valid_rectangle.left;
    if (width <= 0)
        return;

    point.x = static_cast<i16>(valid_rectangle.left);
    for (point.z = static_cast<i16>(start_z); point.z < stop_z; point.z++) {
        for (fly = 0; fly <= fly_level; fly++) {
            for (point.y = static_cast<i16>(valid_rectangle.top); point.y < valid_rectangle.bottom;
                    point.y++) {
                pathCell* row = get_cell(point, fly != 0);
                memset(row, 0, width * sizeof(pathCell));
            }
        }
    }
}

// A Nomad in the army cancels the sand penalty.
i32 CalcTerrainCost(const NewmapCell* cell, EMapDirection dir, i32 points_left,
                    TSkillMastery iPathfinding, TRoadType end_road,
                    TSkillMastery flying, TSkillMastery water_walking,
                    TTerrainType native_terrain, bool hasNomad, const hero* traveler)
{
    // Ground types first, followed by the three road surfaces. Columns
    // are Pathfinding levels. Each level takes 25 off a ground penalty.
    // Road costs do not depend on the skill.
    static const i32 terrain_cost[kNumTerrainTypes + kNumRoadTypes - 1][kNumMasteries + 1] = {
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
    static const i32 road_terrain_map[kNumRoadTypes] = {
        0, kNumTerrainTypes, kNumTerrainTypes + 1, kNumTerrainTypes + 2
    };
    static i32 magic_costs[kNumMasteries + 1] = { 140, 140, 120, 100 };

    TTerrainType terrain = cell->GroundSet;
    TRoadType road = cell->RoadSet;
    float diagonalCost = 1.4142135f;
    i32 cost;
    if (hasNomad && terrain == eTerrainSand)
        terrain = eTerrainDirt;
    i32 ground = Era::stepCost(terrain, iPathfinding, terrain_cost[terrain][iPathfinding], traveler);
    TAdventureObjectType special = cell->get_special_terrain();
    if (road != eRoadNone && end_road != eRoadNone)
        cost = Era::stepCost(road_terrain_map[road], iPathfinding,
                             terrain_cost[road_terrain_map[road]][iPathfinding], traveler);
    else if (terrain == native_terrain && special != CURSED_GROUND)
        cost = BASE_TERRAIN_COST;
    else
        cost = ground;
    // Water Walk and Fly replace the cost after the wind discount.
    if (terrain == eTerrainWater
            && special == FAVORABLE_WINDS)
        cost = cost * 2 / 3;
    if (water_walking >= 0 && terrain == eTerrainWater)
        cost = magic_costs[water_walking];
    if (flying >= 0) {
        if (!cell->Passable || terrain == eTerrainWater)
            // Retail bug: over water Fly's cost also replaces the cost of a
            // better Water Walk.
            cost = magic_costs[flying];
        else
            cost = min(cost, magic_costs[flying]);
    }
    // Retail bug: T below is the terrain's table cost at this Pathfinding
    // level, without roads, native terrain and spells. On a road over swamp
    // a hero with 80 points is refused a last diagonal step, although a
    // straight one costs only 75.
    //
    // Odd directions are diagonal.
    //
    //   points left   0             T            T * 1.4142135
    //                 +-------------+------------+------------->
    //   cost            * 1.4142135    unchanged   * 1.4142135
    if (dir & 1) {
        if (points_left < ground
                || static_cast<float>(points_left)
                        >= static_cast<float>(ground) * diagonalCost)
            cost = static_cast<i32>(static_cast<float>(cost) * diagonalCost);
    }
    return cost;
}

i32 MinimumTerrainCost(const NewmapCell* cell, i32 points_left,
                       TSkillMastery iPathfinding, TSkillMastery flying,
                       TSkillMastery water_walking, bool hasNomad, const hero* traveler)
{
    // A straight step avoids the diagonal multiplier.
    return CalcTerrainCost(cell, MAP_DIRECTION_NORTH, points_left, iPathfinding,
                           cell->RoadSet, flying, water_walking,
                           cell->GroundSet, hasNomad, traveler);
}

i32 GetTerrainCost(hero* current_hero, type_point start, EMapDirection direction, i32 move_left)
{
    const i32 dest_x = start.x + normalDirTable[direction].m_x;
    const i32 destY = start.y + normalDirTable[direction].m_y;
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
                               eCreatureNomad) > 0, current_hero);
}

// The search takes points from the back of the queue, preferring
// a higher barrier value and then a lower adjusted cost. Danger
// counts only beyond this turn's movement.
//
// The queue receives a copy before the map entry is updated.
void searchArray::PushPoint(const pathCell& old_cell, pathCell& point,
                            EMapDirection direction, i32 move_cost, i32 limit,
                            i32 barrier_value, type_point monster,
                            i32 isTrigger)
{
    i32 cost = move_cost + old_cell.cost;
    i32 adjusted_cost = cost + point.adjusted_cost - point.cost;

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
        // The search crosses rock (#) tile by tile. Each tile points
        // back to A, so the range check measures the whole jump to B.
        // Expert Dimension Door uses 200 movement points. To rank the
        // route, add 500 for the cast and 100 per tile through B.
        //
        //    search          A ---> # ---> # ---> B
        //    last_point             A      A      A
        //    cost            0    200    200    200
        //    adjusted_cost   0    800    900   1000
        if (!old_cell.can_stop) {
            point.last_point = old_cell.last_point;
            point.last_can_stop = 1;
        }
        i32 deltaX = point.x - point.last_point.x;
        i32 deltaY = point.y - point.last_point.y;
        if (abs(deltaX) > advManager::DIMENSION_DOOR_REACH_X
            || abs(deltaY) > advManager::DIMENSION_DOOR_REACH_Y)
            return;
        point.delta_x = deltaX;
        point.delta_y = deltaY;
    } else {
        point.delta_x = 0;
        point.delta_y = 0;
    }

    i32 danger = 0;
    if (danger_zones != NULL) {
        danger = get_danger_cell(danger_zones, point);
        if (cost > this_turns_movement) {
            danger = min(old_cell.danger_value, danger);
            // The AI excludes this route on a later turn.
            if (danger <= AI_DEFEAT_CUTOFF)
                return;
        }
    }

    pathCell* pCell = get_cell(point, !point.can_stop);

    bool cheaper = false;
    i32 key = barrier_value;
    i32 comparisonKey;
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

    // Retail bug: the best point stands last, so a full queue drops the one
    // to be searched next. On a large map a flying hero with very many
    // movement points can then be sent on a detour, or find no way to a far
    // tile.
    if (queue.size() >= g_searchQueueLimit)
        queue.pop_back();

    i32 upper = queue.size();
    i32 lower = 0;
    i32 middle;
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
    point.cost = static_cast<u16>(cost);
    point.adjusted_cost = static_cast<u16>(adjusted_cost);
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

static i32 dimensionDoorCost(const hero* traveler)
{
    return traveler->get_spell_level(eSpellDimensionWalk) == eMasteryExpert
        ? EXPERT_TELEPORT_MOVE_COST : TELEPORT_MOVE_COST;
}

// A diagonal boat step must clear both corners.
//
//    source ---- horizontal
//       |            |
//    vertical ---- dest
static bool cutsAcrossLand(const type_point& source, const tilePoint& step)
{
    if (step.m_x == 0 || step.m_y == 0)
        return false;
    type_point horizontal = source;
    type_point vertical = source;
    horizontal.x += step.m_x;
    vertical.y += step.m_y;
    return gpGame->get_cell(horizontal)->GroundSet != eTerrainWater
        || gpGame->get_cell(vertical)->GroundSet != eTerrainWater;
}

// Try the eight neighboring tiles. A monster guarding the source
// can force the next step onto its own tile. A spell may let the
// hero cross a tile where he cannot stop.
void searchArray::TestPossibleDirections(const hero* current_hero, pathCell& source,
                                         i32 turn_mobility, i32 maxMobility,
                                         bool adjacent_monster,
                                         type_point monster_location,
                                         TSkillMastery iPathfinding,
                                         type_search_type search_type,
                                         TTerrainType native_terrain)
{
    const NewmapCell* const srcCell = gpAdvManager->GetCell(source);
    TTerrainType source_terrain = srcCell->GroundSet;
    pathCell dest;
    bool hasNomad =
        current_hero->heroArmy.get_creature_total(eCreatureNomad) > 0;

    for (EMapDirection direction = MAP_DIRECTION_NORTH; direction < MAP_DIRECTION_COUNT;
         direction = EMapDirection(direction + 1)) {
        i32 cost;
        bool teleport_required;
        bool flying_required;
        bool water_walking_required;

        dest = source;
        dest.x = source.x + normalDirTable[direction].m_x;
        dest.y = source.y + normalDirTable[direction].m_y;
        if (!dest.is_valid())
            continue;
        if (adjacent_monster && dest != monster_location)
            continue;

        NewmapCell* destCell = gpAdvManager->GetCell(dest);
        const i32 terrain = destCell->GroundSet;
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
            dest.adjusted_cost += BASE_TERRAIN_COST;
        } else if (dest.dimension_door) {
            cost = 0;
            dest.adjusted_cost += BASE_TERRAIN_COST;
        } else if (source.in_boat) {
            cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                   iPathfinding, eRoadNone, eMasteryInvalid,
                                   eMasteryInvalid, eTerrainNone, hasNomad, current_hero);
        } else {
            cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                   iPathfinding, destCell->RoadSet,
                                   dest.flying ? flight_level : eMasteryInvalid,
                                   dest.water_walking ? water_walk_level
                                                           : eMasteryInvalid,
                                   native_terrain, hasNomad, current_hero);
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
                                       eMasteryInvalid, eMasteryInvalid, native_terrain, hasNomad, current_hero);
            dest.flying = 0;
            dest.water_walking = 0;
        }

        if (destCell->IsBlocked) {
            dest.can_stop = 0;
            flying_required = true;
        }

        if (!(GetMapExtra(dest) & giCurPlayerBit)
            && search_type != const_AI_enemy_search
            && (gpCurPlayer->IsHuman()
                || (!(GetMapExtra(source) & giCurPlayerBit) && gpCurPlayer->numTowns > 0))) {
            dest.can_stop = 0;
            flying_required = true;
        }

        if (destCell->type == SANCTUARY && destCell->is_trigger
                && search_type == const_AI_enemy_search) {
            flying_required = true;
            dest.can_stop = 0;
        }

        if (((1 << direction) & MAP_STEPS_NORTH) && srcCell->cell_is_trigger()
            && !akAdvObjectTypeTraits[srcCell->get_map_object()].m_approachFromAnyDirection)
            flying_required = true;
        if (((1 << direction) & MAP_STEPS_SOUTH) && destCell->cell_is_trigger()
            && !akAdvObjectTypeTraits[destCell->get_map_object()].m_approachFromAnyDirection)
            continue;

        if (terrain == eTerrainWater) {
            if (source.in_boat) {
                if (destCell->type == BOAT && destCell->is_trigger) {
                    dest.can_stop = 0;
                    teleport_required = true;
                }
                if (source_terrain == eTerrainWater && cutsAcrossLand(source, normalDirTable[direction]))
                    teleport_required = true;
            } else {
                if (!destCell->isWaterTargetOnFoot()) {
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
            hero* other = gpGame->GetHero(destCell->GetHeroId());
            if ((other->obscured_is_trigger() && other->get_obscured_type() == SANCTUARY &&
                 other->playerOwner != current_hero->playerOwner) ||
                Era::hiddenByCover(other, current_hero->playerOwner)) {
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
        // A guard that the computer's hero cannot beat closes the tile. Only
        // Fly or Dimension Door may pass over it, without a stop. Water Walk
        // may not.
        //
        // Retail bug: boarding a boat or landing beside a guard starts no
        // fight, but the computer counts one and may give up the crossing.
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
            dest.adjusted_cost += g_travelPenalty;
            cost = dimensionDoorCost(current_hero);
        }

        if (flying_required && !dest.flying && !dest.dimension_door) {
            if (!source.can_stop || source.magic_forbidden
                    || (!can_cast_flight && !can_cast_teleport))
                continue;
            dest.adjusted_cost += g_travelPenalty;
            if (can_cast_teleport) {
                dest.dimension_door = 1;
                cost = dimensionDoorCost(current_hero);
            } else {
                if (source.in_boat)
                    continue;
                dest.flying = 1;
                cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                       iPathfinding, destCell->RoadSet,
                                       flight_level,
                                       dest.water_walking
                                           ? water_walk_level : eMasteryInvalid,
                                       native_terrain, hasNomad, current_hero);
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
                                       eTerrainNone, hasNomad, current_hero);
                boat_cell.adjusted_cost += g_travelPenalty;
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
            // From a boat only Dimension Door can start this crossing.
            if (!can_cast_teleport
                    && (!can_cast_flight || source.in_boat)
                    && (!can_cast_water_walk || source.in_boat))
                continue;
            if (can_cast_teleport) {
                dest.adjusted_cost += g_travelPenalty;
                dest.dimension_door = 1;
                cost = dimensionDoorCost(current_hero);
            } else if (flight_level <= water_walk_level) {
                // Retail bug: the levels are compared even if the hero
                // knows only one of the two spells. A hero with only Water
                // Walk but better Air Magic gets a route by Fly, and the
                // computer casts it although it is not in the book.
                if (!current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation))
                    dest.adjusted_cost += g_travelPenalty;
                dest.water_walking = 1;
                cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                       iPathfinding, destCell->RoadSet,
                                       dest.flying ? flight_level : eMasteryInvalid,
                                       water_walk_level, native_terrain,
                                       hasNomad, current_hero);
                dest.move_left = land_movement - cost;
            } else {
                if (!current_hero->IsWieldingArtifact(eArtifactAngelWings))
                    dest.adjusted_cost += g_travelPenalty;
                dest.flying = 1;
                cost = CalcTerrainCost(srcCell, direction, turn_mobility,
                                       iPathfinding, destCell->RoadSet,
                                       flight_level,
                                       dest.water_walking
                                           ? water_walk_level : eMasteryInvalid,
                                       native_terrain, hasNomad, current_hero);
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

// Never called.
// Only the unused enemy overload calls this hex test.
bool searchArray::valid_move_adjacent(const army* current_army, i32 hex)
{
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST;
         direction < COMBAT_DIRECTION_COUNT; direction = ECombatDirection(direction + 1)) {
        i32 adjacent = gpCombatManager->gAdjacentIndex[hex][direction];
        if (combatManager::ValidHex(adjacent)
            && gpCombatManager->cell[adjacent].bValidMove
            && !bIsMoatSlowed[adjacent])
            return true;
        if (current_army->Is(creatureDoubleWide)) {
            adjacent -= current_army->OffsetToFront();
            if (combatManager::ValidHex(adjacent)
                && gpCombatManager->cell[adjacent].bValidMove
                && !bIsMoatSlowed[adjacent])
                return true;
        }
    }
    return false;
}

// Never called.
// Test both halves of a wide enemy for a reachable adjacent hex.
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

// Both the initial search and any new search during placement ignore
// the stack's combat speed.
const i32 COMBAT_PLACEMENT_SPEED = 1000;

// In ordinary combat Bind leaves no movement.
void searchArray::SeedCombatPosition(const army* thisArmy, i32 current_group, i32 limit, bool in_placement_phase, i32 base_speed)
{
    const pathCell* cell;
    i32 i;
    i32 second;
    i32 other;
    const army* enemy;

    if (cellData == NULL)
        Init();
    if (in_placement_phase) {
        limit = COMBAT_PLACEMENT_SPEED;
        base_speed = COMBAT_PLACEMENT_SPEED;
    } else {
        if (base_speed < 0)
            base_speed = thisArmy->GetSpeed();
        if (thisArmy->get_spell_time(eSpellBind))
            limit = 0;
    }
    FindCombatPath(thisArmy, current_group, combatManager::INVALID_HEX_INDEX,
                   in_placement_phase, limit, base_speed);

    for (i = 0; i < COMBAT_GRID_CELLS; i++) {
        cell = get_hex(i);
        if (!cell->visited || static_cast<i32>(cell->cost) > base_speed
                || cell->flight_cost != 0)
            continue;
        if (in_placement_phase
                && gpCombatManager->is_outside_placement_boundry(current_group, i))
            continue;

        gpCombatManager->cell[i].bValidMove = true;
        if (!thisArmy->Is(creatureDoubleWide) || thisArmy->Is(creatureSiegeWeapon))
            continue;

        second = i + thisArmy->OffsetToFront();
        if (gpCombatManager->InInvisibleColumn(second))
            continue;
        if (in_placement_phase
                && gpCombatManager->is_outside_placement_boundry(current_group, second)) {
            gpCombatManager->cell[i].bValidMove = false;
            continue;
        }
        gpCombatManager->cell[second].front_move = true;
    }

    if (thisArmy->can_shoot(NULL) && !in_placement_phase
            && (thisArmy->armyType != eCreatureCatapult || Era::fieldCatapult(thisArmy))) {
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

void searchArray::mark_teleport(const army* current_army, ECombatSide current_group)
{
    pathCell* cell;
    i32 i;

    if (cellData == NULL)
        Init();

    for (i = 0; i < COMBAT_GRID_CELLS; i++) {
        cell = get_hex(i);
        cell->x = static_cast<i16>(i);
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

    const ECombatSide enemy_group = opposite_combat_side(current_group);
    for (i = 0; i < gpCombatManager->numArmies[enemy_group]; ++i) {
        const army* enemy = &gpCombatManager->Armies[enemy_group][i];
        if (enemy == current_army || enemy->Is(creatureDead)
                || enemy->armyType == eCreatureArrowTower)
            continue;

        for (i32 index = enemy->attack_direction_count(); index-- > 0; ) {
            const i32 hex = enemy->get_adjacent_hex(ECombatDirection(index));
            if (!gpCombatManager->ValidHex(hex) || !get_hex(hex)->visited)
                continue;
            mark_enemy(enemy->gridIndex, 1);

            // Retail bug: both calls mark the same hex of a wide enemy.
            // Its second hex is skipped.
            if (enemy->Is(creatureDoubleWide))
                mark_enemy(enemy->gridIndex, 1);
            break;
        }
    }
}

// The controlling side decides who can cross the drawbridge.
// The owning side determines whether the stack can see quicksand.
void searchArray::set_moat(const army* current_army)
{
    memset(bIsMoatSlowed, 0, COMBAT_GRID_CELLS);
    if (current_army->Is(creatureFlyingArmy) || Era::Catalog::creatureDevil(current_army->armyType))
        return;
    if (gpCombatManager->bMoatOn) {
        for (i32 hex = 0; hex < COMBAT_GRID_ROW_COUNT; ++hex) {
            bIsMoatSlowed[combatManager::moatCell[hex]] = true;
            if (gpCombatManager->moatIsWide)
                bIsMoatSlowed[combatManager::moat2Cell[hex]] = true;
        }
        if (gpCombatManager->iDoorStatus != combatManager::DOOR_UP
                || current_army->get_controlling_side() == 1) {
            bIsMoatSlowed[combatManager::moatCell[combatManager::DRAWBRIDGE_HEX_Y]] = false;
            if (gpCombatManager->moatIsWide)
                bIsMoatSlowed[combatManager::moat2Cell[combatManager::DRAWBRIDGE_HEX_Y]] = false;
        }
    }
    for (i32 cell = 0; cell < COMBAT_GRID_CELLS; ++cell) {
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

// Trace the route back to its start. A group attack already has
// the final step in result.
bool searchArray::build_combat_path(const army* current_army,
                                 i32 start_hex, i32 end_hex, i32 destination)
{
    if (!combatManager::ValidHex(destination))
        return false;
    if (current_army->groupToAttack != NO_COMBAT_STACK) {
        if (result.size() == 0)
            return false;
    } else if (end_hex != destination)
        return false;

    while (end_hex != start_hex) {
        pathCell* pCell = get_hex(end_hex);
        result.push_back(pCell);
        const ECombatDirection direction = OppositeDirection(pCell->get_combat_direction());
        end_hex = current_army->GetAdjacentCellIndex(end_hex, direction);
    }
    return result.size() > 0;
}

void searchArray::mark_enemy(i32 hex, i32 cost)
{
    hexcell* combatCell = &gpCombatManager->cell[hex];
    pathCell* cell = get_hex(hex);
    if (combatCell->bValidMove && cell->cost <= cost)
        return;
    combatCell->bValidMove = true;
    cell->cost = static_cast<u16>(cost);
}

// Mark both hexes of a wide enemy as attackable. Only the hex
// under examination counts as reaching the destination.
bool searchArray::check_enemy_armies(i32 hex, i32 cost,
                                  i32 current_group, i32 destination)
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

static bool shouldAvoidMoat(const army* mover, i32 side)
{
    if (!gpCombatManager->combatTown || !gpCombatManager->is_computer_action(mover))
        return false;

    const bool canUseGate = side == COMBAT_DEFENDER
        || gpCombatManager->iDoorStatus != combatManager::DOOR_UP;
    const i32 hitPoints = mover->get_total_hit_points(false);
    const i32 damage = g_moatDamage[gpCombatManager->combatTown->townType];
    return (canUseGate || hitPoints <= damage * 4) && hitPoints <= damage * 40;
}

// A stack that avoids walking into the moat can still attack enemies in it.
bool searchArray::FindCombatPath(const army* current_army,
                                          i32 current_group, i32 destination,
                                          bool in_placement_phase,
                                          i32 limit, i32 base_speed)
{
    i32 clearHex;

    if (current_army == NULL)
        return false;

    const bool avoidMoat = shouldAvoidMoat(current_army, current_group);

    for (clearHex = 0; clearHex < COMBAT_GRID_CELLS; clearHex++) {
        gpCombatManager->cell[clearHex].bValidMove = false;
        gpCombatManager->cell[clearHex].front_move = false;
    }

    if (in_placement_phase) {
        limit = COMBAT_PLACEMENT_SPEED;
        base_speed = COMBAT_PLACEMENT_SPEED;
    } else {
        if (base_speed < 0)
            base_speed = current_army->GetSpeed();
        if (base_speed == 0 || current_army->get_spell_time(eSpellBind))
            limit = 0;
    }

    i32 start_hex = current_army->gridIndex;
    if (cellData == NULL)
        Init();
    set_moat(current_army);

    i32 best_dist = 800;
    i32 end_hex = combatManager::INVALID_HEX_INDEX;
    pathCell pc;
    i32 distance;
    i32 adjacent;
    i32 move_cost;
    i32 flight_cost;
    bool in_moat;
    i32 currentSecond;
    i32 adjacentSecond;

    result.clear();
    queue.clear();
    memset(cellData, 0, COMBAT_GRID_CELLS * sizeof(pathCell));

    // "game bug fixes extended.dll" (0x4B3309): war machines go nowhere, and no
    // enemy stands beside them.
    if (!Era::plugins() || !(current_army->Is(creatureSiegeWeapon) || IsSiegeWeapon(current_army->armyType)))
        PushCombatPoint(start_hex, current_army->facing ? COMBAT_DIRECTION_EAST
                                                        : COMBAT_DIRECTION_WEST,
                        0, 0, limit);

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

        for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST;
             direction < COMBAT_DIRECTION_COUNT; direction = ECombatDirection(direction + 1)) {
            adjacent = current_army->GetAdjacentCellIndex(pc.x, direction);
            if (!combatManager::ValidHex(adjacent))
                continue;

            flight_cost = 0;
            in_moat = false;
            if (!current_army->Is(creatureDoubleWide)) {
                in_moat = is_moat(adjacent);
            } else {
                // At speed 5, the front (F) spends the last 3 points
                // entering the moat. When the rear (R) steps onto the
                // same hex next turn, it costs just 1 point.
                //
                //    path cost        moat
                //                      v
                //        2      [R][F] .  .
                //        5       . [R][F] .
                //        6       .  . [R][F]
                currentSecond = pc.x + current_army->OffsetToFront();
                adjacentSecond = adjacent + current_army->OffsetToFront();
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
                // Only the main hex adds a turn of cost. Either half in
                // the moat prevents an attack in a one-turn search.
                const bool mainInMoat = is_moat(pc.x);
                const i32 enemyCost = pc.cost + (mainInMoat ? base_speed : 0);
                const bool oneTurn = limit <= base_speed;
                const bool frontHeld = oneTurn && current_army->Is(creatureDoubleWide)
                    && is_moat(pc.x + current_army->OffsetToFront());
                // "game bug fixes extended.dll" (0x4B352F): a creature in the air over
                // a blocked hex does not reach the enemies beside it.
                const bool heldByMoat = (oneTurn && mainInMoat) || frontHeld
                    || (Era::plugins() && pc.flight_cost != 0);
                // Each call marks enemies even if it misses the destination.
                bool reachedTarget = false;
                // Retail bug: A flyer may attack from a hex it can only pass
                // over. A fully surrounded enemy is offered as a target, but
                // there is nowhere to land and the turn is lost. With HD+ it
                // attacks only from where it can stand.
                const bool overHeld = gHDOptions.hdPlus && pc.flight_cost != 0;
                if (enemyCost <= limit && !heldByMoat && !overHeld) {
                    reachedTarget = check_enemy_armies(adjacent, enemyCost, current_group, destination);
                    if (!reachedTarget && current_army->Is(creatureDoubleWide)) {
                        const i32 front = adjacent + current_army->OffsetToFront();
                        reachedTarget = check_enemy_armies(front, enemyCost, current_group, destination);
                    }
                }
                if (reachedTarget) {
                    // With HD+ the flight can lead over the target's own hex,
                    // which then keeps its step for build_combat_path.
                    pathCell* path_cell = get_hex(adjacent);
                    path_cell->x = static_cast<i16>(adjacent);
                    // So it is while the rules run (0x4B37A5, 0x4B37BC).
                    if (!gHDOptions.hdPlus && !Era::plugins())
                        path_cell->direction = direction;
                    path_cell->last_point = pc;
                    result.push_back(path_cell);
                    break;
                }
                if (!current_army->Is(creatureFlyingArmy) && !Era::Catalog::creatureDevil(current_army->armyType))
                    continue;
                // A speed-3 flyer can cross two blocked hexes in a row.
                // It needs the third step to land.
                flight_cost = pc.flight_cost + 1;
                if (flight_cost >= current_army->GetSpeed())
                    continue;
            }
            PushCombatPoint(adjacent, direction, pc.cost + move_cost,
                            flight_cost, limit);
        }

        if (result.size() > 0) {
            end_hex = result[0]->last_point.x;
            break;
        }
    }

    return build_combat_path(current_army, start_hex, end_hex,
                             destination);
}

void searchArray::PushCombatPoint(i32 index, ECombatDirection direction, i32 cost,
                                  i32 flight_cost, i32 limit)
{
    if (!combatManager::ValidHex(index))
        return;
    if (cost > limit)
        return;

    pathCell* pCell = get_hex(index);
    if (pCell->visited && pCell->cost <= cost)
        return;
    if (queue.size() >= g_searchQueueLimit)
        return;

    i32 last = queue.size();
    i32 first = 0;
    i32 middle;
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

// The drawbridge on row 5, from attacker to defender.
// The outer hex belongs to the moat only in a Fortress.
//
//    [94 outer] [95 moat] [96 gate]
void searchArray::lower_door()
{
    bIsMoatSlowed[COMBAT_HEX_GATE_MOAT] = false;
    bIsMoatSlowed[COMBAT_HEX_OUTER_MOAT] = false;
}

i32 searchArray::get_travel_time(const army* current_army, i32 hex) const
{
    i32 turns;
    pathCell* cell = get_hex(hex);
    i32 speed = current_army->GetSpeed();
    // Machines and stacks that cannot walk never arrive in ERA (0x4B3C80).
    enum { NeverArrives = 99 };
    if (Era::plugins() && (current_army->sMonInfo.attributes == creatureSiegeWeapon
                           || current_army->sMonInfo.speed < 1))
        return NeverArrives;
    turns = (cell->cost + speed - 1) / speed;

    if (turns < 1)
        turns = 1;
    return turns;
}
