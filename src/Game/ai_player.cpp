#include "era_hooks.h"
#include "era.h"
#include "era_sites.h"
#include "era_creatures.h"
#include "era_troops.h"
#include "era_fate.h"
#include "includes.h"

#include <algorithm>
#include <functional>
#include <math.h>

#include "ai_player.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "ai_combat.h"
#include "ai_tactical.h"
#include "ai_spellvalue.h"
#include "armygrp.h"
#include "castle.h"
#include "creaturetype.h"
#include "exec.h"
#include "findpath.h"
#include "difficulty.h"
#include "game.h"
#include "global.h"
#include "hdoptions.h"
#include "hero.h"
#include "kb.h"
#include "misc.h"
#include "mousemgr.h"
#include "netgame.h"
#include "objnames.h"
#include "original_sort.h"
#include "philai.h"
#include "recruit.h"
#include "remote.h"
#include "soundmgr.h"
#include "terrain.h"
#include "text.h"
#include "town.h"
#include "townmgr_globals.h"
#include "tradpost.h"

float type_AI_player::attack_computer_bonus = 0.5f;
float type_AI_player::attack_human_bonus = 0.5f;

static const float kTargetDestinationScale = 1.5f;
type_AI_player AI_player[kNumPlayers];

const std::bitset<kNumTownTypes>& get_angelic_alliance_alignment_mask();

class type_AI_initializer {
public:
    type_AI_initializer();
};

static type_AI_initializer AI_initializer;

// Destination search leaves a flagged object to the nearer hero.
u8 g_oneUseFlags[ADVENTURE_OBJECT_TRAIT_COUNT];
i32 AI_event_visibility_values[ADVENTURE_OBJECT_TRAIT_COUNT];

static bool can_take_town(const hero* attacking_hero, const town* defending_town)
{
    armyGroup local_army = attacking_hero->heroArmy;
    armyGroup local_defender = defending_town->get_army();
    NewmapCell* cell = gpGame->get_cell(defending_town->get_location());
    type_AI_combat_data attacker(attacking_hero, &local_army, 1.25, NULL,
                                 defending_town, cell);
    type_AI_combat_data defender(NULL, &local_defender, 0.75, attacking_hero, NULL,
                                 cell);
    attacker.simulate_combat(defender);
    return attacker.get_total() > 0;
}

// Each player checks the towns twice with different rules for marking
// attackers.
class type_town_threat_checker {
public:
    type_town_threat_checker(i32 new_player);
    void check_towns();

protected:
    i32 current_player_id;

    void mark_towns(hero* enemy_hero, searchArray* search_array);
    virtual void clear_marks() const;
    virtual bool is_marked(const town* our_town) const;
    virtual void mark_town(town* our_town) const;
};

type_town_threat_checker::type_town_threat_checker(i32 new_player)
{
    current_player_id = new_player;
}

void type_town_threat_checker::check_towns()
{
    i32 playerId;
    i32 heroIndex;
    const playerData* player;
    hero* enemyHero;
    i32 mobility;

    clear_marks();
    for (playerId = 0; playerId < kNumPlayers; ++playerId) {
        if (gpGame->OnSameTeam(playerId, current_player_id))
            continue;
        if (gpGame->playerDead[playerId])
            continue;
        player = &gpGame->player[playerId];
        for (heroIndex = 0; heroIndex < player->numHeroes; ++heroIndex) {
            enemyHero = gpGame->GetHero(player->heroes[heroIndex]);
            mobility = enemyHero->GetMobility() + 800;
            enemyHero->bounty = 0;
            gpSearchArray->SeedPosition(
                enemyHero, enemyHero->get_location(), NO_MAP_LOCATION,
                mobility, enemyHero->flags & hero::HERO_FLAG_IN_BOAT,
                const_AI_enemy_search, mobility, false);
            mark_towns(enemyHero, gpSearchArray);
        }
    }
}

void type_town_threat_checker::clear_marks() const
{
    for (u32 i = 0; i < gpGame->townPool.size(); ++i)
        gpGame->townPool[i].threatening_heroes = 0;
}

void type_town_threat_checker::mark_towns(hero* enemy_hero,
                                         searchArray* search_array)
{
    playerData& player = gpGame->player[current_player_id];

    i32 townIndex;
    pathCell* cell;
    town* ourTown;
    for (townIndex = 0; townIndex < player.numTowns; ++townIndex) {
        ourTown = gpGame->GetTown(player.towns[townIndex]);
        if (is_marked(ourTown))
            continue;
        cell = search_array->get_cell(ourTown->get_location(), false);
        if (!cell->visited)
            continue;
        if (!can_take_town(enemy_hero, ourTown))
            continue;
        enemy_hero->bounty = AI_OBJECTIVE_VALUE / player.numTowns;
        mark_town(ourTown);
    }
}

bool type_town_threat_checker::is_marked(const town* our_town) const
{
    return false;
}

void type_town_threat_checker::mark_town(town* our_town) const
{
    ++our_town->threatening_heroes;
}

class type_garrison_purchaser : public type_town_threat_checker {
public:
    type_garrison_purchaser(i32 new_player);

protected:
    virtual void clear_marks() const;
    virtual bool is_marked(const town* our_town) const;
    virtual void mark_town(town* our_town) const;
};

type_garrison_purchaser::type_garrison_purchaser(i32 new_player)
    : type_town_threat_checker(new_player)
{
}

void type_garrison_purchaser::clear_marks() const
{
}

bool type_garrison_purchaser::is_marked(const town* our_town) const
{
    return false;
}

void type_garrison_purchaser::mark_town(town* our_town) const
{
    type_AI_creature_purchaser purchaser(current_player_id, our_town);
    playerData* player = &gpGame->player[current_player_id];
    bool hasAngelicAlliance = player->hasGivenArtifact(eArtifactAngelicAlliance);
    purchaser.set_subtract_mode(false);
    purchaser.do_purchase(&our_town->get_army(), MORALE_LUCK_LIMIT, NULL,
                          player->resources, true, hasAngelicAlliance);
}

// Truncate the running total to an i32 after each resource.
i32 type_AI_player::get_resource_value(i32* resources) const
{
    i32 value = 0;
    for (i32 resource = 0; resource < NUM_RESOURCES; ++resource)
        value += resource_value[resource] * resources[resource];
    return value;
}

float type_AI_player::get_attack_bonus(i16 player)
{
    if (player < 0)
        return 0.0f;
    if (gpGame->IsHuman(player))
        return attack_human_bonus;
    return attack_computer_bonus;
}

// Estimate supply after two turns and reserve the highest cost of each
// resource across legal buildings. Add the cost of recruiting the three
// most valuable populations and price shortages at the market rate.
void type_AI_player::calculate_demand()
{
    playerData* player = &gpGame->player[team];
    i32 i;
    town* currentTown;
    i32 townIndex;
    i32 building;
    i32* build_cost;
    i32 dwelling;
    type_creature_value creature;

    memset(resource_supply, 0, sizeof(resource_supply));
    memset(resource_demand, 0, sizeof(resource_demand));

    for (i = 0; i < NUM_RESOURCES; i++)
        resource_supply[i] = player->resources[i]
            + 2 * player->ai.turnProductionResource[i];

    for (townIndex = 0; townIndex < player->numTowns; townIndex++) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        const i64 build_mask = currentTown->get_buildable_mask();
        for (building = 0; building < MAX_BUILDING_TYPE; building++) {
            if (build_mask & bitNumber[building]) {
                // Retail bug: The Grail can be in this mask. Its price
                // index is one past the faction's nine special buildings.
                build_cost = currentTown->get_build_cost_array(
                    type_building_id(building));
                for (i = 0; i < NUM_RESOURCES; i++)
                    resource_demand[i] = max(
                        resource_demand[i], build_cost[i]);
            }
        }
    }

    // Replacement dwellings of ERA use the full creature table.
    const i32 count = Era::plugins() ? kNumCreatureAndSiegeWeaponTypes : kNumCreatureTypes;
    std::vector<type_creature_value> creatures(kNumCreatureAndSiegeWeaponTypes);
    for (creature.type = eCreaturePikeman; creature.type < kNumCreatureAndSiegeWeaponTypes;
         creature.type = TCreatureType(creature.type + 1)) {
        creatures[creature.type].type = creature.type;
        creatures[creature.type].amount = 0;
    }

    for (townIndex = 0; townIndex < player->numTowns; townIndex++) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        for (dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; dwelling++) {
            creature.amount = currentTown->population[dwelling];
            if (gpGame->day >= DAY_OF_WEEK_FRIDAY) {
                creature.amount += currentTown->get_growth_rate(dwelling);
            }
            if (creature.amount > 0) {
                creature.type = gDwellingType[currentTown->townType][dwelling];
                if (!Era::unitAvailable(creature.type))
                    continue;
                creatures[creature.type].amount += creature.amount;
            }
        }
    }

    for (creature.type = eCreaturePikeman; creature.type < count;
         creature.type = TCreatureType(creature.type + 1))
        creatures[creature.type].value = creatures[creature.type].amount
            * akCreatureTypeTraits[creature.type].AI_value;

    originalSort(creatures.begin(), creatures.begin() + count,
                 std::greater<type_creature_value>());
    for (i32 valuableCreature = 0;
         valuableCreature < 3 && valuableCreature < count;
         valuableCreature++) {
        creature = creatures[valuableCreature];
        for (i = 0; i < NUM_RESOURCES; i++)
            resource_demand[i] += creature.amount
                * akCreatureTypeTraits[creature.type].cost[i];
    }

    i32 markets = 0;
    for (townIndex = 0; townIndex < player->numTowns; townIndex++) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (currentTown->is_legal_building(MARKETPLACE_ID))
            markets++;
    }
    markets = limit(1, markets, MARKETPLACE_COUNT_LIMIT);
    double efficiency = fTradingPostEfficency[markets];
    double average_value;
    double total_value;

    for (i = 0; i < NUM_RESOURCES; i++) {
        if (resource_demand[i] == 0) {
            average_value = efficiency;
        } else {
            if (resource_demand[i] <= resource_supply[i]) {
                total_value = resource_demand[i];
                total_value += (resource_supply[i]
                    - resource_demand[i]) * efficiency;
                average_value = total_value / resource_supply[i];
            } else {
                average_value = resource_demand[i];
                if (resource_supply[i] > 1)
                    average_value /= resource_supply[i];
                if (average_value > 1.0 / efficiency)
                    average_value = 1.0 / efficiency;
            }
        }
        resource_value[i] = average_value
            * get_market_value(EGameResource(i));
        player->ai.resource_value[i] = resource_value[i];
    }

    // Six resources contribute to the sum. Each addition truncates to
    // an integer and the final divisor is five.
    i32 resourceTotal = 0;
    for (i = 0; i < GOLD; i++)
        resourceTotal = resourceTotal + resource_value[i];
    player->ai.average_resource_value = resourceTotal / 5;
}

void type_AI_player::end_turn()
{
    i16 i;
    playerData* player = &gpGame->player[team];
    gpGame->calculate_production();

    for (i = 0; i < NUM_RESOURCES; i++) {
        reserved_funds[i] -= player->ai.turnProductionResource[i];
        if (reserved_funds[i] < 0)
            reserved_funds[i] = 0;
    }

    type_garrison_purchaser purchaser(team);
    purchaser.check_towns();
    type_town_threat_checker checker(team);
    checker.check_towns();

    purchase_buildings();
    hire_heroes();
    calculate_demand();

    bool hasMarket = false;
    for (i = 0; i < player->numTowns; i++)
        if (gpGame->GetTown(player->towns[i])->HasBuilding(MARKETPLACE_ID, true)) {
            hasMarket = true;
            break;
        }

    if (hasMarket) {
        for (i = 0; i < kNumPlayers; i++) {
            if (gpGame->playerDead[i] || i == team)
                continue;
            if (!gpGame->OnSameTeam(i, team))
                continue;
            if (gpGame->player[i].IsHuman())
                continue;
            make_gift(i);
        }
        for (i = 0; i < kNumPlayers; i++) {
            if (gpGame->playerDead[i] || i == team)
                continue;
            if (!gpGame->OnSameTeam(i, team))
                continue;
            if (!gpGame->player[i].IsHuman())
                continue;
            make_gift(i);
        }
    }

    std::string msg;
    for (i = 0; i < NUM_RESOURCES; i++) {
        if (player->resources[i] < 0) {
            msg += format_string(
                "Warning!  AI player has %i %s.\n",
                player->resources[i],
                gResourceNames[i]);
        }
    }
    if (msg.length() > 0)
        NormalDialog(msg.c_str(), NORMAL_DIALOG_DEFAULT);
}

// Offer allies any surplus above reserves. An AI recipient accepts
// only what it needs. A shortfall can prompt a human ally for supplies.
// The request dialog has a 15-second timeout.
void type_AI_player::make_gift(i32 player_id)
{
    i32 surplus[NUM_RESOURCES];
    i32 i;
    playerData& player = gpGame->player[team];

    for (i = 0; i < NUM_RESOURCES; i++) {
        surplus[i] = resource_supply[i]
            - resource_demand[i];
        if (surplus[i] > 0) {
            surplus[i] = min(
                surplus[i],
                (player.resources[i]
                    - gpGame->player[player_id].resources[i]) / 2);
            if (i == GOLD)
                surplus[i] = min(
                    surplus[i], player.resources[i] - 10000);
            else
                surplus[i] = min(
                    surplus[i], player.resources[i] - 20);

            surplus[i] -= reserved_funds[i];
            if (i == GOLD) {
                if (surplus[i] < 1000)
                    surplus[i] = 0;
            } else if (surplus[i] < 5) {
                surplus[i] = 0;
            }
            // The gift must also be at least five times the ally's stock.
            if (surplus[i] < 5 * gpGame->player[player_id].resources[i])
                surplus[i] = 0;
            surplus[i] = max(surplus[i], 0);
        }
    }

    bool hasSurplus = false;
    for (i = 0; i < NUM_RESOURCES; i++) {
        if (surplus[i] > 0)
            hasSurplus = true;
    }
    if (!hasSurplus)
        return;

    if (!gpGame->player[player_id].IsHuman()) {
        AI_player[player_id].calculate_demand();
        for (i = 0; i < NUM_RESOURCES; i++) {
            surplus[i] = min(
                surplus[i],
                AI_player[player_id].resource_demand[i]
                    - AI_player[player_id].resource_supply[i]);
            if (surplus[i] > 0) {
                gpGame->player[player_id].resources[i] += surplus[i];
                player.resources[i] -= surplus[i];
            }
        }
        return;
    }

    for (i = 0; i < NUM_RESOURCES; i++) {
        if (surplus[i] > 0) {
            gpGame->player[player_id].resources[i] += surplus[i];
            player.resources[i] -= surplus[i];
        }
    }

    if (gpGame->player[player_id].IsHuman()) {
        std::vector<type_dialog_resource> list;
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (surplus[i] > 0) {
                type_dialog_resource resource;
                resource.resource = EGameResource(i);
                resource.qualifier = surplus[i];
                if (gpGame->player[player_id].IsLocalHuman()) {
                    list.push_back(resource);
                } else if (gbRemoteOn) {
                    CGiftMsg msg(giCurPlayer, resource.resource,
                                 resource.qualifier);
                    TransmitRemoteData(&msg, player_id, false, true);
                }
            }
        }

        std::string msg;
        if (gpGame->player[player_id].IsLocalHuman()) {
            msg = format_string(
                (*GameText)[GENERAL_TEXT_GIFT_RECEIVED_FORMAT],
                gColors[team]);
            extended_dialog(msg.c_str(), list);
        }

        list.clear();
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (surplus[i] < 0) {
                type_dialog_resource resource;
                resource.resource = EGameResource(i);
                resource.qualifier = 0;
                if (gpGame->player[player_id].IsLocalHuman()) {
                    list.push_back(resource);
                } else if (gbRemoteOn) {
                    CGiftRequestMsg msg(giCurPlayer, resource.resource);
                    TransmitRemoteData(&msg, player_id, false, true);
                }
            }
        }

        if (gpGame->player[player_id].IsLocalHuman() && list.size() > 0) {
            if (list.size() == 1) {
                msg = format_string(
                    (*GameText)[
                        GENERAL_TEXT_SINGLE_RESOURCE_REQUEST_FORMAT],
                    gColors[team],
                    gResourceNames[list[0].resource]);
            } else {
                msg = format_string(
                    (*GameText)[
                        GENERAL_TEXT_MULTIPLE_RESOURCE_REQUEST_FORMAT],
                    gColors[team]);
            }
            i32 timeout = 0;
            if (g_turnDuration.IsOn())
                timeout = DIALOG_TIMEOUT_MS;
            extended_dialog(msg.c_str(), list, DIALOG_CENTER, DIALOG_CENTER, timeout);
        }
    }
}

static i32 find_magus_hut_value(i32 player_id, bool explore_mode)
{
    type_point point;
    i32 value = 0;
    for (point.z = 0; point.z < gpGame->GetNumMapLevels(); point.z++) {
        for (point.x = 0; point.x < MAP_WIDTH; point.x++) {
            for (point.y = 0; point.y < MAP_HEIGHT; point.y++) {
                NewmapCell* cell = gpGame->get_cell(point);
                if (cell->type == EYE_OF_MAGI && cell->is_trigger)
                    value += AI_value_of_observatory(point, player_id, 10);
            }
        }
    }
    if (explore_mode && value > 0)
        return 1000000;
    return value;
}

void type_AI_player::start_turn()
{
    playerData* player = &gpGame->player[team];
    hero* currentHero;
    town* currentTown;
    i32 i;

    for (i = 0; i < player->numHeroes; i++) {
        currentHero = gpGame->GetHero(player->heroes[i]);
        currentHero->target_is_critical = false;
        currentHero->IsSleeping = 0;
    }

    for (i = 0; i < player->numTowns; i++) {
        currentTown = gpGame->GetTown(player->towns[i]);
        if (currentTown->garrisonHero < 0)
            continue;
        currentHero = gpGame->GetHero(currentTown->garrisonHero);
        currentHero->target_is_critical = false;
        currentHero->IsSleeping = 0;
    }

    gpGame->calculate_production();
    magus_hut_value = find_magus_hut_value(
        team, gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY && player->numTowns > 0);

    type_garrison_purchaser purchaser(team);
    purchaser.check_towns();
    type_town_threat_checker checker(team);
    checker.check_towns();

    calculate_reserve();
    calculate_demand();
    player->guess_grail_location(team);
}

void type_AI_player::reset_magus_hut_value()
{
    magus_hut_value = find_magus_hut_value(team, false);
}

