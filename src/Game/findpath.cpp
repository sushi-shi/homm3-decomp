#include "va.h"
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
#include "herospec.h"
#include "kb.h"
#include "path.h"
#include "philai.h"
#include "terrain.h"

// At capacity the adventure search evicts the last entry. The combat
// search refuses the new entry instead.
const int g_searchQueueLimit = 500;

// Added to the route score only. A cast or boat has its own cost.
const int g_travelPenalty = 500;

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

VA(0x004b13e0, 0x78)
DC_ADDRESS(0x09ee08, 0x2c)
MAC_ADDRESS(0x0c465c, 0xa8)
OD_ADDRESS(0x52d060, 0x71)
DC_LOC(65, 3)
searchArray::~searchArray()
{
    Close();
}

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
    cellData = new pathCell[MAP_WIDTH * MAP_HEIGHT * PATH_PLANES_PER_LEVEL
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

// A Nomad in the army cancels the sand penalty.
//
// Evidence: Dreamcast 0x9f034 lacks the final parameter. GetTerrainCost supplies
// the result of testing the number of Nomads in the army.
VA(0x004b1740, 0x13E)
DC_ADDRESS(0x09f034, 0x11e)
MAC_ADDRESS(0x0c4a78, 0x204)
DC_LOC(131, 83)
int CalcTerrainCost(const NewmapCell* cell, int dir, int points_left,
                    TSkillMastery iPathfinding, TRoadType end_road,
                    TSkillMastery flying, TSkillMastery water_walking,
                    TTerrainType native_terrain, bool hasNomad)
{
    // Ground types first, followed by the three road surfaces. Columns
    // are Pathfinding levels. Each level takes 25 off a ground penalty,
    // and no cost falls below 100: sand and snow start at 150, swamp at
    // 175 and rough at 125. Road costs do not depend on the skill.
    DATA(0x0063e510) static const int terrain_cost[kNumTerrainTypes + kNumRoadTypes - 1][kNumMasteries + 1] = {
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
    DATA(0x0063e5e0) static const int road_terrain_map[kNumRoadTypes] = {
        0, kNumTerrainTypes, kNumTerrainTypes + 1, kNumTerrainTypes + 2
    };
    DATA(0x006778ac) static int magic_costs[kNumMasteries + 1] = { 140, 140, 120, 100 };

    TTerrainType terrain = cell->GroundSet;
    TRoadType road = cell->RoadSet;
    // SoD 0x52d4e0 stores the float locally. Complete uses 0x63e5f0.
    float diagonalCost = 1.4142135f;
    long cost;
    if (hasNomad && terrain == eTerrainSand)
        terrain = eTerrainDirt;
    TAdventureObjectType special = cell->get_special_terrain();
    if (road != eRoadNone && end_road != eRoadNone)
        cost = terrain_cost[road_terrain_map[road]][iPathfinding];
    else if (terrain == native_terrain && special != CURSED_GROUND)
        cost = BASE_TERRAIN_COST;
    else
        cost = terrain_cost[terrain][iPathfinding];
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
            // Dreamcast 0x9f034 calls the by-value min at 0x2da4.
            cost = min(cost, magic_costs[flying]);
    }
    // Retail bug: T below is the terrain's table cost at this Pathfinding
    // level, without roads, native terrain and spells. On a road over swamp
    // a hero with 80 points is refused a last diagonal step, although a
    // straight one costs only 75.
    //
    // Odd directions are diagonal. The step costs 1.4142135 times as much,
    // except when the points left reach T but not T * 1.4142135:
    //
    //   points left   0             T            T * 1.4142135
    //                 +-------------+------------+------------->
    //   cost            * 1.4142135    unchanged   * 1.4142135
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
    // A straight step avoids the diagonal multiplier.
    return CalcTerrainCost(cell, MAP_DIRECTION_NORTH, points_left, iPathfinding,
                           cell->RoadSet, flying, water_walking,
                           cell->GroundSet, hasNomad);
}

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

// The search takes points from the back of the queue, preferring
// a higher barrier value and then a lower adjusted cost. Danger
// counts only beyond this turn's movement.
//
// Dreamcast 0x9f2a4 pops the back at 500 entries before searching
// for the insertion point. The queue receives a copy before the
// map entry is updated.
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
        long deltaX = point.x - point.last_point.x;
        long deltaY = point.y - point.last_point.y;
        if (abs(deltaX) > advManager::HERO_VIEW_TILE_X
            || abs(deltaY) > advManager::HERO_VIEW_TILE_Y)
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
            // The AI excludes this route on a later turn.
            if (danger <= AI_DEFEAT_CUTOFF)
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

    // Retail bug: the best point stands last, so a full queue drops the one
    // to be searched next. On a large map a flying hero with very many
    // movement points can then be sent on a detour, or find no way to a far
    // tile.
    if (queue.size() >= g_searchQueueLimit)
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

// Try the eight neighboring tiles. A monster guarding the source
// can force the next step onto its own tile. A spell may let the
// hero cross a tile where he cannot stop.
//
// Evidence: Dreamcast 0x9f718 constructs dest once and copies source into it on
// each pass. The direction masks enclose separate trigger checks.
// SoD uses GetMapExtra(point) for both fog tests at 0x52e3dc and
// 0x52e41e. Both diagonal corners go through game::get_cell at
// 0x52e5ff and 0x52e61c. Complete advances the copied coordinates.
// On Mac the extra terrain reads belong to getSpellLevel.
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
            dest.adjusted_cost += BASE_TERRAIN_COST;
        } else if (dest.dimension_door) {
            cost = 0;
            dest.adjusted_cost += BASE_TERRAIN_COST;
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

        if ((1 << direction) & MAP_STEPS_NORTH) {
            if (srcCell->cell_is_trigger()
                    && akAdvObjectTypeTraits[srcCell->get_map_object()].m_approachFromAnyDirection == 0)
                flying_required = true;
        }
        if ((1 << direction) & MAP_STEPS_SOUTH) {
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
                    type_point corner_1 = source;
                    type_point corner_2 = source;
                    // A southeast boat step checks both corner tiles.
                    //
                    //    source ---- corner_1
                    //       |            |
                    //    corner_2 ---- dest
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
            if (current_hero->get_spell_level(eSpellDimensionWalk) == eMasteryExpert)
                cost = EXPERT_TELEPORT_MOVE_COST;
            else
                cost = TELEPORT_MOVE_COST;
        }

        if (flying_required && !dest.flying && !dest.dimension_door) {
            if (!source.can_stop || source.magic_forbidden
                    || (!can_cast_flight && !can_cast_teleport))
                continue;
            dest.adjusted_cost += g_travelPenalty;
            if (can_cast_teleport) {
                dest.dimension_door = 1;
                if (current_hero->get_spell_level(eSpellDimensionWalk) == eMasteryExpert)
                    cost = EXPERT_TELEPORT_MOVE_COST;
                else
                    cost = TELEPORT_MOVE_COST;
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
                if (current_hero->get_spell_level(eSpellDimensionWalk) == eMasteryExpert)
                    cost = EXPERT_TELEPORT_MOVE_COST;
                else
                    cost = TELEPORT_MOVE_COST;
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
                                       hasNomad);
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

// Dead in retail (never called; SoD 3.1 /Od 0x52f2c0, unconfirmed in Complete):
// Only the unused enemy overload calls this hex test.
DC_ADDRESS(0x0a02c8, 0xc6)
OD_ADDRESS(0x52f2c0, 0x102)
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
            adjacent -= current_army->OffsetToFront();
            if (combatManager::ValidHex(adjacent)
                && gpCombatManager->cell[adjacent].bValidMove
                && !bIsMoatSlowed[adjacent])
                return true;
        }
    }
    return false;
}

