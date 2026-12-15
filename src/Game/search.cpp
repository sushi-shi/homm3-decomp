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
#include "seerhut.h"
#include "terrain.h"

// DC struct.h proves the const-reference comparison operators; their
// canonical definitions live in struct.h.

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
DC_LOC(32, 72)
int searchArray::BuildPath(const hero* current_hero, long limit)
{
    type_point source(current_hero->mapX, current_hero->mapY, current_hero->mapZ);
    type_point dest(current_hero->targetX, current_hero->targetY,
                    current_hero->targetZ);
    bool flying = false;
    pathCell* path_cell;
    int previousCost = 0x30d400;
    result.clear();

    while (dest != source) {
        if (!dest.is_valid()) {
            result.clear();
            break;
        }

        path_cell = get_cell(dest, flying);
        if (path_cell->adjusted_cost > previousCost) {
            result.clear();
            break;
        }
        previousCost = path_cell->adjusted_cost;

        if (*path_cell != dest) {
            result.clear();
            break;
        }
        if (!path_cell->visited) {
            result.clear();
            break;
        }

        if (path_cell->cost <= limit)
            result.push_back(path_cell);

        if (dest == path_cell->last_point) {
            result.clear();
            break;
        }

        dest = path_cell->last_point;
        flying = !path_cell->last_can_stop;
    }

    return result.size();
}

long AI_value_of_event(const hero* current_hero, type_point point);
int AI_resource_cost(const playerData* player, const int* resources);

#ifdef min
#undef min
#endif

// A monster guarding the cell being entered: the pathCell's `monster`
// slot remembers the one already charged for, so a second sighting of the
// same stack costs nothing. The enemy-only search treats any adjacent
// monster as impassable (it returns true at once).
// Mac stores the found monster before loading the barrier value, as retail
// does. Reversing the addition operands and hoisting `value` to function scope
// were byte-flat in VC6 (93.26%, before the GetMapExtra overload below);
// int/long and const variants also emit the same body. Retain the direct
// source order.
// DC calls the three-coordinate GetMapExtra here; using that overload
// restores the full nine-block retail shape without a point-wrapper copy.
// DC search.cpp:113 proves the pathCell reference; retail uses the
// same cell address and the body requires its referent.
VA(0x0056a360, 0x9E)
DC_ADDRESS(0x12b3f0, 0xb6)
MAC_ADDRESS(0x1618b4, 0xe4)  // exhaustive search.obj order-map
OD_ADDRESS(0x659b70, 0xdb)
DC_LOC(113, 32)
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

// Every exit of a lith family (or whirlpool) is seeded from the entry
// cell. The AI first prices the worst monster guarding any exit into the
// shared barrier, then pushes one exit cell per list entry: an enemy hero
// standing on an exit is a target, a friendly one is skipped, and the
// exit must be a live trigger of the entry's own type that is not the
// entry itself. Every exit gets the same extra cost, (count - 1) * 16 for
// whirlpools and * 100 for liths; a whirlpool also lowers the shared
// barrier by 500 per pushed exit, so the penalty grows exit by exit. DC records list and entry_point as references.
// There is no separate count guard outside the for-loop test.
VA(0x0056a400, 0x32F)
DC_ADDRESS(0x12b4a8, 0x34c)
MAC_ADDRESS(0x161998, 0x3e4)  // exhaustive search.obj order-map
DC_LOC(155, 82)
void searchArray::enter_lith(const hero* current_hero,
                             const std::vector<type_point>& list,
                             long cell_type, long excluded,
                             pathCell& entry_point, long limit,
                             type_search_type search_type)
{
    type_point monster;
    long value;
    int count;
    int i;
    NewmapCell* cell;

    if (entry_point.cost > 0
        && check_adjacent_monster(current_hero, entry_point, search_type))
        return;
    count = list.size();
    type_point exit_point;
    long barrierValue = 0;
    if (search_type >= const_AI_search && cell_type != LITH_TWOWAY) {
        for (i = 0; i < count; i++) {
            exit_point = list[i];
            cell = gpGame->worldMap.cell(exit_point.x, exit_point.y,
                                         exit_point.z);
            if (cell->type != cell_type || cell->extraInfo == excluded
                || !cell->is_trigger)
                continue;
            if (!gpAdvManager->FindAdjacentMonster(
                    exit_point, monster, entry_point.monster))
                continue;
            value = AI_value_of_event(current_hero, monster);
            if (value <= -500000000)
                return;
            if (barrierValue > value)
                barrierValue = value;
        }
    }
    pathCell exit_cell = entry_point;
    for (i = 0; i < count; i++) {
        exit_point = list[i];
        cell = gpGame->worldMap.cell(exit_point.x, exit_point.y,
                                     exit_point.z);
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
            gpAdvManager->FindAdjacentMonster(exit_point, monster,
                                              entry_point.monster);
        exit_cell.x = exit_point.x;
        exit_cell.y = exit_point.y;
        exit_cell.z = exit_point.z;
        if (cell_type == WHIRLPOOL) {
            barrierValue -= 500;
            exit_cell.adjusted_cost =
                entry_point.adjusted_cost + (count - 1) * 16;
        } else {
            exit_cell.adjusted_cost =
                entry_point.adjusted_cost + (count - 1) * 100;
        }
        PushPoint(entry_point, exit_cell, entry_point.direction, 0, limit,
                  entry_point.barrier_value + barrierValue, monster,
                  cell->type == HERO);
    }
}