void type_AI_player::calculate_reserve()
{
    i16 townIndex;
    i16 creature;
    playerData* player = &gpGame->player[team];
    i16 townId;
    town* currentTown;
    i32 cost[NUM_RESOURCES];
    i32 total_cost[NUM_RESOURCES];
    i16 dwelling;
    i16 value;
    i16 resource;
    type_creature_value creature_info;
    std::vector<type_creature_value> creatures;

    memset(reserved_funds, 0, sizeof(reserved_funds));

    for (townIndex = 0; townIndex < player->numTowns; townIndex++) {
        townId = player->towns[townIndex];
        currentTown = gpGame->GetTown(townId);
        creatures.clear();

        for (dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; dwelling++) {
            if (currentTown->population[dwelling] > 0) {
                creature_info.type = gDwellingType[currentTown->townType][dwelling];
                value = currentTown->population[dwelling];
                creature_info.amount = value;
#if HOMM3_FIX_BUGS
                creature_info.value = creature_info.amount
                    * akCreatureTypeTraits[creature_info.type].AI_value;
#else
                // Retail bug: The signed short product can rank four
                // Archangels below one Pikeman before the sort key widens.
                value *= akCreatureTypeTraits[creature_info.type].AI_value;
                creature_info.value = value;
#endif
                creatures.push_back(creature_info);
            }
        }

        std::sort(creatures.begin(), creatures.end());
        memset(total_cost, 0, sizeof(total_cost));
        // Reserve the cost of the two most valuable stacks.
#if HOMM3_FIX_BUGS
        const i32 stackCount = static_cast<i32>(creatures.size());
        for (creature = static_cast<i16>(stackCount - 1);
             creature >= 0 && creature >= stackCount - 2;
             creature--) {
#else
        // Retail bug: With only one stack, the unsigned size() - 2
        // wraps and the town reserves nothing.
        for (creature = creatures.size() - 1;
             creature >= 0 && creature >= creatures.size() - 2;
             creature--) {
#endif
            GetMonsterCost(creatures[creature].type, cost);
            for (resource = 0; resource < NUM_RESOURCES; resource++)
                total_cost[resource] += cost[resource]
                    * creatures[creature].amount;
        }

        for (resource = 0; resource < NUM_RESOURCES; resource++) {
            if (total_cost[resource] > reserved_funds[resource])
                reserved_funds[resource] = total_cost[resource];
        }
    }
}

static i32 value_of_dwelling(town* current_town, i16 dwelling, bool* prohibited, i32* extra_cost)
{
    TCreatureType creature = gDwellingType[current_town->townType][dwelling];
    if (prohibited[creature])
        return -1;
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[creature];
    i32 growth = traits.growthRate;
    if (gpGame->day >= DAY_OF_WEEK_FRIDAY) {
        growth *= 2;
        growth += current_town->get_castle_growth_bonus(creature);
    }
    for (i32 i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += growth * traits.cost[i];
    return traits.AI_value * growth;
}

static i32 value_of_dwelling_upgrade(town* current_town, i16 dwelling, i32* extra_cost)
{
    i16 baseDwelling = dwelling - kNumCreatureTypesPerTown;
    TCreatureType creature = gDwellingType[current_town->townType][baseDwelling];
    TCreatureType upgraded = gDwellingType[current_town->townType][dwelling];
    i32 value;
    i32 i;
    i32 amount = current_town->population[baseDwelling];
    if (gpGame->day >= DAY_OF_WEEK_FRIDAY)
        amount += current_town->get_growth_rate(baseDwelling);
    const TCreatureTypeTraits& baseTraits = akCreatureTypeTraits[creature];
    const TCreatureTypeTraits& upgradedTraits = akCreatureTypeTraits[upgraded];
    for (i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += amount * (upgradedTraits.cost[i]
                                   - baseTraits.cost[i]);
    value = upgradedTraits.AI_value - baseTraits.AI_value;
    return value * amount;
}

static i32 sum_player_dwellings(i32 player_id)
{
    i32 townIndex;
    i32 value = 0;
    playerData* player = &gpGame->player[player_id];
    town* currentTown;
    TCreatureType creature;
    i32 growth;
    i32 dwelling;
    for (townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        for (dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; ++dwelling) {
            growth = currentTown->get_growth_rate(dwelling);
            if (growth > 0) {
                creature = gDwellingType[currentTown->townType][dwelling];
                value += akCreatureTypeTraits[creature].AI_value * growth;
            }
        }
    }
    return value;
}

static void fill_prohibited_array(playerData* player, bool* prohibited)
{
    town* currentTown;
    i16 i;
    i16 townId;
    i16 dwelling;
    TCreatureType creature;
    i16 resource;
    i32 resources[NUM_RESOURCES];
    i32 income[NUM_RESOURCES];
    i16 growth;

    for (i = 0; i < NUM_RESOURCES; ++i)
        income[i] = player->ai.turnProductionResource[i] * DAYS_PER_WEEK;

    for (i = 0; i < player->numTowns; ++i) {
        townId = player->towns[i];
        currentTown = gpGame->GetTown(townId);
        for (dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; ++dwelling) {
            growth = currentTown->get_growth_rate(dwelling);
            if (growth > 0) {
                creature = gDwellingType[currentTown->townType][dwelling];
                GetMonsterCost(creature, resources);
                for (resource = 0; resource < NUM_RESOURCES; ++resource) {
                    income[resource] -= growth * resources[resource];
                }
            }
        }
    }

    i32 ownStrength = 0;
    i32 human_strength = 0;
    if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY) {
        if (!gpGame->is_human_ally(giCurPlayer)) {
            for (i = 0; i < kNumPlayers; ++i) {
                if (!gpGame->playerDead[i]
                    && gpGame->IsHuman(i)) {
                    human_strength = max(human_strength, sum_player_dwellings(i));
                }
            }

            ownStrength = sum_player_dwellings(giCurPlayer);
        }
    }

    for (creature = eCreaturePikeman; creature < kNumCreatureAndSiegeWeaponTypes;
         creature = TCreatureType(creature + 1)) {
        prohibited[creature] = !Era::unitAvailable(creature);
        if (prohibited[creature])
            continue;
        GetMonsterCost(creature, resources);
        for (i = 0; i < GOLD; ++i) {
            if (resources[i] > 0 && income[i] <= 0)
                prohibited[creature] = true;
        }

        if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY) {
            if (!gpGame->is_human_ally(giCurPlayer)) {
                if (akCreatureTypeTraits[creature].level == kNumCreatureLevels - 1)
                    prohibited[creature] = true;
                if (akCreatureTypeTraits[creature].growthRate
                            * akCreatureTypeTraits[creature].AI_value
                        + ownStrength
                        > human_strength) {
                    prohibited[creature] = true;
                }
            }
        }
    }
}

static i32 value_of_castle_upgrade(town* current_town, i32* extra_cost)
{
    i16 dwelling;
    i32 value = 0;
    i32 i;
    const VictoryConditionStruct& victory =
        gpGame->sMapHeader.m_victoryCondition;
    TCreatureType creature;
    const TCreatureTypeTraits* traits;

    const bool upgradeTarget = victory.Type == eVCUpgradeTown
        && victory.TownX == current_town->mapX
        && victory.TownY == current_town->mapY
        && victory.TownZ == current_town->mapZ;
    if (upgradeTarget
        && !current_town->HasBuilding(CASTLE_FORT_ID + victory.CastleLevel, true))
        value += AI_OBJECTIVE_VALUE;
    // Only the last three days of the week count the extra growth.
    if (gpGame->day < DAY_OF_WEEK_FRIDAY)
        return value;
    for (dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; ++dwelling) {
        if (current_town->get_growth_rate(dwelling) > 0) {
            creature = gDwellingType[current_town->townType][dwelling];
            traits = akCreatureTypeTraits + creature;
            for (i = 0; i < NUM_RESOURCES; ++i)
                extra_cost[i] += traits->cost[i];
            value += akCreatureTypeTraits[creature].AI_value;
        }
    }
    return value;
}

static i32 value_of_silo(town* current_town, playerData* player)
{
    i32* income = current_town->get_silo_income();
    return DAYS_PER_WEEK * AI_resource_cost(player, income);
}

static i32 value_of_horde(town* current_town, type_building_id building, bool* prohibited, i32* extra_cost)
{
    type_horde_effect* horde = current_town->get_horde_effect(building);
    // This test never rejects anything. The callers only pass the two horde
    // buildings, and both always have an effect.
    if (horde < static_cast<type_horde_effect*>(0))
        return -1;
    if (prohibited[horde->creature])
        return -1;
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[horde->creature];
    for (i32 i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += horde->bonus * traits.cost[i];
    return horde->bonus * traits.AI_value;
}

static i32 value_of_horde_upgrade(town* current_town, type_building_id building, bool* prohibited, i32* extra_cost)
{
    type_horde_effect* horde = current_town->get_horde_effect(building);
    if (!horde)
        return -1;
    if (current_town->HasBuilding(building - 1, false))
        return -1;
    if (prohibited[horde->creature])
        return -1;
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[horde->creature];
    for (i32 i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += traits.cost[i] * horde->bonus;
    return horde->bonus * traits.AI_value;
}

static i32 value_of_hall(town* current_town, type_building_id building)
{
    i32 value = 0;
    if (current_town->threatening_heroes > 0)
        return -1;
    const VictoryConditionStruct& victory =
        gpGame->sMapHeader.m_victoryCondition;
    const bool upgradeTarget = victory.Type == eVCUpgradeTown
        && victory.TownX == current_town->mapX
        && victory.TownY == current_town->mapY
        && victory.TownZ == current_town->mapZ;
    if (upgradeTarget && building >= victory.HallLevel + HALL_TOWN_ID)
        value += AI_OBJECTIVE_VALUE;
    playerData* player = &gpGame->player[current_town->playerOwner];
    switch (building) {
    case HALL_VILLAGE_ID:
        return static_cast<i32>(
            value + 3500.0 * player->ai.resource_value[GOLD]);
    case HALL_TOWN_ID:
        return static_cast<i32>(
            value + 3500.0 * player->ai.resource_value[GOLD]);
    case HALL_CITY_ID:
        return static_cast<i32>(
            value + 7000.0 * player->ai.resource_value[GOLD]);
    case HALL_CAPITOL_ID:
        return static_cast<i32>(
            value + 14000.0 * player->ai.resource_value[GOLD]);
    default:
        return value;
    }
}

// Score a building and add the recruiting costs of any extra growth.
// The caller has already checked legality and ownership. A score of -1
// rules the building out for this turn.
static i32 value_of_building(town* current_town, type_building_id building,
                            bool* prohibited_creatures,
                            i32* extra_cost)
{
    i32 value = 0;
    playerData* player = &gpGame->player[current_town->playerOwner];
    switch (building) {
    case CASTLE_CITADEL_ID:
    case CASTLE_CASTLE_ID:
        value = value_of_castle_upgrade(current_town, extra_cost);
        break;
    case HALL_VILLAGE_ID:
    case HALL_TOWN_ID:
    case HALL_CITY_ID:
    case HALL_CAPITOL_ID:
        value = value_of_hall(current_town, building);
        break;
    case MARKETPLACE_SILO_ID:
        if (current_town->threatening_heroes)
            value = -1;
        else
            value = value_of_silo(current_town, player);
        break;
    case HORDE_ID:
    case HORDE_2_ID:
        if (current_town->threatening_heroes)
            value = -1;
        else
            value = value_of_horde(current_town, building,
                                   prohibited_creatures, extra_cost);
        break;
    case HORDE_UPG_ID:
    case HORDE_2_UPG_ID:
        if (current_town->threatening_heroes)
            value = -1;
        else
            value = value_of_horde_upgrade(current_town, building,
                                           prohibited_creatures, extra_cost);
        break;
    case DWELLING_0_ID:
    case DWELLING_1_ID:
    case DWELLING_2_ID:
    case DWELLING_3_ID:
    case DWELLING_4_ID:
    case DWELLING_5_ID:
    case DWELLING_6_ID:
        if (current_town->threatening_heroes)
            value = -1;
        else
            value = value_of_dwelling(current_town, building - DWELLING_0_ID,
                                      prohibited_creatures, extra_cost);
        break;
    case DWELLING_0_UPG_ID:
    case DWELLING_1_UPG_ID:
    case DWELLING_2_UPG_ID:
    case DWELLING_3_UPG_ID:
    case DWELLING_4_UPG_ID:
    case DWELLING_5_UPG_ID:
    case DWELLING_6_UPG_ID:
        if (current_town->threatening_heroes)
            value = -1;
        else
            value = value_of_dwelling_upgrade(current_town,
                                              building - DWELLING_0_ID,
                                              extra_cost);
        break;
    default:
        switch (current_town->townType) {
        case eTownRampart:
            if (building == const_treasury) {
                if (gpGame->day != DAY_OF_WEEK_SUNDAY)
                    return 0;
                return static_cast<i32>(
                    player->resources[GOLD]
                    * player->ai.resource_value[GOLD] / 10.0);
            } else if (building == const_mystic_garden) {
                return 2 * player->ai.average_resource_value;
            }
            break;
        case eTownTower:
            if (building == const_watchtower)
                return 100;
            break;
        case eTownStronghold:
            if (building == const_escape_tunnel
                && current_town->threatening_heroes
                && current_town->garrisonHero >= 0)
                return 5000;
            break;
        case eTownNecropolis:
            if (building == const_necromancy_amplifier) {
                value = 0;
                for (i32 i = 0; i < player->numHeroes; ++i) {
                    // Retail bug: this counts the heroes of the Necromancer
                    // class, not those with the Necromancy skill. Death
                    // Knights are left out.
                    if (gpGame->GetHero(player->heroes[i])->hero_class
                        == eClassNecromancer)
                        value += 1000;
                }
                return value;
            } else if (building == const_shroud_generator) {
                return 10;
            }
            break;
        case eTownFortress:
            if ((building == const_blood_obelisk || building == const_glyphs_of_fear)
                && current_town->threatening_heroes)
                return current_town->get_army().get_AI_value() / 20;
            break;
        }
        return 0;
    }
    return value;
}

// Include the building and every unmet prerequisite. Retry the scan
// from zero whenever a new building adds requirements. An illegal
// prerequisite rules out the entire chain.
static i64 get_requirements(const town* current_town,
                               type_building_id building)
{
    // Each arrow points to a prerequisite.
    //
    //       +-> B -+
    //     A |      +-> D    D appears in both branches. Its bit
    //       +-> C -+        enters the cost and score only once.
    i64 prerequisites = bitNumber[building];
    i64 requirements = 0;
    while (building < MAX_BUILDING_TYPE) {
        if (prerequisites & bitNumber[building]) {
            if (!current_town->is_legal_building(building))
                return 0;
            requirements |= bitNumber[building];
            prerequisites |= gHierarchyMask[current_town->townType][building];
            prerequisites &= ~current_town->get_building_mask();
            prerequisites &= ~requirements;
            building = MAGE_GUILD_ID;
        } else {
            building = static_cast<type_building_id>(building + 1);
        }
    }
    return requirements;
}

static void get_full_cost(const town* current_town, i32* result,
                        i64 requirements)
{
    for (type_building_id building = MAGE_GUILD_ID;
         building < MAX_BUILDING_TYPE;
         building = static_cast<type_building_id>(building + 1)) {
        if (requirements & bitNumber[building]) {
            i32* costs = current_town->get_build_cost_array(building);
            for (i32 i = 0; i < NUM_RESOURCES; ++i)
                result[i] += costs[i];
        }
    }
}

i32 type_AI_player::get_total_value(i32 basic_value, i32* cost)
{
    i32 i;
    bool tradeNeeded = false;
    playerData* player = &gpGame->player[team];
    for (i = 0; i < NUM_RESOURCES; i++) {
        if (cost[i] > player->resources[i]
            && player->ai.turnProductionResource[i] == 0)
            tradeNeeded = true;
    }

    if (tradeNeeded) {
        i32 supply[NUM_RESOURCES];
        std::vector<i32> trade_qty;
        if (!check_trade_supply(cost, 1, supply, trade_qty))
            return -1;
        if (!can_trade_resources(cost, supply, trade_qty))
            return -1;
    }

    return basic_value * 1000 / get_resource_value(cost);
}

static void mark_values(i32* full_value, i32 total_value,
                       i64 requirements)
{
    for (type_building_id building = MAGE_GUILD_ID;
         building < MAX_BUILDING_TYPE;
         building = static_cast<type_building_id>(building + 1)) {
        if (requirements & bitNumber[building])
            full_value[building] += total_value;
    }
}

// Record the first quantity that would exceed the stock of each resource, then
// cap the tradeable surplus by expected demand and the reserve.
bool type_AI_player::check_trade_supply(const i32* cost, i32 number,
                                      i32* supply,
                                      std::vector<i32>& trade_qty)
{
    i32 resource;
    bool trade_needed = false;
    bool supplyAvailable = false;
    i32 reserve;
    i32 limit;
    playerData* player = &gpGame->player[team];

    trade_qty.push_back(number);
    for (resource = 0; resource < NUM_RESOURCES; ++resource) {
        supply[resource] =
            player->resources[resource] - cost[resource] * number;
        if (supply[resource] < 0 && cost[resource] > 0) {
            trade_needed = true;
            limit = player->resources[resource] / cost[resource] + 1;
            trade_qty.push_back(limit);
        } else {
            if (reserved_funds[resource] < 20)
                reserve = 20;
            else
                reserve = reserved_funds[resource];
            supply[resource] -= reserve;

            if (supply[resource]
                > resource_supply[resource] - resource_demand[resource])
                supply[resource] =
                    resource_supply[resource] - resource_demand[resource];
            if (supply[resource] <= 0)
                supply[resource] = 0;
            else
                supplyAvailable = true;
        }
    }

    if (!trade_needed || !supplyAvailable)
        return false;

    std::sort(trade_qty.begin(), trade_qty.end());
    for (i32 i = trade_qty.size() - 1; i >= 1; --i) {
        if (trade_qty[i] == trade_qty[i - 1])
            trade_qty.erase(trade_qty.begin() + i);
    }
    return true;
}

void type_AI_player::trade_resources(const i32 cost[], i32 number)
{
    i32 supply[NUM_RESOURCES];
    std::vector<i32> trade_qty;
    if (!check_trade_supply(cost, number, supply, trade_qty))
        return;
    if (!can_trade_resources(cost, supply, trade_qty))
        return;
    if (build_markets(supply)) {
        trade_qty.clear();
        if (!check_trade_supply(cost, number, supply, trade_qty))
            return;
        if (!can_trade_resources(cost, supply, trade_qty))
            return;
    }
    do_resource_trade(supply);
}

bool type_AI_player::can_trade_resources(const i32* cost, i32* supply,
                                       std::vector<i32>& trade_qty)
{
    i32 markets = 0;
    town* currentTown;
    bool canBuildMarket = false;
    i32 j;
    playerData* player = &gpGame->player[team];
    if (supply[WOOD] >= 0
        && player->ai.turnProductionResource[WOOD] > 0)
        canBuildMarket = true;

    for (j = 0; j < player->numTowns; ++j) {
        currentTown = gpGame->GetTown(player->towns[j]);
        if (currentTown->HasBuilding(MARKETPLACE_ID, true))
            ++markets;
        else if (canBuildMarket) {
            if (currentTown->can_build(MARKETPLACE_ID))
                ++markets;
        }
    }

    markets = min(markets, MARKETPLACE_COUNT_LIMIT);
    if (markets == 0)
        return false;
    i32 market_value = 0;
    double efficiency = fTradingPostEfficency[markets];
    i32 i;
    i32 on_hand;
    i32 required;
    i32 value;

    // Eight recruits at 2 wood and 3 ore each, with 6 wood and 15 ore.
    // Price each shortage at market value. Between columns, each extra
    // recruit needs the same trade until the next resource runs short.
    //
    //     trade_qty          4       6       8
    //     wood short         2       6      10
    //     ore short          0       3       9
    std::vector<i32> base_cost;
    std::vector<i32> unit_cost;
    base_cost.insert(base_cost.begin(), trade_qty.size(), 0);
    unit_cost.insert(unit_cost.begin(), trade_qty.size(), 0);

    for (i = 0; i < NUM_RESOURCES; ++i) {
        if (supply[i] > 0) {
            market_value += supply[i] * get_market_value(EGameResource(i))
                * efficiency;
            continue;
        }
        if (supply[i] == 0)
            continue;
        on_hand = player->resources[i];
        value = get_market_value(EGameResource(i));
        for (j = 0; j < trade_qty.size(); ++j) {
            required = cost[i] * trade_qty[j];
            if (required > on_hand) {
                base_cost[j] += (required - on_hand) * value;
                unit_cost[j] += cost[i] * value;
            }
        }
    }

    for (j = base_cost.size() - 1; j >= 0; --j) {
        if (base_cost[j] <= market_value)
            break;
    }
    if (j < 0)
        return false;

    if (j == trade_qty.size() - 1)
        return true;

    i32 qty = trade_qty[j];
    if (j + 1 < trade_qty.size()
        && trade_qty[j] + 1 < trade_qty[j + 1]) {
        qty += (market_value - base_cost[j]) / unit_cost[j];
        if (qty >= trade_qty[j + 1])
            qty = trade_qty[j + 1] - 1;
    }

    i32 remaining = trade_qty.back() - qty;
    for (i = 0; i < NUM_RESOURCES; ++i) {
        if (supply[i] < 0) {
            supply[i] += remaining * cost[i];
            if (supply[i] > 0)
                supply[i] = 0;
        }
    }
    return true;
}

bool type_AI_player::build_markets(i32 supply[])
{
    i32 townIndex;
    playerData* player = &gpGame->player[team];
    town* currentTown;
    bool built = false;
    if (supply[WOOD] < 0 || player->ai.turnProductionResource[WOOD] <= 0)
        return false;
    for (townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (!currentTown->HasBuilding(MARKETPLACE_ID, true)) {
            if (!currentTown->can_build(MARKETPLACE_ID))
                continue;
            if (!CanBuy(currentTown, MARKETPLACE_ID))
                return built;
            currentTown->buy_building(MARKETPLACE_ID);
            built = true;
        }
    }
    return built;
}

void type_AI_player::do_resource_trade(i32* supply)
{
    i32 source;
    i32 dest;
    i32 townIndex;
    i32 markets = 0;
    playerData* player = &gpGame->player[team];
    town* currentTown;
    double efficiency;
    double trade_ratio;
    i32 traded;
    i32 limit;
    for (townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (currentTown->HasBuilding(MARKETPLACE_ID, true))
            ++markets;
    }

    markets = min(markets, MARKETPLACE_COUNT_LIMIT);
    if (markets == 0)
        return;

    efficiency = fTradingPostEfficency[markets];
    for (source = 0; source < NUM_RESOURCES; ++source) {
        if (supply[source] <= 0)
            continue;
        for (dest = 0; dest < NUM_RESOURCES; ++dest) {
            if (supply[dest] >= 0)
                continue;
            trade_ratio = get_trade_ratio(static_cast<EGameResource>(source),
                                          static_cast<EGameResource>(dest),
                                          efficiency);
            traded = static_cast<i32>(-supply[dest] * trade_ratio + 0.99999);
            limit = static_cast<i32>(
                static_cast<i32>(supply[source] / trade_ratio) * trade_ratio);
            if (traded > limit)
                traded = limit;
            supply[source] -= traded;
            player->resources[source] -= traded;
            traded = static_cast<i32>(traded / trade_ratio);
            supply[dest] += traded;
            player->resources[dest] += traded;
            if (supply[dest] > 0)
                supply[dest] = 0;
            if (supply[source] <= 0)
                break;
        }
    }
    calculate_demand();
}

// Score every candidate and credit its full score to each prerequisite.
// Buy the best building available this turn across all towns.
bool type_AI_player::purchase_building(
    bool* prohibited_creatures)
{
    i16 i;
    i16 townId;
    town* currentTown;
    i32 best_value = 0;
    town* bestTown = NULL;
    i32 building;
    i32 bestBuilding = MAX_BUILDING_TYPE;
    playerData* player = &gpGame->player[team];
    i64 build_mask;
    i32 extra_costs[MAX_BUILDING_TYPE][NUM_RESOURCES];
    i32 basic_value[MAX_BUILDING_TYPE];
    i32 full_value[MAX_BUILDING_TYPE];
    i64 requirements;
    i32 totalValue;
    i32 cost[NUM_RESOURCES];

    for (i = 0; i < player->numTowns; ++i) {
        townId = player->towns[i];
        currentTown = gpGame->GetTown(townId);
        build_mask = currentTown->get_buildable_mask();
        if (!gpGame->TownAlreadyBuiltOn(currentTown->id)) {
            memset(extra_costs, 0, sizeof(extra_costs));
            for (building = 0; building < MAX_BUILDING_TYPE; ++building) {
                if (!currentTown->is_legal_building(static_cast<type_building_id>(building))
                    || currentTown->HasBuilding(building, true)
                    || building == HOLY_GRAIL_ID) {
                    basic_value[building] = -1;
                } else {
                    basic_value[building] = value_of_building(
                        currentTown, static_cast<type_building_id>(building),
                        prohibited_creatures, extra_costs[building]);
                }
            }

            memset(full_value, 0, sizeof(full_value));
            for (building = 0; building < MAX_BUILDING_TYPE; ++building) {
                if (basic_value[building] <= 0)
                    continue;
                requirements = get_requirements(
                    currentTown, static_cast<type_building_id>(building));
                if (requirements == 0)
                    continue;
                get_full_cost(currentTown, extra_costs[building],
                              requirements);
                totalValue = get_total_value(basic_value[building],
                                             extra_costs[building]);
                if (totalValue < 0)
                    continue;
                mark_values(full_value, totalValue, requirements);
            }

            for (building = 0; building < MAX_BUILDING_TYPE; ++building) {
                if ((build_mask & bitNumber[building])
                    && full_value[building] > best_value) {
                    best_value = full_value[building];
                    bestTown = currentTown;
                    bestBuilding = building;
                }
            }
        }
    }

    if (!bestTown)
        return false;

    bestTown->get_build_cost(static_cast<type_building_id>(bestBuilding), cost);
    trade_resources(cost, 1);
    if (gpGame->TownAlreadyBuiltOn(bestTown->id))
        return false;
    if (bestBuilding >= HALL_VILLAGE_ID
        && bestBuilding <= MARKETPLACE_SILO_ID) {
        if (!CanBuy(bestTown, bestBuilding))
            return false;
    } else {
        for (i = 0; i < NUM_RESOURCES; ++i) {
            if (cost[i] + reserved_funds[i] > player->resources[i])
                return false;
        }
    }
    if (!bestTown->buy_building(static_cast<type_building_id>(bestBuilding)))
        return false;
    calculate_demand();
    return true;
}

// The scarcest required resource limits the number of recruits.
static i32 MaxBuyableCreatures(
    const i32* funds, TCreatureType type, i32 limit)
{
    i32 affordable;
    i32 resources[NUM_RESOURCES];
    GetMonsterCost(type, resources);
    for (i32 resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (resources[resource] > 0) {
            if (funds[resource] > 0)
                affordable = funds[resource] / resources[resource];
            else
                affordable = 0;
            if (affordable < limit)
                limit = affordable;
        }
    }
    return limit;
}

void type_AI_player::purchase_buildings()
{
    bool prohibited_creatures[kNumCreatureAndSiegeWeaponTypes];
    fill_prohibited_array(&gpGame->player[team], prohibited_creatures);
    while (purchase_building(prohibited_creatures)) {
    }
}

// Price each buildable dwelling with the resources left over after
// construction. Keep the best affordable purchase.
void type_AI_player::buy_creatures(hero* current_hero, town* current_town)
{
    Era::Troops::Trade ranks(current_town->get_army(), &current_hero->heroArmy);
    playerData* player = &gpGame->player[team];
    type_AI_creature_purchaser purchaser(current_hero->playerOwner, current_town);

    hero* garrisonHero = NULL;
    if (current_town->garrisonHero > eHeroNone)
        garrisonHero = gpGame->GetHero(current_town->garrisonHero);

    bool alliance = gpGame->player[current_hero->playerOwner]
        .hasGivenArtifact(eArtifactAngelicAlliance);
    purchaser.do_swap(current_hero, &current_town->get_army(),
                     garrisonHero, alliance);

    purchaser.set_subtract_mode(false);
    purchaser.do_purchase(&current_hero->heroArmy,
                          current_hero->GetMorale(NULL, false, true),
                          &current_town->get_army(), player->resources,
                          true, alliance);

    if (gpGame->TownAlreadyBuiltOn(current_town->id) ||
        (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY && !gpGame->is_human_ally(giCurPlayer))) {
        ranks.commit();
        return;
    }
    i64 build_mask;
    i32 value;
    i32 bestValue = 0;
    i32 building;
    type_building_id best_building;
    TCreatureType creature;
    i32* cost;
    bool affordable;
    i16 resource;
    i16 amount;
    i32 funds[NUM_RESOURCES];
    i16 morale;
    const TCreatureTypeTraits* traits;
    build_mask = current_town->get_buildable_mask();
    morale = current_hero->GetMorale(NULL, false, true);
    for (building = DWELLING_0_ID;
         building <= DWELLING_6_ID; building++) {
        if (build_mask & bitNumber[building]) {
            creature = gDwellingType[current_town->townType][building - DWELLING_0_ID];
            traits = &akCreatureTypeTraits[creature];
            cost = current_town->get_build_cost_array(
                static_cast<type_building_id>(building));
            affordable = true;
            for (resource = 0; resource < NUM_RESOURCES; ++resource) {
                funds[resource] = player->resources[resource] - cost[resource];
                if (funds[resource] < 0)
                    affordable = false;
            }
            if (affordable) {
                amount = traits->growthRate;
                purchaser.set(creature, &amount);
                value = purchaser.get_purchase_value(
                    &current_hero->heroArmy, morale,
                    &current_town->get_army(),
                    funds, alliance);
                if (value > bestValue) {
                    bestValue = value;
                    best_building = static_cast<type_building_id>(building);
                }
            }
        }
    }
    if (bestValue > 0) {
        cost =
            current_town->get_build_cost_array(best_building);
        current_town->BuildBuilding(best_building, true, true);
        for (resource = 0; resource < NUM_RESOURCES; ++resource)
            player->resources[resource] -= cost[resource];
        Era::constructed(*current_town, best_building);
        purchaser.set(current_town);
        purchaser.do_purchase(&current_hero->heroArmy, morale,
                              &current_town->get_army(), player->resources,
                              true, alliance);
    }
    ranks.commit();
}

void type_AI_player::buy_mage_guild(hero* current_hero, town* current_town)
{
    i32 level = current_town->mageLevel;
    i32 building = level;
    i32 townIndex;
    town* otherTown;
    playerData* player;

    if (level >= MAGE_GUILD_LEVELS)
        return;
    if (level >= current_hero->SSLevel[eSecSkillWisdom]
                   + MAX_SPELL_LEVEL_WITHOUT_WISDOM)
        return;
    if (!current_town->can_build(building))
        return;

    if (current_hero->GetPrimarySkill(ePriSkillPower) < 3
        || current_hero->GetPrimarySkill(ePriSkillKnowledge) < 3) {
        if (level > 0)
            return;
        if (current_hero->SpellIsAvailable(eSpellCure)
            || current_hero->SpellIsAvailable(eSpellDispel))
            return;
    }

    if (level > 0
        || resource_supply[WOOD] < resource_demand[WOOD]
        || resource_supply[ORE] < resource_demand[ORE]) {
        player = &gpGame->player[team];
        for (townIndex = 0; townIndex < player->numTowns; ++townIndex) {
            otherTown = gpGame->GetTown(player->towns[townIndex]);
            if (otherTown->mageLevel > level
                && otherTown->mageLevel < current_hero->SSLevel[eSecSkillWisdom]
                                              + MAX_SPELL_LEVEL_WITHOUT_WISDOM
                && otherTown->can_build(otherTown->mageLevel))
                return;
        }
    }

    i32 cost[NUM_RESOURCES];
    current_town->get_build_cost(type_building_id(building), cost);
    trade_resources(cost, 1);
    if (!CanBuy(current_town, building))
        return;
    if (gpGame->TownAlreadyBuiltOn(current_town->id))
        return;
    current_town->buy_building(type_building_id(building));
}

// Other parts of the computer's decisions add their own values to this one.
static i32 limit_troop_value(ai_troop_value_t value)
{
#if HOMM3_FIX_BUGS
    const i32 MAX_TROOP_VALUE = 0x3fffffff;
    if (value > MAX_TROOP_VALUE)
        return MAX_TROOP_VALUE;
#endif
    return static_cast<i32>(value);
}

static void move_creatures(armyGroup* army, TCreatureType type,
                           ai_troop_count_t amount)
{
    ai_troop_value_t value;
    ai_troop_value_t weakestValue;
    i16 weakestSlot;
    i16 candidate;
    const TCreatureTypeTraits* traits;
    TCreatureType creature;

    if (!army)
        return;
    if (army->Add(type, amount))
        return;
    weakestSlot = -1;
    weakestValue = -static_cast<ai_troop_value_t>(amount)
        * akCreatureTypeTraits[type].AI_value;
    for (candidate = 0;
         candidate < armyGroup::ARMY_GROUP_SLOT_COUNT; ++candidate) {
        creature = army->armies[candidate];
        traits = &akCreatureTypeTraits[creature];
        value = -static_cast<ai_troop_value_t>(traits->AI_value)
            * army->numTroops[candidate];
        if (value > weakestValue) {
            weakestValue = value;
            weakestSlot = candidate;
        }
    }
    if (weakestSlot < 0)
        return;
    army->Dismiss(weakestSlot);
    army->Add(type, amount, weakestSlot);
}

type_AI_creature_swapper::type_AI_creature_swapper()
{
    army = NULL;
    adjacent_army = NULL;
    morale = 0;
    alignment_count = 0;
    army_value_increase = 0;
}

TTownType type_AI_creature_swapper::normalizeAlignment(TTownType alignment) const
{
    if (m_hasAngelicAlliance) {
        const std::bitset<kNumTownTypes>& alliedAlignments =
            get_angelic_alliance_alignment_mask();
        // WoG takes neutral creatures for troops of the Castle, which the
        // Alliance joins (0x42C77F, 0x42C8B4).
        if (Era::plugins() && u32(alignment) >= alliedAlignments.size())
            alignment = eTownCastle;
        // Neutral creatures have alignment -1 and count as not allied. The
        // original looked them up past the end of the bitset, whose check
        // throws: a computer hero with the Angelic Alliance meeting
        // neutral creatures in an army ended the game.
        if (alignment < 0)
            return alignment;
        if (alliedAlignments[alignment]) {
            i32 firstAlignment;
            for (firstAlignment = 0; !alliedAlignments[firstAlignment];
                 ++firstAlignment)
                ;
            alignment = TTownType(firstAlignment);
        }
    }
    return alignment;
}

// Count all alignments covered by Angelic Alliance as one.
void type_AI_creature_swapper::compute_alignments()
{
    alignment_count = army->GetAlignments(&alignments);
    if (m_hasAngelicAlliance) {
        for (TTownType alignment = eTownCastle; alignment < kNumTownTypes;
             alignment = TTownType(alignment + 1)) {
            if (alignments[alignment + 1] == 0)
                continue;
            const TTownType other = normalizeAlignment(alignment);
            if (other != alignment) {
                if (alignments[other + 1] > 0) {
                    --alignment_count;
                }
                alignments[other + 1] += alignments[alignment + 1];
                alignments[alignment + 1] = 0;
            }
        }
    }
}

void type_AI_creature_swapper::add_creatures(
    TCreatureType type, ai_troop_count_t amount, i16 slot)
{
    TCreatureType oldType = army->armies[slot];
    ai_troop_count_t oldAmount;
    ai_troop_value_t value;

    value = akCreatureTypeTraits[type].AI_value;
    army_value_increase += amount * value;
    if (oldType != type && oldType != eCreatureNone) {
        oldAmount = army->numTroops[slot];
        value = akCreatureTypeTraits[oldType].AI_value;
        army_value_increase -= oldAmount * value;
        move_creatures(adjacent_army, oldType, army->numTroops[slot]);
        army->Dismiss(slot);
    }
    army->Add(type, amount, slot);
}

ai_troop_value_t type_AI_creature_swapper::do_best_swap(bool can_take_all)
{
    i16 source;
    i16 slot;
    i16 alternate_slot;
    ai_troop_value_t best_value = 0;
    i16 best_slot = -1;
    i16 best_source_slot = -1;
    ai_troop_count_t bestAmount = 0;
    ai_troop_value_t value;
    ai_troop_value_t reducedValue;
    TCreatureType type;
    ai_troop_count_t count;
    compute_alignments();

    for (source = 0; source < armyGroup::ARMY_GROUP_SLOT_COUNT; ++source) {
        if (adjacent_army->armies[source] != eCreatureNone) {
            type = adjacent_army->armies[source];
            // Retail bug: the exchange counts troops in 16 bits. More than
            // 32,767 in a stack turn into a negative number, and of more
            // than 65,535 only the remainder is left. The computer then
            // leaves such a stack behind, or takes the remainder and loses
            // the rest.
            count = adjacent_army->numTroops[source];
            if (can_take_all) {
                value = value_of_adding_army(type, count, slot, false);
            } else {
                value = value_of_adding_army(type, count, slot, true);
                if (count > 1) {
                    reducedValue = value_of_adding_army(
                        type, count - 1, alternate_slot, false);
                    if (reducedValue > value) {
                        count--;
                        value = reducedValue;
                        slot = alternate_slot;
                    }
                }
            }
            // Retail bug: for a very large army this product no longer
            // fits. A worse swap can then look better, and the computer can
            // go on swapping the same stacks forever.
            value = value * improvement / AI_PRIMARY_SKILL_SCALE;
            if (value > best_value) {
                best_value = value;
                best_slot = slot;
                best_source_slot = source;
                bestAmount = count;
            }
        }
    }

    if (best_value > 0) {
        type = adjacent_army->armies[best_source_slot];
        count = adjacent_army->numTroops[best_source_slot];
        if (count == bestAmount)
            adjacent_army->Dismiss(best_source_slot);
        else
            adjacent_army->numTroops[best_source_slot] -= bestAmount;
        add_creatures(type, bestAmount, best_slot);
    }
    return best_value;
}

static i16 calculate_improvement(
    const hero* current_hero, const hero* second_hero)
{
    i16 improvement =
        current_hero->get_primary_skill_total();
    if (second_hero)
        improvement -=
            second_hero->get_primary_skill_total();
    if (improvement < 0)
        improvement = 0;
    return improvement;
}

void type_AI_creature_swapper::do_swap(hero* current_hero,
                                      armyGroup* source_army,
                                      hero* second_hero,
                                      bool newHasAngelicAlliance)
{
    Era::Troops::Trade ranks(*source_army, &current_hero->heroArmy);
    m_hasAngelicAlliance = newHasAngelicAlliance;
    army = &current_hero->heroArmy;
    adjacent_army = source_army;
    morale = current_hero->GetMorale(NULL, false, true);
    improvement = calculate_improvement(current_hero, second_hero);
    AI_consolidate_army(*army);
    dump_extra_creature();
// Keep swapping until no trade improves the army.
    ai_troop_value_t swap;
    do {
        swap = do_best_swap(adjacent_army->GetNumArmies() > 1);
    } while (swap > 0);
    AI_arrange_army(*army);
    ranks.commit();
}

i32 type_AI_creature_swapper::get_swap_value(
    const hero* current_hero, const armyGroup* source_army,
    const hero* second_hero, bool newHasAngelicAlliance)
{
    ai_troop_value_t value = 0;
    ai_troop_value_t swapValue;
    armyGroup local_army(current_hero->heroArmy);
    armyGroup local_source(*source_army);

    m_hasAngelicAlliance = newHasAngelicAlliance;
    army = &local_army;
    adjacent_army = &local_source;
    morale = current_hero->GetMorale(NULL, false, true);
    improvement = calculate_improvement(current_hero, second_hero);

    AI_consolidate_army(local_army);
    dump_extra_creature();

    do {
        swapValue = do_best_swap(adjacent_army->GetNumArmies() > 1);
        value += swapValue;
    } while (swapValue > 0);
    return limit_troop_value(value);
}

void type_AI_creature_swapper::dump_extra_creature()
{
    i32 slot;
    i16 addSlot;
    TCreatureType type;
    i32 count;

    if (!adjacent_army)
        return;
    if (adjacent_army->GetNumArmies() == armyGroup::ARMY_GROUP_SLOT_COUNT)
        return;
    if (army->GetNumArmies() == 1)
        return;

    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        type = army->armies[slot];
        if (type == eCreatureNone)
            continue;
        if (adjacent_army->GetNumArmies() == armyGroup::ARMY_GROUP_SLOT_COUNT)
            return;
        if (army->GetNumArmies() == 1)
            return;

        count = army->numTroops[slot];
        army->Dismiss(slot);
        compute_alignments();

        if (value_of_adding_army(type, count, addSlot, false) <= 0) {
            adjacent_army->Add(type, count);
            if (adjacent_army->GetNumArmies()
                == armyGroup::ARMY_GROUP_SLOT_COUNT)
                return;
            if (army->GetNumArmies() == 1)
                return;
        } else {
            army->armies[slot] = type;
            army->numTroops[slot] = count;
        }
    }
}

// Preserve a lone shooter and prefer to replace a shooter when the army
// has more than three. The alignment check restricts the choice to
// stacks that are the only representatives of their alignment.
i32 type_AI_creature_swapper::choose_weakest_army(
    bool is_shooter, bool check_alignments)
{
    i32 shooter_count = 0;
    i32 slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (army->armies[slot] != eCreatureNone
            && (akCreatureTypeTraits[army->armies[slot]].attributes
                & creatureShootingArmy)) {
            ++shooter_count;
        }
    }

    bool replaceShooter = is_shooter && shooter_count > 3;
    bool preserveShooter = !is_shooter && shooter_count == 1;
    i32 weakestSlot = -1;
    ai_troop_value_t value;
    ai_troop_value_t weakestValue = 0;

    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (army->armies[slot] == eCreatureNone)
            continue;

        const TCreatureTypeTraits& traits = akCreatureTypeTraits[army->armies[slot]];
        if (check_alignments
            && alignments[normalizeAlignment(
                   gpGame->get_creature_alignment(army->armies[slot])) + 1] != 1)
            continue;

        if (replaceShooter && !(traits.attributes & creatureShootingArmy))
            continue;
        if (preserveShooter && (traits.attributes & creatureShootingArmy))
            continue;

        value = static_cast<ai_troop_value_t>(traits.AI_value)
            * army->numTroops[slot];
        if (weakestSlot >= 0 && value >= weakestValue)
            continue;
        weakestValue = value;
        weakestSlot = slot;
    }
    return weakestSlot;
}

