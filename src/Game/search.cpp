#include "va.h"
#include "objnames.h"
#include "includes.h"

#include <stdlib.h>

#include "advmgr.h"
#include "findpath.h"
#include "game.h"
#include "hero.h"
#include "herospec.h"
#include "kb.h"
#include "quest.h"
#include "terrain.h"

// DC struct.h proves the const-reference comparison operators; their
// canonical definitions live in struct.h.

// E:\gamedcs\search.cpp:32
// The point-mismatch and unvisited paths clear independently, agreeing with
// DC's separate 71/79 source groups. Flying is Boolean state passed to the
// Boolean getCell parameter. DC lines 32/36 construct both points with
// type_point(short,short,short) from the hero's coordinates, not through
// get_location/get_target, and lines 42/96 call vector::clear directly
// (search.cpp rows, not FindPath.h's ClearPath). flying is initialized
// before the previous-cost local.
VA(0x0056a0d0, 0x282)
DC_ADDRESS(0x12b2e0, 0x110)
MAC_ADDRESS(0x161498, 0x41c)  // anchor-global
int searchArray::BuildPath(const hero* current_hero, long limit)
{
    type_point source(current_hero->mapX, current_hero->mapY, current_hero->mapZ);
    type_point dest(current_hero->targetX, current_hero->targetY,
                    current_hero->targetZ);
    pathCell* currentPathCell;
    bool flying = false;
    int previousCost = 0x30d400;
    result.clear();

    while (dest != source) {
        if (!dest.is_valid()) {
            result.clear();
            break;
        }

        currentPathCell = get_cell(dest, flying);
        if (currentPathCell->adjusted_cost > previousCost) {
            result.clear();
            break;
        }
        previousCost = currentPathCell->adjusted_cost;

        if (*currentPathCell != dest) {
            result.clear();
            break;
        }
        if (!currentPathCell->visited) {
            result.clear();
            break;
        }

        if (currentPathCell->cost <= limit)
            result.push_back(currentPathCell);

        if (currentPathCell->last_point == dest) {
            result.clear();
            break;
        }

        dest = currentPathCell->last_point;
        flying = !currentPathCell->last_can_stop;
    }

    return result.size();
}

long AI_value_of_event(const hero* current_hero, type_point point);
int AI_resource_cost(const playerData* player, const int* resources);

#ifdef min
#undef min
#endif

// E:\gamedcs\search.cpp:113
// A monster guarding the cell being entered: the pathCell's `monster`
// slot remembers the one already charged for, so a second sighting of the
// same stack costs nothing. The enemy-only search never prices it.
// Mac stores the found monster before loading the barrier value, as retail
// does. Reversing the addition operands and hoisting `value` to function scope
// were byte-flat in VC6 (93.26%, before the GetMapExtra overload below);
// int/long and const variants also emit the same body. Retain the direct
// source order.
// DC calls the three-coordinate GetMapExtra here; using that overload
// restores the full nine-block retail shape without a point-wrapper copy.
// DC search.cpp:113 proves the pathCell reference; retail uses the
// same cell address and the body requires its referent.
// Native DC public ?check_adjacent_monster@@YA_N... proves bool;
// CodeView proves the function and parameter spellings below.
VA(0x0056a360, 0x9E)
DC_ADDRESS(0x12b3f0, 0xb6)
MAC_ADDRESS(0x1618b4, 0xe4)  // exhaustive search.obj order-map
bool check_adjacent_monster(const hero* current_hero,
                            pathCell& entry_point,
                            type_search_type search_type)
{
    type_point monster;
    if (GetMapExtra(entry_point.x,
                    entry_point.y,
                    entry_point.z)
        & MAP_EXTRA_MONSTER) {
        if (gpAdvManager->FindAdjacentMonster(entry_point, monster,
                                              entry_point.monster)) {
            if (search_type == const_AI_enemy_search)
                return true;
            long value = AI_value_of_event(current_hero, monster);
            if (value <= -500000000)
                return true;
            if (value < 0) {
                entry_point.monster = monster;
                entry_point.barrier_value += value;
            }
        }
    }
    return false;
}