// The x coordinate game::get_underground_gate_exit gives a gate without an
// exit (events.cpp has the same constant).
static const int kNoGateExit = 0xff;

// DC search.cpp:244 proves the pathCell reference.
VA(0x0056a730, 0x111)
DC_ADDRESS(0x12b7f4, 0x10c)
MAC_ADDRESS(0x161d7c, 0x1b8)
DC_LOC(244, 15)
void searchArray::enter_gate(const pathCell& cell, const NewmapCell* map_cell,
                             long limit)
{
    type_point exit_point = gpGame->get_underground_gate_exit(map_cell);
    if (exit_point.x == kNoGateExit)
        return;

    pathCell exit_cell = cell;
    // DC search.cpp:251 names game::get_cell; inlined.
    NewmapCell* exitMapCell = gpGame->get_cell(exit_point);
    exit_cell.x = exit_point.x;
    exit_cell.y = exit_point.y;
    exit_cell.z = exit_point.z;
    PushPoint(cell, exit_cell, cell.direction, 0, limit,
              cell.barrier_value, cell.monster,
              exitMapCell->type == HERO);
}

// Inlined in enter_trigger's boat arm.
DC_ADDRESS(0x12b900, 0x88)
MAC_ADDRESS(0x161f34, 0xf8)
DC_LOC(264, 12)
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
DC_LOC(283, 77)
void searchArray::enter_town(const hero* current_hero, long start_town,
                             const pathCell& path_cell, long limit,
                             type_search_type search_type)
{
    town* thisTown = gpGame->GetTown(start_town);
    if (!gpGame->OnSameTeam(thisTown->playerOwner, current_hero->playerOwner)
        || thisTown->townType != eTownInferno)
        return;
    long barrier_value = 0;
    int gates = 0;
    int* cost = thisTown->get_build_cost_array(EXTRA_1_ID);
    int i;
    int affordable;
    playerData* player = current_hero->get_player();
    int townId;
    if (search_type == const_AI_search) {
        gates = 2;
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (cost[i] > 0) {
                affordable = player->resources[i] / cost[i];
                gates = min(gates, affordable);
                if (!gates)
                    break;
            }
        }
    }
    if (!thisTown->HasBuilding(EXTRA_1_ID, true)) {
        if (!thisTown->can_build(EXTRA_1_ID))
            return;
        if (!gates)
            return;
        barrier_value = -AI_resource_cost(player, cost);
        gates--;
    }
    pathCell new_cell;
    for (i = 0; i < player->numTowns; i++) {
        townId = player->towns[i];
        if (townId == start_town)
            continue;
        thisTown = gpGame->GetTown(townId);
        if (thisTown->townType != eTownInferno
            || thisTown->occupyingHero >= 0)
            continue;
        new_cell = path_cell;
        if (!thisTown->HasBuilding(EXTRA_1_ID, true)) {
            if (!thisTown->can_build(EXTRA_1_ID) || !gates)
                continue;
            new_cell.barrier_value -= AI_resource_cost(player, cost);
        }
        new_cell.x = thisTown->mapX;
        new_cell.y = thisTown->mapY;
        new_cell.z = thisTown->mapZ;
        new_cell.castle_gate = 1;
        PushPoint(path_cell, new_cell, 0, 0, limit,
                  barrier_value + new_cell.barrier_value, new_cell.monster,
                  0);
    }
}