// Charge the incoming stack for lost movement and morale. Try to merge
// it first, then use an empty slot, then consider replacing a stack.
// ERA never counts an exchange as a loss (0x42C830).
static ai_troop_value_t exchangeValue(ai_troop_value_t value)
{
    return value < 0 && Era::plugins() ? 0 : value;
}

ai_troop_value_t type_AI_creature_swapper::value_of_adding_army(
    TCreatureType type, ai_troop_count_t count, i16& slot,
    bool must_replace_creature)
{
    const TCreatureTypeTraits* traits = &akCreatureTypeTraits[type];
    ai_troop_value_t value =
        static_cast<ai_troop_value_t>(count) * traits->AI_value;
    bool badMorale = false;
    ai_troop_value_t moraleArmyValue = 0;
    i32 index;
    i32 newMorale;
    i32 minimumMorale;
    i32 slowestSpeed;
    i32 old_move;
    i32 newMove;
    ai_troop_value_t armyValue;

    if (alignments[normalizeAlignment(gpGame->get_creature_alignment(type)) + 1] == 0
        && army->GetNumArmies() > 0) {
        // Only a Necropolis stack uses the higher morale threshold.
        if (gpGame->get_creature_alignment(type) == eTownNecropolis)
            minimumMorale = 2;
        else
            minimumMorale = 1;

        newMorale = army->GetMorale(NULL, NULL, NULL, NULL, false,
                                    m_hasAngelicAlliance, false)
                    + morale;
        if (newMorale < minimumMorale) {
            for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT;
                 ++index) {
                if (army->armies[index] == eCreatureNone)
                    continue;
                if (akCreatureTypeTraits[army->armies[index]].attributes
                    & creatureNoMorale)
                    continue;
                if (army->armies[index] == eCreatureMinotaur
                    || army->armies[index] == eCreatureMinotaurKing)
                    continue;
                moraleArmyValue +=
                    static_cast<ai_troop_value_t>(army->numTroops[index])
                    * akCreatureTypeTraits[army->armies[index]].AI_value;
            }
            if (!(traits->attributes & creatureNoMorale)
                && type != eCreatureMinotaur
                && type != eCreatureMinotaurKing) {
                moraleArmyValue += value;
            }
            badMorale = moraleArmyValue >= value * 10;
        }
    }

    slowestSpeed = type_movement_constants::MAX_LAND_SPEED;
    for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT; ++index) {
        if (army->armies[index] != eCreatureNone) {
            slowestSpeed = min(
                slowestSpeed, akCreatureTypeTraits[army->armies[index]].speed);
        }
    }
    if (slowestSpeed > traits->speed) {
        old_move = move_constants.m_land[slowestSpeed];
        newMove = move_constants.m_land[traits->speed];
#if HOMM3_FIX_BUGS
        armyValue = 500;
        for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT; ++index) {
            if (army->armies[index] != eCreatureNone)
                armyValue +=
                    static_cast<ai_troop_value_t>(army->numTroops[index])
                    * akCreatureTypeTraits[army->armies[index]].AI_value;
        }
#else
        armyValue = army->get_creature_value() + 500;
#endif
        armyValue = static_cast<ai_troop_value_t>(
            static_cast<double>(armyValue) * newMove / old_move - armyValue);
        value += armyValue;
    }

    slot = -1;
    for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT; ++index) {
        if (army->armies[index] == type) {
            slot = index;
            if (must_replace_creature)
                return exchangeValue(-1);
            return exchangeValue(value);
        }
    }

    if (!badMorale && !must_replace_creature
        && (army->GetNumArmies() < armyGroup::ARMY_GROUP_SLOT_COUNT - 1
            || !adjacent_army)) {
        for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT; ++index) {
            if (army->armies[index] == eCreatureNone) {
                slot = index;
                return exchangeValue(value);
            }
        }
    }

    slot = choose_weakest_army(
        (traits->attributes & creatureShootingArmy) != 0, badMorale);
    if (slot < 0)
        return 0;
    return exchangeValue(value
        - static_cast<ai_troop_value_t>(
              akCreatureTypeTraits[army->armies[slot]].AI_value)
            * army->numTroops[slot]);
}

type_AI_creature_purchaser::type_AI_creature_purchaser(
    i32 player, generator* current_generator)
{
    player_id = player;
    funds = NULL;
    subtract_cost_mode = true;
    for (i16 i = 0; i < GENERATOR_CREATURE_SLOTS; ++i) {
        TCreatureType type = current_generator->type[i];
        if (type != eCreatureNone) {
            creatures.push_back(type_creature_source(
                type, &current_generator->population[i],
                akCreatureTypeTraits[type].level == 0));
        }
    }
}

type_AI_creature_purchaser::type_AI_creature_purchaser(
    i32 player, town* current_town)
{
    funds = NULL;
    player_id = player;
    subtract_cost_mode = true;
    set(current_town);
}

type_AI_creature_purchaser::type_AI_creature_purchaser(
    i32 player, TCreatureType type, i16* amount, bool is_free)
{
    player_id = player;
    funds = NULL;
    subtract_cost_mode = true;
    creatures.push_back(type_creature_source(type, amount, is_free));
}

void type_AI_creature_purchaser::set(town* current_town)
{
    creatures.clear();
    for (i16 dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; dwelling++) {
        TCreatureType type = gDwellingType[current_town->townType][dwelling];
        if (current_town->population[dwelling] > 0)
            creatures.push_back(type_creature_source(
                type, &current_town->population[dwelling], false));
    }
}

void type_AI_creature_purchaser::set(TCreatureType type,
                                     i16* amount)
{
    creatures.clear();
    creatures.push_back(
        type_creature_source(type, amount, false));
}

// Paid recruits can cost at most three quarters of their value in this
// comparison. Both paid and free recruits reduce the chosen source's
// stock.
ai_troop_value_t type_AI_creature_purchaser::do_best_purchase(
    bool trade_allowed)
{
    i16 sourceIndex;
    i32 number;
    ai_troop_value_t best_value = 0;
    i16 bestNumber = 0;
    i16 bestSource = -1;
    i16 best_slot = -1;
    i16 slot;
    ai_troop_value_t value;
    TCreatureType type;
    i32 resource_cost[NUM_RESOURCES];
    ai_troop_value_t costValue;

    // Redundant.
    // Both variables already hold -1.
    bestSource = -1;
    best_slot = -1;
    compute_alignments();
    for (sourceIndex = 0; sourceIndex < creatures.size(); ++sourceIndex) {
        type = creatures[sourceIndex].type;
        if (creatures[sourceIndex].number <= 0)
            continue;
        if (creatures[sourceIndex].is_free) {
            number = creatures[sourceIndex].number;
        } else {
            GetMonsterCost(type, resource_cost);
            if (trade_allowed)
                AI_player[player_id].trade_resources(
                    resource_cost, creatures[sourceIndex].number);
            number = MaxBuyableCreatures(
                funds, type, creatures[sourceIndex].number);
        }

        if (number > 0) {
            value = value_of_adding_army(type, number, slot, false);
            if (value > 0) {
                if (subtract_cost_mode
                    && !creatures[sourceIndex].is_free) {
                    costValue = number
                        * AI_resource_cost(player_id, resource_cost);
                    if (costValue > value * 3 / 4)
                        costValue = value * 3 / 4;
                    value -= costValue;
                }

                if (value > best_value) {
                    bestSource = sourceIndex;
                    best_value = value;
                    best_slot = slot;
                    bestNumber = number;
                }
            }
        }
    }

    if (best_value > 0) {
        type = creatures[bestSource].type;
        add_creatures(type, bestNumber, best_slot);
        if (!creatures[bestSource].is_free) {
            GetMonsterCost(type, resource_cost);
            bestNumber = MaxBuyableCreatures(
                funds, type, creatures[bestSource].number);
            for (sourceIndex = 0; sourceIndex < NUM_RESOURCES; ++sourceIndex)
                funds[sourceIndex] -= resource_cost[sourceIndex] * bestNumber;
        }
        creatures[bestSource].number -= bestNumber;
    }
    return best_value;
}