// E:\gamedcs\search.cpp:155
// Every exit of a lith family (or whirlpool) is seeded from the entry
// cell. The AI first prices the worst monster guarding any exit into the
// shared barrier, then pushes one exit cell per list entry: an enemy hero
// standing on an exit is a target, a friendly one is skipped, and the
// exit must be a live trigger of the entry's own type that is not the
// entry itself. Whirlpools cost 16 per exit and a flat 500 of barrier
// value; liths 100 per exit. DC records list and entry_point as references.
// There is no separate count guard outside the for-loop test.
VA(0x0056a400, 0x32F)
DC_ADDRESS(0x12b4a8, 0x34c)
MAC_ADDRESS(0x161998, 0x3e4)  // exhaustive search.obj order-map
void searchArray::enter_lith(const hero* current_hero,
                             const std::vector<type_point>& list,
                             long cell_type, long excluded,
                             pathCell& entry_point, long limit,
                             type_search_type search_type)
{
    if (entry_point.cost > 0
        && check_adjacent_monster(current_hero, entry_point, search_type))
        return;
    int count = list.size();
    type_point monster;
    long barrierValue = 0;
    if (search_type >= const_AI_search && cell_type != LITH_TWOWAY) {
        for (int i = 0; i < count; i++) {
            type_point exitPoint = list[i];
            NewmapCell* cell = gpGame->get_cell(exitPoint);
            if (cell->type == cell_type && cell->extraInfo != excluded
                && cell->is_trigger) {
                if (gpAdvManager->FindAdjacentMonster(
                        exitPoint, monster, entry_point.monster)) {
                    long value = AI_value_of_event(current_hero, monster);
                    if (value <= -500000000)
                        return;
                    if (barrierValue > value)
                        barrierValue = value;
                }
            }
        }
    }
    pathCell exitCell = entry_point;
    for (int i = 0; i < count; i++) {
        type_point exitPoint = list[i];
        NewmapCell* cell = gpGame->get_cell(exitPoint);
        if (cell->type == HERO) {
            if (gpGame->OnSameTeam(gpGame->GetHero(cell->extraInfo)->playerOwner,
                                   current_hero->playerOwner))
                continue;
        } else if (cell->type != cell_type || cell->extraInfo == excluded
                   || !cell->is_trigger) {
            continue;
        }
        monster = entry_point.monster;
        if (search_type >= const_AI_search && cell_type != LITH_TWOWAY)
            gpAdvManager->FindAdjacentMonster(exitPoint, monster,
                                              entry_point.monster);
        exitCell.x = exitPoint.x;
        exitCell.y = exitPoint.y;
        exitCell.z = exitPoint.z;
        if (cell_type == WHIRLPOOL) {
            barrierValue -= 500;
            exitCell.adjusted_cost =
                entry_point.adjusted_cost + (count - 1) * 16;
        } else {
            exitCell.adjusted_cost =
                entry_point.adjusted_cost + (count - 1) * 100;
        }
        PushPoint(entry_point, exitCell, entry_point.direction, 0, limit,
                  entry_point.barrier_value + barrierValue, monster,
                  cell->type == HERO);
    }
}

// DC search.cpp:244 proves the pathCell reference.
VA(0x0056a730, 0x111)
DC_ADDRESS(0x12b7f4, 0x10c)
MAC_ADDRESS(0x161d7c, 0x1b8)
void searchArray::enter_gate(const pathCell& cell, const NewmapCell* map_cell,
                             long limit)
{
    type_point exitPoint = gpGame->get_underground_gate_exit(map_cell);
    const int noGateExit = 0xff;
    if (exitPoint.x != noGateExit) {
        pathCell exitCell = cell;
        // DC search.cpp:251 names game::get_cell; inlined.
        NewmapCell* exitMapCell = gpGame->get_cell(exitPoint);
        exitCell.x = exitPoint.x;
        exitCell.y = exitPoint.y;
        exitCell.z = exitPoint.z;
        PushPoint(cell, exitCell, cell.direction, 0, limit,
                  cell.barrier_value, cell.monster,
                  exitMapCell->type == HERO);
    }
}

// Original: searchArray::board_boat; search.cpp:264
// Inlined in enter_trigger's boat arm.
DC_ADDRESS(0x12b900, 0x88)
MAC_ADDRESS(0x161f34, 0xf8)
void searchArray::board_boat(const hero* current_hero, pathCell& cell)
{
    if (pay_transition_costs && !cell.in_boat) {
        cell.cost += cell.move_left;
        cell.move_left = sea_movement;
        cell.flying = 0;
        cell.water_walking = 0;
    }
    cell.in_boat = 1;
    get_cell(cell, !cell.can_stop)->in_boat = 1;
}