VA(0x0056aad0, 0x68)
DC_ADDRESS(0x12bbc8, 0x74)
MAC_ADDRESS(0x162388, 0x104)
OD_ADDRESS(0x65a680, 0x77)
DC_LOC(367, 18)
bool searchArray::enter_hostile_trigger(const hero* current_hero,
                                              pathCell& cell)
{
    if (cell != cell.monster) {
        long value;
        type_point point = cell;
        value = AI_value_of_event(current_hero, point);
        if (value <= -500000000)
            return false;
        if (value < 0) {
            cell.barrier_value += value;
            cell.monster = cell;
        }
    }
    return true;
}

// E:\gamedcs\search.cpp:393
// THE TRIGGER-CELL DISPATCH: what the search does on landing on an
// object cell, keyed on the object type (retail lowers it as one
// 208-entry jump table over types 8..215, so the arm order below is the
// source's). Returns whether the search keeps expanding past the cell:
// the normal search passes only an own garrison and a border gate whose
// tent was visited and stops at every other trigger; the AI searches price
// and seed the rest (liths, gates and whirlpools return false after
// seeding their exits).

// The border-guard/gate pair shares one arm (the guard first insists on
// the full AI search), the garrison falls into the monster's
// `search_type >= const_AI_search` answer, and the hero arm's identical
// answer is cross-jumped onto it.
// Keep the canonical helper calls: a direct border-mask return and a direct
// GetAIValue call were tried while the body still differed (99.97%) and
// left MAX unchanged.
// DC search.cpp:393 proves the pathCell reference; retail uses the
// same cell address and the body requires its referent.
VA(0x0056ab40, 0x50C)
DC_ADDRESS(0x12bc3c, 0x29e)
MAC_ADDRESS(0x16248c, 0x560)  // exhaustive search.obj order-map
DC_LOC(393, 95)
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
        if (gpGame->GuardFlags[mapCell->objectIndex] & giCurPlayerBit)
            return true;
        return false;
    case BORDER_GATE:
        if (gpGame->GuardFlags[mapCell->objectIndex] & giCurPlayerBit)
            return true;
        return false;
    case QUEST_GUARD: {
        if (search_type < const_AI_search)
            return false;
        type_quest_guard* guard =
            &gpGame->worldMap.m_questGuardList[mapCell->extraInfo];
        if (!guard->get_quest() || guard->get_quest()->hasExpired())
            return false;
        if (!guard->PlayerHasInfo(current_hero->playerOwner))
            return true;
        if (!guard->get_quest()->isSatisfied(const_cast<hero*>(current_hero)))
            return false;
        cell.barrier_value -=
            guard->get_quest()->getAIPaymentValue(current_hero->playerOwner);
        return true;
    }
    case HERO:
        if (gpGame->OnSameTeam(gpGame->heroAllocInfo[mapCell->extraInfo],
                               current_hero->playerOwner))
            return false;
        if (search_type == const_AI_enemy_search)
            return true;
        if (search_type < const_AI_search)
            return false;
        return true;
    case GARRISON: {
        garrison* currentGarrison =
            gpGame->GetGarrison(mapCell->extraInfo);
        if (gpGame->OnSameTeam(currentGarrison->playerOwner,
                               current_hero->playerOwner))
            return true;
        if (search_type < const_AI_search)
            return false;
        return true;
    }
    case MONSTER:
        if (search_type < const_AI_search)
            return false;
        return true;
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
    return akAdvObjectTypeTraits[type].m_stopOnTrigger == 0;
}