void type_AI_creature_purchaser::do_purchase(
    armyGroup* new_army, i16 new_morale, armyGroup* new_adjacent_army,
    i32* const new_funds, bool allow_trade,
    bool newHasAngelicAlliance)
{
    Era::Troops::Trade ranks(new_adjacent_army ? *new_adjacent_army : *new_army, new_adjacent_army ? new_army : NULL);
    army = new_army;
    adjacent_army = new_adjacent_army;
    morale = new_morale;
    funds = new_funds;
    m_hasAngelicAlliance = newHasAngelicAlliance;

    AI_consolidate_army(*army);
    dump_extra_creature();
    ai_troop_value_t purchase;
    do {
        purchase = do_best_purchase(allow_trade);
    } while (purchase > 0);

    for (i16 source = 0; source < creatures.size(); ++source)
        *creatures[source].ptr = creatures[source].number;
    ranks.commit();
}

// Simulate the full purchase on copies of the armies and resources.
// The adjacent army may be absent.
i32 type_AI_creature_purchaser::get_purchase_value(
    const armyGroup* new_army, i16 new_morale,
    const armyGroup* new_adjacent_army, const i32* const new_funds,
    bool newHasAngelicAlliance)
{
    armyGroup local_army(*new_army);
    armyGroup local_adjacent_army;
    i32 local_funds[NUM_RESOURCES];
    ai_troop_value_t value = 0;
    memcpy(local_funds, new_funds, sizeof local_funds);

    army = &local_army;
    morale = new_morale;
    funds = local_funds;
    m_hasAngelicAlliance = newHasAngelicAlliance;

    if (!new_adjacent_army) {
        adjacent_army = NULL;
    } else {
        local_adjacent_army = *new_adjacent_army;
        adjacent_army = &local_adjacent_army;
    }

    AI_consolidate_army(*army);
    dump_extra_creature();
    ai_troop_value_t purchase;
    do {
        purchase = do_best_purchase(false);
        value += purchase;
    } while (purchase > 0);
    return limit_troop_value(value);
}

void AI_consolidate_army(armyGroup& current_army)
{
    i32 first;
    i32 duplicate;
    TCreatureType type;
    for (first = 0; first < armyGroup::ARMY_GROUP_SLOT_COUNT - 1;
         ++first) {
        type = current_army.armies[first];
        if (type != eCreatureNone) {
            for (duplicate = first + 1;
                duplicate < armyGroup::ARMY_GROUP_SLOT_COUNT;
                ++duplicate) {
                if (current_army.armies[duplicate] == type) {
                    current_army.numTroops[first] +=
                        current_army.numTroops[duplicate];
                    current_army.Dismiss(duplicate);
                }
            }
        }
    }
}

namespace {
// A stack taken out to be placed again, sorted by speed.
struct TArrangedStack {
    TCreatureType type;
    i32 value;
    i32 amount;

    bool operator<(const TArrangedStack& arg) const
    {
        return value < arg.value;
    }
};
}

void AI_arrange_army(armyGroup& current_army)
{
    i32 i;
    TArrangedStack creature_info;
    std::vector<TArrangedStack> creatures;
    i32 slot;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (current_army.armies[i] != eCreatureNone) {
            creature_info.type = current_army.armies[i];
            creature_info.amount = Era::plugins() ? current_army.numTroops[i]
                : static_cast<ai_troop_count_t>(current_army.numTroops[i]);
            creature_info.value = akCreatureTypeTraits[creature_info.type].speed;
            creatures.push_back(creature_info);
            current_army.Dismiss(i);
        }
    }
    std::sort(creatures.begin(), creatures.end());

    // Place shooters fastest first in slots 0,2,4,6,1,3,5. Fill gaps
    // with the other stacks, slowest first.
    //
    //     slot      0   1   2   3   4   5   6
    //     shooters  1       2       3
    //     others        1       2       3   4
    slot = 0;
    for (i = creatures.size() - 1; i >= 0; --i) {
        creature_info = creatures[i];
        if (akCreatureTypeTraits[creature_info.type].attributes
            & creatureShootingArmy) {
            current_army.Add(creature_info.type, creature_info.amount, slot);
            slot += 2;
            if (slot >= armyGroup::ARMY_GROUP_SLOT_COUNT)
                slot = 1;
        }
    }

    slot = 0;
    for (i = 0; i < creatures.size(); ++i) {
        creature_info = creatures[i];
        if (!(akCreatureTypeTraits[creature_info.type].attributes
              & creatureShootingArmy)) {
            while (current_army.armies[slot] != eCreatureNone)
                ++slot;
            current_army.Add(creature_info.type, creature_info.amount, slot);
        }
    }
}

#if HOMM3_FIX_BUGS
static i32 split_army(armyGroup& current_army, i16 index, i32 limit,
#else
static i32 split_army(armyGroup& current_army, i16 index, i16 limit,
#endif
                      i16 open_slots)
{
#if HOMM3_FIX_BUGS
    if (limit <= 0)
        return 0;
#endif
    i32 slot;
    i32 per;
    i32 value;
    i32 remaining;
    i32 pieces;
    TCreatureType army_type;

    army_type = current_army.armies[index];
    value = akCreatureTypeTraits[army_type].AI_value
        * current_army.numTroops[index];
    // With a limit of zero (an enemy worth nothing after the heroes'
    // ratio, or a product that truncates to zero) the stack splits as far
    // as the slots allow. The original divided by zero.
    if (limit == 0)
        limit = 1;
    pieces = value / limit;
    if (pieces > open_slots + 1)
        pieces = open_slots + 1;
    if (pieces > current_army.numTroops[index])
        pieces = current_army.numTroops[index];
    if (pieces <= 1)
        return 0;
    remaining = pieces;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (current_army.armies[slot] == eCreatureNone) {
            per = current_army.numTroops[index] / remaining;
            current_army.Add(army_type, per, slot);
            current_army.numTroops[index] -= per;
            --remaining;
            if (remaining <= 1)
                return pieces - 1;
        }
    }
    return pieces - 1;
}

// Split large shooter stacks first. Only split other stacks against
// a stronger ranged force, even if some slots stay empty. The caller
// consolidates before splitting and arranges the stacks afterwards.
static void split_armies(hero* current_hero, const hero* enemy_hero,
                        const armyGroup& enemy)
{
    armyGroup& current_army = current_hero->heroArmy;
    i32 openSlots = armyGroup::ARMY_GROUP_SLOT_COUNT - current_army.GetNumArmies();
    i32 slot;
    i32 value;
    i32 enemyMaxValue;
    i32 enemyShooterCount;
    i32 enemyShooterValue;
    float ratio;
    TCreatureType type;
    const TCreatureTypeTraits* traits;
    i32 heroShooterValue;
    i32 walker_count;
    i32 splitsNeeded;
    if (openSlots <= 0)
        return;
    enemyMaxValue = 0;
    enemyShooterCount = 0;
    enemyShooterValue = 0;
    if (enemy_hero == NULL)
        ratio = 1.0f;
    else
        ratio = enemy_hero->get_combat_value_modifier();
    ratio /= current_hero->get_combat_value_modifier();

    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        type = enemy.armies[slot];
        if (type != eCreatureNone) {
            traits = &akCreatureTypeTraits[type];
            value = static_cast<i32>(
                traits->AI_value * enemy.numTroops[slot] * ratio);
            if (traits->attributes & creatureShootingArmy) {
                ++enemyShooterCount;
                enemyShooterValue += value;
            }
            if (value > enemyMaxValue)
                enemyMaxValue = value;
        }
    }

    // Retail bug: Five times the strongest enemy stack's value is
    // truncated to 16 bits when passed to split_army. If that leaves
    // exactly 0, split_army divides by it and the game crashes.
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        type = current_army.armies[slot];
        if (type != eCreatureNone
            && (akCreatureTypeTraits[type].attributes & creatureShootingArmy)) {
            openSlots -= split_army(current_army, slot, enemyMaxValue * 5,
                                     openSlots);
            if (openSlots == 0)
                return;
        }
    }

    if (enemyShooterCount == 0)
        return;
    heroShooterValue = 0;
    walker_count = 0;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        type = current_army.armies[slot];
        if (type != eCreatureNone) {
            traits = &akCreatureTypeTraits[type];
            if (traits->attributes & creatureShootingArmy) {
                value = traits->AI_value * current_army.numTroops[slot];
                heroShooterValue += value;
            } else {
                ++walker_count;
            }
        }
    }

    if (heroShooterValue >= enemyShooterValue)
        return;
    // Aim for one walker per two unmatched shooter stacks, rounding
    // up. Flyers count as walkers. Suppose our shooters are worth 400
    // against five stacks worth 1000 in all.
    //
    //    shooters left    5 - (5 * 400 / 1000) = 3
    //    walkers wanted   (3 + 1) / 2          = 2
    //    splits needed    2 - 1 existing stack = 1
    enemyShooterCount -= enemyShooterCount * heroShooterValue
                         / enemyShooterValue;
    splitsNeeded = (enemyShooterCount + 1) / 2 - walker_count;
    if (splitsNeeded <= 0)
        return;
    if (splitsNeeded < openSlots)
        openSlots = splitsNeeded;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        type = current_army.armies[slot];
        if (type != eCreatureNone) {
            traits = &akCreatureTypeTraits[type];
            if (!(traits->attributes & creatureShootingArmy)) {
                openSlots -= split_army(current_army, slot, enemyMaxValue,
                                       openSlots);
                if (openSlots == 0)
                    return;
            }
        }
    }
}

void AI_arrange_army_for_combat(hero* current_hero, const hero* enemy_hero,
                            const armyGroup& enemy)
{
    AI_consolidate_army(current_hero->heroArmy);
    split_armies(current_hero, enemy_hero, enemy);
    AI_arrange_army(current_hero->heroArmy);
}

// Mark the cells that this enemy hero can reach. The caller visits
// every enemy hero in turn.
static void mark_danger_zones(const hero* our_hero, hero* enemy_hero,
                            i32* danger_zones)
{
    i32 visitedIndex;
    pathCell* cell;
    i32 value = AI_value_of_combat(
        our_hero, enemy_hero, enemy_hero->heroArmy, NULL, NULL);
    if (value >= 0)
        return;
    i32 mobility = enemy_hero->GetMobility() + 300;
    CheckDoMain(0, 0);
    gpSearchArray->SeedPosition(
        enemy_hero, enemy_hero->get_location(), NO_MAP_LOCATION,
        mobility, enemy_hero->flags & hero::HERO_FLAG_IN_BOAT,
        const_AI_enemy_search, mobility, false);

    visitedIndex = gpSearchArray->get_visited_count();
    while (visitedIndex--) {
        cell = gpSearchArray->get_visited_cell(visitedIndex);
        if (value >= AI_DEFEAT_CUTOFF)
            get_danger_cell(danger_zones, *cell) += value;
        else
            get_danger_cell(danger_zones, *cell) = AI_DEFEAT_VALUE;
    }
}

void AI_mark_danger_zones(hero* current_hero, i32* danger_zones)
{
    i32 playerId;
    i32 heroIndex;
    const playerData* player;
    hero* enemyHero;
    for (playerId = 0; playerId < kNumPlayers; ++playerId) {
        if (gpGame->OnSameTeam(playerId, current_hero->playerOwner))
            continue;
        if (gpGame->playerDead[playerId])
            continue;
        player = &gpGame->player[playerId];
        for (heroIndex = 0; heroIndex < player->numHeroes; ++heroIndex) {
            enemyHero = gpGame->GetHero(player->heroes[heroIndex]);
            mark_danger_zones(current_hero, enemyHero, danger_zones);
        }
    }
}

// For each friendly hero, start at their target if valid, otherwise
// at their current tile. Add the cost left to that target to every
// reachable tile within their patrol radius. Return the danger at the
// active hero's location.
static i32 mark_destinations(hero* current_hero, i32 max_distance,
                             searchArray* search_array,
                             u16* friendly_distances,
                             type_search_type search_type)
{
    pathCell* cell;
    hero* friendly;
    NewmapCell* map_cell;
    i32 i;
    i32 j;
    THeroID heroId;
    type_point point;
    i32 level_size = MAP_WIDTH * MAP_HEIGHT;
    u16 extraCost;
    u16 cost;
    u16* distance;
    i32 current_value;
    searchArray friendly_search;
    i32 movePoints = current_hero->currMobility;

    current_value = search_array->get_danger_value(
        current_hero->get_location());
    gpAdvManager->advWindow->animate_bottom_view(false);
    search_array->SeedPosition(current_hero, current_hero->get_location(),
                               NO_MAP_LOCATION,
                               max_distance,
                               current_hero->flags & hero::HERO_FLAG_IN_BOAT, search_type,
                               movePoints, false);
    // Never read.
    // The next lookup replaces this starting cell.
    cell = search_array->get_cell(
        type_point(current_hero->mapX, current_hero->mapY, current_hero->mapZ), false);

    for (i = 0; i < gpCurPlayer->numHeroes; ++i) {
        heroId = gpCurPlayer->heroes[i];
        friendly = gpGame->GetHero(heroId);
        if (friendly != current_hero) {
            cell = search_array->get_cell(
                type_point(friendly->mapX, friendly->mapY, friendly->mapZ), false);
            if (!cell->visited)
                continue;

            point.x = friendly->targetX;
            point.y = friendly->targetY;
            point.z = friendly->targetZ;
            if (!point.is_valid()) {
                point.x = friendly->mapX;
                point.y = friendly->mapY;
                point.z = friendly->mapZ;
                extraCost = 0;
            } else {
                // Retail bug: A target beyond this turn's movement adds
                // no cost. For a nearer target the unsigned cost wraps.
                extraCost = friendly->target_distance;
                if (extraCost > friendly->currMobility)
                    extraCost = 0;
                else
                    extraCost -= friendly->currMobility;
            }

            map_cell = gpAdvManager->GetCell(point);
            gpAdvManager->advWindow->animate_bottom_view(false);
            friendly_search.SeedPosition(
                friendly, point, NO_MAP_LOCATION,
                friendly->maxMobility,
                map_cell->GroundSet == eTerrainWater, const_AI_allied_search,
                friendly->maxMobility, false);

            j = friendly_search.get_visited_count();
            while (j--) {
                cell = friendly_search.get_visited_cell(j);
                if (friendly->is_in_patrol_radius(*cell)) {
                    distance = &friendly_distances[
                        cell->x + cell->y * MAP_WIDTH + cell->z * level_size];
                    cost = cell->cost + extraCost;
                    if (cost < *distance)
                        *distance = cost;
                }
            }
        }
    }
    return current_value;
}

// Consider the puzzle guess as a destination for digging up the Grail.
static void check_holy_grail(
    const hero* current_hero, const searchArray* search_array,
    std::vector<HeroDestination>& destinations,
    const u16* friendly_distances)
{
    playerData* player = &gpGame->player[current_hero->playerOwner];
    if (player->puzzle_guess.x < 0)
        return;
    HeroDestination point;
    point.x = player->puzzle_guess.x;
    point.y = player->puzzle_guess.y;
    point.z = player->puzzle_guess.z;
    point.is_critical = false;
    pathCell* guessCell = search_array->get_cell(point, false);
    if (!guessCell->visited)
        return;
    NewmapCell* mapCell = gpGame->get_cell(point);
    if (mapCell->type == HERO && mapCell->is_trigger
        && mapCell->extraInfo
            != static_cast<u32>(current_hero->id))
        return;
    if (!current_hero->is_in_patrol_radius(point))
        return;
    point.move_cost = guessCell->cost;
    if (point.move_cost > friendly_distances[
            point.x + point.y * MAP_WIDTH
            + point.z * MAP_HEIGHT * MAP_WIDTH])
        return;
    if (gpGame->sMapHeader.m_victoryCondition.Type
        == eVCBuildHolyGrailStruct) {
        point.value = AI_OBJECTIVE_VALUE;
    } else {
        point.value = AI_get_value_of_artifact(
            eArtifactHolyGrail, current_hero->playerOwner);
    }
    point.move_cost = max(
        point.move_cost,
        current_hero->currMobility + current_hero->GetMobility());
    if (point.value > 0)
        destinations.push_back(point);
}

// Collect triggers and, while we own a town, unexplored tiles within
// the hero's patrol radius. Leave a one-use object to a friend who can
// reach it more cheaply. In town, only enemy heroes reachable this turn
// qualify. Finally consider the Grail.
static i32 find_all_destinations(hero* current_hero, searchArray* search_array,
                                std::vector<HeroDestination>& destinations,
                                i32 max_distance, bool hiring_hero,
                                bool allow_spells,
                                bool explore_mode)
{
    HeroDestination point;
    pathCell* cell;
    NewmapCell* mapCell;
    u16* friendlyDistances;
    const i32 level_size = MAP_HEIGHT * MAP_WIDTH;
    const i32 levelCells = level_size * gpGame->GetNumMapLevels();
    friendlyDistances = new u16[levelCells];
    memset(friendlyDistances, 0xff, levelCells * sizeof(u16));

    const type_search_type searchType = allow_spells
        ? const_AI_search : const_AI_alternate_search;
    const i32 current_value = mark_destinations(
        current_hero, max_distance, search_array, friendlyDistances,
        searchType);

    // Stay in town against several threats. Against one, consider only
    // enemy heroes we can reach this turn.
    const i32 townId = gpGame->GetTownId(current_hero->mapX, current_hero->mapY,
                                         current_hero->mapZ);
    const i32 threats = townId >= 0 ? gpGame->GetTown(townId)->threatening_heroes : 0;
    if (threats > 1) {
        delete[] friendlyDistances;
        return current_value;
    }

    const Era::VisitCurses restrictions(current_hero);
    i32 j = search_array->get_visited_count();
    while (j--) {
        cell = search_array->get_visited_cell(j);
        if (!allow_spells && cell->cost < cell->adjusted_cost)
            continue;
        mapCell = gpAdvManager->GetCell(*cell);
        if (mapCell->is_trigger && (GetMapExtra(*cell) & giCurPlayerBit)
            && restrictions.blocked(*current_hero, *mapCell, false))
            continue;
        if (!mapCell->is_trigger
            && ((GetMapExtra(*cell) & giCurPlayerBit)
                || gpCurPlayer->numTowns == 0))
            continue;
        if (!current_hero->is_in_patrol_radius(*cell) ||
            Era::hiddenVisitor(mapCell,current_hero->playerOwner))
            continue;
        gpAdvManager->advWindow->animate_bottom_view(false);
        CheckDoMain(0, 0);

        point.is_critical = false;
        if (threats == 1) {
            if (mapCell->type != HERO)
                continue;
            hero* other = gpGame->GetHero(mapCell->GetHeroId());
            if (gpGame->OnSameTeam(other->playerOwner, current_hero->playerOwner))
                continue;
            if (cell->cost > current_hero->currMobility)
                continue;
            point.is_critical = true;
        }

        point.x = cell->x;
        point.y = cell->y;
        point.z = cell->z;
        point.move_cost = cell->cost;
        if (point == current_hero->get_location())
            continue;

        if (g_oneUseFlags[mapCell->type]
            && point.move_cost > friendlyDistances[
                point.x + point.y * MAP_WIDTH
                + point.z * level_size])
            continue;
        point.move_cost = hiring_hero ? 10000 : cell->adjusted_cost;
        if (!(GetMapExtra(point) & giCurPlayerBit)
            && gpCurPlayer->numTowns > 0) {
            point.value = explore_mode ? 100000 : 100;
        } else {
            point.value = AI_value_of_event(current_hero, point,
                                            point.move_cost);
        }
        if (point.value > 0 || (point.value == 0 && current_value < 0))
            destinations.push_back(point);
    }

    if (threats == 0)
        check_holy_grail(current_hero, search_array, destinations,
                         friendlyDistances);
    delete[] friendlyDistances;
    return current_value;
}

static void mark_strategic_map(
    hero* current_hero, i32* strategic_map,
    std::vector<HeroDestination>& destinations)
{
    i16 i;
    searchArray search_array;
    HeroDestination point;
    NewmapCell* cell;
    pathCell* path_cell;
    i32 j;
    i16 top_x;
    i16 top_y;
    i16 stopX;
    i16 stopY;
    type_point pt;
    i32 value;
    TAdventureObjectType type;
    i16 nearbyCost;
    i32 level_size = MAP_WIDTH * MAP_HEIGHT;
    tagRECT rect;
    u8 was_trigger = 0;

    for (i = 0; i < destinations.size(); ++i) {
        point = destinations[i];
        cell = gpAdvManager->GetCell(point);
        type = cell->type;
        if (!(GetMapExtra(point)
              & giCurPlayerBit)) {
            strategic_map[point.x + point.y * MAP_WIDTH
                          + point.z * level_size]
                += point.value;
            continue;
        }

        was_trigger = cell->is_trigger;
        if (akAdvObjectTypeTraits[type].m_stopOnTrigger)
            cell->is_trigger = 0;

        // Search five tiles each way from the prize, clipping to the map.
        // For a stop-on-trigger object the highest path cost in the inner
        // three by three sets the limit for awarding full value.
        //
        //       -5    -1 0 1    +5
        //    -5  +---------------+
        //    -1  |     o o o     |
        //     0  |     o @ o     |   @ prize
        //    +1  |     o o o     |   o adjacent tile
        //    +5  +---------------+
        rect.left = max(0, point.x - 5);
        rect.top = max(0, point.y - 5);
        rect.right = min(MAP_WIDTH, point.x + 6);
        rect.bottom = min(MAP_HEIGHT, point.y + 6);
        search_array.set_rectangle(rect);
        gpAdvManager->advWindow->animate_bottom_view(false);
        search_array.SeedPosition(
            current_hero, point, NO_MAP_LOCATION, 5 * BASE_TERRAIN_COST,
            cell->GroundSet == eTerrainWater, const_AI_treasure_search,
            PATH_UNLIMITED_MOBILITY, false);

        if (!akAdvObjectTypeTraits[type].m_stopOnTrigger) {
            nearbyCost = 0;
        } else {
            cell->is_trigger = was_trigger;
            top_x = max(0, point.x - 1);
            top_y = max(0, point.y - 1);
            stopX = min(MAP_WIDTH, point.x + 2);
            stopY = min(MAP_HEIGHT, point.y + 2);
            pt.z = point.z;
            nearbyCost = 0;
            for (pt.x = top_x; pt.x < stopX; ++pt.x) {
                for (pt.y = top_y; pt.y < stopY; ++pt.y) {
                    path_cell = search_array.get_cell(pt, false);
                    if (path_cell->cost > nearbyCost)
                        nearbyCost = path_cell->cost;
                }
            }
        }

        // At 300 movement points beyond nearbyCost, a prize contributes
        // half its value. Shares from nearby prizes add up on each tile.
        j = search_array.get_visited_count();
        while (j--) {
            path_cell = search_array.get_visited_cell(j);
            if (path_cell->cost <= nearbyCost) {
                value = point.value;
            } else {
                value = point.value * 3 * BASE_TERRAIN_COST
                    / (path_cell->cost + 3 * BASE_TERRAIN_COST - nearbyCost);
            }
            strategic_map[path_cell->x + path_cell->y * MAP_WIDTH
                          + path_cell->z * level_size]
                += value;
        }
    }
}