// E:\gamedcs\search.cpp:283
// Castle Gate travel between the player's Inferno towns. The AI search
// counts how many gates the treasury can still afford (capped at two:
// one here, one at the far end) and charges each unbuilt gate's cost
// into the barrier; the normal search only routes through built gates.
// A town with a visiting hero cannot receive. DC records const pathCell&.
// DC lines 352-354 copy the destination town's x/y/z into the new cell's
// point field by field rather than through town::get_location.
VA(0x0056a850, 0x27E)
DC_ADDRESS(0x12b988, 0x240)
MAC_ADDRESS(0x16202c, 0x35c)  // exhaustive search.obj order-map MAC_ABSTRACTION_FROM(tokens1:599c6f83f8ff,39.8402): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
void searchArray::enter_town(const hero* current_hero, long start_town,
                             const pathCell& path_cell, long limit,
                             type_search_type search_type)
{
    const town* ourTown = gpGame->GetTown(start_town);
    if (!gpGame->OnSameTeam(ourTown->playerOwner, current_hero->playerOwner))
        return;
    if (ourTown->townType != TOWN_INFERNO)
        return;
    long barrierValue = 0;
    int gates = 0;
    int* cost = ourTown->get_build_cost_array(EXTRA_1_ID);
    playerData* player = current_hero->get_player();
    if (search_type == const_AI_search) {
        gates = 2;
        for (int i = 0; i < NUM_RESOURCES; i++) {
            if (cost[i] > 0) {
                gates = min(gates, player->resources[i] / cost[i]);
                if (!gates)
                    break;
            }
        }
    }
    if (!ourTown->HasBuilding(EXTRA_1_ID, true)) {
        if (!ourTown->can_build(EXTRA_1_ID))
            return;
        if (!gates)
            return;
        barrierValue = -AI_resource_cost(player, cost);
        gates--;
    }
    pathCell newCell;
    for (int i = 0; i < player->numTowns; i++) {
        int townId = player->towns[i];
        if (townId == start_town)
            continue;
        town* otherTown = gpGame->GetTown(townId);
        if (otherTown->townType != TOWN_INFERNO)
            continue;
        if (otherTown->occupyingHero >= 0)
            continue;
        newCell = path_cell;
        if (!otherTown->HasBuilding(EXTRA_1_ID, true)) {
            if (!otherTown->can_build(EXTRA_1_ID))
                continue;
            if (!gates)
                continue;
            newCell.barrier_value -= AI_resource_cost(player, cost);
        }
        newCell.x = otherTown->mapX;
        newCell.y = otherTown->mapY;
        newCell.z = otherTown->mapZ;
        newCell.castle_gate = 1;
        PushPoint(path_cell, newCell, 0, 0, limit,
                  newCell.barrier_value + barrierValue, newCell.monster,
                  0);
    }
}

VA(0x0056aad0, 0x68)
DC_ADDRESS(0x12bbc8, 0x74)
MAC_ADDRESS(0x162388, 0x104)
bool searchArray::enter_hostile_trigger(const hero* current_hero,
                                              pathCell& cell)
{
    if (cell != cell.monster) {
        type_point point = cell;
        long value = AI_value_of_event(current_hero, point);
        if (value <= -500000000)
            return 0;
        if (value < 0) {
            cell.barrier_value += value;
            cell.monster = cell;
        }
    }
    return 1;
}

// E:\gamedcs\search.cpp:393
// THE TRIGGER-CELL DISPATCH: what the search does on landing on an
// object cell, keyed on the object type (retail lowers it as one
// 208-entry jump table over types 8..215, so the arm order below is the
// source's). The normal search only ever stops at garrisons and border
// gates; the AI searches price and seed everything else. Returns whether
// the cell is enterable at all.