// Dead in retail (never called; SoD 3.1 /Od 0x52f410, unconfirmed in Complete):
// Test both halves of a wide enemy for a reachable adjacent hex.
DC_ADDRESS(0x0a0390, 0x6c)
OD_ADDRESS(0x52f410, 0x6C)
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

// Both the initial search and any new search during placement ignore
// the stack's combat speed.
const int COMBAT_PLACEMENT_SPEED = 1000;

// In ordinary combat Bind leaves no movement.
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
        if (!cell->visited || static_cast<long>(cell->cost) > base_speed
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

// Dreamcast 0xa0736 assigns enemy_group separately from the outer
// group counter. At 0xa07a4 hex holds the adjacent hex index.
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
    for (group = 0; group < combatManager::NUM_SIDES; group++) {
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
                direction = COMBAT_DIRECTION_WIDE_COUNT;
            else
                direction = COMBAT_DIRECTION_COUNT;
            while (direction-- > 0) {
                hex = enemy->get_adjacent_hex(direction);
                if (gpCombatManager->ValidHex(hex)) {
                    if (get_hex(hex)->visited)
                        break;
                }
            }
            if (direction >= 0) {
                mark_enemy(enemy->gridIndex, 1);

                // Retail bug: both calls mark the same hex of a wide enemy.
                // Its second hex is skipped.
                if (enemy->Is(creatureDoubleWide))
                    mark_enemy(enemy->gridIndex, 1);
            }
        }
    }
}