// Refund the last step onto a visible stop-on-trigger tile. Combine
// nearby rewards with danger and the cost of barriers. A second monster
// next to the destination can change the total.
//
// Favor the current target by multiplying gains by 1.5 or dividing
// losses by 1.5, then adding 20. Other targets keep 76 to 100 percent
// of their gains and take the reciprocal penalty on losses.
static i32 net_value_of_location(hero* current_hero, HeroDestination& destination,
                       i32* strategic_map, pathCell* path_cell,
                       searchArray* search_array)
{
    NewmapCell* cell;
    TAdventureObjectType type;
    i32 value;
    type_point point = destination;

    cell = gpAdvManager->GetCell(point);
    type = cell->type;
    if (cell->is_trigger && akAdvObjectTypeTraits[type].m_stopOnTrigger
        && (GetMapExtra(point) & giCurPlayerBit)) {
        point = path_cell->last_point;
        destination.move_cost -= path_cell->cost;
        path_cell = search_array->get_cell(point, false);
        destination.move_cost += path_cell->cost;
    }

    value = strategic_map[point.x
                          + (point.y + point.z * MAP_HEIGHT) * MAP_WIDTH]
        + path_cell->barrier_value;
    // Keep an objective worth pursuing even across a losing fight.
    // The full bonus still leaves half its value after the penalty.
    if (path_cell->danger_value <= AI_DEFEAT_CUTOFF && value >= AI_OBJECTIVE_VALUE)
        path_cell->danger_value = -AI_OBJECTIVE_VALUE / 2;
    if (value >= AI_DEFEAT_CUTOFF)
        value += path_cell->danger_value;

    type_point monster;
    if (!akAdvObjectTypeTraits[type].m_stopOnTrigger
        && gpAdvManager->FindAdjacentMonster(destination, monster,
                                             destination)
        && path_cell->monster != monster
        && value >= AI_DEFEAT_CUTOFF)
        value += AI_value_of_event(current_hero, monster,
                                   destination.move_cost);

    if (destination.x == current_hero->targetX
        && destination.y == current_hero->targetY
        && destination.z == current_hero->targetZ) {
        if (value < 0)
            value = static_cast<float>(value) / kTargetDestinationScale;
        else
            value = static_cast<float>(value) * kTargetDestinationScale;
        value += 20;
        if (current_hero->target_is_critical)
            destination.is_critical = true;
    } else {
        i32 factor = Random(1, 25) + 75;
        if (value <= 0)
            // A lost fight counts twice here, and the product can pass the range
            // of i32. The original keeps its low 32 bits. Without the step
            // through i64 other compilers give the smallest i32 instead.
            value = static_cast<i32>(static_cast<i64>(value * (100.0 / factor)));
        else {
            value = value * factor / 100;
            if (value < 1)
                value = 1;
        }
    }
    return value;
}

static void unblock_lith(hero* current_hero,
                        HeroDestination& destination,
                        i32& best_distance)
{
    bool was_on_map = current_hero->is_on_map();
    current_hero->restore_cell();
    NewmapCell* cell =
        gpGame->get_cell(current_hero->get_location());

    if (!cell->is_trigger
        || (cell->type == TOWN
            && gpGame->GetTown(cell->extraInfo)->playerOwner == current_hero->playerOwner)
        || cell->type == SANCTUARY) {
        if (was_on_map)
            current_hero->obscure_cell();
        return;
    }

    type_point point;
    pathCell* currentPathCell;
    i32 closest = 0;
    point.z = current_hero->mapZ;
    for (EMapDirection direction = MAP_DIRECTION_NORTH; direction < MAP_DIRECTION_COUNT;
         direction = EMapDirection(direction + 1)) {
        point.x = current_hero->mapX + normalDirTable[direction].m_x;
        point.y = current_hero->mapY + normalDirTable[direction].m_y;
        if (!point.is_valid())
            continue;
        cell = gpGame->worldMap.cell(point.x, point.y, point.z);
        if (cell->is_trigger)
            continue;
        if (GetMapExtra(point.x, point.y, point.z) & MAP_EXTRA_MONSTER)
            continue;
        currentPathCell = gpSearchArray->get_cell(point, false);
        if (!currentPathCell->visited)
            continue;
        if (destination.x >= 0 && closest <= currentPathCell->cost)
            continue;
        if (gpSearchArray->get_danger_value(point) < 0)
            continue;
        closest = currentPathCell->cost;
        destination.x = point.x;
        destination.y = point.y;
        destination.z = point.z;
        destination.is_critical = false;
        best_distance = 0;
    }
    if (was_on_map)
        current_hero->obscure_cell();
}

// Compare the two scores only after accounting for the value of the
// event itself. A zero-value event must improve the score even when
// the destination is critical.
static bool preferDestination(const HeroDestination& candidate, i32 score, i32 distance,
                              const HeroDestination& best, i32 bestScore, i32 bestDistance)
{
    if (candidate.value == 0 && score <= bestScore)
        return false;
    if (candidate.is_critical)
        return true;

    // The search skips zero-value events once it has a positive one.
    // A positive event can still displace a zero-value destination.
    const bool samePriority = (best.value == 0 && candidate.value == 0)
        || (best.value > 0 && candidate.value > 0);
    if (!samePriority)
        return true;

    if (best.is_nearby != candidate.is_nearby)
        return candidate.is_nearby;
    if (candidate.is_nearby && bestDistance != distance)
        return distance < bestDistance;
    return score > bestScore;
}

// Compare destinations by value per 100 movement points. A critical
// destination ends the search. Otherwise nearby targets get priority
// while we own a town. A trigger one step away can count as nearby
// even beyond the usual 21 percent of a day's movement.
i32 AI_choose_destination(hero* current_hero, i32 max_distance,
                        HeroDestination& best_point,
                        i32& best_raw_value,
                        bool allow_spells,
                        bool explore_mode)
{
    std::vector<HeroDestination> destinations(0);
    HeroDestination point;
    i32 mapCells = MAP_WIDTH * MAP_HEIGHT * gpGame->GetNumMapLevels();
    i32 raw_value = find_all_destinations(current_hero, gpSearchArray,
                                          destinations, max_distance, false,
                                          allow_spells, explore_mode);
    i32* strategicMap = new i32[mapCells];
    memset(strategicMap, 0, mapCells * sizeof(i32));
    mark_strategic_map(current_hero, strategicMap, destinations);

    i16 i;
    type_point start(current_hero->get_location());
    i32 nearby_cost = current_hero->maxMobility * 21 / 100;
    i32 best_distance = 0x7fff;
    const bool no_towns = !gpGame->player[giCurPlayer].numTowns;
    pathCell* cell;
    best_point.is_critical = false;

    if (best_point.x < 0) {
        best_point.is_nearby = false;
        if (raw_value < 0) {
            best_point.value = 0;
        } else {
            best_point.value = 1;
            if (!gpSearchArray->limit_was_reached())
                unblock_lith(current_hero, best_point, best_distance);
        }
    } else {
        best_distance = best_point.move_cost;
        raw_value = best_raw_value;
        if (best_point.move_cost > BASE_TERRAIN_COST)
            raw_value = best_raw_value * BASE_TERRAIN_COST / best_point.move_cost;
        // Retail bug: the search may have been too short to reach the old
        // target. Its cell is then empty with a cost of zero, so a far
        // target counts as nearby and wins over better ones.
        cell = gpSearchArray->get_cell(best_point, false);
        best_point.is_nearby = (cell->last_point == start || cell->cost <= nearby_cost)
            && cell->adjusted_cost <= cell->cost
            && raw_value >= 0 && !no_towns;
    }

    for (i = 0; i < destinations.size(); ++i) {
        point = destinations[i];
        if (best_point.value > 0 && point.value == 0)
            continue;

        cell = gpSearchArray->get_cell(point, false);
        // Check proximity before the appraisal can refund the last step.
        const bool adjacentTrigger = cell->last_point == start
            && gpGame->get_cell(*cell)->is_trigger;
        const bool shortTrip = cell->cost <= nearby_cost && point.move_cost <= nearby_cost;
        point.is_nearby = (adjacentTrigger || shortTrip)
            && cell->adjusted_cost <= cell->cost && !no_towns;

        const i32 candidateRaw = net_value_of_location(
            current_hero, point, strategicMap, cell, gpSearchArray);
        i32 value = candidateRaw;
        if (candidateRaw > 0 && point.move_cost > BASE_TERRAIN_COST) {
            value = candidateRaw * BASE_TERRAIN_COST / point.move_cost;
            if (value < 1)
                value = 1;
        }
        if (value < 0)
            point.is_nearby = false;
        gpAdvManager->advWindow->animate_bottom_view(false);

        if (!preferDestination(point, value, cell->cost,
                               best_point, raw_value, best_distance))
            continue;

        best_point = point;
        best_distance = cell->cost;
        raw_value = value;
        best_raw_value = candidateRaw;
        if (best_point.is_critical)
            break;
    }

    if (best_distance > current_hero->currMobility)
        best_distance -= current_hero->currMobility;
    else
        best_distance = 0;
    current_hero->targetX = best_point.x;
    current_hero->targetY = best_point.y;
    current_hero->targetZ = best_point.z;
    current_hero->target_is_critical = best_point.is_critical;
    current_hero->target_distance = static_cast<u16>(best_distance);
    delete[] strategicMap;
    return raw_value;
}

void AI_build_ship(const hero* our_hero, i32 x, i32 y, i32 z);

// Hide the mouse during a visible move and restore the old drawing flag.
static void ConsiderHidingMouse(hero* current_hero, EMapDirection direction)
{
    if (gpMouseManager->IsVis()
        && gpAdvManager->GetMoveShowIt(current_hero, direction)) {
        i32 saveDraw = bShowIt;
        bShowIt = 1;
        gpMouseManager->HidePointer();
        bShowIt = saveDraw;
    }
}

bool attempt_step(hero* current_hero, pathCell& path_cell,
                 bool bStandEnd, bool first_step)
{
    NewmapCell* cell;
    i32 bNoMove;
    i32 bFoughtBattle;
    type_point trigger_point;
    ConsiderHidingMouse(current_hero, path_cell.get_map_direction());

    trigger_point = path_cell;
    cell = gpGame->get_cell(trigger_point);

    if (path_cell.in_boat && !(current_hero->flags & hero::HERO_FLAG_IN_BOAT)) {
        if (!(cell->type == BOAT && cell->is_trigger)) {
            gpAdvManager->StopCursor(true);
            // Retail bug: the route does not count on Summon Boat when a
            // boat already lies beside the hero, and plans to build a ship.
            // Here the hero casts the spell anyway. If the boat lands off
            // the route, the computer plans the same route again, until the
            // mana is gone.
            if (current_hero->can_summon_boat()) {
                // Retail bug: the spell picks any open water beside the
                // hero, not the tile of the route. If a map event covers
                // the only water there, no boat comes, no mana is spent and
                // the computer tries again forever.
                if (first_step)
                    gpAdvManager->CastSpell(eSpellSummonBoat);
                return false;
            }
            if (cell->can_build_ship)
                AI_build_ship(current_hero, trigger_point.x,
                            trigger_point.y, trigger_point.z);
        }
    }

    i32 savedX = current_hero->targetX;
    i32 savedY = current_hero->targetY;
    i32 savedZ = current_hero->targetZ;

    bool retargeted =
        path_cell.flying && path_cell.can_stop && cell->is_trigger;
    if (retargeted) {
        current_hero->targetX = trigger_point.x;
        current_hero->targetY = trigger_point.y;
        current_hero->targetZ = trigger_point.z;
    }

    cell = gpAdvManager->MoveHero(
        path_cell.get_map_direction(), bStandEnd, trigger_point, &bNoMove, true,
        &bFoughtBattle, false);
    if (retargeted) {
        current_hero->targetX = savedX;
        current_hero->targetY = savedY;
        current_hero->targetZ = savedZ;
    }

    if (current_hero->playerOwner != giCurPlayer)
        return false;

    if (cell == NULL && bNoMove != 0)
        current_hero->currMobility = 0;
    if (cell != NULL) {
        gpAdvManager->DoAIEvent(cell, current_hero, trigger_point);
        if (gpCurPlayer->currHero == eHeroNone)
            return false;
        if (cell->get_map_object() == HUT_OF_MAGI
            && cell->cell_is_trigger())
            AI_player[current_hero->playerOwner].clear_magus_hut_value();
        AI_set_hero_bonuses(current_hero);
    }

    return cell == NULL && bNoMove == 0 && bFoughtBattle == 0;
}

static void build_path(hero* current_hero, searchArray* search_array,
                      std::vector<pathCell>& path,
                      HeroDestination& destination)
{
    const pathCell* currentPathCell;
    // Never read.
    // The search_array parameter is ignored. Every step comes from
    // gpSearchArray.
    path.clear();
    // Take the full path. Even the largest 16-bit cell cost passes this limit.
    gpSearchArray->BuildPath(current_hero, 99999);
    i32 i = gpSearchArray->get_path_steps();
    if (i == 0) {
        current_hero->currMobility = 0;
        return;
    }

    while (i-- > 0) {
        currentPathCell = gpSearchArray->get_step_cell(i);
        const type_point& previous = currentPathCell->last_point;
        if (currentPathCell->flying
            && (abs(currentPathCell->x - previous.x) > 1
                || abs(currentPathCell->y - previous.y) > 1
                || currentPathCell->z != previous.z)) {
            destination.x = previous.x;
            destination.y = previous.y;
            destination.z = previous.z;
            current_hero->targetX = previous.x;
            current_hero->targetY = previous.y;
            current_hero->targetZ = previous.z;
            return;
        }
        path.push_back(*currentPathCell);
    }
}

static bool check_move_spell(hero* current_hero,
                                    std::vector<pathCell>& path,
                                    i32 step, SpellID spell,
                                    bool already_active)
{
    i32 i;
    for (i = step; i < path.size(); ++i) {
        if (path[i].can_stop)
            break;
    }

    if (i == path.size()) {
        if (step == 0)
            current_hero->currMobility = 0;
        return false;
    }

    i32 moveCost = path[i].cost;
    if (step > 0)
        moveCost -= path[step - 1].cost;

    i32 mobility = current_hero->currMobility;
    if (mobility < moveCost) {
        if (step == 0)
            current_hero->currMobility = 0;
        return false;
    }

    if (!already_active) {
        gpAdvManager->StopCursor(true);
        gpAdvManager->CastSpell(spell);
    }
    return true;
}

// Test Dimension Door from here and from the next possible stops.
// Wait if a later jump saves more movement.
static bool attempt_teleport(hero* current_hero,
                                     std::vector<pathCell>& path,
                                     i32 step)
{
    // Minimum savings as a percentage of a day's movement. If we can
    // afford two casts with 20 mana in reserve, a shortcut normally
    // has to save 150%, even if we can only cast once more today.
    static i32 const_thresholds[] = {
        1000, 150, 100, 75, 50, 25
    };
    i32 mana_cost;
    i32 mastery;
    i32 castsAllowed;
    i32 threshold;
    i32 castsRemaining;
    bool targetIsManaSource;
    TAdventureObjectType targetType;
    i32 pathIndex;
    i32 i;
    bool will_teleport;
    i32 start_cost;
    u8 in_boat;

    if (!path[step].last_can_stop)
        return false;
    if (!current_hero->SpellIsAvailable(eSpellDimensionWalk))
        return false;
    if (current_hero->get_special_terrain() == CURSED_GROUND)
        return false;

    mana_cost = current_hero->GetManaCost(eSpellDimensionWalk);
    if (mana_cost + philAI::TRAVEL_MANA_RESERVE > current_hero->mana)
        return false;

    mastery = current_hero->get_spell_level(eSpellDimensionWalk);
    castsAllowed = akSpellTraits[eSpellDimensionWalk].m_mastery_bonus[mastery];
    if (current_hero->dWalkSpellsCast >= castsAllowed) {
        if (path[step].dimension_door) {
            if (step == 0)
                current_hero->currMobility = 0;
            return true;
        }
        return false;
    }

    castsRemaining = (current_hero->mana - philAI::TRAVEL_MANA_RESERVE) / mana_cost;
    // Redundant.
    // The target type determines this flag below.
    targetIsManaSource = false;
    targetType = gpGame->get_cell(current_hero->get_target())->type;
    targetIsManaSource = targetType == MAGIC_WELL || targetType == MAGIC_SPRING;
    const i32 maxCastsPriced = sizeof(const_thresholds) / sizeof(const_thresholds[0]);
    if (castsRemaining > maxCastsPriced)
        castsRemaining = maxCastsPriced;
    threshold = const_thresholds[castsRemaining - 1]
                * current_hero->maxMobility / 100;
    if (targetIsManaSource && castsRemaining > 1)
        threshold = 200;

    pathIndex = step - 1;
    in_boat = (current_hero->flags & hero::HERO_FLAG_IN_BOAT) != 0;
    type_point start_point = current_hero->get_location();
    i32 candidateDestination;
    i32 destination_index = -1;
    i32 savings;
    i32 best_savings = 0;

    do {
        will_teleport = false;
        // The shortcut estimate uses the Expert price at every mastery.
        if (pathIndex < 0)
            start_cost = EXPERT_TELEPORT_MOVE_COST;
        else
            start_cost = path[pathIndex].cost + EXPERT_TELEPORT_MOVE_COST;

        savings = 0;
        candidateDestination = -1;
        // Dimension Door reaches this 19 by 17 rectangle on one level.
        // Land only on a safe stop with the same boat status.
        //
        //         -9       0       +9  x
        //     -8   +---------------+
        //      0   |       @       |   @ proposed takeoff
        //     +8   +---------------+
        //      y
        for (i = pathIndex + 1; i < path.size(); ++i) {
            if (path[i].dimension_door)
                will_teleport = true;
            if (!path[i].can_stop)
                continue;
            if (abs(path[i].x - start_point.x) > advManager::DIMENSION_DOOR_REACH_X
                || abs(path[i].y - start_point.y) > advManager::DIMENSION_DOOR_REACH_Y
                || path[i].z != start_point.z)
                continue;
            if (gpGame->get_cell(path[i])->is_trigger)
                continue;
            if (path[i].in_boat != in_boat)
                continue;

            savings = path[i].cost - start_cost;
            if (targetIsManaSource && savings > 0 && i + 2 == path.size())
                will_teleport = true;
            if (!will_teleport && savings < threshold)
                continue;
            candidateDestination = i;
        }

        if (pathIndex < step && candidateDestination < 0)
            return false;

        if (destination_index < 0 || savings > best_savings) {
            if (pathIndex >= step)
                return false;
            best_savings = savings;
            destination_index = candidateDestination;
        }

        while (++pathIndex < destination_index) {
            if (!path[pathIndex].can_stop
                || path[pathIndex].dimension_door) {
                pathIndex = destination_index;
                break;
            }
            if (path[pathIndex].z == start_point.z
                && path[pathIndex].in_boat == in_boat) {
                start_point = path[pathIndex];
                break;
            }
        }
    } while (pathIndex < destination_index);

    // Retail bug: The AI spends mana and a daily Dimension Door cast
    // but keeps its movement points. The 200 points above only affect
    // the shortcut estimate.
    gpAdvManager->TeleportTo(current_hero, path[destination_index], NULL, false, true, false);
    current_hero->UseSpell(mana_cost);
    ++current_hero->dWalkSpellsCast;
    return true;
}

static void check_gate_purchase(type_point point)
{
    i32 town_id = gpGame->GetTownId(point.x, point.y, point.z);
    if (town_id < 0)
        return;
    town* currentTown = gpGame->GetTown(town_id);
    if (currentTown->HasBuilding(CASTLE_GATE_ID, true))
        return;
    currentTown->buy_building(CASTLE_GATE_ID);
}