// The border-guard/gate pair shares one arm (the guard first insists on
// the full AI search), the garrison falls into the monster's
// `search_type >= const_AI_search` answer, and the hero arm's identical
// answer is cross-jumped onto it.
// Keep the canonical helper calls: a direct border-mask return and a direct
// GetAIValue call were tried while the body still differed (99.97%) and
// left MAX unchanged.
// DC search.cpp:393 proves the pathCell reference; retail uses the
// same cell address and the body requires its referent.
// Native DC public ?enter_trigger@searchArray@@AAA_N... proves bool;
// retain its original member and parameter spellings.
VA(0x0056ab40, 0x50C)
DC_ADDRESS(0x12bc3c, 0x29e)
MAC_ADDRESS(0x16248c, 0x560)  // exhaustive search.obj order-map
bool searchArray::enter_trigger(const hero* current_hero,
                                pathCell& cell, long limit,
                                type_search_type search_type)
{
    NewmapCell* mapCell = gpAdvManager->GetCell(cell);
    int type = mapCell->type;
    if (search_type == const_normal_search && type != GARRISON
        && type != BORDER_GATE)
        return false;
    switch (type) {
    case BORDER_GUARD:
        if (search_type < const_AI_search)
            return false;
        // Falls through: the guard then answers as its gate.
    case BORDER_GATE: {
        bool visited =
            (gpGame->GuardFlags[mapCell->objectIndex]
             & giCurPlayerBit)
            != 0;
        return visited;
    }
    case QUEST_GUARD: {
        if (search_type < const_AI_search)
            return false;
        TQuestGuard* guard =
            &gpGame->worldMap.m_questGuardList[mapCell->extraInfo];
        if (!guard->m_quest || guard->m_quest->hasExpired())
            return false;
        if (!guard->playerHasInfo(current_hero->playerOwner))
            return true;
        if (!guard->m_quest->isSatisfied(const_cast<hero*>(current_hero)))
            return false;
        type_quest* quest = guard->m_quest;
        int player = current_hero->playerOwner;
        cell.barrier_value -= quest->getAIPaymentValue(player);
        return true;
    }
    case HERO:
        if (gpGame->OnSameTeam(gpGame->heroAllocInfo[mapCell->extraInfo],
                               current_hero->playerOwner))
            return false;
        if (search_type == const_AI_enemy_search)
            return true;
        if (search_type >= const_AI_search)
            return true;
        return false;
    case GARRISON: {
        garrison* currentGarrison =
            gpGame->GetGarrison(mapCell->extraInfo);
        if (gpGame->OnSameTeam(currentGarrison->playerOwner,
                               current_hero->playerOwner))
            return true;
    }
        // Falls through: an enemy garrison answers as a monster.
    case MONSTER:
        if (search_type >= const_AI_search)
            return true;
        return false;
    case BOAT:
        if (cell.in_boat)
            return false;
        if (search_type < const_AI_search)
            return false;
        board_boat(current_hero, cell);
        return true;
    case UNDERGROUND_GATE:
        if (search_type < const_AI_enemy_search)
            return false;
        if (cell.cost > 0
            && check_adjacent_monster(current_hero, cell, search_type))
            return false;
        enter_gate(cell, mapCell, limit);
        return false;
    case LITH_ONEWAY_ENTRANCE:
        if (search_type < const_AI_enemy_search)
            return false;
        enter_lith(current_hero, gpGame->get_lith_exits(mapCell->objectIndex),
                   LITH_ONEWAY_EXIT, -1, cell, limit, search_type);
        return false;
    case LITH_TWOWAY:
        if (search_type < const_AI_enemy_search)
            return false;
        enter_lith(current_hero, gpGame->get_liths(mapCell->objectIndex),
                   LITH_TWOWAY, mapCell->extraInfo, cell, limit,
                   search_type);
        return false;
    case WHIRLPOOL:
        if (search_type < const_AI_enemy_search)
            return false;
        enter_lith(current_hero, gpGame->get_whirlpools(), WHIRLPOOL,
                   mapCell->extraInfo, cell, limit, search_type);
        return false;
    case TOWN:
        if (search_type < const_AI_enemy_search)
            return false;
        if (check_adjacent_monster(current_hero, cell, search_type))
            return false;
        enter_town(current_hero, mapCell->extraInfo, cell, limit,
                   search_type);
        return true;
    }
    return akAdvObjectTypeTraits[type].m_blocksLanding == 0;
}