// Dreamcast retains this file-static helper as a separate procedure and
// SeedPosition calls it; inlined at the only call site.
DC_ADDRESS(0x12bedc, 0x104)
MAC_ADDRESS(0x1629ec, 0x22c)
DC_LOC(494, 20)
static bool check_summon_boat(const hero* current_hero)
{
    if (!current_hero->can_summon_boat())
        return false;

    type_point point = current_hero->get_location();
    // The /Od SoD 3.1 build declares the counter ahead of new_point. DC has
    // no breakpoint row for source line 502 before the loop (503).
    int i;
    type_point new_point;
    for (i = 0; i < MAP_DIRECTION_COUNT; ++i) {
        new_point.x = point.x + normalDirTable[i].m_x;
        new_point.y = point.y + normalDirTable[i].m_y;
        new_point.z = point.z;
        if (new_point.is_valid()
            && gpGame->get_cell(new_point)->type == BOAT
            && gpGame->get_cell(new_point)->is_trigger)
            return false;
    }
    return true;
}

// DC search.cpp:535 proves the pathCell reference. GetManaCost/get_player/
// get_spell_level have recovered const contracts.
VA(0x0056b050, 0x3E7)
DC_ADDRESS(0x12bfe0, 0x38c)
MAC_ADDRESS(0x162c18, 0x45c)
DC_LOC(535, 74)
void searchArray::check_town_portal(const hero* current_hero,
                                    const pathCell& start_cell,
                                    long maxMobility)
{
    if (!current_hero->SpellIsAvailable(eSpellTownPortal)
        || current_hero->mana < current_hero->GetManaCost(eSpellTownPortal) + 20)
        return;
    if (start_cell.in_boat)
        return;
    std::vector<type_point> destinations;
    int i;
    playerData* player = current_hero->get_player();
    town* currentTown;
    if (current_hero->get_spell_level(eSpellTownPortal) >= eMasteryAdvanced) {
        for (i = 0; i < player->numTowns; i++) {
            currentTown = gpGame->GetTown(player->towns[i]);
            if (currentTown->occupyingHero < 0)
                destinations.push_back(currentTown->get_location());
        }
    } else {
        town* closestTown = NULL;
        int distance;
        long closest = 0;
        for (i = 0; i < player->numTowns; i++) {
            currentTown = gpGame->GetTown(player->towns[i]);
            if (currentTown->mapZ != start_cell.z)
                continue;
            distance = (currentTown->mapX - start_cell.x)
                    * (currentTown->mapX - start_cell.x)
                + (currentTown->mapY - start_cell.y)
                    * (currentTown->mapY - start_cell.y);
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
    pathCell new_cell;
    int cost;
    if (current_hero->get_spell_level(eSpellTownPortal) == eMasteryExpert)
        cost = 200;
    else
        cost = 300;
    for (i = 0; i < destinations.size(); i++) {
        new_cell = start_cell;
        new_cell.x = destinations[i].x;
        new_cell.y = destinations[i].y;
        new_cell.z = destinations[i].z;
        new_cell.town_portal = 1;
        int distance = abs(new_cell.x - start_cell.x)
            + abs(new_cell.y - start_cell.y)
            + abs(new_cell.z - start_cell.z) * (MAP_WIDTH + MAP_HEIGHT) / 2;
        new_cell.adjusted_cost += distance * 50 + 200;
        PushPoint(start_cell, new_cell, 0, cost, maxMobility, 0,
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
    if (!mapCell->is_trigger)
        return;
    if (mapCell->type == LITH_ONEWAY_ENTRANCE
        || mapCell->type == LITH_TWOWAY
        || mapCell->type == UNDERGROUND_GATE) {
        pathCell triggerCell = *startCell;
        triggerCell.m_startAtTrigger = 1;
        triggerCell.adjusted_cost += 50;
        enter_trigger(currentHero, triggerCell, maxMobility, searchType);
    }
}

VA(0x0056b440, 0x8EC)
DC_ADDRESS(0x12c36c, 0x728)
MAC_ADDRESS(0x1631a0, 0xbac)  // exhaustive search.obj order-map
OD_ADDRESS(0x65b470, 0x8fb)
DC_LOC(621, 193)
void searchArray::SeedPosition(hero* current_hero, type_point start,
                               type_point target, int maxMobility,
                               bool is_boat,
                               type_search_type search_type,
                               int iCurTempMobility,
                               bool bSeedContinuation)
{
    long turnMobility;
    bool was_on_map;
    unsigned char flying;
    unsigned char waterWalking;
    TSkillMastery iPathfinding =
        current_hero->get_secondary_skill(eSecSkillPathfinding);
    this_turns_movement = iCurTempMobility;
    // Complete snapshots the validity byte directly (`mov dl,[hero+6]`).
    // The native bool accessor returns its bool field without normalization.
    was_on_map = current_hero->is_on_map();
    current_hero->restore_cell();

    limit_reached = false;
    pay_transition_costs = false;
    can_summon_boat = false;
    can_cast_teleport = false;
    can_cast_flight = false;
    can_cast_water_walk = false;
    land_movement = current_hero->GetMobility(false);
    sea_movement = current_hero->GetMobility(true);
    flight_level = current_hero->flightLevel;
    water_walk_level = current_hero->waterWalkLevel;

    if (current_hero->IsWieldingArtifact(eArtifactAngelWings))
        flight_level = eMasteryExpert;
    if (current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation))
        water_walk_level = eMasteryExpert;

    flying = flight_level > eMasteryInvalid && !is_boat;
    waterWalking =
        water_walk_level > eMasteryInvalid && !is_boat;

    if (search_type >= const_AI_search) {
        pay_transition_costs = true;
        if (search_type == const_AI_search) {
            if (current_hero->SpellIsAvailable(eSpellDimensionDoor)
                && current_hero->GetManaCost(eSpellDimensionDoor) + 20
                       <= current_hero->mana)
                can_cast_teleport = true;

            can_summon_boat = check_summon_boat(current_hero);

            if (current_hero->IsWieldingArtifact(eArtifactAngelWings)) {
                can_cast_flight = true;
            } else {
                can_cast_flight =
                    current_hero->SpellIsAvailable(eSpellFly)
                    && current_hero->GetManaCost(eSpellFly) + 20
                           <= current_hero->mana;
                flight_level = current_hero->get_spell_level(eSpellFly);
            }

            if (current_hero->IsWieldingArtifact(eArtifactBootsOfLevitation)) {
                can_cast_water_walk = true;
            } else {
                can_cast_water_walk =
                    current_hero->SpellIsAvailable(eSpellWaterWalk)
                    && current_hero->GetManaCost(eSpellWaterWalk) + 20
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
    // The /Od SoD 3.1 build passes 255 for all three; the four-bit Z field
    // keeps -1 of it.
    type_point monster(NO_MONSTER_COORDINATE, NO_MONSTER_COORDINATE,
                       NO_MONSTER_COORDINATE);
    pathCell cell;

    if (!bSeedContinuation) {
        cell.x = start.x;
        cell.y = start.y;
        cell.z = start.z;
        cell.in_boat = is_boat;
        cell.cost = 0;
        cell.danger_value = 0;
        // Dreamcast's older order is flying, move_left, transition flags,
        // then water_walking (lines 727..733); the /Od SoD 3.1 build stores
        // the two mode bits first, then the four transition flags in this
        // order. Retail's single 0xfffffc0f mask comes from either.
        cell.flying = flying;
        cell.water_walking = waterWalking;
        cell.dimension_door = 0;
        cell.town_portal = 0;
        cell.castle_gate = 0;
        cell.m_startAtTrigger = 0;
        cell.move_left = iCurTempMobility;
        cell.can_stop = 1;

        // Complete adds terrain-aware stopping here. Use the canonical
        // Hero.h helpers (check_terrain=1), which own the private can_land call.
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

    while (queue.size() > 0) {
        cell = queue.back();
        queue.pop_back();
        cell = *get_cell(cell, !cell.can_stop);

        if (queue.size() > 0) {
            next_cell = queue.back();
            if (next_cell.x == cell.x && next_cell.y == cell.y
                && next_cell.z == cell.z
                && next_cell.can_stop == cell.can_stop)
                continue;
        }

        cell.town_portal = 0;
        cell.castle_gate = 0;
        cell.m_startAtTrigger = 0;
        turnMobility = iCurTempMobility - cell.cost;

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

        // Retail keeps searchType in EDI and currentHero in ESI through this
        // loop, so this exit and the exhausted queue keep separate
        // obscure_cell calls. That register state follows from the queue
        // test above comparing x, y, z and can_stop field by field, as DC
        // line 767 and the /Od SoD 3.1 build do; type_point::operator==
        // there gave 96.34%.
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