// Try Castle Gate or Town Portal, then Dimension Door, Fly or Water
// Walk before taking an ordinary step. At a stop with at least 100
// movement points left, reconsider any noncritical destination.
void AI_AttemptMove(hero* current_hero, HeroDestination& best_point,
                   i32& best_raw_value, bool explore_mode)
{
    std::vector<pathCell> path;
    i32 max_distance;
    i32 step;

    if (gpCurPlayer->puzzle_guess == current_hero->get_location()
        && current_hero->get_location() == current_hero->get_target()) {
        if (current_hero->currMobility == current_hero->maxMobility)
            gpAdvManager->ProcessSearch(current_hero->mapX, current_hero->mapY,
                                        current_hero->mapZ);
        else
            current_hero->currMobility = 0;
        return;
    }

    build_path(current_hero, gpSearchArray, path, best_point);
    if (path.size() == 0) {
        current_hero->currMobility = 0;
        return;
    }

    if (path[0].m_startAtTrigger) {
        gpAdvManager->MobilizeCurrHero();
        NewmapCell* cell = gpGame->get_cell(current_hero->get_location());
        gpAdvManager->DoAIEvent(cell, current_hero,
                                current_hero->get_location());
        return;
    }

    step = min(static_cast<i32>(path.size()) - 1, 7);
    max_distance = min(path[step].cost, current_hero->currMobility);
    max_distance = max(max_distance, 350);
    bool first_step = true;
    bool standEnd = false;
    i32 total_cost = 0;

    for (step = 0; step < path.size(); ++step) {
        if (path[step].castle_gate) {
            check_gate_purchase(current_hero->get_location());
            check_gate_purchase(path[step]);
            current_hero->currMobility = max(current_hero->currMobility - 100, 0);
            gpAdvManager->TeleportTo(current_hero, path[step], NULL,
                                     false, true, false);
            return;
        }

        if (path[step].town_portal && step == 0) {
            gpAdvManager->TeleportTo(current_hero, path[step], NULL,
                                     false, true, false);
            current_hero->UseSpell(
                current_hero->GetManaCost(eSpellPortal));
            current_hero->currMobility -=
                current_hero->get_spell_level(eSpellPortal) == eMasteryExpert
                    ? EXPERT_TELEPORT_MOVE_COST : TELEPORT_MOVE_COST;
            if (current_hero->currMobility < 0)
                current_hero->currMobility = 0;
            return;
        }

        if (attempt_teleport(current_hero, path, step))
            return;

        // In ERA a hero who knows only Water Walk walks where the path flies
        // over water, and stops when the spell already works (0x43020E).
        bool walks = path[step].water_walking;
        if (path[step].flying && Era::plugins() && !current_hero->IsFlying(false)
            && !current_hero->SpellIsAvailable(eSpellFlight)
            && current_hero->SpellIsAvailable(eSpellWaterWalk)) {
            if (current_hero->waterWalkLevel != eMasteryInvalid)
                return;
            walks = true;
        } else if (path[step].flying) {
            if (!check_move_spell(current_hero, path, step, eSpellFlight,
                                  current_hero->IsFlying(false)))
                return;
        }

        if (walks) {
            if (!check_move_spell(
                    current_hero, path, step, eSpellWaterWalk,
                    current_hero->IsFlying(false)
                        || current_hero->CanWalkOnWater(false)))
                return;
        }

        if (step + 1 >= path.size())
            standEnd = true;
        else if (static_cast<i32>(path[step + 1].cost) - total_cost
                 > current_hero->currMobility)
            standEnd = true;

        if (!attempt_step(current_hero, path[step], standEnd, first_step))
            return;
        if (standEnd)
            return;

        first_step = false;
        best_point.move_cost -=
            static_cast<i32>(path[step].cost) - total_cost;
        if (best_point.move_cost < 0)
            best_point.move_cost = 0;
        total_cost = path[step].cost;

        if (path[step].can_stop
            && current_hero->currMobility >= BASE_TERRAIN_COST
            && !best_point.is_critical) {
            type_point destination = best_point;
            AI_choose_destination(current_hero, max_distance, best_point,
                                  best_raw_value, false, explore_mode);
            if (destination != best_point) {
                build_path(current_hero, gpSearchArray, path, best_point);
                step = -1;
                total_cost = 0;
                first_step = true;
            }
        }
    }
}

// Try the recruit on the town square with copies of the army and
// funds. Count prizes behind a monster only if they outweigh it. Share
// the result with friendly heroes the search also reached.
static i32 value_of_hiring(town* current_town, hero* candidate,
                          searchArray& search_array)
{
    i16 player_id = current_town->playerOwner;
    playerData* player = &gpGame->player[current_town->playerOwner];
    armyGroup hero_army = candidate->heroArmy;
    armyGroup town_army = current_town->get_army();
    i32 resources[NUM_RESOURCES];
    i16 population[TOWN_DWELLING_SLOTS];
    type_AI_creature_purchaser purchaser(player_id, current_town);

    // This trial restores the hero and never accepts its purchases.
    Era::Troops::Trade preview(candidate->heroArmy, &town_army);
    candidate->playerOwner = static_cast<char>(player_id);
    candidate->turnExperienceToRVRatio = 0;
    memcpy(resources, player->resources, sizeof(resources));
    memcpy(population, current_town->population, sizeof(population));
    player->resources[GOLD] -= gHeroGoldCost;

    bool hasAlliance =
        candidate->IsWieldingArtifact(eArtifactAngelicAlliance)
        || player->hasGivenArtifact(eArtifactAngelicAlliance);
    purchaser.do_swap(candidate, &town_army, NULL, hasAlliance);
    purchaser.do_purchase(&candidate->heroArmy, candidate->GetMorale(NULL, false, true),
                          &town_army, player->resources, false, hasAlliance);

    std::vector<HeroDestination> destinations;
    candidate->mapX = current_town->mapX;
    candidate->mapY = current_town->mapY;
    candidate->mapZ = current_town->mapZ;
    find_all_destinations(candidate, &search_array, destinations, 0x7fff,
                          true, false, false);

    std::vector<pathCell*> monsters;
    i32 i;
    NewmapCell* mapCell;
    pathCell* cell;
    pathCell* monster_cell;
    HeroDestination destination;
    i32 value;
    i32 totalValue = 0;
    for (i = 0; i < destinations.size(); ++i) {
        destination = destinations[i];
        cell = search_array.get_cell(destination, false);
        value = destination.value;
        mapCell = gpAdvManager->GetCell(destination);
        if (mapCell->type == HERO && mapCell->is_trigger
            && gpGame->GetHero(mapCell->GetHeroId())->playerOwner == player_id) {
            cell->barrier_value = value;
            continue;
        }
        if (cell->barrier_value < 0
            && cell->monster.x < NO_MAP_COORDINATE) {
            monster_cell = search_array.get_cell(cell->monster, false);
            if (monster_cell->visited) {
                monsters.push_back(monster_cell);
                monster_cell->visited = 0;
            }
            monster_cell->barrier_value += value;
        } else {
            totalValue += value;
        }
    }
    for (i = 0; i < monsters.size(); ++i) {
        monster_cell = monsters[i];
        if (monster_cell->barrier_value > 0)
            totalValue += monster_cell->barrier_value;
    }

    i32 heroes_touched = 1;
    hero* other = NULL;
    i32 best_hero_value = 0;
    for (i = 0; i < player->numHeroes; ++i) {
        other = gpGame->GetHero(player->heroes[i]);
        if (other->mapZ != candidate->mapZ)
            continue;
        cell = search_array.get_cell(
            type_point(other->mapX, other->mapY, other->mapZ), false);

        if (cell->visited) {
            ++heroes_touched;
            value = cell->barrier_value;
            if (cell->monster.x < NO_MAP_COORDINATE) {
                monster_cell = search_array.get_cell(cell->monster, false);
                if (monster_cell->barrier_value < 0)
                    value += monster_cell->barrier_value;
            }
            if (value > best_hero_value)
                best_hero_value = value;
        }
    }
    totalValue += best_hero_value;

    candidate->playerOwner = NO_PLAYER;
    candidate->heroArmy = hero_army;
    memcpy(player->resources, resources, sizeof(resources));
    memcpy(current_town->population, population, sizeof(population));
    return totalValue / heroes_touched;
}

// Price the recruit's backpack and equipped artifacts for this player.
static i32 total_artifact_value(hero* candidate, i32 player_id)
{
    i32 i;
    i32 j;
    i32 total = 0;
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        type_artifact backpackArtifact(
            candidate->get_backpack(i).type);
        total += AI_get_value_of_artifact(backpackArtifact, player_id);
    }
    for (j = 0; j < kNumArtifactSlots; ++j) {
        type_artifact equippedArtifact(
            candidate->get_artifact(TArtifactSlot(j)).type);
        total += AI_get_value_of_artifact(equippedArtifact, player_id);
    }
    return total;
}

static bool consider_hiring(i32 player_id, hero* candidate)
{
    i32 total;
    i32 i;
    i32 j;
    i32 townId;
    town* currentTown;
    const i32* creature_cost;
    TCreatureType type;
    playerData& player = gpGame->player[player_id];
    i32 base_value;
    i32 bestValue;
    town* bestTown;
    i32* cost;

    total = total_artifact_value(candidate, player_id);
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        type = candidate->heroArmy.armies[i];
        if (type != eCreatureNone) {
            creature_cost = akCreatureTypeTraits[type].cost;
            for (j = 0; j < NUM_RESOURCES; ++j)
                total += player.ai.resource_value[j] * creature_cost[j]
                    * candidate->heroArmy.numTroops[i];
        }
    }

    bestTown = NULL;
    searchArray search_array;
    bestValue = player.ai.resource_value[GOLD] * gHeroGoldCost
        * player.numHeroes;
    if (bestValue > total
        && player.resources[GOLD] < gHeroGoldCost * player.numHeroes)
        return false;

    for (i = 0; i < player.numTowns; ++i) {
        townId = player.towns[i];
        currentTown = gpGame->GetTown(townId);
        if (currentTown->occupyingHero >= 0)
            continue;
        base_value = total;
        if (!currentTown->HasBuilding(TAVERN_ID, true)) {
            if (!currentTown->can_build(TAVERN_ID))
                continue;
            if (!CanBuy(currentTown, TAVERN_ID))
                continue;
            cost = currentTown->get_build_cost_array(TAVERN_ID);
            base_value -= AI_resource_cost(player_id, cost);
        }
        base_value += value_of_hiring(currentTown, candidate, search_array);
        if (base_value > bestValue) {
            bestValue = base_value;
            bestTown = currentTown;
        }
    }
    if (bestTown == NULL)
        return false;

    if (!bestTown->HasBuilding(TAVERN_ID, true)) {
        if (!bestTown->buy_building(TAVERN_ID))
            return false;
        if (player.resources[GOLD] < gHeroGoldCost)
            return false;
    }
    bestTown->hire(candidate, player_id);
    return true;
}

// Try owned town docks before checking claimed map shipyards.
static town* get_shipyard_town(const playerData* player, i32 x, i32 y,
                             i32 z)
{
    town* currentTown;
    for (i32 i = 0; i < player->numTowns; ++i) {
        currentTown = gpGame->GetTown(player->towns[i]);
        if (currentTown->boatX == x && currentTown->boatY == y
            && currentTown->mapZ == z)
            return currentTown;
    }
    return NULL;
}

static bool get_map_shipyard(const playerData* player, i32 x,
                                    i32 y, i32 z)
{
    NewmapCell* cell;
    for (u32 i = 0; i < player->shipyards.size(); ++i) {
        if (player->shipyards[i].z != z)
            continue;
        cell = gpGame->get_cell(player->shipyards[i]);
        if (cell->shipyard_info.boatX == x && cell->shipyard_info.boatY == y)
            return true;
    }
    return false;
}

void AI_build_ship(const hero* our_hero, i32 x, i32 y, i32 z)
{
    if (our_hero->belongs_to_human() && !gbGoSolo)
        return;

    playerData* player = &gpGame->player[our_hero->playerOwner];
    town* shipyardTown = get_shipyard_town(player, x, y, z);
    if (!shipyardTown) {
        if (!get_map_shipyard(player, x, y, z))
            return;
    } else if (!shipyardTown->HasBuilding(DOCK_ID, true)
               && !shipyardTown->buy_building(DOCK_ID)) {
        return;
    }

    if (player->resources[WOOD] < BOAT_WOOD_COST
        || player->resources[GOLD] < BOAT_GOLD_COST)
        return;
    if (gpGame->CreateBoat(x, y, z, our_hero->playerOwner,
                           false, BOAT_TYPE_SHIPYARD) == -1)
        return;
    player->resources[GOLD] -= BOAT_GOLD_COST;
    player->resources[WOOD] -= BOAT_WOOD_COST;
}

i32 AI_get_ship_cost(const hero* our_hero, type_point point)
{
    playerData* player = &gpGame->player[our_hero->playerOwner];
    town* shipyardTown =
        get_shipyard_town(player, point.x, point.y, point.z);
    i32 cost[NUM_RESOURCES];
    memset(cost, 0, sizeof cost);

    if (!shipyardTown) {
        if (!get_map_shipyard(player, point.x, point.y, point.z))
            return -200000;
    } else if (!shipyardTown->HasBuilding(DOCK_ID, true)) {
        shipyardTown->get_build_cost(DOCK_ID, cost);
    }

    cost[WOOD] += BOAT_WOOD_COST;
    cost[GOLD] += BOAT_GOLD_COST;
    return -AI_resource_cost(player, cost);
}