// E:\gamedcs\search.cpp:494
// Dreamcast retains this file-static helper as a separate procedure and
// SeedPosition calls it; inlined at the only call site.
DC_ADDRESS(0x12bedc, 0x104)
MAC_ADDRESS(0x1629ec, 0x22c)
static unsigned char check_summon_boat(const hero* current_hero)
{
    if (!current_hero->can_summon_boat())
        return 0;

    type_point point = current_hero->get_location();
    type_point newPoint;
    // DC has no breakpoint row for source line 502 between new_point (501)
    // and the loop (503). The original VC6-era spelling declares the
    // register-promoted counter separately; both target compilers erase it.
    int i;
    for (i = 0; i < MAP_DIRECTION_COUNT; ++i) {
        newPoint.x = point.x + normalDirTable[i].m_x;
        newPoint.y = point.y + normalDirTable[i].m_y;
        newPoint.z = point.z;
        if (newPoint.is_valid()
            && gpGame->get_cell(newPoint)->type == BOAT
            && gpGame->get_cell(newPoint)->is_trigger)
            return 0;
    }
    return 1;
}

// DC search.cpp:535 proves the pathCell reference. getManaCost/getPlayer/
// getSpellLevel have recovered const contracts.
VA(0x0056b050, 0x3E7)
DC_ADDRESS(0x12bfe0, 0x38c)
MAC_ADDRESS(0x162c18, 0x45c)
void searchArray::check_town_portal(const hero* current_hero,
                                    const pathCell& start_cell,
                                    long maxMobility)
{
    if (!current_hero->SpellIsAvailable(eSpellTownPortal))
        return;
    if (current_hero->mana < current_hero->GetManaCost(eSpellTownPortal) + 20)
        return;
    if (start_cell.in_boat)
        return;
    std::vector<type_point> destinations;
    playerData* player = current_hero->get_player();
    int i;
    if (current_hero->get_spell_level(eSpellTownPortal) >= eMasteryAdvanced) {
        for (i = 0; i < player->numTowns; i++) {
            town* currentTown = gpGame->GetTown(player->towns[i]);
            if (currentTown->occupyingHero < 0)
                destinations.push_back(currentTown->get_location());
        }
    } else {
        town* closestTown = NULL;
        long closest = 0;
        for (i = 0; i < player->numTowns; i++) {
            town* currentTown = gpGame->GetTown(player->towns[i]);
            if (currentTown->mapZ != start_cell.z)
                continue;
            int deltaY = currentTown->mapY - start_cell.y;
            int deltaX = currentTown->mapX - start_cell.x;
            int distance = deltaX * deltaX + deltaY * deltaY;
            if (!closestTown || distance < closest) {
                closestTown = currentTown;
                closest = distance;
            }
        }
        if (!closestTown)
            return;
        if (closestTown->occupyingHero >= 0)
            return;
        destinations.push_back(closestTown->get_location());
    }
    pathCell newCell;
    int cost = current_hero->get_spell_level(eSpellTownPortal) == eMasteryExpert
        ? 200 : 300;
    for (unsigned int destinationIndex = 0;
         destinationIndex < destinations.size(); destinationIndex++) {
        newCell = start_cell;
        newCell.x = destinations[destinationIndex].x;
        newCell.y = destinations[destinationIndex].y;
        newCell.z = destinations[destinationIndex].z;
        newCell.town_portal = 1;
        int distance = abs(newCell.z - start_cell.z)
                * (MAP_WIDTH + MAP_HEIGHT) / 2
            + abs(newCell.x - start_cell.x)
            + abs(newCell.y - start_cell.y);
        newCell.adjusted_cost += (distance + 4) * 50;
        PushPoint(start_cell, newCell, 0, cost, maxMobility, 0,
                  start_cell.monster, 0);
    }
}

// Mac retains this helper between check_town_portal and SeedPosition, which
// calls it; inlined in the start-town-negative arm. The older Dreamcast
// build does not give this Complete helper a name.
MAC_ADDRESS(0x163074, 0x12c)
void searchArray::enterStartTrigger(const hero* currentHero,
                                    const pathCell* startCell,
                                    long maxMobility,
                                    type_search_type searchType)
{
    NewmapCell* mapCell = gpGame->get_cell(*startCell);
    if (mapCell->is_trigger
        && (mapCell->type == LITH_ONEWAY_ENTRANCE
            || mapCell->type == LITH_TWOWAY
            || mapCell->type == UNDERGROUND_GATE)) {
        pathCell triggerCell = *startCell;
        triggerCell.m_startAtTrigger = 1;
        triggerCell.adjusted_cost += 50;
        enter_trigger(currentHero, triggerCell, maxMobility, searchType);
    }
}