// The controlling side decides who can cross the drawbridge.
// The owning side determines whether the stack can see quicksand.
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
        for (int hex = 0; hex < COMBAT_GRID_ROW_COUNT; ++hex) {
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

// Trace the route back to its start. A group attack already has
// the final step in result.
//
// SoD 0x52fde0 saves the opposite direction before stepping back.
// Dreamcast has a single scope at the second failure test. Braces
// there take VC6 from 174 to 176 tuples, past its inline limit of 175.
DC_ADDRESS(0x0a0970, 0xd4)
MAC_ADDRESS(0x0c6bd8, 0x170)
DC_LOC(1136, 30)
bool searchArray::build_combat_path(const army* current_army,
                                 int start_hex, int end_hex, int destination)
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

// Mark both hexes of a wide enemy as attackable. Only the hex
// under examination counts as reaching the destination.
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

// A computer stack avoids walking into the moat when defending,
// when the gate is open or broken, or with at most four hits of
// moat damage left. A stack that can survive forty hits ignores
// this restriction. Enemies in the moat can still be attacked.
//
// Evidence: Dreamcast 0xa0b18 lacks the opening moat check. It constructs pc
// before clearing either vector and records the last step inside
// the successful enemy test before leaving the direction loop.
// Mac computes the current front hex before the adjacent one.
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
        limit = COMBAT_PLACEMENT_SPEED;
        base_speed = COMBAT_PLACEMENT_SPEED;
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
    int end_hex = combatManager::INVALID_HEX_INDEX;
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

        for (direction = 0; direction < COMBAT_DIRECTION_COUNT; direction++) {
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
                // in_moat now records whether the moat holds this stack back.
                enemyCost = pc.cost;
                in_moat = false;
                if (is_moat(pc.x))
                    enemyCost += base_speed;
                if (limit <= base_speed) {
                    if (is_moat(pc.x))
                        in_moat = true;
                    if (current_army->Is(creatureDoubleWide)
                            && is_moat(pc.x + current_army->OffsetToFront()))
                        in_moat = true;
                }
                // Retail bug: A flyer may attack from a hex it can only pass
                // over. A fully surrounded enemy is offered as a target, but
                // there is nowhere to land and the turn is lost.
                if (enemyCost <= limit && !in_moat) {
                    if (check_enemy_armies(adjacent, enemyCost, current_group,
                                         destination)
                            || (current_army->Is(creatureDoubleWide)
                                && check_enemy_armies(adjacent
                                    + current_army->OffsetToFront(),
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
    if (queue.size() >= g_searchQueueLimit)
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

// The drawbridge on row 5, from attacker to defender.
// The outer hex belongs to the moat only in a Fortress.
//
//    [94 outer] [95 moat] [96 gate]
VA(0x004b3f10, 0xF)
DC_ADDRESS(0x0a10b0, 0x12)
MAC_ADDRESS(0x0c772c, 0x18)
OD_ADDRESS(0x530a40, 0x27)
DC_LOC(1427, 3)
void searchArray::lower_door()
{
    bIsMoatSlowed[COMBAT_HEX_GATE_MOAT] = false;
    bIsMoatSlowed[COMBAT_HEX_OUTER_MOAT] = false;
}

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