bool type_AI_player::hire_heroes()
{
    // By difficulty d, 0 (Easy) to 4: a computer player hires up to
    // d + 2 heroes, and none beyond its first once the live computer
    // players hold 8 + 3 * d heroes together.
    static i32 hero_limits[GAME_DIFFICULTY_COUNT] = { 2, 3, 4, 5, 6 };
    static i32 global_limits[GAME_DIFFICULTY_COUNT] = { 8, 11, 14, 17, 20 };
    playerData* player = &gpGame->player[team];
    hero* first = NULL;
    hero* second = NULL;
    if (player->numHeroes >= Era::maxHeroes())
        return false;
    if (player->resources[GOLD] < gHeroGoldCost)
        return false;
    if (player->numHeroes >= hero_limits[gpGame->sSetup.difficulty])
        return false;

    i32 globalHeroes = 0;
    for (i32 playerId = 0; playerId < kNumPlayers; ++playerId) {
        if (!gpGame->playerDead[playerId]
            && !gpGame->IsHuman(playerId)) {
            globalHeroes += gpGame->player[playerId].numHeroes;
        }
    }
    if (player->numHeroes > 0
        && globalHeroes >= global_limits[gpGame->sSetup.difficulty]) {
        return false;
    }

    THeroID heroId = player->recruits[0];
    i32 firstValue;
    i32 secondValue;
    if (heroId != eHeroNone) {
        first = gpGame->GetHero(heroId);
        firstValue = total_artifact_value(first, team);
    }
    heroId = player->recruits[1];
    if (heroId != eHeroNone) {
        second = gpGame->GetHero(heroId);
        secondValue = total_artifact_value(second, team);
    }

#if HOMM3_FIX_BUGS
    if (!first || (second && secondValue > firstValue)) {
#else
    // Retail bug: An empty second recruit slot leaves secondValue
    // uninitialized. A stale high value can skip the first hero.
    if (!first || secondValue > firstValue) {
#endif
        if (!second)
            return false;
        return consider_hiring(team, second);
    }
    if (!second || secondValue < firstValue)
        return consider_hiring(team, first);
    if (second->get_primary_skill_total()
        > first->get_primary_skill_total())
        return consider_hiring(team, second);
    return consider_hiring(team, first);
}

i32 AI_value_of_observatory(type_point origin, i32 player_id, i32 range)
{
    type_point point;
    u16 bPlayerBit = static_cast<u16>(1 << player_id);
    double distance = static_cast<double>(range) + 0.5;
    i32 value = 0;
    NewmapCell* cell;
    RECT rect;
    rect.left = max(origin.x - range, 0);
    rect.right = min(origin.x + range + 1, MAP_WIDTH);
    rect.top = max(origin.y - range, 0);
    rect.bottom = min(origin.y + range + 1, MAP_HEIGHT);
    point.z = origin.z;

    for (point.y = static_cast<i16>(rect.top); point.y < rect.bottom;
         ++point.y) {
        for (point.x = static_cast<i16>(rect.left); point.x < rect.right;
             ++point.x) {
            const i32 distanceSquared =
                (point.y - origin.y) * (point.y - origin.y)
                + (point.x - origin.x) * (point.x - origin.x);
            if (sqrt(static_cast<double>(distanceSquared)) > distance)
                continue;
            if (GetMapExtra(point.x, point.y, point.z) & bPlayerBit)
                continue;

            ++value;
            cell = gpGame->get_cell(point);
            if (!cell->is_trigger)
                continue;
            value += AI_event_visibility_values[cell->type];
        }
    }
    return value;
}

// Each row gives an artifact, its effects and their arguments. A -1 ends
// the row and -100 ends the table.
extern const i32 g_aiArtifactEffectDefinitions[] = {
    eArtifactHolyGrail,
        ARTIFACT_EFFECT_INCOME, 5000, GOLD,
        ARTIFACT_EFFECT_CREATURE_GROWTH, 0, 5,
        ARTIFACT_EFFECT_CREATURE_GROWTH, 1, 4,
        ARTIFACT_EFFECT_CREATURE_GROWTH, 2, 3,
        ARTIFACT_EFFECT_CREATURE_GROWTH, 3, 2,
        ARTIFACT_EFFECT_CREATURE_GROWTH, 4, 1,
        ARTIFACT_EFFECT_CREATURE_GROWTH, 5, 1,
        ARTIFACT_EFFECT_CREATURE_GROWTH, 6, 1, -1,
    eArtifactCentaursAxe, ARTIFACT_EFFECT_MIGHT, 1, -1,
    eArtifactBlackshardOfTheDeadKnight, ARTIFACT_EFFECT_MIGHT, 2, -1,
    eArtifactGreaterGnollsFlail, ARTIFACT_EFFECT_MIGHT, 3, -1,
    eArtifactOgresClubOfHavoc, ARTIFACT_EFFECT_MIGHT, 4, -1,
    eArtifactSwordOfHellfire, ARTIFACT_EFFECT_MIGHT, 5, -1,
    eArtifactTitansGladius, ARTIFACT_EFFECT_MIGHT, 9, -1,
    eArtifactShieldOfTheDwarvenLords, ARTIFACT_EFFECT_MIGHT, 1, -1,
    eArtifactShieldOfTheYawningDead, ARTIFACT_EFFECT_MIGHT, 2, -1,
    eArtifactBucklerOfTheGnollKing, ARTIFACT_EFFECT_MIGHT, 3, -1,
    eArtifactTargOfTheRampagingOgre, ARTIFACT_EFFECT_MIGHT, 4, -1,
    eArtifactShieldOfTheDamned, ARTIFACT_EFFECT_MIGHT, 5, -1,
    eArtifactSentinelsShield, ARTIFACT_EFFECT_MIGHT, 9, -1,
    eArtifactHelmOfTheAlabasterUnicorn, ARTIFACT_EFFECT_KNOWLEDGE, 1, -1,
    eArtifactSkullHelmet, ARTIFACT_EFFECT_KNOWLEDGE, 2, -1,
    eArtifactHelmOfTheChaos, ARTIFACT_EFFECT_KNOWLEDGE, 3, -1,
    eArtifactCrownOfTheSupremeMagi, ARTIFACT_EFFECT_KNOWLEDGE, 4, -1,
    eArtifactHellstormHelmet, ARTIFACT_EFFECT_KNOWLEDGE, 5, -1,
    eArtifactThunderHelmet, ARTIFACT_EFFECT_KNOWLEDGE, 12, ARTIFACT_EFFECT_POWER, -3, -1,
    eArtifactBreastplateOfPetrifiedWood, ARTIFACT_EFFECT_POWER, 1, -1,
    eArtifactRibCage, ARTIFACT_EFFECT_POWER, 2, -1,
    eArtifactScalesOfTheGreaterBasilisk, ARTIFACT_EFFECT_POWER, 3, -1,
    eArtifactTunicOfTheCyclopsKing, ARTIFACT_EFFECT_POWER, 4, -1,
    eArtifactBreastplateOfBrimstone, ARTIFACT_EFFECT_POWER, 5, -1,
    eArtifactTitansCuirass, ARTIFACT_EFFECT_POWER, 12, ARTIFACT_EFFECT_KNOWLEDGE, -3, -1,
    eArtifactArmorOfWonder,
        ARTIFACT_EFFECT_MIGHT, 2,
        ARTIFACT_EFFECT_POWER, 1,
        ARTIFACT_EFFECT_KNOWLEDGE, 1, -1,
    eArtifactSandalsOfTheSaint,
        ARTIFACT_EFFECT_MIGHT, 4,
        ARTIFACT_EFFECT_POWER, 2,
        ARTIFACT_EFFECT_KNOWLEDGE, 2, -1,
    eArtifactCelestialNecklaceOfBliss,
        ARTIFACT_EFFECT_MIGHT, 6,
        ARTIFACT_EFFECT_POWER, 3,
        ARTIFACT_EFFECT_KNOWLEDGE, 3, -1,
    eArtifactLionsShieldOfCourage,
        ARTIFACT_EFFECT_MIGHT, 8,
        ARTIFACT_EFFECT_POWER, 4,
        ARTIFACT_EFFECT_KNOWLEDGE, 4, -1,
    eArtifactSwordOfJudgement,
        ARTIFACT_EFFECT_MIGHT, 10,
        ARTIFACT_EFFECT_POWER, 5,
        ARTIFACT_EFFECT_KNOWLEDGE, 5, -1,
    eArtifactHelmOfHeavenlyEnlightenment,
        ARTIFACT_EFFECT_MIGHT, 12,
        ARTIFACT_EFFECT_POWER, 6,
        ARTIFACT_EFFECT_KNOWLEDGE, 6, -1,
    eArtifactQuietEyeOfTheDragon, ARTIFACT_EFFECT_MIGHT, 2, -1,
    eArtifactRedDragonFlameTongue, ARTIFACT_EFFECT_MIGHT, 4, -1,
    eArtifactDragonScaleShield, ARTIFACT_EFFECT_MIGHT, 6, -1,
    eArtifactDragonScaleArmor, ARTIFACT_EFFECT_MIGHT, 8, -1,
    eArtifactDragonboneGreaves, ARTIFACT_EFFECT_POWER, 1, ARTIFACT_EFFECT_KNOWLEDGE, 1, -1,
    eArtifactDragonWingTabard, ARTIFACT_EFFECT_POWER, 2, ARTIFACT_EFFECT_KNOWLEDGE, 2, -1,
    eArtifactNecklaceOfDragonteeth, ARTIFACT_EFFECT_POWER, 3, ARTIFACT_EFFECT_KNOWLEDGE, 3, -1,
    eArtifactCrownOfDragonTooth, ARTIFACT_EFFECT_POWER, 4, ARTIFACT_EFFECT_KNOWLEDGE, 4, -1,
    eArtifactStillEyeOfTheDragon, ARTIFACT_EFFECT_LUCK, 1, ARTIFACT_EFFECT_MORALE, 1, -1,
    eArtifactCloverOfFortune, ARTIFACT_EFFECT_LUCK, 1, -1,
    eArtifactCardsOfProphecy, ARTIFACT_EFFECT_LUCK, 1, -1,
    eArtifactLadybirdOfLuck, ARTIFACT_EFFECT_LUCK, 1, -1,
    eArtifactBadgeOfCourage, ARTIFACT_EFFECT_MORALE, 1, -1,
    eArtifactCrestOfValor, ARTIFACT_EFFECT_MORALE, 1, -1,
    eArtifactGlyphOfGallantry, ARTIFACT_EFFECT_MORALE, 1, -1,
    eArtifactSpeculum, ARTIFACT_EFFECT_SCOUTING, 1, -1,
    eArtifactSpyglass, ARTIFACT_EFFECT_SCOUTING, 1, -1,
    eArtifactAmuletOfTheUndertaker, ARTIFACT_EFFECT_NECROMANCY, 5, -1,
    eArtifactVampiresCowl, ARTIFACT_EFFECT_NECROMANCY, 10, -1,
    eArtifactDeadMansBoots, ARTIFACT_EFFECT_NECROMANCY, 15, -1,
    eArtifactGarnitureOfInterference, ARTIFACT_EFFECT_COMBAT, 1, -1,
    eArtifactSurcoatOfCounterpoise, ARTIFACT_EFFECT_COMBAT, 3, -1,
    eArtifactBootsOfPolarity, ARTIFACT_EFFECT_COMBAT, 5, -1,
    eArtifactBowOfElvenCherrywood, ARTIFACT_EFFECT_SHOOTER_BONUS, 2, -1,
    eArtifactBowstringOfTheUnicornsMane, ARTIFACT_EFFECT_SHOOTER_BONUS, 5, -1,
    eArtifactAngelFeatherArrows, ARTIFACT_EFFECT_SHOOTER_BONUS, 7, -1,
    eArtifactBirdOfPerception, ARTIFACT_EFFECT_COMBAT, 1, -1,
    eArtifactStoicWatchman, ARTIFACT_EFFECT_COMBAT, 2, -1,
    eArtifactEmblemOfCognizance, ARTIFACT_EFFECT_COMBAT, 3, -1,
    eArtifactStatesmansMedal, ARTIFACT_EFFECT_COMBAT, 1, -1,
    eArtifactDiplomatsRing, ARTIFACT_EFFECT_COMBAT, 2, -1,
    eArtifactAmbassadorsSash, ARTIFACT_EFFECT_COMBAT, 3, -1,
    eArtifactBootsOfSpeed, ARTIFACT_EFFECT_MOVEMENT, 25, -1,
    eArtifactEquestriansGloves, ARTIFACT_EFFECT_MOVEMENT, 12, -1,
    eArtifactNecklaceOfOceanGuidance, ARTIFACT_EFFECT_MOVEMENT, 25, -1,
    eArtifactAngelWings, ARTIFACT_EFFECT_MOVEMENT, 50, -1,
    eArtifactCharmOfMana, ARTIFACT_EFFECT_SPELLCASTER, 2, -1,
    eArtifactTalismanOfMana, ARTIFACT_EFFECT_SPELLCASTER, 4, -1,
    eArtifactMysticOrbOfMana, ARTIFACT_EFFECT_SPELLCASTER, 6, -1,
    eArtifactCollarOfConjuring, ARTIFACT_EFFECT_DURATION, 1, -1,
    eArtifactRingOfConjuring, ARTIFACT_EFFECT_DURATION, 2, -1,
    eArtifactCapeOfConjuring, ARTIFACT_EFFECT_DURATION, 3, -1,
    eArtifactOrbOfTheFirmament, ARTIFACT_EFFECT_SCHOOL, eSchoolAir, 100, -1,
    eArtifactOrbOfSilt, ARTIFACT_EFFECT_SCHOOL, eSchoolEarth, 100, -1,
    eArtifactOrbOfTempestuousFire, ARTIFACT_EFFECT_SCHOOL, eSchoolFire, 100, -1,
    eArtifactOrbOfDrivingRain, ARTIFACT_EFFECT_SCHOOL, eSchoolWater, 100, -1,
    eArtifactRecantersCloak,
        ARTIFACT_EFFECT_ANTIMAGIC, MAX_SPELL_LEVEL_WITH_RECANTERS_CLOAK + 1, -1,
    eArtifactSpiritOfOppression, ARTIFACT_EFFECT_ANTIMORALE, -1,
    eArtifactHourglassOfTheEvilHour, ARTIFACT_EFFECT_ANTILUCK, -1,
    eArtifactTomeOfFireMagic, ARTIFACT_EFFECT_TOME, eSchoolFire, -1,
    eArtifactTomeOfAirMagic, ARTIFACT_EFFECT_TOME, eSchoolAir, -1,
    eArtifactTomeOfWaterMagic, ARTIFACT_EFFECT_TOME, eSchoolWater, -1,
    eArtifactTomeOfEarthMagic, ARTIFACT_EFFECT_TOME, eSchoolEarth, -1,
    eArtifactBootsOfLevitation, ARTIFACT_EFFECT_COMBAT, 5, -1,
    eArtifactGoldenBow, ARTIFACT_EFFECT_SHOOTER_BONUS, 5, -1,
    eArtifactSphereOfPermanence, ARTIFACT_EFFECT_COMBAT, 2, -1,
    eArtifactOrbOfVulnerability, ARTIFACT_EFFECT_COMBAT, 10, -1,
    eArtifactRingOfVitality, ARTIFACT_EFFECT_COMBAT, 1, -1,
    eArtifactRingOfLife, ARTIFACT_EFFECT_COMBAT, 1, -1,
    eArtifactVialOfLifeblood, ARTIFACT_EFFECT_COMBAT, 2, -1,
    eArtifactNecklaceOfSwiftness, ARTIFACT_EFFECT_COMBAT, 5, -1,
    eArtifactRingOfTheWayfarer, ARTIFACT_EFFECT_COMBAT, 5, -1,
    eArtifactCapeOfVelocity, ARTIFACT_EFFECT_COMBAT, 10, -1,
    eArtifactPendantOfDispassion, ARTIFACT_EFFECT_COMBAT, 1, -1,
    eArtifactPendantOfSecondSight, ARTIFACT_EFFECT_COMBAT, 10, -1,
    eArtifactPendantOfHoliness, ARTIFACT_EFFECT_COMBAT, 1, -1,
    eArtifactPendantOfLife, ARTIFACT_EFFECT_COMBAT, 5, -1,
    eArtifactPendantOfDeath, ARTIFACT_EFFECT_COMBAT, 5, -1,
    eArtifactPendantOfFreeWill, ARTIFACT_EFFECT_COMBAT, 1, -1,
    eArtifactPendantOfAgitation, ARTIFACT_EFFECT_COMBAT, 10, -1,
    eArtifactPendantOfTotalRecall, ARTIFACT_EFFECT_COMBAT, 1, -1,
    eArtifactPendantOfCourage, ARTIFACT_EFFECT_COMBAT, 10, -1,
    eArtifactEverflowingCrystalCloak, ARTIFACT_EFFECT_INCOME, 1, CRYSTAL, -1,
    eArtifactRingOfInfiniteGems, ARTIFACT_EFFECT_INCOME, 1, GEMS, -1,
    eArtifactEverpouringVialOfMercury, ARTIFACT_EFFECT_INCOME, 1, MERCURY, -1,
    eArtifactInexhaustableCartOfOre, ARTIFACT_EFFECT_INCOME, 1, ORE, -1,
    eArtifactEversmokingRingOfSulfur, ARTIFACT_EFFECT_INCOME, 1, SULFUR, -1,
    eArtifactInexhaustableCartOfLumber, ARTIFACT_EFFECT_INCOME, 1, WOOD, -1,
    eArtifactEndlessSackOfGold, ARTIFACT_EFFECT_INCOME, 1000, GOLD, -1,
    eArtifactEndlessBagOfGold, ARTIFACT_EFFECT_INCOME, 750, GOLD, -1,
    eArtifactEndlessPurseOfGold, ARTIFACT_EFFECT_INCOME, 500, GOLD, -1,
    eArtifactLegsOfLegion, ARTIFACT_EFFECT_CREATURE_GROWTH, 1, 5, -1,
    eArtifactHipsOfLegion, ARTIFACT_EFFECT_CREATURE_GROWTH, 2, 4, -1,
    eArtifactTorsoOfLegion, ARTIFACT_EFFECT_CREATURE_GROWTH, 3, 3, -1,
    eArtifactArmsOfLegion, ARTIFACT_EFFECT_CREATURE_GROWTH, 4, 2, -1,
    eArtifactHeadOfLegion, ARTIFACT_EFFECT_CREATURE_GROWTH, 5, 1, -1,
    eArtifactSeaCaptainsHat, ARTIFACT_EFFECT_MOVEMENT, 5, -1,
    eArtifactSpellbindersHat, ARTIFACT_EFFECT_SPELLCASTER, 20, -1,
    eArtifactShacklesOfWar, ARTIFACT_EFFECT_COMBAT, 5, -1,
    eArtifactOrbOfInhibition, ARTIFACT_EFFECT_ANTIMAGIC, 0, -1,
    eArtifactArmageddonsBlade,
        ARTIFACT_EFFECT_MIGHT, 6,
        ARTIFACT_EFFECT_POWER, 3,
        ARTIFACT_EFFECT_KNOWLEDGE, 6, -1,
    eArtifactVialOfDragonBlood, ARTIFACT_EFFECT_MIGHT, 10, -1,
    eArtifactAngelicAlliance, ARTIFACT_EFFECT_ANGELIC_ALLIANCE, -1,
    eArtifactCloakOfTheUndeadKing, ARTIFACT_EFFECT_UNDEAD_KING_CLOAK, -1,
    eArtifactElixirOfLife, ARTIFACT_EFFECT_ELIXIR_OF_LIFE, -1,
    eArtifactArmorOfTheDamned,
        ARTIFACT_EFFECT_COMBAT, 15,
        ARTIFACT_EFFECT_MIGHT, 6,
        ARTIFACT_EFFECT_SHOOTER_BONUS, 10, -1,
    eArtifactStatueOfLegion, ARTIFACT_EFFECT_STATUE_OF_LEGION, -1,
    eArtifactPowerOfTheDragonFather,
        ARTIFACT_EFFECT_MIGHT, 12,
        ARTIFACT_EFFECT_POWER, 6,
        ARTIFACT_EFFECT_KNOWLEDGE, 6,
        ARTIFACT_EFFECT_COMBAT, 10, -1,
    eArtifactTitansThunder, ARTIFACT_EFFECT_SPELL, eSpellTitansLightningBolt, -1,
    eArtifactAdmiralsHat, ARTIFACT_EFFECT_MOVEMENT, 12, -1,
    eArtifactBowOfTheSharpshooter, ARTIFACT_EFFECT_SHOOTER_BONUS, 7, -1,
    eArtifactWizardsWell, ARTIFACT_EFFECT_SPELLCASTER, 10, -1,
    eArtifactRingOfTheMagi, ARTIFACT_EFFECT_DURATION, 50, -1,
    eArtifactCornucopia,
        ARTIFACT_EFFECT_INCOME, 4, CRYSTAL,
        ARTIFACT_EFFECT_INCOME, 4, GEMS,
        ARTIFACT_EFFECT_INCOME, 4, MERCURY,
        ARTIFACT_EFFECT_INCOME, 4, SULFUR, -1,
    -100
};

std::vector<type_artifact_effect*> const_artifact_effects[kNumArtifactTypes];

// Replace each listed artifact's effects in table order.
static void initialize_artifact_effects()
{
    const i32* definition = g_aiArtifactEffectDefinitions;
    while (*definition >= 0) {
        TArtifact artifact = (TArtifact)*definition++;
        const_artifact_effects[artifact].clear();
        while (*definition >= 0) {
            EArtifactEffectKind kind = (EArtifactEffectKind)*definition++;
            type_artifact_effect* effect;
            switch (kind) {
                case ARTIFACT_EFFECT_MIGHT:
                    effect = new type_might_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_POWER:
                    effect = new type_power_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_KNOWLEDGE:
                    effect = new type_knowledge_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_MORALE:
                    effect = new type_morale_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_LUCK:
                    effect = new type_luck_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_SCOUTING:
                    effect = new type_scouting_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_NECROMANCY:
                    effect = new type_necromancy_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_COMBAT:
                    effect = new type_combat_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_MOVEMENT:
                    effect = new type_movement_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_SPELLCASTER:
                    effect = new type_spellcaster_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_DURATION:
                    effect = new type_duration_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_SCHOOL: {
                    TSpellSchool school = (TSpellSchool)*definition++;
                    effect = new type_school_artifact(
                        school, *definition++);
                    break;
                }
                case ARTIFACT_EFFECT_ANTIMAGIC:
                    effect = new type_antimagic_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_ANTIMORALE:
                    effect = new type_antimorale_artifact;
                    break;
                case ARTIFACT_EFFECT_ANTILUCK:
                    effect = new type_antiluck_artifact;
                    break;
                case ARTIFACT_EFFECT_TOME:
                    effect = new type_tome_artifact(
                        (TSpellSchool)*definition++);
                    break;
                case ARTIFACT_EFFECT_INCOME: {
                    i32 amount = *definition++;
                    effect = new type_income_artifact(
                        amount, (EGameResource)*definition++);
                    break;
                }
                case ARTIFACT_EFFECT_CREATURE_GROWTH: {
                    i32 level = *definition++;
                    effect = new type_creature_growth_artifact(
                        level, *definition++);
                    break;
                }
                case ARTIFACT_EFFECT_SPELL:
                    effect = new type_spell_artifact(
                        (SpellID)*definition++);
                    break;
                case ARTIFACT_EFFECT_SHOOTER_BONUS:
                    effect = new type_shooter_bonus_artifact(*definition++);
                    break;
                case ARTIFACT_EFFECT_ANGELIC_ALLIANCE:
                    effect = new type_angelic_alliance_artifact;
                    break;
                case ARTIFACT_EFFECT_UNDEAD_KING_CLOAK:
                    effect = new type_undead_king_cloak_artifact;
                    break;
                case ARTIFACT_EFFECT_ELIXIR_OF_LIFE:
                    effect = new type_elixir_of_life_artifact;
                    break;
                case ARTIFACT_EFFECT_STATUE_OF_LEGION:
                    effect = new type_statue_of_legion_artifact;
                    break;
            }
            const_artifact_effects[artifact].push_back(effect);
        }
        ++definition;
    }
}

type_artifact_effect::type_artifact_effect()
{
}

type_artifact_effect::~type_artifact_effect()
{
}

type_scouting_artifact::type_scouting_artifact(i32 new_bonus)
{
    m_bonus = new_bonus;
}

i32 type_scouting_artifact::get_value(const hero* owner, bool, bool) const
{
    return owner->maxMobility * m_bonus / 100;
}

type_combat_artifact::type_combat_artifact(i32 new_bonus)
{
    m_bonus = new_bonus;
}

i32 type_combat_artifact::get_value(const hero* owner, bool, bool) const
{
    return owner->heroArmy.get_AI_value() * m_bonus / 100;
}

type_might_artifact::type_might_artifact(i32 new_bonus)
    : type_combat_artifact(new_bonus)
{
}

i32 type_might_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->heroArmy.get_AI_value() * m_bonus / AI_PRIMARY_SKILL_SCALE;
}

type_power_artifact::type_power_artifact(i32 new_bonus)
    : type_combat_artifact(new_bonus)
{
}

i32 type_power_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->get_value_of_power() * m_bonus;
}

type_knowledge_artifact::type_knowledge_artifact(i32 new_bonus)
    : type_combat_artifact(new_bonus)
{
}

i32 type_knowledge_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->get_value_of_knowledge() * m_bonus;
}

type_base_necromancy_artifact::type_base_necromancy_artifact(
    i32 newBonus)
    : type_combat_artifact(newBonus)
{
}

i32 type_base_necromancy_artifact::get_base_value(
    const hero* owner, bool equipped, bool) const
{
    i32 effect = static_cast<i32>(
        (1.0f - owner->GetNecromancyFactor(false)) * 100.0f);
    if (equipped) {
        if (effect > 0)
            effect = 0;
        effect += m_bonus;
    } else {
        effect = min(effect, m_bonus);
    }
    if (effect <= 0)
        return 0;
    return effect * owner->heroArmy.get_AI_value() / 250;
}

type_necromancy_artifact::type_necromancy_artifact(i32 new_bonus)
    : type_base_necromancy_artifact(new_bonus)
{
}

i32 type_necromancy_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    if (owner->SSLevel[eSecSkillNecromancy] == eMasteryNone)
        return 0;
    return get_base_value(owner, equipped, exact);
}

type_movement_artifact::type_movement_artifact(i32 new_bonus)
    : type_combat_artifact(new_bonus)
{
}

i32 type_movement_artifact::get_value(const hero* owner, bool, bool) const
{
    return (owner->heroArmy.get_AI_value() + 2500) * m_bonus / 100;
}

type_spellcaster_artifact::type_spellcaster_artifact(i32 new_bonus)
    : type_combat_artifact(new_bonus)
{
}

i32 type_spellcaster_artifact::get_value(const hero* owner, bool, bool) const
{
    if (owner->get_value_of_power() == 0)
        return 0;
    if (owner->SSLevel[eSecSkillWisdom] == eMasteryNone)
        return 0;
    return owner->heroArmy.get_AI_value() * m_bonus / 100;
}

type_morale_artifact::type_morale_artifact(i32 new_bonus)
    : type_combat_artifact(new_bonus)
{
}

i32 type_morale_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    if (exact)
        return 0;
    i32 morale = owner->GetMorale(NULL, false, false);
    if (equipped)
        morale -= m_bonus;
    return static_cast<i32>(AI_value_of_morale(morale, m_bonus)
                            * owner->heroArmy.get_AI_value());
}

type_luck_artifact::type_luck_artifact(i32 new_bonus)
    : type_combat_artifact(new_bonus)
{
}

i32 type_luck_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    if (exact)
        return 0;
    i32 luck = owner->GetLuck(NULL, false, false);
    if (equipped)
        luck -= m_bonus;
    return static_cast<i32>(AI_value_of_luck(luck, m_bonus)
                            * owner->heroArmy.get_AI_value());
}

type_duration_artifact::type_duration_artifact(i32 new_bonus)
    : type_power_artifact(new_bonus)
{
}

i32 type_duration_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->get_value_of_duration() * m_bonus;
}

type_school_artifact::type_school_artifact(TSpellSchool new_school,
                                           i32 new_bonus)
    : type_power_artifact(new_bonus)
{
    m_school = new_school;
}

i32 type_school_artifact::get_value(const hero* owner, bool equipped,
                                    bool exact) const
{
    if (exact)
        return 0;

    type_spellvalue caster(owner);
    if (!caster.can_cast_spells())
        return 0;

    SpellID spell;
    i32 value;
    i32 change;
    i32 power = owner->GetPrimarySkill(ePriSkillPower);
    i32 base_value;
    i32 best_value = 0;
    if (equipped) {
        base_value = power;
        power = power * 100 / (m_bonus + 100);
    } else {
        base_value = power * (m_bonus + 100) / 100;
    }

    for (spell = eSpellSummonBoat; spell < kNumSpells; spell = SpellID(spell + 1)) {
        if (!owner->SpellIsAvailable(spell))
            continue;
        if (!(akSpellTraits[spell].m_school & m_school))
            continue;
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DAMAGE))
            continue;

        caster.set_power(power);
        value = caster.get_raw_spell_value(spell);
        caster.set_power(base_value);
        change = caster.get_raw_spell_value(spell) - value;
        if (m_bonus < 0)
            best_value = min(change, best_value);
        else
            best_value = max(change, best_value);
    }
    return best_value;
}

type_antimagic_artifact::type_antimagic_artifact(i32 _max_level)
{
    m_maxLevel = _max_level;
}

i32 type_antimagic_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    i32 value;
    if (m_maxLevel == 0)
        value = owner->heroArmy.get_AI_value() / 5;
    else
        value = owner->heroArmy.get_AI_value() / 8;
    if (exact)
        return value;
    if (equipped) {
        if (m_maxLevel == 0)
            return value - owner->GetPrimarySkill(ePriSkillPower) * 50;
        return value - owner->GetPrimarySkill(ePriSkillPower) * 25;
    }
    return value;
}

type_antimorale_artifact::type_antimorale_artifact()
{
}

i32 type_antimorale_artifact::get_value(const hero* owner, bool, bool exact) const
{
    i32 army = owner->heroArmy.get_AI_value();
    i32 result = static_cast<i32>(army * AI_value_of_morale(0, 2));
    if (exact)
        return result;
    i32 morale = owner->GetMorale(NULL, false, true);
    if (morale > 0)
        result = static_cast<i32>(result + army * AI_value_of_morale(morale, -morale));
    return result;
}

type_antiluck_artifact::type_antiluck_artifact()
{
}

i32 type_antiluck_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    i32 army = owner->heroArmy.get_AI_value();
    i32 result = static_cast<i32>(army * AI_value_of_luck(0, 2));
    if (exact)
        return result;
    i32 luck = owner->GetLuck(NULL, false, true);
    if (luck > 0)
        result = static_cast<i32>(result + army * AI_value_of_luck(luck, -luck));
    return result;
}

type_tome_artifact::type_tome_artifact(TSpellSchool new_school)
    : type_combat_artifact(0)
{
    m_school = new_school;
}

i32 type_tome_artifact::get_value(const hero* owner, bool equipped,
                                  bool exact) const
{
    if (exact)
        return 0;

    type_spellvalue caster(owner);
    if (!caster.can_cast_spells())
        return 0;

    SpellID spell;
    i32 value;
    i32 best_value = 0;
    for (spell = eSpellSummonBoat; spell < kNumSpells; spell = SpellID(spell + 1)) {
        if (owner->is_in_spellbook(spell))
            continue;
        if (!equipped && owner->SpellIsAvailable(spell))
            continue;
        if (!(akSpellTraits[spell].m_school & m_school))
            continue;

        value = caster.get_raw_spell_value(spell);
        best_value = max(value, best_value);
    }
    return best_value;
}

type_income_artifact::type_income_artifact(
    i32 new_amount, EGameResource new_resource)
{
    m_amount = new_amount;
    m_resource = new_resource;
}

i32 type_income_artifact::get_value(const hero* owner, bool,
                                    bool) const
{
    return static_cast<i32>(
        AI_player[owner->playerOwner].get_resource_value(m_resource)
        * m_amount * 3.0);
}

type_creature_growth_artifact::type_creature_growth_artifact(
    i32 new_level, i32 new_bonus)
{
    m_level = new_level;
    m_bonus = new_bonus;
}

i32 type_creature_growth_artifact::get_value(const hero* owner,
                                             bool equipped,
                                             bool exact) const
{
    i32 playerId = owner->playerOwner;
    i32 townIndex;
    i32 dwelling;
    i32 value = 0;
    TCreatureType creature;
    town* currentTown;
    const playerData* player = &gpGame->player[playerId];

    if (exact) {
        townIndex = gpGame->GetTownId(owner->mapX, owner->mapY, owner->mapZ);
        if (townIndex < 0)
            return 0;

        currentTown = gpGame->GetTown(townIndex);
        if (!currentTown->HasBuilding(DWELLING_0_ID + m_level, true))
            return 0;
        if (currentTown->garrisonHero != owner->id)
            return 1;

        dwelling = m_level;
        if (currentTown->HasBuilding(DWELLING_0_UPG_ID + m_level, true))
            dwelling += kNumCreatureTypesPerTown;
        creature = gDwellingType[currentTown->townType][dwelling];
        return akCreatureTypeTraits[creature].AI_value * m_bonus;
    }

    for (townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (!currentTown->HasBuilding(DWELLING_0_ID + m_level, true))
            continue;
        dwelling = m_level;
        if (currentTown->HasBuilding(DWELLING_0_UPG_ID + m_level, true))
            dwelling += kNumCreatureTypesPerTown;
        creature = gDwellingType[currentTown->townType][dwelling];
        value = max(
            value, akCreatureTypeTraits[creature].AI_value * m_bonus);
    }
    return value;
}