// E:\gamedcs\search.cpp:621
VA(0x0056b440, 0x8EC)
DC_ADDRESS(0x12c36c, 0x728)
MAC_ADDRESS(0x1631a0, 0xbac)  // exhaustive search.obj order-map
void searchArray::SeedPosition(hero* current_hero, type_point start,
                               type_point target, int maxMobility,
                               bool is_boat,
                               type_search_type search_type,
                               int iCurTempMobility,
                               bool bSeedContinuation)
{
    TSkillMastery iPathfinding =
        current_hero->get_secondary_skill(eSecSkillPathfinding);
    this_turns_movement = iCurTempMobility;
    // Complete snapshots the validity byte directly (`mov dl,[hero+6]`).
    // The native bool accessor returns its bool field without normalization.
    unsigned char was_on_map = current_hero->is_on_map();
    current_hero->restore_cell();

    limit_reached = 0;
    pay_transition_costs = 0;
    can_summon_boat = 0;
    can_cast_teleport = 0;
    can_cast_flight = 0;
    can_cast_water_walk = 0;
    land_movement = current_hero->GetMobility(false);
    sea_movement = current_hero->GetMobility(true);
    flight_level = current_hero->flightLevel;
    water_walk_level = current_hero->waterWalkLevel;

    if (current_hero->IsWieldingArtifact(eArtifactAngelWings))
        flight_level = eMasteryExpert;
    if (current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation))
        water_walk_level = eMasteryExpert;

    unsigned char flying = flight_level > eMasteryInvalid && !is_boat;
    unsigned char waterWalking =
        water_walk_level > eMasteryInvalid && !is_boat;

    if (search_type >= const_AI_search) {
        pay_transition_costs = 1;
        if (search_type == const_AI_search) {
            const int manaReserve = 20;
            if (current_hero->SpellIsAvailable(eSpellDimensionDoor)
                && current_hero->GetManaCost(eSpellDimensionDoor) + manaReserve
                       <= current_hero->mana)
                can_cast_teleport = 1;

            can_summon_boat = check_summon_boat(current_hero);

            if (current_hero->IsWieldingArtifact(eArtifactAngelWings)) {
                can_cast_flight = 1;
            } else {
                can_cast_flight =
                    current_hero->SpellIsAvailable(eSpellFly)
                    && current_hero->GetManaCost(eSpellFly) + manaReserve
                           <= current_hero->mana;
                flight_level = current_hero->get_spell_level(eSpellFly);
            }

            if (current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation)) {
                can_cast_water_walk = 1;
            } else {
                can_cast_water_walk =
                    current_hero->SpellIsAvailable(eSpellWaterWalk)
                    && current_hero->GetManaCost(eSpellWaterWalk) + manaReserve
                           <= current_hero->mana;
                water_walk_level =
                    current_hero->get_spell_level(eSpellWaterWalk);
            }

            if (current_hero->flightLevel > eMasteryInvalid
                && flight_level > current_hero->flightLevel)
                flight_level = current_hero->flightLevel;
            if (current_hero->waterWalkLevel > eMasteryInvalid
                && water_walk_level > current_hero->waterWalkLevel)
                water_walk_level = current_hero->waterWalkLevel;
        }
    }

    if (cellData == NULL)
        Init();

    if (!bSeedContinuation) {
        gpAdvManager->fullySeeded = 0;
        if (search_type == const_normal_search) {
            Clear(water_walk_level > eMasteryInvalid
                      || flight_level > eMasteryInvalid,
                  0, gpGame->GetNumMapLevels());
        } else {
            Clear(water_walk_level > eMasteryInvalid
                      || flight_level > eMasteryInvalid
                      || can_cast_teleport || can_cast_flight
                      || can_cast_water_walk,
                  0, gpGame->GetNumMapLevels());
        }
    }

    gpAdvManager->seedingValid = 1;
    // Both retail builds store 255 in X/Y and -1 in the four-bit Z field.
    type_point monster(NO_MONSTER_COORDINATE, NO_MONSTER_COORDINATE, -1);
    pathCell cell;

    if (!bSeedContinuation) {
        cell.x = start.x;
        cell.y = start.y;
        cell.z = start.z;
        cell.in_boat = is_boat;
        cell.cost = 0;
        cell.danger_value = 0;
        // Dreamcast's older order is flying, move_left, transition flags,
        // then water_walking (lines 727..733). Complete's retail lowering
        // clears bits 4..9 with one 0xfffffc0f mask, then inserts both mode
        // bits before the movement store. With the pinned VC6 compiler, that
        // sequence requires the later revision's contiguous flag group.
        cell.town_portal = 0;
        cell.dimension_door = 0;
        cell.castle_gate = 0;
        cell.m_startAtTrigger = 0;
        cell.flying = flying;
        cell.water_walking = waterWalking;
        cell.move_left = iCurTempMobility;
        cell.can_stop = 1;

        // Complete adds terrain-aware stopping here. Use the canonical
        // Hero.h helpers (checkTerrain=1), which own the private can_land call.
        if (current_hero->IsFlying(true) || current_hero->CanWalkOnWater(true))
            cell.can_stop = 0;

        // Complete inserts the can-land rule before materializing this value;
        // retail keeps the constructor stores on the far side of both calls.
        cell.last_point = type_point(-1, -1, -1);
        cell.adjusted_cost = 0;

        PushPoint(cell, cell, 2, 0, maxMobility, 0, monster, 0);

        if (search_type >= const_AI_enemy_search) {
            int startTown = gpGame->GetTownId(
                cell.x, cell.y, cell.z);
            if (startTown >= 0) {
                enter_town(current_hero, startTown, cell, maxMobility,
                           search_type);
            } else {
                enterStartTrigger(current_hero, &cell, maxMobility, search_type);
            }
        }
        if (search_type == const_AI_search)
            check_town_portal(current_hero, cell, maxMobility);
    }

    pathCell next_cell;
    TTerrainType native_terrain = current_hero->heroArmy.GetNativeTerrain();

    while (queue.size()) {
        cell = queue.back();
        queue.pop_back();
        cell = *get_cell(cell, !cell.can_stop);

        if (queue.size()) {
            next_cell = queue.back();
            if (next_cell == cell
                && next_cell.can_stop == cell.can_stop)
                continue;
        }

        cell.town_portal = 0;
        cell.castle_gate = 0;
        cell.m_startAtTrigger = 0;
        long turnMobility = iCurTempMobility - cell.cost;

        // DC 776/777 and 782/783: each guard is one `if` (row at depth 3)
        // whose `continue` sits one level deeper (unbraced); byte-flat.
        if (cell.bIsTrigger
            && !enter_trigger(current_hero, cell, maxMobility, search_type))
            continue;

        bool adjacentMonster = false;
        if (cell.in_boat
            && gpAdvManager->GetCell(cell)->GroundSet != eTerrainWater)
            continue;

        // DC also calls the three-coordinate GetMapExtra at this site.
        if (!cell.flying && !cell.dimension_door
            && search_type < const_AI_search
            && (GetMapExtra(cell.x,
                            cell.y,
                            cell.z)
                & MAP_EXTRA_MONSTER)
            && cell != start
            && gpAdvManager->FindAdjacentMonster(
                cell, monster, cell.monster))
            adjacentMonster = true;

        TestPossibleDirections(current_hero, cell, turnMobility,
                               maxMobility, adjacentMonster, monster,
                               iPathfinding, search_type, native_terrain);

        // Retail retains separate obscureCell expansions for this exit and
        // the exhausted queue because its loop keeps searchType in EDI (from
        // enter_trigger's argument through TestPossibleDirections) and loads
        // currentHero into ESI for TestPossibleDirections; this exit then
        // passes ESI while the final call reloads [ebp+8]. Ours reads
        // searchType from its home and passes currentHero in ECX, so both
        // calls reload the parameter and VC6 merges them. Six natural guard
        // forms leave VC6 sharing them.
        if (target.is_valid() && get_cell(target, false)->visited) {
            if (was_on_map)
                current_hero->obscure_cell();
            return;
        }
    }

    gpAdvManager->fullySeeded = 1;
    if (was_on_map)
        current_hero->obscure_cell();
}

VA_COMPGEN(0x0056bd30, 0x33, VECTOR_ERASE, pathCell)