type_spell_artifact::type_spell_artifact(SpellID newSpell)
    : m_spell(newSpell)
{
}

i32 type_spell_artifact::get_value(const hero* owner, bool equipped,
                                   bool exact) const
{
    if (exact)
        return 0;
    if (owner->is_in_spellbook(m_spell))
        return 0;
    if (!equipped && owner->SpellIsAvailable(m_spell))
        return 0;

    type_spellvalue caster(owner);
    if (!caster.can_cast_spells())
        return 0;
    return caster.get_raw_spell_value(m_spell);
}

type_shooter_bonus_artifact::type_shooter_bonus_artifact(i32 newBonus)
    : type_combat_artifact(newBonus)
{
}

i32 type_shooter_bonus_artifact::get_value(const hero* owner, bool, bool) const
{
    i32 total = 0;
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType type = owner->heroArmy.armies[i];
        if (type != eCreatureNone
            && (akCreatureTypeTraits[type].attributes & creatureShootingArmy))
            total += akCreatureTypeTraits[type].AI_value * owner->heroArmy.numTroops[i];
    }
    return total * m_bonus / 100;
}

type_angelic_alliance_artifact::type_angelic_alliance_artifact()
    : type_might_artifact(8)
{
}

i32 type_angelic_alliance_artifact::get_value(
    const hero* owner, bool equipped, bool exact) const
{
    std::bitset<kNumTownTypes> alliedAlignments =
        get_angelic_alliance_alignment_mask();
    i32 playerId = owner->playerOwner;
    playerData* player = &gpGame->player[playerId];
    i32 total = 0;

    for (i32 heroIndex = 0; heroIndex < player->numHeroes; ++heroIndex) {
        hero* currentHero = gpGame->GetHero(player->heroes[heroIndex]);
        for (i32 heroSlot = 0;
             heroSlot < armyGroup::ARMY_GROUP_SLOT_COUNT;
             ++heroSlot) {
            TCreatureType creature = currentHero->heroArmy.armies[heroSlot];
            if (creature == eCreatureNone)
                continue;
            TTownType alignment = gpGame->get_creature_alignment(creature);
            if (alignment == eTownNeutral || !alliedAlignments[alignment])
                continue;
            total += akCreatureTypeTraits[creature].AI_value
                     * currentHero->heroArmy.numTroops[heroSlot];
        }
    }

    for (i32 townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        const town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        const armyGroup& townArmy = currentTown->get_army();
        for (i32 townSlot = 0;
             townSlot < armyGroup::ARMY_GROUP_SLOT_COUNT;
             ++townSlot) {
            TCreatureType creature = townArmy.armies[townSlot];
            if (creature == eCreatureNone)
                continue;
            TTownType alignment = gpGame->get_creature_alignment(creature);
            if (alignment == eTownNeutral || !alliedAlignments[alignment])
                continue;
            total += akCreatureTypeTraits[creature].AI_value
                     * townArmy.numTroops[townSlot];
        }
    }

    return total * 5 / 100
        + type_might_artifact::get_value(owner, equipped, exact);
}

type_undead_king_cloak_artifact::type_undead_king_cloak_artifact()
    : type_base_necromancy_artifact(30)
{
}

i32 type_undead_king_cloak_artifact::get_value(const hero* owner,
                                               bool equipped,
                                               bool exact) const
{
    if (owner->SSLevel[eSecSkillNecromancy] == eMasteryNone)
        return get_base_value(owner, equipped, exact);

    TCreatureType creature;
    switch (owner->SSLevel[eSecSkillNecromancy]) {
    case eMasteryBasic:
        creature = eCreatureZombie;
        break;
    case eMasteryAdvanced:
        creature = eCreatureWight;
        break;
    case eMasteryExpert:
        creature = eCreatureLich;
        break;
    }

    float skeletonValue = akCreatureTypeTraits[eCreatureSkeleton].AI_value;
    float creatureValue = akCreatureTypeTraits[creature].AI_value;
    float multiplier = (creatureValue - skeletonValue) / skeletonValue;
    return static_cast<i32>(get_base_value(owner, equipped, exact) * multiplier);
}

i32 type_elixir_of_life_artifact::get_value(const hero* owner, bool, bool) const
{
    i32 total = 0;
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType type = owner->heroArmy.armies[i];
        if (type != eCreatureNone && (akCreatureTypeTraits[type].attributes & creatureAlive))
            total += akCreatureTypeTraits[type].AI_value * owner->heroArmy.numTroops[i];
    }
    return total / 8;
}

i32 type_statue_of_legion_artifact::get_value(
    const hero* owner, bool, bool) const
{
    i32 total = 0;
    i32 playerId = owner->playerOwner;
    playerData* player = &gpGame->player[playerId];
    for (i32 townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        const town* currentTown =
            gpGame->GetTown(player->towns[townIndex]);
        for (i32 dwelling = 0; dwelling < kNumCreatureTypesPerTown; ++dwelling) {
            if (!currentTown->HasBuilding(DWELLING_0_ID + dwelling, true))
                continue;

            i32 dwellingSlot = dwelling;
            if (currentTown->HasBuilding(DWELLING_0_UPG_ID + dwelling, true))
                dwellingSlot += kNumCreatureTypesPerTown;
            TCreatureType creature = gDwellingType[currentTown->townType][dwellingSlot];
            i32 growth = akCreatureTypeTraits[creature].growthRate;
            growth += currentTown->get_castle_growth_bonus(creature);
            total += akCreatureTypeTraits[creature].AI_value * growth / 2;
        }
    }
    return total;
}

// Price scrolls and war machines separately. Other artifacts draw
// their values from the effect list.
i32 AI_get_value_of_artifact(type_artifact artifact, const hero* owner, bool equipped, bool exact)
{
    i32 i;
    i32 value;
    if (artifact.type == eArtifactNone)
        return 0;

    value = 0;
    switch (artifact.type) {
    case eArtifactSpellScroll: {
        if (owner->is_in_spellbook(artifact.spell))
            return 0;
        if (!equipped && owner->SpellIsAvailable(artifact.spell))
            return 0;
        return AI_get_spell_value(owner, artifact.spell);
    }

    case eArtifactHolyGrail:
    case eArtifactCatapult:
        break;

    case eArtifactBallista: {
        value = static_cast<i32>(
            sqrt(static_cast<double>(owner->GetPrimarySkill(ePriSkillAttack) + 1))
            * 500.0);
        value += value * owner->get_secondary_skill(
            eSecSkillBattlefieldBallistics) / 2;
        i = owner->heroArmy.get_AI_value()
            * (owner->get_primary_skill_total() + AI_PRIMARY_SKILL_SCALE)
            / AI_PRIMARY_SKILL_SCALE;
        return value * i / (i + value);
    }

    case eArtifactAmmoCart: {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            TCreatureType creature = owner->heroArmy.armies[i];
            if (creature != eCreatureNone) {
                const TCreatureTypeTraits& traits =
                    akCreatureTypeTraits[creature];
                if (traits.attributes & creatureShootingArmy)
                    value += traits.AI_value
                             * owner->heroArmy.numTroops[i] / 40;
            }
        }
        return value;
    }

    case eArtifactFirstAidTent: {
        TCreatureType creature;
        i32 firstAid = static_cast<i32>(
            owner->GetFirstAidFactor() * 25.0f);
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            creature = owner->heroArmy.armies[i];
            if (creature != eCreatureNone) {
                const TCreatureTypeTraits& traits =
                    akCreatureTypeTraits[creature];
                if (firstAid >= traits.hitPoints)
                    value = max(value, traits.AI_value);
                else
                    value = max(value, traits.AI_value * firstAid / traits.hitPoints);
            }
        }
        return value;
    }
    default:
        // Use the artifact's effects to price ordinary items.
        break;
    }

    const std::vector<type_artifact_effect*>& effects =
        const_artifact_effects[artifact.type];
    if ((gpGame->sMapHeader.m_victoryCondition.Type == eVCAquireArtifact
         || gpGame->sMapHeader.m_victoryCondition.Type == eVCTransportArtifact)
        && gpGame->sMapHeader.m_victoryCondition.ArtifactNum
               == artifact.type) {
        value += AI_OBJECTIVE_VALUE;
    }

    for (i = 0; i < effects.size(); ++i) {
        value += effects[i]->get_value(
            owner, equipped, exact);
    }

    i32 combination = akArtifactTraits[artifact.type].m_comboType;
    if (combination != NO_ARTIFACT_COMBINATION) {
        const std::bitset<kNumArtifactTypes>& components =
            g_combinationArtifacts[combination].m_components;
        for (i32 component = 0; component < kNumArtifactTypes; ++component) {
            if (!components[component])
                continue;
            const std::vector<type_artifact_effect*>& componentEffects =
                const_artifact_effects[component];
            std::vector<type_artifact_effect*>::const_iterator effect;
            for (effect = componentEffects.begin();
                 effect != componentEffects.end(); effect++)
                value += (*effect)->get_value(owner, equipped, exact);
        }
    }
    return value;
}

i32 AI_get_equip_value(type_artifact artifact, const hero* our_hero,
                       bool exact)
{
    TArtifactSlot slot;
    i32 value;
    i32 replacedValue;
    bool first;
    for (slot = const_first_artifact_slot; slot < kNumArtifactSlots;
         slot = TArtifactSlot(slot + 1)) {
        if (our_hero->can_equip_artifact(artifact.type, slot)) {
            break;
        }
    }

    value = AI_get_value_of_artifact(artifact, our_hero, false, exact);
    value = max(value, 0);
    if (slot < kNumArtifactSlots)
        return value;
    replacedValue = 0;
    // Retail bug: first stays true, so the last replaceable item sets
    // the price even when another one costs less.
    first = true;
    for (slot = const_first_artifact_slot; slot < kNumArtifactSlots;
         slot = TArtifactSlot(slot + 1)) {
        if (const_cast<hero*>(our_hero)->canReplaceArtifactInSlot(
                artifact.type, slot)) {
            i32 slotValue = AI_get_value_of_artifact(
                our_hero->get_artifact(slot), our_hero, true, exact);
            if (first || slotValue < replacedValue)
                replacedValue = slotValue;
        }
    }
    value = max(0, value - replacedValue);
    return value;
}

i32 AI_get_value_of_artifact(const type_artifact& artifact, i32 player_id)
{
    if (artifact.type == eArtifactNone)
        return 0;
    playerData* player = &gpGame->player[player_id];
    i32 i;
    hero* currentHero;
    i32 value;
    i32 best = 10;
    for (i = 0; i < player->numHeroes; ++i) {
        currentHero = gpGame->GetHero(player->heroes[i]);
        value = AI_get_equip_value(artifact, currentHero, false);
        if (value > best)
            best = value;
    }
    return best;
}

static i32 get_full_value(const hero* our_hero)
{
    type_spellvalue caster(our_hero);
    i32 value = 0;
    i32 morale;
    i32 luck;
    i32 i;
    TCreatureType creature;
    bool hasAlliance;
    i32 slot;

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        creature = our_hero->heroArmy.armies[i];
        if (creature == eCreatureNone)
            continue;
        if (our_hero->playerOwner >= 0)
            hasAlliance = gpGame->player[our_hero->playerOwner]
                              .hasGivenArtifact(eArtifactAngelicAlliance);
        else
            hasAlliance = our_hero->IsWieldingArtifact(
                eArtifactAngelicAlliance);

        morale = our_hero->heroArmy.GetArmyMorale(
            i, our_hero, NULL, MAGIC_TERRAIN_INVALID, hasAlliance, true);
        luck = our_hero->heroArmy.GetArmyLuck(
            i, our_hero, NULL, MAGIC_TERRAIN_INVALID, true);
        value += akCreatureTypeTraits[creature].AI_value
                 * our_hero->heroArmy.numTroops[i]
                 * (AI_value_of_morale(0, morale) + 1.0)
                 * (AI_value_of_luck(0, luck) + 1.0);
    }

    value = static_cast<i32>(
        value * our_hero->get_combat_value_modifier());
    value += caster.get_best_spell_value(
        SPELL_FLAG_AI_CLASS_MASK ^ SPELL_FLAG_AI_SPECIAL);
    value += caster.get_best_spell_value(SPELL_FLAG_AI_SPECIAL);

    // Never read.
    // The slot loop replaces the initial empty artifact.
    type_artifact artifact(eArtifactNone);
    for (slot = 0; slot < kNumArtifactSlots; ++slot) {
        artifact = our_hero->get_artifact(TArtifactSlot(slot));
        if (artifact.type != eArtifactNone)
            value += AI_get_value_of_artifact(artifact, our_hero, true, true);
    }
    return value;
}

static i32 remove_negative_artifacts(hero* our_hero)
{
    i32 slot;
    type_artifact artifact(eArtifactNone);
    i32 value;
    i32 bestValue = get_full_value(our_hero);
    if (our_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        return bestValue;

    // Retail bug: This loop, add_artifact and AI_swap_artifacts all
    // stop at the spellbook, skipping the fifth miscellaneous slot.
    for (slot = 0; slot < eArtifactSlotSpellbook; ++slot) {
        artifact = our_hero->get_artifact(TArtifactSlot(slot));
        if (artifact.type == eArtifactNone)
            continue;
        our_hero->remove_artifact(TArtifactSlot(slot));
        value = get_full_value(our_hero);
        if (value <= bestValue) {
            our_hero->equip_artifact(artifact, TArtifactSlot(slot));
        } else {
            our_hero->add_to_backpack(artifact);
            bestValue = value;
            if (our_hero->get_number_in_backpack(true)
                >= HERO_BACKPACK_CAPACITY)
                return bestValue;
        }
    }
    return bestValue;
}

static bool add_artifact(hero* our_hero, type_artifact artifact,
                         i32& base_value, hero* source_hero,
                         TArtifactSlot source_slot, i32* source_value,
                         i32 best_change)
{
    if (our_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        return false;

    type_artifact old_artifact(eArtifactNone);
    TArtifactSlot slot;
    TArtifactSlot bestSlot = kNumArtifactSlots;
    i32 best_value;
    i32 newValue;
    i32 newSourceValue = 0;
    i32 value;
    i32 best_source_value;
    bool is_swap;
    bool best_is_swap;

    for (slot = const_first_artifact_slot; slot < eArtifactSlotSpellbook;
         slot = TArtifactSlot(slot + 1)) {
        if (!our_hero->canReplaceArtifactInSlot(artifact.type, slot))
            continue;

        old_artifact = our_hero->get_artifact(slot);
        is_swap = false;
        value = 0;
        if (source_value)
            newSourceValue = *source_value;

        if (old_artifact.type != eArtifactNone) {
            our_hero->remove_artifact(slot);
            if (source_hero
                && source_hero->canReplaceArtifactInSlot(old_artifact.type,
                                                         source_slot)) {
                source_hero->equip_artifact(old_artifact, source_slot);
                newSourceValue = get_full_value(source_hero);
                if (newSourceValue > *source_value) {
                    is_swap = true;
                    value += newSourceValue - *source_value;
                }
                source_hero->remove_artifact(source_slot);
            }
        }

        our_hero->equip_artifact(artifact, slot);
        newValue = get_full_value(our_hero);
        value += newValue - base_value;
        our_hero->remove_artifact(slot);
        if (old_artifact.type != eArtifactNone)
            our_hero->equip_artifact(old_artifact, slot);

        if (value > best_change) {
            best_value = newValue;
            best_change = value;
            bestSlot = slot;
            best_source_value = newSourceValue;
            best_is_swap = is_swap;
        }
        if (old_artifact.type == eArtifactNone)
            break;
    }

    if (bestSlot == kNumArtifactSlots)
        return false;

    old_artifact = our_hero->get_artifact(bestSlot);
    if (old_artifact.type != eArtifactNone) {
        our_hero->remove_artifact(bestSlot);
        if (best_is_swap) {
            source_hero->equip_artifact(old_artifact, source_slot);
            *source_value = best_source_value;
        } else {
            our_hero->add_to_backpack(old_artifact);
        }
    }
    our_hero->equip_artifact(artifact, bestSlot);
    base_value = best_value;
    return true;
}

void AI_equip_artifacts(hero* our_hero)
{
    i32 base_value = remove_negative_artifacts(our_hero);
    type_artifact artifact;
    i32 backpackSlot = our_hero->get_last_backpack_index() + 1;
    while (backpackSlot-- > 0) {
        artifact = our_hero->get_backpack(backpackSlot);
        if (artifact.type == eArtifactNone)
            continue;
        if (add_artifact(our_hero, artifact, base_value, NULL,
                         kNumArtifactSlots, NULL, 0))
            our_hero->remove_backpack_artifact(backpackSlot);
    }
}

void AI_swap_artifacts(hero* source, hero* dest)
{
    i32 sourceValue;
    i32 dest_value;
    TArtifactSlot slot;
    type_artifact artifact(eArtifactNone);
    i32 new_source_value;
    i32 backpackSlot;

    sourceValue = remove_negative_artifacts(source);
    dest_value = remove_negative_artifacts(dest);
    for (slot = const_first_artifact_slot; slot < eArtifactSlotSpellbook;
         slot = TArtifactSlot(slot + 1)) {
        artifact = source->get_artifact(slot);
        if (artifact.type == eArtifactNone)
            continue;
        source->remove_artifact(slot);
        new_source_value = get_full_value(source);
        if (add_artifact(dest, artifact, dest_value, source, slot,
                         &new_source_value,
                         sourceValue - new_source_value))
            sourceValue = new_source_value;
        else
            source->equip_artifact(artifact, eArtifactSlotAny);
    }

    backpackSlot = source->get_last_backpack_index() + 1;
    while (backpackSlot-- > 0) {
        artifact = source->get_backpack(backpackSlot);
        if (artifact.type == eArtifactNone)
            continue;
        if (add_artifact(dest, artifact, dest_value, NULL,
                         kNumArtifactSlots, NULL, 0))
            source->remove_backpack_artifact(backpackSlot);
    }
}

// Initialize one-use flags and discovery values by object type.
//
// Retail bug: The first loop marks indices 0 through 36, ignoring the
// object IDs in the list.
type_AI_initializer::type_AI_initializer()
{
    static TAdventureObjectType const_one_use_events[] = {
        ARTIFACT, BLACK_BOX, BORDER_GUARD, BORDER_TENT, CAMPFIRE,
        CARTOGRAPHER, CREATURE_BANK, DEAD_GUY, DERELICT_SHIP, FLOTSAM,
        HUT_OF_MAGI, LEAN_TO, LIGHTHOUSE, MAGIC_SPRING, MINE, MONSTER,
        MYSTICAL_GARDEN, OBELISK, OBSERVATORY, OCEAN_BOTTLE, PILLAR_OF_FIRE,
        PRISON, PYRAMID, RESOURCE, SANCTUARY, SCHOLAR, SEA_CHEST, SEPULCHER,
        SHIPWRECK, SHIPWRECK_SURVIVOR, SPELL_SCROLL, TRADING_POST,
        TREASURE_CHEST, WAGON, WARRIOR_TOMB, WATER_WHEEL, WINDMILL, NOTHING
    };
    // Each object type is followed by the value of discovering it.
    static i32 const_visibility_values[] = {
        ALTAR_OF_SACRIFICE, 1, ARENA, 100, ARTIFACT, 200, BLACK_BOX, 400, BOAT, 100,
        BORDER_TENT, 500, BUOY, 1, CAMPFIRE, 10, CARTOGRAPHER, 1000,
        CLOVER_FIELD, 1, COVER_OF_DARKNESS, 1, CREATURE_BANK, 10,
        CREATURE_GENERATOR_1, 10, CREATURE_GENERATOR_4, 10, DEAD_GUY, 1,
        DEFENSE_TOWER, 100, DERELICT_SHIP, 10, DRAGON_CITY, 10, FAERIE_RING, 1,
        FLOTSAM, 5, FOUNTAIN_OF_FORTUNE, 1, FOUNTAIN_OF_YOUTH, 1,
        GARDEN_OF_REVELATION, 100, HILL_FORT, 1, HOLY_GRAIL, 1000, HUT_OF_MAGI, 200,
        IDOL_OF_FORTUNE, 1, LEAN_TO, 1, LIBRARY, 400, LIGHTHOUSE, 10,
        LITH_ONEWAY_ENTRANCE, 50, LITH_TWOWAY, 100, MAGIC_SCHOOL, 50,
        MAGIC_SPRING, 10, MAGIC_WELL, 10, MERC_CAMP, 100, MERMAID, 1, MINE, 20,
        MYSTICAL_GARDEN, 10, OASIS, 1, OBELISK, 10, OBSERVATORY, 100,
        PILLAR_OF_FIRE, 100, POWER_SCHOOL, 100, PRISON, 200, PYRAMID, 10,
        RALLY_FLAG, 1, REFUGEE_CAMP, 10, RESOURCE, 10, SCHOLAR, 20, SEA_CHEST, 10,
        SEER, 10, SEPULCHER, 10, SHIPWRECK, 10, SHIPWRECK_SURVIVOR, 10, SHRINE1, 10,
        SHRINE2, 10, SHRINE3, 10, SPELL_SCROLL, 10, STABLES, 10, TEMPLE, 1,
        TOWN, 200, TRAINING_GROUNDS, 50, TREASURE_CHEST, 20, TREE_OF_KNOWLEDGE, 100,
        UNIVERSITY, 50, WAGON, 1, WAR_MACHINE_FACTORY, 1, WAR_SCHOOL, 50,
        WARRIOR_TOMB, 10, WATER_WHEEL, 10, WATERING_HOLE, 1, WHIRLPOOL, 50,
        WINDMILL, 10, WITCH_HUT, 50, NOTHING, 0
    };
    i32 i;
    memset(g_oneUseFlags, 0, sizeof(g_oneUseFlags));
    for (i = 0; const_one_use_events[i]; ++i) {
        g_oneUseFlags[i] = 1;
    }
    memset(AI_event_visibility_values, 0, sizeof(AI_event_visibility_values));
    for (i = 0; const_visibility_values[i]; ++i) {
        i32 event = const_visibility_values[i++];
        AI_event_visibility_values[event] = const_visibility_values[i];
    }
}

void AI_initialize()
{
    for (i16 i = 0; i < kNumPlayers; ++i)
        AI_player[i].init(i);
    initialize_artifact_effects();
}

void AI_shut_down()
{
    for (i32 i = 0; i < kNumArtifactTypes; ++i) {
        for (u32 j = 0; j < const_artifact_effects[i].size(); ++j)
            delete const_artifact_effects[i][j];
        const_artifact_effects[i].clear();
    }
}
