#include "objnames.h"
#include "text.h"
#include "includes.h"

#include <algorithm>
#include <functional>
#include <math.h>

#include "ai_player.h"

#include "advmgr.h"
#include "ai_combat.h"
#include "ai_spellvalue.h"
#include "armygrp.h"
#include "creaturetype.h"
#include "exec.h"
#include "findpath.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "kb.h"
#include "misc.h"
#include "mousemgr.h"
#include "netgame.h"
#include "recruit.h"
#include "remote.h"
#include "soundmgr.h"
#include "terrain.h"
#include "town.h"
#include "tradpost.h"

float type_AI_player::attack_computer_bonus = 0.5f;
float type_AI_player::attack_human_bonus = 0.5f;
const int g_aiArtifactEffectDefinitions[637] = {
    2, 16, 5000, 6, 17, 0, 5, 17, 1, 4, 17, 2, 3, 17, 3, 2, 17, 4, 1, 17, 5, 1, 17, 6, 1, -1,
    7, 0, 1, -1,
    8, 0, 2, -1,
    9, 0, 3, -1,
    10, 0, 4, -1,
    11, 0, 5, -1,
    12, 0, 9, -1,
    13, 0, 1, -1,
    14, 0, 2, -1,
    15, 0, 3, -1,
    16, 0, 4, -1,
    17, 0, 5, -1,
    18, 0, 9, -1,
    19, 2, 1, -1,
    20, 2, 2, -1,
    21, 2, 3, -1,
    22, 2, 4, -1,
    23, 2, 5, -1,
    24, 2, 12, 1, -3, -1,
    25, 1, 1, -1,
    26, 1, 2, -1,
    27, 1, 3, -1,
    28, 1, 4, -1,
    29, 1, 5, -1,
    30, 1, 12, 2, -3, -1,
    31, 0, 2, 1, 1, 2, 1, -1,
    32, 0, 4, 1, 2, 2, 2, -1,
    33, 0, 6, 1, 3, 2, 3, -1,
    34, 0, 8, 1, 4, 2, 4, -1,
    35, 0, 10, 1, 5, 2, 5, -1,
    36, 0, 12, 1, 6, 2, 6, -1,
    37, 0, 2, -1,
    38, 0, 4, -1,
    39, 0, 6, -1,
    40, 0, 8, -1,
    41, 1, 1, 2, 1, -1,
    42, 1, 2, 2, 2, -1,
    43, 1, 3, 2, 3, -1,
    44, 1, 4, 2, 4, -1,
    45, 4, 1, 3, 1, -1,
    46, 4, 1, -1,
    47, 4, 1, -1,
    48, 4, 1, -1,
    49, 3, 1, -1,
    50, 3, 1, -1,
    51, 3, 1, -1,
    52, 5, 1, -1,
    53, 5, 1, -1,
    54, 6, 5, -1,
    55, 6, 10, -1,
    56, 6, 15, -1,
    57, 7, 1, -1,
    58, 7, 3, -1,
    59, 7, 5, -1,
    60, 19, 2, -1,
    61, 19, 5, -1,
    62, 19, 7, -1,
    63, 7, 1, -1,
    64, 7, 2, -1,
    65, 7, 3, -1,
    66, 7, 1, -1,
    67, 7, 2, -1,
    68, 7, 3, -1,
    98, 8, 25, -1,
    70, 8, 12, -1,
    71, 8, 25, -1,
    72, 8, 50, -1,
    73, 9, 2, -1,
    74, 9, 4, -1,
    75, 9, 6, -1,
    76, 10, 1, -1,
    77, 10, 2, -1,
    78, 10, 3, -1,
    79, 11, 1, 100, -1,
    80, 11, 8, 100, -1,
    81, 11, 2, 100, -1,
    82, 11, 4, 100, -1,
    83, 13, 3, -1,
    84, 14, -1,
    85, 15, -1,
    86, 12, 2, -1,
    87, 12, 1, -1,
    88, 12, 4, -1,
    89, 12, 8, -1,
    90, 7, 5, -1,
    91, 19, 5, -1,
    92, 7, 2, -1,
    93, 7, 10, -1,
    94, 7, 1, -1,
    95, 7, 1, -1,
    96, 7, 2, -1,
    97, 7, 5, -1,
    69, 7, 5, -1,
    99, 7, 10, -1,
    100, 7, 1, -1,
    101, 7, 10, -1,
    102, 7, 1, -1,
    103, 7, 5, -1,
    104, 7, 5, -1,
    105, 7, 1, -1,
    106, 7, 10, -1,
    107, 7, 1, -1,
    108, 7, 10, -1,
    109, 16, 1, 4, -1,
    110, 16, 1, 5, -1,
    111, 16, 1, 1, -1,
    112, 16, 1, 2, -1,
    113, 16, 1, 3, -1,
    114, 16, 1, 0, -1,
    115, 16, 1000, 6, -1,
    116, 16, 750, 6, -1,
    117, 16, 500, 6, -1,
    118, 17, 1, 5, -1,
    119, 17, 2, 4, -1,
    120, 17, 3, 3, -1,
    121, 17, 4, 2, -1,
    122, 17, 5, 1, -1,
    123, 8, 5, -1,
    124, 9, 20, -1,
    125, 7, 5, -1,
    126, 13, 0, -1,
    128, 0, 6, 1, 3, 2, 6, -1,
    127, 0, 10, -1,
    129, 20, -1,
    130, 21, -1,
    131, 22, -1,
    132, 7, 15, 0, 6, 19, 10, -1,
    133, 23, -1,
    134, 0, 12, 1, 6, 2, 6, 7, 10, -1,
    135, 18, 57, -1,
    136, 8, 12, -1,
    137, 19, 7, -1,
    138, 9, 10, -1,
    139, 10, 50, -1,
    140, 16, 4, 4, 16, 4, 5, 16, 4, 1, 16, 4, 3, -1,
    -100
};

// AIInitialize's eight 0x98-byte records and GetAttackBonus's two floats.
type_AI_player AI_player[kNumPlayers];

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

// Rampart's treasury appraisal below tests game::day against game.h's
// DAY_OF_WEEK_SUNDAY.

int AI_resource_cost(long player_id, const int* resources);
int AI_resource_cost(const playerData* player, const int* resources);
long AI_get_spell_value(const hero* our_hero, SpellID spell);
static bool consider_hiring(long player_id, hero* candidate);
static bool can_take_town(const hero* attacking_hero,
                                 const town* defending_town);
static long find_magus_hut_value(long player_id, bool explore_mode);
static long find_all_destinations(hero* current_hero,
                                searchArray* search_array,
                                std::vector<HeroDestination>& destinations,
                                long max_distance, bool hiring_hero,
                                bool allow_spells,
                                bool explore_mode);
int net_value_of_location(hero* current_hero,
                       HeroDestination& destination,
                       long* strategic_map,
                       struct pathCell* path_cell,
                       searchArray* search_array);
const std::bitset<kNumTownTypes>& getAngelicAllianceAlignments();
int CanBuy(const town* currTown, int buildingId);
double get_trade_ratio(EGameResource source, EGameResource dest,
                     double efficiency);

class type_AI_initializer {
public:
    type_AI_initializer();
};
static type_AI_initializer g_aiInitializer;

unsigned char g_oneUseEvents[ADVENTURE_OBJECT_TRAIT_COUNT];
long AI_event_visibility_values[ADVENTURE_OBJECT_TRAIT_COUNT];

class type_town_threat_checker {
public:
    type_town_threat_checker(long newPlayer) { current_player_id = newPlayer; }
    void check_towns();

protected:
    long current_player_id;

    void mark_towns(hero* enemy_hero, searchArray* search_array);
    virtual void clear_marks() const;
    virtual bool is_marked(const town* our_town) const;
    virtual void mark_town(town* our_town) const;
};

void type_town_threat_checker::check_towns()
{
    clear_marks();

    for (int playerId = 0; playerId < kNumPlayers; ++playerId) {
        const playerData& player = gpGame->player[playerId];
        if (!gpGame->OnSameTeam(playerId, current_player_id)
            && !gpGame->playerDead[playerId]) {
            for (int heroIndex = 0; heroIndex < player.numHeroes;
                 ++heroIndex) {
                hero* enemyHero = gpGame->GetHero(player.heroes[heroIndex]);
                long mobility = enemyHero->GetMobility() + 800;
                type_point start = enemyHero->get_location();
                type_point target(-1, -1, -1);
                enemyHero->bounty = 0;
                gpSearchArray->SeedPosition(
                    enemyHero, start, target, mobility,
                    (enemyHero->flags >> 18) & 1,
                    const_AI_enemy_search, mobility, false);
                mark_towns(enemyHero, gpSearchArray);
            }
        }
    }
}

void type_town_threat_checker::clear_marks() const
{
    for (unsigned int i = 0; i < gpGame->townPool.size(); ++i)
        gpGame->townPool[i].threatening_heroes = 0;
}

void type_town_threat_checker::mark_towns(hero* enemy_hero,
                                         searchArray* search_array)
{
    playerData& player = gpGame->player[current_player_id];

    for (int townIndex = 0; townIndex < player.numTowns; ++townIndex) {
        town* ourTown = gpGame->GetTown(player.towns[townIndex]);
        if (!is_marked(ourTown)) {
            type_point location = ourTown->get_location();
            if (search_array->get_cell(location, false)->visited
                && can_take_town(enemy_hero, ourTown)) {
                enemy_hero->bounty = 5000000 / player.numTowns;
                mark_town(ourTown);
            }
        }
    }
}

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

    type_garrison_purchaser(long newPlayer)
        : type_town_threat_checker(newPlayer) {}

protected:
    virtual void clear_marks() const;
    virtual bool is_marked(const town* our_town) const;
    virtual void mark_town(town* our_town) const;
};

// The slot is the shared empty return.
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
    unsigned char hasAngelicAlliance = player->hasGivenArtifact(eArtifactAngelicAlliance);
    purchaser.set_subtract_mode(false);
    purchaser.do_purchase(&our_town->get_army(), 3, NULL, player->resources,
                          true, hasAngelicAlliance);
}

// The indexed double reads are direct.
long type_AI_player::get_resource_value(int* resources) const
{
    long value = 0;
    for (int resource = 0; resource < NUM_RESOURCES; ++resource)
        value = static_cast<long>(
            value + resources[resource] * resource_value[resource]);
    return value;
}

float type_AI_player::get_attack_bonus(short player)
{
    if (player < 0)
        return 0.0f;
    if (gpGame->IsHuman(player))
        return attack_human_bonus;
    return attack_computer_bonus;
}

// Lines 397/398 multiply average_value into this object's resource value, then
// copy that field to playerData. The population loop uses the procedure-scope
// creature record. The initialization and valuation loops count in that
// record's type field. The final running sum is an explicit assignment, as in
// getResourceValue. The building and dwelling passes count their towns in one
// townIndex; the marketplace pass has its own counter. Sharing the resource
// counters too, or one currentTown, is lower. Independent population locals or
// one collapsed value double lose native stores.
void type_AI_player::calculate_demand()
{
    __int64 build_mask;
    double total_value;
    double average_value;
    type_creature_value creature;
    int* build_cost;
    playerData* player = &gpGame->player[team];
    memset(resource_supply, 0, sizeof(resource_supply));
    memset(resource_demand, 0, sizeof(resource_demand));

    int supplyResource;
    for (supplyResource = 0; supplyResource < NUM_RESOURCES; supplyResource++)
        resource_supply[supplyResource] = player->resources[supplyResource]
            + 2 * player->ai.turnProductionResource[supplyResource];

    int townIndex;
    for (townIndex = 0; townIndex < player->numTowns; townIndex++) {
        town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        build_mask = currentTown->get_buildable_mask();
        int building;
        for (building = 0; building < MAX_BUILDING_TYPE; building++) {
            if (bitNumber[building] & build_mask) {
                build_cost = currentTown->get_build_cost_array(
                    type_building_id(building));
                int buildResource;
                for (buildResource = 0; buildResource < NUM_RESOURCES; buildResource++)
                    resource_demand[buildResource] = max(
                        resource_demand[buildResource], build_cost[buildResource]);
            }
        }
    }

    std::vector<type_creature_value> creatures(kNumCreatureTypes);
    for (creature.type = TCreatureType(0); creature.type < kNumCreatureTypes;
         creature.type = TCreatureType(creature.type + 1)) {
        creatures[creature.type].type = creature.type;
        creatures[creature.type].amount = 0;
    }

    for (townIndex = 0; townIndex < player->numTowns; townIndex++) {
        town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        for (int dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; dwelling++) {
            creature.amount = currentTown->population[dwelling];
            if (gpGame->day >= 5) {
                creature.amount += currentTown->get_growth_rate(dwelling);
            }
            if (creature.amount > 0) {
                creature.type = gDwellingType[currentTown->townType][dwelling];
                creatures[creature.type].amount += creature.amount;
            }
        }
    }

    for (creature.type = TCreatureType(0); creature.type < kNumCreatureTypes;
         creature.type = TCreatureType(creature.type + 1))
        creatures[creature.type].value = creatures[creature.type].amount
            * akCreatureTypeTraits[creature.type].AI_value;

    std::sort(creatures.begin(), creatures.end(),
              std::greater<type_creature_value>());
    int valuableCreature;
    for (valuableCreature = 0;
         valuableCreature < 3 && valuableCreature < creatures.size();
         valuableCreature++) {
        creature = creatures[valuableCreature];
        int costResource;
        for (costResource = 0; costResource < NUM_RESOURCES; costResource++)
            resource_demand[costResource] +=
                akCreatureTypeTraits[creature.type].cost[costResource]
                * creature.amount;
    }

    int markets = 0;
    int marketTownIndex;
    for (marketTownIndex = 0; marketTownIndex < player->numTowns;
         marketTownIndex++) {
        town* currentTown = gpGame->GetTown(
            player->towns[marketTownIndex]);
        if (currentTown->is_legal_building(MARKETPLACE_ID))
            markets++;
    }
    markets = limit(1, markets, 10);
    double efficiency = fTradingPostEfficency[markets];

    int valueResource;
    for (valueResource = 0; valueResource < NUM_RESOURCES;
         valueResource++) {
        if (resource_demand[valueResource] == 0) {
            average_value = efficiency;
        } else {
            if (resource_demand[valueResource]
                <= resource_supply[valueResource]) {
                total_value = resource_demand[valueResource];
                total_value += (resource_supply[valueResource]
                    - resource_demand[valueResource]) * efficiency;
                average_value = total_value / resource_supply[valueResource];
            } else {
                average_value = resource_demand[valueResource];
                if (resource_supply[valueResource] > 1)
                    average_value /= resource_supply[valueResource];
                if (average_value > 1.0 / efficiency)
                    average_value = 1.0 / efficiency;
            }
        }
        resource_value[valueResource] = average_value
            * get_market_value(EGameResource(valueResource));
        player->ai.resource_value[valueResource] = resource_value[valueResource];
    }

    // The final accumulator is separate from the double average_value above.
    int resourceTotal = 0;
    int averageResource;
    for (averageResource = 0; averageResource < GOLD; averageResource++)
        resourceTotal = resourceTotal + resource_value[averageResource];
    player->ai.average_resource_value = resourceTotal / 5;
}

void type_AI_player::end_turn()
{
    playerData* player = &gpGame->player[team];
    gpGame->calculate_production();

    for (int resource = 0; resource < NUM_RESOURCES; resource++) {
        reserved_funds[resource] -= player->ai.turnProductionResource[resource];
        if (reserved_funds[resource] < 0)
            reserved_funds[resource] = 0;
    }

    type_garrison_purchaser purchaser(team);
    purchaser.check_towns();
    type_town_threat_checker checker(team);
    checker.check_towns();

    purchase_buildings();
    hire_heroes();
    calculate_demand();

    for (short townIndex = 0; townIndex < player->numTowns; townIndex++) {
        town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (currentTown->HasBuilding(MARKETPLACE_ID, true)) {
            for (short playerId = 0; playerId < kNumPlayers; playerId++) {
                if (!gpGame->playerDead[playerId]
                    && playerId != team
                    && gpGame->OnSameTeam(playerId, team)
                    && !gpGame->player[playerId].IsHuman())
                    make_gift(playerId);
            }
            for (short humanPlayerId = 0; humanPlayerId < kNumPlayers;
                 humanPlayerId++) {
                if (!gpGame->playerDead[humanPlayerId]
                    && humanPlayerId != team
                    && gpGame->OnSameTeam(humanPlayerId, team)
                    && gpGame->player[humanPlayerId].IsHuman())
                    make_gift(humanPlayerId);
            }
            break;
        }
    }

    std::string msg;
    for (short warningResource = 0; warningResource < NUM_RESOURCES; ++warningResource) {
        if (player->resources[warningResource] < 0) {
            msg += format_string(
                "Warning!  AI player has %i %s.\n",
                player->resources[warningResource],
                gResourceNames[warningResource]);
        }
    }
    if (msg.length() > 0)
        NormalDialog(msg.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                     -1, 0, -1, 0, -1, 0);
}

// Positive surplus is capped by the recipient gap, minimum reserves,
// explicit reservations, threshold and five-times-recipient tests. AI
// recipients refresh demand and receive only their shortage; human
// recipients receive local dialogs or the 0x432/0x433 network messages,
// including negative-surplus requests. The request dialog alone observes
// CTurnDuration and times out at 15000 ms.

// Both dialog-resource records are initialized before IsLocalHuman, then
// shared by the local display and remote-message arms.
void type_AI_player::make_gift(long player_id)
{
    playerData& player = gpGame->player[team];
    long surplus[NUM_RESOURCES];
    int resource;

    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        surplus[resource] = resource_supply[resource]
            - resource_demand[resource];
        if (surplus[resource] > 0) {
            surplus[resource] = min(
                surplus[resource],
                (player.resources[resource]
                    - gpGame->player[player_id].resources[resource]) / 2);
            if (resource == GOLD)
                surplus[resource] = min(
                    surplus[resource], player.resources[resource] - 10000);
            else
                surplus[resource] = min(
                    surplus[resource], player.resources[resource] - 20);

            surplus[resource] -= reserved_funds[resource];
            if (resource == GOLD) {
                if (surplus[resource] < 1000)
                    surplus[GOLD] = 0;
            } else if (surplus[resource] < 5) {
                surplus[resource] = 0;
            }
            if (surplus[resource] < 5 * gpGame->player[player_id].resources[resource])
                surplus[resource] = 0;
            surplus[resource] = max(surplus[resource], 0);
        }
    }

    bool hasSurplus = false;
    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        if (surplus[resource] > 0)
            hasSurplus = true;
    }
    if (!hasSurplus)
        return;

    if (!gpGame->player[player_id].IsHuman()) {
        AI_player[player_id].calculate_demand();
        for (resource = 0; resource < NUM_RESOURCES; resource++) {
            surplus[resource] = min(
                surplus[resource],
                AI_player[player_id].resource_demand[resource]
                    - AI_player[player_id].resource_supply[resource]);
            if (surplus[resource] > 0) {
                gpGame->player[player_id].resources[resource] += surplus[resource];
                player.resources[resource] -= surplus[resource];
            }
        }
        return;
    }

    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        if (surplus[resource] > 0) {
            gpGame->player[player_id].resources[resource] += surplus[resource];
            player.resources[resource] -= surplus[resource];
        }
    }

    if (!gpGame->player[player_id].IsHuman())
        return;

    std::vector<type_dialog_resource> list;
    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        if (surplus[resource] > 0) {
            type_dialog_resource displayedResource;
            displayedResource.resource = resource;
            displayedResource.qualifier = surplus[resource];
            if (gpGame->player[player_id].IsLocalHuman()) {
                list.push_back(displayedResource);
            } else if (gbRemoteOn) {
                CGiftMsg msg(giCurPlayer, displayedResource.resource,
                             displayedResource.qualifier);
                TransmitRemoteData(&msg, player_id, false, true);
            }
        }
    }

    std::string message;
    if (gpGame->player[player_id].IsLocalHuman()) {
        message = format_string(
            GameText->GetText(GENERAL_TEXT_AI_GIFT_RECEIVED_FORMAT),
            gColors[team]);
        extended_dialog(message.c_str(), list, -1, -1, 0);
    }

    list.clear();
    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        if (surplus[resource] < 0) {
            type_dialog_resource requestedResource;
            requestedResource.resource = resource;
            requestedResource.qualifier = 0;
            if (gpGame->player[player_id].IsLocalHuman()) {
                list.push_back(requestedResource);
            } else if (gbRemoteOn) {
                CGiftRequestMsg msg(giCurPlayer, requestedResource.resource);
                TransmitRemoteData(&msg, player_id, false, true);
            }
        }
    }

    if (gpGame->player[player_id].IsLocalHuman() && list.size()) {
        if (list.size() == 1) {
            message = format_string(
                GameText->GetText(
                    GENERAL_TEXT_AI_SINGLE_RESOURCE_REQUEST_FORMAT),
                gColors[team],
                gResourceNames[list[0].resource]);
        } else {
            message = format_string(
                GameText->GetText(
                    GENERAL_TEXT_AI_MULTIPLE_RESOURCE_REQUEST_FORMAT),
                gColors[team]);
        }
        int timeout = 0;
        if (g_turnDuration.IsOn())
            timeout = 15000;
        extended_dialog(message.c_str(), list, -1, -1, timeout);
    }
}

void type_AI_player::start_turn()
{
    playerData* player = &gpGame->player[team];

    for (int i = 0; i < player->numHeroes; i++) {
        hero* currentHero = gpGame->GetHero(player->heroes[i]);
        currentHero->target_is_critical = false;
        currentHero->IsSleeping = 0;
    }

    for (int j = 0; j < player->numTowns; j++) {
        town* currentTown = gpGame->GetTown(player->towns[j]);
        if (currentTown->garrisonHero >= 0) {
            hero* currentHero = gpGame->GetHero(currentTown->garrisonHero);
            currentHero->target_is_critical = false;
            currentHero->IsSleeping = 0;
        }
    }

    gpGame->calculate_production();
    magus_hut_value = find_magus_hut_value(
        team, gpGame->sSetup.difficulty > 0 && player->numTowns > 0);

    type_garrison_purchaser purchaser(team);
    purchaser.check_towns();
    type_town_threat_checker checker(team);
    checker.check_towns();

    calculate_reserve();
    calculate_demand();
    player->guess_grail_location(team);
}

static long find_magus_hut_value(long player_id, bool explore_mode)
{
    long value = 0;
    type_point point;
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

void type_AI_player::reset_magus_hut_value()
{
    magus_hut_value = find_magus_hut_value(team, false);
}

void type_AI_player::calculate_reserve()
{
    playerData* player = &gpGame->player[team];
    int cost[NUM_RESOURCES];
    long total_cost[NUM_RESOURCES];
    type_creature_value creature_info;
    std::vector<type_creature_value> creatures;
    memset(reserved_funds, 0, sizeof(reserved_funds));
    short dwelling;
    town* currentTown;

    for (short townIndex = 0; townIndex < player->numTowns; townIndex++) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        creatures.clear();

        dwelling = 0;
        for (; dwelling < TOWN_DWELLING_SLOTS; dwelling++) {
            if (currentTown->population[dwelling] > 0) {
                creature_info.type = gDwellingType[currentTown->townType][dwelling];
                short amount = currentTown->population[dwelling];
                creature_info.amount = amount;
                short value = amount * akCreatureTypeTraits[creature_info.type].AI_value;
                creature_info.value = value;
                creatures.push_back(creature_info);
            }
        }

        std::sort(creatures.begin(), creatures.end());
        memset(total_cost, 0, sizeof(total_cost));
        // Reserves for the two most valuable stacks. Retail bug: the
        // bound size() - 2 is unsigned, so a town with a single stack
        // wraps it and reserves nothing.
        for (short creature = static_cast<short>(creatures.size() - 1);
             creature >= 0 && creature >= creatures.size() - 2;
             creature--) {
            GetMonsterCost(creatures[creature].type, cost);
            for (short resource = 0; resource < NUM_RESOURCES; resource++)
                total_cost[resource] += cost[resource]
                    * creatures[creature].amount;
        }

        for (short reserveResource = 0; reserveResource < NUM_RESOURCES; reserveResource++) {
            if (total_cost[reserveResource] > reserved_funds[reserveResource])
                reserved_funds[reserveResource] = total_cost[reserveResource];
        }
    }
}

static long sum_player_dwellings(long player_id)
{
    long value = 0;
    playerData* player = &gpGame->player[player_id];
    for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        for (int dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; ++dwelling) {
            long growth = currentTown->get_growth_rate(dwelling);
            if (growth > 0) {
                TCreatureType creature = gDwellingType[currentTown->townType][dwelling];
                value += akCreatureTypeTraits[creature].AI_value * growth;
            }
        }
    }
    return value;
}

static void fill_prohibited_array(playerData* player, bool* prohibited)
{
    long human_strength;
    int income[NUM_RESOURCES];
    short i;
    int resources[NUM_RESOURCES];

    for (i = 0; i < NUM_RESOURCES; ++i)
        income[i] = player->ai.turnProductionResource[i] * 7;

    for (i = 0; i < player->numTowns; ++i) {
        town* currentTown = gpGame->GetTown(player->towns[i]);
        short dwelling;
        for (dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; ++dwelling) {
            short growth = currentTown->get_growth_rate(dwelling);
            if (growth > 0) {
                TCreatureType creature = gDwellingType[currentTown->townType][dwelling];
                GetMonsterCost(creature, resources);
                for (short resource = 0; resource < NUM_RESOURCES; ++resource) {
                    income[resource] -= resources[resource] * growth;
                }
            }
        }
    }

    long localGrowth = 0;
    human_strength = 0;
    if (gpGame->sSetup.difficulty == 0) {
        if (!gpGame->is_human_ally(giCurPlayer)) {
            for (i = 0; i < kNumPlayers; ++i) {
                if (!gpGame->playerDead[i]
                    && gpGame->IsHuman(i)) {
                    human_strength = max(human_strength, sum_player_dwellings(i));
                }
            }

            localGrowth = sum_player_dwellings(giCurPlayer);
        }
    }

    for (int creature = 0; creature < kNumCreatureTypes; ++creature) {
        prohibited[creature] = false;
        GetMonsterCost(creature, resources);
        for (short resource = 0; resource < GOLD; ++resource) {
            if (resources[resource] > 0 && income[resource] <= 0)
                prohibited[creature] = true;
        }

        if (gpGame->sSetup.difficulty == 0) {
            if (!gpGame->is_human_ally(giCurPlayer)) {
                if (akCreatureTypeTraits[creature].level
                        == TOWN_DWELLING_COUNT - 1)
                    prohibited[creature] = true;
                if (akCreatureTypeTraits[creature].growthRate
                            * akCreatureTypeTraits[creature].AI_value
                        + localGrowth
                        > human_strength) {
                    prohibited[creature] = true;
                }
            }
        }
    }
}

long type_AI_player::get_total_value(long basic_value, int* cost)
{
    playerData* player = &gpGame->player[team];
    bool tradeNeeded = false;
    for (int i = 0; i < NUM_RESOURCES; i++) {
        if (cost[i] > player->resources[i]
            && player->ai.turnProductionResource[i] == 0)
            tradeNeeded = true;
    }

    if (tradeNeeded) {
        int supply[NUM_RESOURCES];
        std::vector<long> trade_qty;
        if (!check_trade_supply(cost, 1, supply, trade_qty))
            return -1;
        if (!can_trade_resources(cost, supply, trade_qty))
            return -1;
    }

    long totalCost = get_resource_value(cost);
    return basic_value * 1000 / totalCost;
}

// Exact: the reserve clamp is a ternary on the reserved-funds load.
bool type_AI_player::check_trade_supply(const int* cost, long number,
                                      int* supply,
                                      std::vector<long>& trade_qty)
{
    bool trade_needed = false;
    bool supplyAvailable = false;
    playerData* player = &gpGame->player[team];
    long limit;

    trade_qty.push_back(number);
    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
        supply[resource] =
            player->resources[resource] - cost[resource] * number;
        if (supply[resource] < 0 && cost[resource] > 0) {
            trade_needed = true;
            limit = player->resources[resource] / cost[resource] + 1;
            trade_qty.push_back(limit);
        } else {
            supply[resource] -= reserved_funds[resource] < 20
                                    ? 20
                                    : reserved_funds[resource];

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
    for (int i = static_cast<int>(trade_qty.size()) - 1; i >= 1; --i) {
        if (trade_qty[i] == trade_qty[i - 1])
            trade_qty.erase(trade_qty.begin() + i);
    }
    return true;
}

void type_AI_player::trade_resources(const int* cost, long number)
{
    std::vector<long> trade_qty;
    int supply[NUM_RESOURCES];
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

bool type_AI_player::can_trade_resources(const int* cost, int* supply,
                                       std::vector<long>& trade_qty)
{
    long markets = 0;
    bool canBuildMarket = false;
    playerData* player = &gpGame->player[team];
    if (supply[0] >= 0
        && player->ai.turnProductionResource[0] > 0)
        canBuildMarket = true;

    for (int townIndex = 0; townIndex < player->numTowns;
         ++townIndex) {
        town* currentTown = gpGame->GetTown(
            player->towns[townIndex]);
        if (currentTown->HasBuilding(MARKETPLACE_ID, true))
            ++markets;
        else if (canBuildMarket) {
            if (currentTown->can_build(MARKETPLACE_ID))
                ++markets;
        }
    }

    markets = min(markets, 10);
    if (markets == 0)
        return false;
    double efficiency = fTradingPostEfficency[markets];
    long market_value = 0;

    std::vector<long> base_cost;
    std::vector<long> unit_cost;
    base_cost.insert(base_cost.begin(), trade_qty.size(), 0);
    unit_cost.insert(unit_cost.begin(), trade_qty.size(), 0);

    int i;
    for (i = 0; i < NUM_RESOURCES; ++i) {
        const int& offered = supply[i];
        if (offered > 0) {
            EGameResource resource = (EGameResource)i;
            market_value = static_cast<long>(
                get_market_value(resource) * offered
                * efficiency + market_value);
        } else if (offered != 0) {
            long on_hand = player->resources[i];
            long value = get_market_value(EGameResource(i));
            for (unsigned int j = 0; j < trade_qty.size(); ++j) {
                const long required = trade_qty[j] * cost[i];
                if (required > on_hand) {
                    base_cost[j] += (required - on_hand) * value;
                    unit_cost[j] += cost[i] * value;
                }
            }
        }
    }

    int j;
    for (j = static_cast<int>(base_cost.size()) - 1; j >= 0; --j) {
        if (base_cost[j] <= market_value)
            break;
    }
    if (j < 0)
        return false;

    if (j == static_cast<int>(trade_qty.size()) - 1)
        return true;

    long qty = trade_qty[j];
    if (j + 1 < trade_qty.size()
        && trade_qty[j] + 1 < trade_qty[j + 1]) {
        qty += (market_value - base_cost[j]) / unit_cost[j];
        if (qty >= trade_qty[j + 1])
            qty = trade_qty[j + 1] - 1;
    }

    long remaining = trade_qty.back() - qty;
    for (int k = 0; k < NUM_RESOURCES; ++k) {
        if (supply[k] < 0) {
            supply[k] += cost[k] * remaining;
            if (supply[k] > 0)
                supply[k] = 0;
        }
    }
    return true;
}

bool type_AI_player::build_markets(int* supply)
{
    playerData* player = &gpGame->player[team];
    bool built = false;
    if (supply[0] < 0 || player->ai.turnProductionResource[0] <= 0)
        return false;
    for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (!currentTown->HasBuilding(MARKETPLACE_ID, true)
            && currentTown->can_build(MARKETPLACE_ID)) {
            if (!CanBuy(currentTown, MARKETPLACE_ID))
                return built;
            currentTown->buy_building(MARKETPLACE_ID);
            built = true;
        }
    }
    return built;
}

void type_AI_player::do_resource_trade(int* supply)
{
    int marketCount = 0;
    playerData* player = &gpGame->player[team];
    for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (currentTown->HasBuilding(MARKETPLACE_ID, true))
            ++marketCount;
    }

    marketCount = min(marketCount, 10);
    if (marketCount == 0)
        return;

    double efficiency = fTradingPostEfficency[marketCount];
    for (int source = 0; source < NUM_RESOURCES; ++source) {
        if (supply[source] <= 0)
            continue;
        for (int dest = 0; dest < NUM_RESOURCES; ++dest) {
            if (supply[dest] >= 0)
                continue;
            double trade_ratio = get_trade_ratio((EGameResource)source,
                                         (EGameResource)dest,
                                         efficiency);
            long traded = static_cast<long>(0.99999 - supply[dest] * trade_ratio);
            long limit = static_cast<long>(
                static_cast<long>(supply[source] / trade_ratio) * trade_ratio);
            if (traded > limit)
                traded = limit;
            supply[source] -= traded;
            player->resources[source] -= traded;
            long cost = static_cast<long>(traded / trade_ratio);
            supply[dest] += cost;
            player->resources[dest] += cost;
            if (supply[dest] > 0)
                supply[dest] = 0;
            if (supply[source] <= 0)
                break;
        }
    }
    calculate_demand();
}

static long value_of_dwelling(town* current_town, short dwelling,
                            bool* prohibited, int* extra_cost);
static long value_of_dwelling_upgrade(town* current_town, short dwelling,
                                   int* extra_cost);
static int value_of_castle_upgrade(town* current_town, int* extra_cost);
static long value_of_horde(town* current_town, type_building_id building,
                         bool* prohibited, int* extra_cost);
static long value_of_horde_upgrade(town* current_town, type_building_id building,
                                bool* prohibited, int* extra_cost);
static long value_of_hall(town* current_town, type_building_id building);

static long value_of_silo(town* current_town, playerData* player)
{
    return 7 * AI_resource_cost(player, current_town->get_silo_income());
}

// Prices one candidate building for the town, seeding extra_cost with the
// creature costs the dwelling/horde helpers accumulate. -1 refuses
// illegal, built, and Grail slots and every threatened growth building.
// Single call site.
static long value_of_building(town* current_town, type_building_id building,
                            bool* prohibited_creatures,
                            int* extra_cost)
{
    playerData* player = &gpGame->player[current_town->playerOwner];
    switch (building) {
    case CASTLE_CITADEL_ID:
    case CASTLE_CASTLE_ID:
        return value_of_castle_upgrade(current_town, extra_cost);
    case HALL_VILLAGE_ID:
    case HALL_TOWN_ID:
    case HALL_CITY_ID:
    case HALL_CAPITOL_ID:
        return value_of_hall(current_town, building);
    case MARKETPLACE_SILO_ID:
        if (current_town->threatening_heroes)
            return -1;
        return value_of_silo(current_town, player);
    case HORDE_ID:
    case HORDE_2_ID:
        if (current_town->threatening_heroes)
            return -1;
        return value_of_horde(current_town, building, prohibited_creatures,
                              extra_cost);
    case HORDE_UPG_ID:
    case HORDE_2_UPG_ID:
        if (current_town->threatening_heroes)
            return -1;
        return value_of_horde_upgrade(current_town, building,
                                      prohibited_creatures, extra_cost);
    case DWELLING_0_ID:
    case DWELLING_1_ID:
    case DWELLING_2_ID:
    case DWELLING_3_ID:
    case DWELLING_4_ID:
    case DWELLING_5_ID:
    case DWELLING_6_ID:
        if (current_town->threatening_heroes)
            return -1;
        return value_of_dwelling(current_town, building - DWELLING_0_ID,
                                 prohibited_creatures, extra_cost);
    case DWELLING_0_UPG_ID:
    case DWELLING_1_UPG_ID:
    case DWELLING_2_UPG_ID:
    case DWELLING_3_UPG_ID:
    case DWELLING_4_UPG_ID:
    case DWELLING_5_UPG_ID:
    case DWELLING_6_UPG_ID:
        if (current_town->threatening_heroes)
            return -1;
        return value_of_dwelling_upgrade(current_town,
                                         building - DWELLING_0_ID,
                                         extra_cost);
    default:
        switch (current_town->townType) {
        case TOWN_RAMPART:
            if (building == EXTRA_1_ID) {
                if (gpGame->day != DAY_OF_WEEK_SUNDAY)
                    return 0;
                return static_cast<long>(
                    player->resources[GOLD]
                    * player->ai.resource_value[GOLD] / 10.0);
            } else if (building == SPECIAL_BUILDING_ID) {
                return 2 * player->ai.average_resource_value;
            }
            break;
        case TOWN_TOWER:
            if (building == EXTRA_0_ID)
                return 100;
            break;
        case TOWN_STRONGHOLD:
            if (building == SPECIAL_BUILDING_ID
                && current_town->threatening_heroes
                && current_town->garrisonHero >= 0)
                return 5000;
            break;
        case TOWN_NECROPOLIS:
            if (building == EXTRA_0_ID) {
                long value = 0;
                for (int i = 0; i < player->numHeroes; ++i) {
                    if (gpGame->GetHero(player->heroes[i])->hero_class
                        == eClassNecromancer)
                        value += 1000;
                }
                return value;
            } else if (building == SPECIAL_BUILDING_ID) {
                return 10;
            }
            break;
        case TOWN_FORTRESS:
            if ((building == EXTRA_0_ID || building == EXTRA_1_ID)
                && current_town->threatening_heroes)
                return current_town->get_army().get_AI_value() / 20;
            break;
        }
        return 0;
    }
}

// Chases the requirement chain: starting from the building's own bit,
// every unmet requirement pulls its faction row from gHierarchyMask,
// drops what the town already built or the chain already holds, and
// rescans from zero. Returns the chain, or 0 when a link is not legal
// here. Single call site.

static __int64 get_requirements(const town* current_town,
                               type_building_id building)
{
    __int64 prerequisites = bitNumber[building];
    __int64 requirements = 0;
    while (building < MAX_BUILDING_TYPE) {
        if (prerequisites & bitNumber[building]) {
            if (!current_town->is_legal_building((type_building_id)building))
                return 0;
            requirements |= bitNumber[building];
            prerequisites |= gHierarchyMask[current_town->townType][building];
            prerequisites &= ~current_town->get_building_mask();
            prerequisites &= ~requirements;
            building = (type_building_id)0;
        } else {
            building = (type_building_id)(building + 1);
        }
    }
    return requirements;
}

// Single call site.
static void get_full_cost(const town* current_town, int* result,
                        __int64 requirements)
{
    for (int k = 0; k < MAX_BUILDING_TYPE; ++k) {
        if (requirements & bitNumber[k]) {
            int* costs = current_town->get_build_cost_array(
                (type_building_id)k);
            for (int i = 0; i < NUM_RESOURCES; ++i)
                result[i] += costs[i];
        }
    }
}

static void mark_values(long* full_value, long total_value,
                       __int64 requirements)
{
    for (int k = 0; k < MAX_BUILDING_TYPE; ++k) {
        if (requirements & bitNumber[k])
            full_value[k] += total_value;
    }
}

// Prices every candidate building in every town: value_of_building seeds
// basic_value/extra_costs per building, get_requirements resolves the
// build chain, get_full_cost adds the chain's resource bill, and
// get_total_value's affordability-scaled score is spread over the chain
// by mark_values. The best buildable-this-turn candidate across all
// towns is bought after a trade pass, gated by CanBuy for the
// hall/marketplace band and by reserved funds everywhere else.

bool type_AI_player::purchase_building(
    bool* prohibited_creatures)
{
    int extra_costs[MAX_BUILDING_TYPE][NUM_RESOURCES];
    long full_value[MAX_BUILDING_TYPE];
    long basic_value[MAX_BUILDING_TYPE];
    long best_value = 0;
    town* bestTown = NULL;
    int bestBuilding = MAX_BUILDING_TYPE;
    __int64 requirements;
    __int64 build_mask;
    int cost[NUM_RESOURCES];
    playerData* player = &gpGame->player[team];

    for (short townIndex = 0; townIndex < player->numTowns;
         ++townIndex) {
        town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        build_mask = currentTown->get_buildable_mask();
        if (gpGame->TownAlreadyBuiltOn(currentTown->id))
            continue;

        memset(extra_costs, 0, sizeof(extra_costs));
        int building;
        for (building = 0; building < MAX_BUILDING_TYPE; ++building) {
            if (!currentTown->is_legal_building((type_building_id)building)
                || currentTown->HasBuilding(building, true)
                || building == HOLY_GRAIL_ID) {
                basic_value[building] = -1;
                continue;
            }
            basic_value[building] = value_of_building(
                currentTown, (type_building_id)building,
                prohibited_creatures, extra_costs[building]);
        }

        memset(full_value, 0, sizeof(full_value));
        for (building = 0; building < MAX_BUILDING_TYPE; ++building) {
            if (basic_value[building] <= 0)
                continue;
            requirements = get_requirements(
                currentTown, (type_building_id)building);
            if (requirements == 0)
                continue;
            get_full_cost(currentTown, extra_costs[building],
                          requirements);
            long totalValue = get_total_value(basic_value[building],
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

    if (!bestTown)
        return false;

    bestTown->get_build_cost((type_building_id)bestBuilding, cost);
    trade_resources(cost, 1);
    if (gpGame->TownAlreadyBuiltOn(bestTown->id))
        return false;
    if (bestBuilding >= HALL_VILLAGE_ID
        && bestBuilding <= MARKETPLACE_SILO_ID) {
        if (!CanBuy(bestTown, bestBuilding))
            return false;
    } else {
        for (short i = 0; i < NUM_RESOURCES; ++i) {
            if (reserved_funds[i] + cost[i] > player->resources[i])
                return false;
        }
    }
    if (!bestTown->buy_building((type_building_id)bestBuilding))
        return false;
    calculate_demand();
    return true;
}

static long value_of_dwelling(town* current_town, short dwelling, bool* prohibited, int* extra_cost)
{
    TCreatureType creature = gDwellingType[current_town->townType][dwelling];
    if (prohibited[creature])
        return -1;
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[creature];
    long growth = traits.growthRate;
    if (gpGame->day >= 5)
        growth = current_town->get_castle_growth_bonus(creature) + 2 * growth;
    for (int i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += traits.cost[i] * growth;
    return traits.AI_value * growth;
}

static long value_of_dwelling_upgrade(town* current_town, short dwelling, int* extra_cost)
{
    short baseDwelling = dwelling - TOWN_DWELLING_COUNT;
    TCreatureType creature = gDwellingType[current_town->townType][baseDwelling];
    TCreatureType upgraded = gDwellingType[current_town->townType][dwelling];
    long amount = current_town->population[baseDwelling];
    if (gpGame->day >= 5)
        amount += current_town->get_growth_rate(baseDwelling);
    const TCreatureTypeTraits& baseTraits = akCreatureTypeTraits[creature];
    const TCreatureTypeTraits& upgradedTraits = akCreatureTypeTraits[upgraded];
    for (int i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += (upgradedTraits.cost[i]
                          - baseTraits.cost[i]) * amount;
    return (upgradedTraits.AI_value - baseTraits.AI_value) * amount;
}

static int value_of_castle_upgrade(town* current_town, int* extra_cost)
{
    long value = 0;
    if (gpGame->sMapHeader.m_victoryCondition.Type
            == eVCUpgradeTown
        && gpGame->sMapHeader.m_victoryCondition.TownX == current_town->mapX
        && gpGame->sMapHeader.m_victoryCondition.TownY == current_town->mapY
        && gpGame->sMapHeader.m_victoryCondition.TownZ == current_town->mapZ
        && !current_town->HasBuilding(
            CASTLE_FORT_ID + gpGame->sMapHeader.m_victoryCondition.CastleLevel,
            true))
        value = 5000000;
    if (gpGame->day >= 5) {
        for (short dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; ++dwelling) {
            if (current_town->get_growth_rate(dwelling) > 0) {
                int creature = gDwellingType[current_town->townType][dwelling];
                const TCreatureTypeTraits* traits =
                    akCreatureTypeTraits + creature;
                for (int i = 0; i < NUM_RESOURCES; ++i)
                    extra_cost[i] += traits->cost[i];
                value += akCreatureTypeTraits[creature].AI_value;
            }
        }
    }
    return value;
}

static long value_of_horde(town* current_town, type_building_id building, bool* prohibited, int* extra_cost)
{
    type_horde_effect* horde = current_town->get_horde_effect(building);
    TCreatureType creature = horde->creature;
    if (prohibited[creature])
        return -1;
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[creature];
    for (int i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += horde->bonus * traits.cost[i];
    return traits.AI_value * horde->bonus;
}

static long value_of_horde_upgrade(town* current_town, type_building_id building, bool* prohibited, int* extra_cost)
{
    type_horde_effect* horde = current_town->get_horde_effect(building);
    if (!horde)
        return -1;
    if (current_town->HasBuilding(building - 1, false))
        return -1;
    TCreatureType creature = horde->creature;
    if (prohibited[creature])
        return -1;
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[creature];
    for (int i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += horde->bonus * traits.cost[i];
    return traits.AI_value * horde->bonus;
}

static long value_of_hall(town* current_town, type_building_id building)
{
    long value = 0;
    if (current_town->threatening_heroes > 0)
        return -1;
    if (gpGame->sMapHeader.m_victoryCondition.Type
            == eVCUpgradeTown
        && gpGame->sMapHeader.m_victoryCondition.TownX == current_town->mapX
        && gpGame->sMapHeader.m_victoryCondition.TownY == current_town->mapY
        && gpGame->sMapHeader.m_victoryCondition.TownZ == current_town->mapZ
        && building >= gpGame->sMapHeader.m_victoryCondition.HallLevel
                           + HALL_TOWN_ID)
        value = 5000000;
    playerData* player = &gpGame->player[current_town->playerOwner];
    switch (building) {
    case HALL_VILLAGE_ID:
        return static_cast<long>(
            player->ai.resource_value[GOLD] * 3500.0 + value);
    case HALL_TOWN_ID:
        return static_cast<long>(
            player->ai.resource_value[GOLD] * 3500.0 + value);
    case HALL_CITY_ID:
        return static_cast<long>(
            player->ai.resource_value[GOLD] * 7000.0 + value);
    case HALL_CAPITOL_ID:
        return static_cast<long>(
            player->ai.resource_value[GOLD] * 14000.0 + value);
    default:
        return value;
    }
}

// : the static MaxBuyableCreatures(const long*, TCreatureType, int).
static int __cdecl MaxBuyableCreatures(
    const long* funds, TCreatureType type, int limit)
{
    int resources[NUM_RESOURCES];
    GetMonsterCost(type, resources);
    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (resources[resource] > 0) {
            int affordable;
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

// Complete extends the prohibited-creature table to 145 entries.
void type_AI_player::purchase_buildings()
{
    bool prohibited_creatures[kNumCreatureTypes];
    fill_prohibited_array(&gpGame->player[team], prohibited_creatures);
    while (purchase_building(prohibited_creatures)) {
    }
}

// The dwelling scan walks bitNumber[DWELLING_0_ID..DWELLING_6_ID] against
// get_buildable_mask and prices each candidate through the single-candidate
// set overload with the leftover supply as funds.
void type_AI_player::buy_creatures(hero* current_hero, town* current_town)
{
    playerData* player = &gpGame->player[team];
    type_AI_creature_purchaser purchaser(current_hero->playerOwner, current_town);

    hero* garrisonHero = NULL;
    if (current_town->garrisonHero > -1)
        garrisonHero = gpGame->GetHero(current_town->garrisonHero);

    unsigned char alliance = gpGame->player[current_hero->playerOwner]
        .hasGivenArtifact(eArtifactAngelicAlliance);
    purchaser.do_swap(current_hero, &current_town->get_army(),
                     garrisonHero, alliance);

    purchaser.set_subtract_mode(false);
    purchaser.do_purchase(&current_hero->heroArmy,
                          current_hero->GetMorale(NULL, false, true),
                          &current_town->get_army(), player->resources,
                          true, alliance);

    if (gpGame->TownAlreadyBuiltOn(current_town->id))
        return;
    if (!gpGame->sSetup.difficulty
        && !gpGame->is_human_ally(giCurPlayer))
        return;
    short amount;
    const TCreatureTypeTraits* traits;
    TCreatureType creature;
    long funds[NUM_RESOURCES];
    long bestValue = 0;
    type_building_id best_building;
    __int64 build_mask = current_town->get_buildable_mask();
    short morale = current_hero->GetMorale(NULL, false, true);
    __int64* maskPtr = &build_mask;
    for (int building = DWELLING_0_ID;
         building <= DWELLING_6_ID; building++) {
        if (*maskPtr & bitNumber[building]) {
            creature = gDwellingType[current_town->townType][building - DWELLING_0_ID];
            traits = &akCreatureTypeTraits[creature];
            int* cost = current_town->get_build_cost_array(
                static_cast<type_building_id>(building));
            bool affordable = true;
            for (short resource = 0; resource < NUM_RESOURCES; ++resource) {
                funds[resource] = player->resources[resource] - cost[resource];
                if (funds[resource] < 0)
                    affordable = false;
            }
            if (affordable) {
                amount = traits->growthRate;
                purchaser.set(creature, &amount);
                long value = purchaser.get_purchase_value(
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
        int* cost =
            current_town->get_build_cost_array(best_building);
        current_town->BuildBuilding(best_building, true, true);
        for (int resource = 0; resource < NUM_RESOURCES; ++resource)
            player->resources[resource] -= cost[resource];
        purchaser.set(current_town);
        purchaser.do_purchase(&current_hero->heroArmy, morale,
                              &current_town->get_army(), player->resources,
                              true, alliance);
    }
}

void type_AI_player::buy_mage_guild(hero* current_hero, town* current_town)
{
    int building;
    building = current_town->mageLevel;

    if (building >= 5
        || building >= current_hero->SSLevel[eSecSkillWisdom] + 2
        || !current_town->can_build(building))
        return;

    if ((current_hero->GetPrimarySkill(ePriSkillPower) < 3
         || current_hero->GetPrimarySkill(ePriSkillKnowledge) < 3)
        && (building > 0
            || current_hero->SpellIsAvailable(eSpellCure)
            || current_hero->SpellIsAvailable(eSpellDispel)))
        return;

    if (building > 0
        || resource_supply[WOOD] < resource_demand[WOOD]
        || resource_supply[ORE] < resource_demand[ORE]) {
        playerData* player = &gpGame->player[team];
        for (int townIndex = 0; townIndex < player->numTowns;
             ++townIndex) {
            town* otherTown = gpGame->GetTown(player->towns[townIndex]);
            int otherLevel = otherTown->mageLevel;
            if (otherLevel > building
                && otherLevel < current_hero->SSLevel[eSecSkillWisdom] + 2
                && otherTown->can_build(otherTown->mageLevel))
                return;
        }
    }

    int cost[NUM_RESOURCES];
    current_town->get_build_cost(type_building_id(building), cost);
    trade_resources(cost, 1);
    if (CanBuy(current_town, building)
        && !gpGame->TownAlreadyBuiltOn(current_town->id))
        current_town->buy_building(type_building_id(building));
}

static void move_creatures(armyGroup* army, TCreatureType type, short amount)
{
    if (!army)
        return;
    if (army->Add(type, amount, -1))
        return;
    long weakestValue = -akCreatureTypeTraits[type].AI_value * amount;
    short weakestSlot = -1;
    for (short candidate = 0;
         candidate < armyGroup::ARMY_GROUP_SLOT_COUNT; ++candidate) {
        long value = -akCreatureTypeTraits[army->armies[candidate]].AI_value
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

int type_AI_creature_swapper::normalizeAlignment(int alignment) const
{
    int normalizedAlignment = alignment;
    if (m_hasAngelicAlliance) {
        const std::bitset<kNumTownTypes>& alliedAlignments = getAngelicAllianceAlignments();
        if (alliedAlignments.test(alignment)) {
            int firstAlignment = 0;
            while (!alliedAlignments.test(firstAlignment))
                ++firstAlignment;
            normalizedAlignment = firstAlignment;
        }
    }
    return normalizedAlignment;
}

void type_AI_creature_swapper::getAlignments()
{
    alignment_count = army->GetAlignments(alignments);
    if (!m_hasAngelicAlliance) {
        return;
    }
    for (int alignment = 0; alignment < kNumTownTypes; ++alignment) {
        if (alignments[alignment + 1] != 0) {
            int other = normalizeAlignment(alignment);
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
    TCreatureType type, short amount, short slot)
{
    TCreatureType oldType = army->armies[slot];
    army_value_increase += akCreatureTypeTraits[type].AI_value * amount;
    if (oldType != type && oldType != eCreatureNone) {
        army_value_increase -= akCreatureTypeTraits[oldType].AI_value
            * static_cast<short>(army->numTroops[slot]);
        short oldAmount = army->numTroops[slot];

        move_creatures(adjacent_army, oldType, oldAmount);
        army->Dismiss(slot);
    }
    army->Add(type, amount, slot);
}

long type_AI_creature_swapper::do_best_swap(bool can_take_all)
{
    long best_value = 0;
    short best_slot = -1;
    short best_source_slot = -1;
    short bestAmount = 0;
    getAlignments();

    for (short source = 0; source < armyGroup::ARMY_GROUP_SLOT_COUNT; ++source) {
        TCreatureType type = adjacent_army->armies[source];
        if (type == eCreatureNone)
            continue;
        short count = adjacent_army->numTroops[source];
        short slot;
        long value;
        if (can_take_all) {
            value = value_of_adding_army(type, count, slot, false);
        } else {
            value = value_of_adding_army(type, count, slot, true);
            if (count > 1) {
                short reducedSlot;
                long reducedValue = value_of_adding_army(
                    type, count - 1, reducedSlot, false);
                if (reducedValue > value) {
                    count = count - 1;
                    value = reducedValue;
                    slot = reducedSlot;
                }
            }
        }
        long weighted = improvement * value / 40;
        if (weighted > best_value) {
            best_value = weighted;
            best_slot = slot;
            best_source_slot = source;
            bestAmount = count;
        }
    }

    if (best_value <= 0)
        return best_value;

    TCreatureType swapType = adjacent_army->armies[best_source_slot];
    if (static_cast<short>(adjacent_army->numTroops[best_source_slot])
        == bestAmount)
        adjacent_army->Dismiss(best_source_slot);
    else
        adjacent_army->numTroops[best_source_slot] -= bestAmount;
    add_creatures(swapType, bestAmount, best_slot);
    return best_value;
}

static short calculate_improvement(
    const hero* current_hero, const hero* second_hero)
{
    short improvement =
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
                                      unsigned char newHasAngelicAlliance)
{
    m_hasAngelicAlliance = newHasAngelicAlliance;
    army = &current_hero->heroArmy;
    adjacent_army = source_army;
    morale = current_hero->GetMorale(NULL, false, true);
    improvement = calculate_improvement(current_hero, second_hero);
    AI_consolidate_army(*army);
    dump_extra_creature();
    do {
    } while (do_best_swap(adjacent_army->GetNumArmies() > 1) > 0);
    AI_arrange_army(*army);
}

long type_AI_creature_swapper::get_swap_value(
    const hero* current_hero, const armyGroup* source_army,
    const hero* second_hero, unsigned char newHasAngelicAlliance)
{
    long value = 0;
    armyGroup local_army(current_hero->heroArmy);
    armyGroup local_source(*source_army);

    m_hasAngelicAlliance = newHasAngelicAlliance;
    army = &local_army;
    adjacent_army = &local_source;
    morale = current_hero->GetMorale(NULL, false, true);
    improvement = calculate_improvement(current_hero, second_hero);

    AI_consolidate_army(local_army);
    dump_extra_creature();

    long swapValue;
    do {
        swapValue = do_best_swap(adjacent_army->GetNumArmies() > 1);
        value += swapValue;
    } while (swapValue > 0);
    return value;
}

void type_AI_creature_swapper::dump_extra_creature()
{
    if (!adjacent_army
        || adjacent_army->GetNumArmies() == armyGroup::ARMY_GROUP_SLOT_COUNT
        || army->GetNumArmies() == 1)
        return;

    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        TCreatureType type = army->armies[slot];
        if (type != eCreatureNone) {
            if (adjacent_army->GetNumArmies()
                    == armyGroup::ARMY_GROUP_SLOT_COUNT
                || army->GetNumArmies() == 1)
                return;

            int count = army->numTroops[slot];
            army->Dismiss(slot);
            getAlignments();

            short addSlot;
            if (value_of_adding_army(type, count, addSlot, false) <= 0) {
                adjacent_army->Add(type, count, -1);
                if (adjacent_army->GetNumArmies()
                        == armyGroup::ARMY_GROUP_SLOT_COUNT
                    || army->GetNumArmies() == 1)
                    return;
            } else {
                army->armies[slot] = type;
                army->numTroops[slot] = count;
            }
        }
    }
}

long type_AI_creature_swapper::choose_weakest_army(
    bool is_shooter, bool check_alignments)
{
    long shooter_count = 0;
    int shooterSlot;
    for (shooterSlot = 0;
         shooterSlot < armyGroup::ARMY_GROUP_SLOT_COUNT;
         ++shooterSlot) {
        TCreatureType type = army->armies[shooterSlot];
        if (type != eCreatureNone
            && (akCreatureTypeTraits[type].attributes & creatureShootingArmy)) {
            ++shooter_count;
        }
    }

    bool replaceShooter = is_shooter && shooter_count > 3;
    bool preserveShooter = !is_shooter && shooter_count == 1;
    long weakestSlot = -1;
    long weakestValue = 0;

    int slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (army->armies[slot] == eCreatureNone)
            continue;

        int groupedAlignment;
        const TCreatureTypeTraits& traits = akCreatureTypeTraits[army->armies[slot]];
        if (check_alignments) {
            int alignment = gpGame->getAlignment(army->armies[slot]);
            groupedAlignment = normalizeAlignment(alignment);
            if (alignments[groupedAlignment + 1] != 1)
                continue;
        }

        if (replaceShooter && !(traits.attributes & creatureShootingArmy))
            continue;
        if (preserveShooter && (traits.attributes & creatureShootingArmy))
            continue;

        long value = army->numTroops[slot] * traits.AI_value;
        if (weakestSlot < 0 || value < weakestValue) {
            weakestValue = value;
            weakestSlot = slot;
        }
    }
    return weakestSlot;
}

long type_AI_creature_swapper::value_of_adding_army(
    TCreatureType type, short count, short& slot,
    bool must_replace_creature)
{
    const TCreatureTypeTraits* traits = &akCreatureTypeTraits[type];
    long value = traits->AI_value * count;
    bool badMorale = false;
    long moraleArmyValue = 0;

    int alignment = gpGame->getAlignment(type);
    alignment = normalizeAlignment(alignment);

    if (alignments[alignment + 1] == 0 && army->GetNumArmies() > 0) {
        int minimumMorale;
        if (gpGame->getAlignment(type) == TOWN_NECROPOLIS)
            minimumMorale = 2;
        else
            minimumMorale = 1;

        if (army->GetMorale(NULL, NULL, NULL, NULL, false,
                           m_hasAngelicAlliance, false)
                + morale < minimumMorale) {
            int index;
            for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT;
                 ++index) {
                TCreatureType current = army->armies[index];
                if (current != eCreatureNone
                    && !(akCreatureTypeTraits[current].attributes
                         & creatureNoMorale)
                    && current != eCreatureMinotaur
                    && current != eCreatureMinotaurKing) {
                    moraleArmyValue +=
                        akCreatureTypeTraits[current].AI_value
                        * army->numTroops[index];
                }
            }
            if (!(traits->attributes & creatureNoMorale)
                && type != eCreatureMinotaur
                && type != eCreatureMinotaurKing) {
                moraleArmyValue += value;
            }
            badMorale = moraleArmyValue >= value * 10;
        }
    }

    int slowestSpeed = 20;
    int index;
    for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT; ++index) {
        TCreatureType current = army->armies[index];
        if (current != eCreatureNone) {
            slowestSpeed = min(
                slowestSpeed, akCreatureTypeTraits[current].speed);
        }
    }
    if (slowestSpeed > traits->speed) {
        long old_move = move_constants.m_land[slowestSpeed];
        long newMove = move_constants.m_land[traits->speed];
        long armyValue = army->get_AI_value() + 500;
        value += static_cast<long>(
            static_cast<double>(newMove) * armyValue
            / static_cast<double>(old_move)
            - static_cast<double>(armyValue));
    }

    slot = -1;
    for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT; ++index) {
        if (army->armies[index] == type) {
            slot = index;
            if (must_replace_creature)
                return -1;
            return value;
        }
    }

    if (!badMorale && !must_replace_creature
        && (army->GetNumArmies() < 6 || !adjacent_army)) {
        for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT; ++index) {
            if (army->armies[index] == eCreatureNone) {
                slot = index;
                return value;
            }
        }
    }

    slot = choose_weakest_army(
        (traits->attributes & creatureShootingArmy) != 0, badMorale);
    if (slot < 0)
        return 0;
    return value - akCreatureTypeTraits[army->armies[slot]].AI_value
        * army->numTroops[slot];
}

type_AI_creature_purchaser::type_AI_creature_purchaser(
    long player, generator* current_generator)
{
    player_id = player;
    funds = NULL;
    subtract_cost_mode = true;
    for (short i = 0; i < 4; ++i) {
        TCreatureType type = current_generator->type[i];
        if (type != eCreatureNone) {
            creatures.push_back(type_creature_source(
                type, &current_generator->population[i],
                akCreatureTypeTraits[type].level == 0));
        }
    }
}

type_AI_creature_purchaser::type_AI_creature_purchaser(
    long player, town* current_town)
{
    funds = NULL;
    player_id = player;
    subtract_cost_mode = true;
    set(current_town);
}

// Both architectures default-construct
// the swapper base and creature vector, initialize the same scalar tail, and
// push exactly one source carrying the supplied creature, amount and bool.
type_AI_creature_purchaser::type_AI_creature_purchaser(
    long player, TCreatureType type, short* amount, bool is_free)
{
    player_id = player;
    funds = NULL;
    subtract_cost_mode = true;
    creatures.push_back(type_creature_source(type, amount, is_free));
}

void type_AI_creature_purchaser::set(town* current_town)
{
    creatures.clear();
    int dwelling = 0;
    int remaining = TOWN_DWELLING_SLOTS;
    short* population = current_town->population;
    for (; remaining; ++dwelling, ++population, --remaining) {
        TCreatureType type = gDwellingType[current_town->townType][dwelling];
        short amount = *population;
        if (amount > 0) {
            creatures.push_back(type_creature_source(type, population, false));
        }
    }
}

void type_AI_creature_purchaser::set(TCreatureType type,
                                     short* amount)
{
    creatures.clear();
    creatures.push_back(
        type_creature_source(type, amount, false));
}

long type_AI_creature_purchaser::do_best_purchase(
    bool trade_allowed)
{
    short slot;
    int resource_cost[NUM_RESOURCES];
    short sourceIndex;
    int best_value = 0;
    short bestNumber = 0;
    short bestSource = -1;
    short best_slot = -1;

    getAlignments();
    for (sourceIndex = 0; sourceIndex < creatures.size(); ++sourceIndex) {
        TCreatureType type = creatures[sourceIndex].type;
        short available = creatures[sourceIndex].number;
        if (available > 0) {
            long number;
            if (creatures[sourceIndex].is_free) {
                number = available;
            } else {
                GetMonsterCost(type, resource_cost);
                if (trade_allowed)
                    AI_player[player_id].trade_resources(
                        resource_cost, creatures[sourceIndex].number);
                number = MaxBuyableCreatures(
                    funds, type, creatures[sourceIndex].number);
            }

            if (number > 0) {
                long value = value_of_adding_army(
                    type, number, slot, false);
                if (value > 0) {
                    if (subtract_cost_mode
                        && !creatures[sourceIndex].is_free) {
                        long costValue = AI_resource_cost(
                            player_id, resource_cost) * number;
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
    }

    if (best_value > 0) {
        TCreatureType type = creatures[bestSource].type;
        add_creatures(type, bestNumber, best_slot);
        if (!creatures[bestSource].is_free) {
            GetMonsterCost(type, resource_cost);
            bestNumber = MaxBuyableCreatures(
                funds, type, creatures[bestSource].number);
            for (short resource = 0; resource < NUM_RESOURCES; ++resource)
                funds[resource] -= resource_cost[resource] * bestNumber;
        }
        creatures[bestSource].number -= bestNumber;
    }
    return best_value;
}

// allow_trade is forwarded to do_best_purchase. All seven Complete callers
// pass 0/1; its added Angelic-Alliance argument remains separate.
void type_AI_creature_purchaser::do_purchase(
    armyGroup* new_army, short new_morale, armyGroup* new_adjacent_army,
    long* const new_funds, bool allow_trade,
    unsigned char newHasAngelicAlliance)
{
    army = new_army;
    adjacent_army = new_adjacent_army;
    morale = new_morale;
    funds = new_funds;
    m_hasAngelicAlliance = newHasAngelicAlliance;

    AI_consolidate_army(*army);
    dump_extra_creature();
    long purchase;
    do {
        purchase = do_best_purchase(allow_trade);
    } while (purchase > 0);

    for (short source = 0; source < creatures.size(); ++source)
        *creatures[source].ptr = creatures[source].number;
}

long type_AI_creature_purchaser::get_purchase_value(
    const armyGroup* new_army, short new_morale,
    const armyGroup* new_adjacent_army, const long* const new_funds,
    unsigned char newHasAngelicAlliance)
{
    armyGroup local_army(*new_army);
    armyGroup local_adjacent_army;
    long local_funds[NUM_RESOURCES];
    long value = 0;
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
    long purchase;
    do {
        purchase = do_best_purchase(false);
        value += purchase;
    } while (purchase > 0);
    return value;
}

void AI_consolidate_army(armyGroup& current_army)
{
    for (int first = 0; first < armyGroup::ARMY_GROUP_SLOT_COUNT - 1;
         ++first) {
        TCreatureType type = current_army.armies[first];
        if (type != eCreatureNone) {
            for (int duplicate = first + 1;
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

void AI_arrange_army(armyGroup& current_army)
{
    std::vector<type_creature_value> values;
    type_creature_value creature_info;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        TCreatureType type = current_army.armies[i];
        if (type != eCreatureNone) {
            creature_info.type = type;
            creature_info.amount = static_cast<short>(current_army.numTroops[i]);
            creature_info.value = akCreatureTypeTraits[type].speed;
            values.push_back(creature_info);
            current_army.Dismiss(i);
        }
    }
    std::sort(values.begin(), values.end());

    int slot = 0;
    for (int shooter = static_cast<int>(values.size()) - 1; shooter >= 0;
         --shooter) {
        creature_info = values[shooter];
        if (akCreatureTypeTraits[creature_info.type].attributes
            & creatureShootingArmy) {
            current_army.Add(creature_info.type, creature_info.amount, slot);
            slot += 2;
            if (slot >= armyGroup::ARMY_GROUP_SLOT_COUNT)
                slot = 1;
        }
    }

    int freeSlot = 0;
    for (unsigned int walker = 0; walker < values.size(); ++walker) {
        creature_info = values[walker];
        if (!(akCreatureTypeTraits[creature_info.type].attributes
              & creatureShootingArmy)) {
            while (current_army.armies[freeSlot] != eCreatureNone)
                ++freeSlot;
            current_army.Add(creature_info.type, creature_info.amount, freeSlot);
        }
    }
}

static long split_army(armyGroup& current_army, short index, short limit,
                      short open_slots);

// This static ordinary helper owns only splitting and its early returns.
// Consolidation and final arrangement belong to AI_arrange_army_for_combat
// below.
static void split_armies(hero* current_hero, const hero* enemy_hero,
                        const armyGroup& enemy)
{
    armyGroup& current_army = current_hero->heroArmy;
    int openSlots = armyGroup::ARMY_GROUP_SLOT_COUNT - current_army.GetNumArmies();
    if (openSlots <= 0) {
        return;
    }
    int enemyMaxValue = 0;
    int enemyShooterCount = 0;
    int enemyShooterValue = 0;
    float ratio;
    if (enemy_hero == NULL)
        ratio = 1.0f;
    else
        ratio = const_cast<hero*>(enemy_hero)
                    ->get_combat_value_modifier();
    ratio /= current_hero->get_combat_value_modifier();

    int k;
    for (k = 0; k < armyGroup::ARMY_GROUP_SLOT_COUNT; ++k) {
        TCreatureType type = enemy.armies[k];
        if (type == eCreatureNone)
            continue;
        long value = static_cast<long>(
            enemy.numTroops[k] * akCreatureTypeTraits[type].AI_value
            * ratio);
        if (akCreatureTypeTraits[type].attributes & creatureShootingArmy) {
            ++enemyShooterCount;
            enemyShooterValue += value;
        }
        if (value > enemyMaxValue)
            enemyMaxValue = value;
    }

    // Retail bug: split_army's limit is a short, so the strongest enemy
    // stack's value (five times it here) is cut to 16 bits.
    int slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        TCreatureType type = current_army.armies[slot];
        if (type != eCreatureNone
            && (akCreatureTypeTraits[type].attributes & creatureShootingArmy)) {
            openSlots -= split_army(current_army, slot, enemyMaxValue * 5,
                                     openSlots);
            if (openSlots == 0) {
                return;
            }
        }
    }

    if (enemyShooterCount == 0) {
        return;
    }
    long heroShooterValue = 0;
    long walker_count = 0;
    int m;
    for (m = 0; m < armyGroup::ARMY_GROUP_SLOT_COUNT; ++m) {
        TCreatureType type = current_army.armies[m];
        if (type == eCreatureNone)
            continue;
        if (akCreatureTypeTraits[type].attributes & creatureShootingArmy)
            heroShooterValue += current_army.numTroops[m]
                * akCreatureTypeTraits[type].AI_value;
        else
            ++walker_count;
    }

    if (heroShooterValue >= enemyShooterValue) {
        return;
    }
    int splitsNeeded = (enemyShooterCount
        - heroShooterValue * enemyShooterCount
            / enemyShooterValue
        + 1) / 2 - walker_count;
    if (splitsNeeded <= 0) {
        return;
    }
    if (splitsNeeded < openSlots)
        openSlots = splitsNeeded;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        TCreatureType type = current_army.armies[slot];
        if (type == eCreatureNone)
            continue;
        if (akCreatureTypeTraits[type].attributes & creatureShootingArmy)
            continue;
        openSlots -= split_army(current_army, slot, enemyMaxValue,
                               openSlots);
        if (openSlots == 0)
            return;
    }
}

void AI_arrange_army_for_combat(hero* current_hero, const hero* enemy_hero,
                            const armyGroup& enemy)
{
    AI_consolidate_army(current_hero->heroArmy);
    split_armies(current_hero, enemy_hero, enemy);
    AI_arrange_army(current_hero->heroArmy);
}

static long split_army(armyGroup& current_army, short index, short limit,
                      short open_slots)
{
    TCreatureType army_type = current_army.armies[index];
    int pieces = akCreatureTypeTraits[army_type].AI_value
        * current_army.numTroops[index] / limit;
    if (pieces > open_slots + 1)
        pieces = open_slots + 1;
    if (pieces > current_army.numTroops[index])
        pieces = current_army.numTroops[index];
    if (pieces <= 1)
        return 0;
    int remaining = pieces;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (current_army.armies[slot] == eCreatureNone) {
            long per = current_army.numTroops[index] / remaining;
            current_army.Add(army_type, per, slot);
            current_army.numTroops[index] -= per;
            --remaining;
            if (remaining <= 1)
                return pieces - 1;
        }
    }
    return pieces - 1;
}

static void mark_danger_zones(const hero* our_hero, hero* enemy_hero,
                            long* danger_zones)
{
    long value = AI_value_of_combat(
        our_hero, enemy_hero, enemy_hero->heroArmy, NULL, NULL);
    if (value < 0) {
        int mobility = enemy_hero->GetMobility() + 300;
        CheckDoMain(0, 0);
        type_point start = enemy_hero->get_location();
        type_point target(-1, -1, -1);
        gpSearchArray->SeedPosition(
            enemy_hero, start, target, mobility,
            (enemy_hero->flags >> 18) & 1,
            const_AI_enemy_search, mobility, false);

        for (long visitedIndex =
                 gpSearchArray->get_visited_count();
             visitedIndex--;) {
            const type_point& point = *gpSearchArray->get_visited_cell(visitedIndex);
            if (value >= -500000000) {
                get_danger_cell(danger_zones, point) += value;
            } else {
                get_danger_cell(danger_zones, point) =
                    -1000000000;
            }
        }
    }
}

void AI_mark_danger_zones(hero* current_hero, long* danger_zones)
{
    for (int playerId = 0; playerId < kNumPlayers; ++playerId) {
        const playerData& player = gpGame->player[playerId];
        if (!gpGame->OnSameTeam(playerId, current_hero->playerOwner)
            && !gpGame->playerDead[playerId]) {
            for (int heroIndex = 0; heroIndex < player.numHeroes;
                 ++heroIndex) {
                hero* enemyHero = gpGame->GetHero(player.heroes[heroIndex]);
                mark_danger_zones(current_hero, enemyHero, danger_zones);
            }
        }
    }
}

static void check_holy_grail(
    const hero* current_hero, const searchArray* search_array,
    std::vector<HeroDestination>& destinations,
    const unsigned short* friendly_distances)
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
            != static_cast<unsigned long>(current_hero->id))
        return;
    if (!current_hero->is_in_patrol_radius(point))
        return;
    point.move_cost = guessCell->cost;
    if (point.move_cost > friendly_distances[
            (point.z * MAP_HEIGHT + point.y)
                * MAP_WIDTH
            + point.x])
        return;
    if (gpGame->sMapHeader.m_victoryCondition.Type
        == eVCBuildHolyGrailStruct) {
        point.value = 5000000;
    } else {
        point.value = AI_get_value_of_artifact(
            type_artifact(eArtifactHolyGrail), current_hero->playerOwner);
    }
    point.move_cost = max(
        point.move_cost,
        current_hero->GetMobility() + current_hero->currMobility);
    if (point.value > 0)
        destinations.push_back(point);
}

static void mark_strategic_map(
    hero* current_hero, long* strategic_map,
    std::vector<HeroDestination>& destinations)
{
    tagRECT rect;
    searchArray currentSearchArray;
    HeroDestination point;
    short top_x;
    unsigned char was_trigger;
    short top_y;
    type_point pt;
    long level_size = MAP_WIDTH * MAP_HEIGHT;

    for (short i = 0; i < destinations.size(); ++i) {
        point = destinations[i];
        NewmapCell* cell = gpAdvManager->GetCell(point);
        int type = cell->type;
        if (!(GetMapExtra(point)
              & giCurPlayerBit)) {
            strategic_map[point.z * level_size
                          + point.y * MAP_WIDTH + point.x]
                += point.value;
            continue;
        }

        was_trigger = cell->is_trigger;
        if (akAdvObjectTypeTraits[type].m_blocksLanding)
            cell->is_trigger = 0;

        rect.left = max(0, point.x - 5);
        rect.top = max(0, point.y - 5);
        rect.right = min(MAP_WIDTH, point.x + 6);
        rect.bottom = min(MAP_HEIGHT, point.y + 6);
        currentSearchArray.set_rectangle(rect);
        gpAdvManager->advWindow->animate_bottom_view(false);
        currentSearchArray.SeedPosition(
            current_hero, point, type_point(-1, -1, -1), 500,
            cell->GroundSet == eTerrainWater, const_AI_treasure_search,
            PATH_UNLIMITED_MOBILITY, false);

        short nearbyCost;
        if (!akAdvObjectTypeTraits[type].m_blocksLanding) {
            nearbyCost = 0;
        } else {
            cell->is_trigger = was_trigger;
            top_x = max(0, point.x - 1);
            top_y = max(0, point.y - 1);
            short stopX = min(MAP_WIDTH, point.x + 2);
            short stopY = min(MAP_HEIGHT, point.y + 2);
            pt.z = point.z;
            nearbyCost = 0;
            for (pt.x = top_x; pt.x < stopX; ++pt.x) {
                for (pt.y = top_y; pt.y < stopY; ++pt.y) {
                    pathCell* nearby = currentSearchArray.get_cell(pt, false);
                    if (nearby->cost > nearbyCost)
                        nearbyCost = nearby->cost;
                }
            }
        }

        for (long j = currentSearchArray.get_visited_count(); j-- != 0;) {
            pathCell* visited = currentSearchArray.get_visited_cell(j);
            long value;
            if (visited->cost <= nearbyCost) {
                value = point.value;
            } else {
                value = point.value * 300
                    / (visited->cost - nearbyCost + 300);
            }
            strategic_map[visited->z * level_size
                          + visited->y * MAP_WIDTH + visited->x]
                += value;
        }
    }
}

static void unblock_lith(hero* current_hero,
                        HeroDestination& destination,
                        long& best_distance)
{
    // Complete snapshots the underlying byte directly.
    bool was_on_map = current_hero->is_on_map();
    current_hero->restore_cell();
    NewmapCell* cell =
        gpGame->get_cell(current_hero->get_location());

    if (!cell->is_trigger) {
        if (was_on_map)
            current_hero->obscure_cell();
        return;
    }
    if (cell->type == TOWN) {
        town* currentTown = gpGame->GetTown(cell->extraInfo);
        if (currentTown->playerOwner == current_hero->playerOwner) {
            if (was_on_map)
                current_hero->obscure_cell();
            return;
        }
    }
    if (cell->type == SANCTUARY) {
        if (was_on_map)
            current_hero->obscure_cell();
        return;
    }

    type_point point;
    long closest = 0;
    point.z = current_hero->mapZ;
    for (long direction = 0; direction < MAP_DIRECTION_COUNT; ++direction) {
        point.x = current_hero->mapX + normalDirTable[direction].m_x;
        point.y = current_hero->mapY + normalDirTable[direction].m_y;
        if (!point.is_valid())
            continue;
        if (gpGame->worldMap.cell(point.x, point.y, point.z)->is_trigger)
            continue;
        if (GetMapExtra(point.x, point.y, point.z) & MAP_EXTRA_MONSTER)
            continue;
        pathCell* currentPathCell =
            gpSearchArray->get_cell(point, false);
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

int AI_choose_destination(hero* current_hero, long max_distance,
                        HeroDestination& best_point,
                        long& best_raw_value,
                        bool allow_spells,
                        bool explore_mode)
{
    long raw_value;
    long nearby_cost;
    bool no_towns;
    short i;
    std::vector<HeroDestination> destinations(0);
    type_point start;
    HeroDestination point;
    long best_distance;
    pathCell* cell;

    long mapCells = gpGame->GetNumMapLevels() * MAP_WIDTH * MAP_HEIGHT;
    raw_value = find_all_destinations(current_hero, gpSearchArray,
                                      destinations, max_distance, false,
                                      allow_spells, explore_mode);
    long* strategicMap = new long[mapCells];
    memset(strategicMap, 0, mapCells * sizeof(long));
    mark_strategic_map(current_hero, strategicMap, destinations);

    start = current_hero->get_location();
    nearby_cost = current_hero->maxMobility * 21 / 100;
    best_distance = 0x7fff;
    no_towns = false;
    if (!gpGame->player[giCurPlayer].numTowns)
        no_towns = true;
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
        if (best_point.move_cost > 100)
            raw_value = raw_value * 100 / best_point.move_cost;
        cell = gpSearchArray->get_cell(best_point, false);
        best_point.is_nearby =
            cell->last_point == start
            || cell->cost <= nearby_cost;
        if (cell->adjusted_cost > cell->cost)
            best_point.is_nearby = false;
        if (raw_value < 0 || no_towns)
            best_point.is_nearby = false;
    }

    for (i = 0; i < destinations.size(); ++i) {
        point = destinations[i];
        if (best_point.value > 0 && point.value == 0)
            continue;

        cell = gpSearchArray->get_cell(point, false);
        bool isNearby = false;
        if (cell->last_point == start
            && gpGame->get_cell(*cell)->is_trigger) {
            isNearby = true;
        }
        if (cell->cost <= nearby_cost
            && point.move_cost <= nearby_cost)
            isNearby = true;
        if (cell->adjusted_cost > cell->cost || no_towns)
            isNearby = false;

        long candidateRaw = net_value_of_location(
            current_hero, point, strategicMap, cell, gpSearchArray);
        long value;
        if (candidateRaw <= 0) {
            value = candidateRaw;
        } else {
            if (point.move_cost > 100) {
                value = candidateRaw * 100 / point.move_cost;
            } else {
                value = candidateRaw;
            }
            if (value < 1)
                value = 1;
        }
        if (value < 0)
            isNearby = false;
        gpAdvManager->advWindow->animate_bottom_view(false);

        if (point.value == 0 && value <= raw_value)
            continue;
        // A critical point always wins. Otherwise, against a best point of
        // the same kind (both valueless or both valued): a nearby point beats
        // a distant one; of two nearby points the closer wins, then the more
        // valuable; of two distant points the more valuable wins.
        if (!point.is_critical
            && ((best_point.value == 0 && point.value == 0)
                || (best_point.value > 0 && point.value > 0))) {
            if (best_point.is_nearby || isNearby) {
                if (!isNearby)
                    continue;
                if (best_point.is_nearby) {
                    if (best_distance < cell->cost)
                        continue;
                    if (best_distance == cell->cost && value <= raw_value)
                        continue;
                }
            } else if (value <= raw_value) {
                continue;
            }
        }

        best_point = point;
        best_distance = cell->cost;
        best_raw_value = candidateRaw;
        best_point.is_nearby = isNearby;
        raw_value = value;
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
    current_hero->target_distance = static_cast<unsigned short>(best_distance);
    delete[] strategicMap;
    return raw_value;
}

static long mark_destinations(hero* current_hero, long max_distance,
                             searchArray* search_array,
                             unsigned short* friendly_distances,
                             type_search_type search_type);
long AI_value_of_event(const hero* current_hero, type_point point,
                    long& move_cost);

static long find_all_destinations(hero* current_hero, searchArray* search_array,
                                std::vector<HeroDestination>& destinations,
                                long max_distance, bool hiring_hero,
                                bool allow_spells,
                                bool explore_mode)
{
    HeroDestination point;
    long current_value;
    bool protecting_town;
    long level_size;

    level_size = MAP_HEIGHT * MAP_WIDTH;
    int levelCells = gpGame->GetNumMapLevels() * level_size;
    unsigned short* friendlyDistances = new unsigned short[levelCells];
    memset(friendlyDistances, -1, levelCells * sizeof(unsigned short));

    type_search_type searchType;
    if (allow_spells) {
        searchType = const_AI_search;
    } else {
        searchType = const_AI_alternate_search;
    }
    current_value = mark_destinations(
        current_hero, max_distance, search_array, friendlyDistances,
        searchType);

    protecting_town = false;
    int townId = gpGame->GetTownId(current_hero->mapX, current_hero->mapY,
                                    current_hero->mapZ);
    if (townId >= 0) {
        town* currentTown = gpGame->GetTown(townId);
        if (currentTown->threatening_heroes > 0) {
            protecting_town = true;
            if (currentTown->threatening_heroes > 1) {
                delete[] friendlyDistances;
                return current_value;
            }
        }
    }

    for (long j = search_array->get_visited_count(); j-- != 0;) {
        pathCell* cell = search_array->get_visited_cell(j);
        if (!allow_spells && cell->cost < cell->adjusted_cost)
            continue;
        NewmapCell* mapCell = gpAdvManager->GetCell(*cell);
        if (!mapCell->is_trigger
            && ((GetMapExtra(*cell) & giCurPlayerBit)
                || gpCurPlayer->numTowns == 0))
            continue;
        if (!current_hero->is_in_patrol_radius(*cell))
            continue;
        gpAdvManager->advWindow->animate_bottom_view(false);
        CheckDoMain(0, 0);

        point.is_critical = false;
        if (protecting_town) {
            if (mapCell->type != HERO)
                continue;
            hero* other = gpGame->GetHero(mapCell->extraInfo);
            if (gpGame->OnSameTeam(other->playerOwner, current_hero->playerOwner))
                continue;
            if (static_cast<int>(cell->cost) > current_hero->currMobility)
                continue;
            point.is_critical = true;
        }

        point.x = cell->x;
        point.y = cell->y;
        point.z = cell->z;
        point.move_cost = cell->cost;
        if (point == current_hero->get_location())
            continue;

        if (g_oneUseEvents[mapCell->type]
            && point.move_cost > friendlyDistances[
                point.z * level_size + point.y * MAP_WIDTH
                + point.x])
            continue;
        point.move_cost = cell->adjusted_cost;
        if (hiring_hero)
            point.move_cost = 10000;
        if (!(GetMapExtra(point) & giCurPlayerBit)
            && gpCurPlayer->numTowns > 0) {
            if (explore_mode) {
                point.value = 100000;
            } else {
                point.value = 100;
            }
        } else {
            point.value = AI_value_of_event(current_hero, point,
                                            point.move_cost);
            if (point.value <= 0
                && (point.value != 0 || current_value >= 0))
                continue;
        }
        destinations.push_back(point);
    }

    if (!protecting_town)
        check_holy_grail(current_hero, search_array, destinations,
                         friendlyDistances);
    delete[] friendlyDistances;
    return current_value;
}

static long mark_destinations(hero* current_hero, long max_distance,
                             searchArray* search_array,
                             unsigned short* friendly_distances,
                             type_search_type search_type)
{
    long level_size = MAP_WIDTH * MAP_HEIGHT;
    long mapSize = gpGame->GetNumMapLevels() * level_size;
    searchArray friendly_search;
    long movePoints = current_hero->currMobility;
    long heroDanger;
    type_point point;
    NewmapCell* map_cell;
    heroDanger = search_array->get_danger_value(
        current_hero->get_location());
    gpAdvManager->advWindow->animate_bottom_view(false);
    search_array->SeedPosition(current_hero, current_hero->get_location(),
                               type_point(-1, -1, -1),
                               max_distance,
                               (current_hero->flags >> 18) & 1, search_type,
                               movePoints, false);
    search_array->get_cell(
        type_point(current_hero->mapX, current_hero->mapY, current_hero->mapZ), false);

    for (int i = 0; i < gpCurPlayer->numHeroes; ++i) {
        int heroId = gpCurPlayer->heroes[i];
        hero* friendly = gpGame->GetHero(heroId);
        if (friendly == current_hero)
            continue;
        pathCell* friendCell = search_array->get_cell(
            type_point(friendly->mapX, friendly->mapY, friendly->mapZ), false);
        if (!friendCell->visited)
            continue;

        point.x = friendly->targetX;
        point.y = friendly->targetY;
        point.z = friendly->targetZ;
        unsigned short extraCost;
        if (!point.is_valid()) {
            point.x = friendly->mapX;
            point.y = friendly->mapY;
            point.z = friendly->mapZ;
            extraCost = 0;
        } else {
            // Retail bug: the test is the reverse of AI_choose_destination's
            // remaining-distance tail. A target beyond this turn's movement
            // adds nothing; a nearer one wraps the unsigned difference.
            extraCost = friendly->target_distance;
            if (extraCost > friendly->currMobility)
                extraCost = 0;
            else
                extraCost -= friendly->currMobility;
        }

        map_cell = gpAdvManager->GetCell(point);
        gpAdvManager->advWindow->animate_bottom_view(false);
        friendly_search.SeedPosition(
            friendly, point, type_point(-1, -1, -1),
            friendly->maxMobility,
            map_cell->GroundSet == eTerrainWater, const_AI_allied_search,
            friendly->maxMobility, false);

        for (int j = static_cast<int>(friendly_search.get_visited_count());
             j-- != 0;) {
            pathCell* visited = friendly_search.get_visited_cell(j);
            if (friendly->is_in_patrol_radius(*visited)) {
                unsigned short* distance = &friendly_distances[
                    visited->z * level_size
                    + visited->y * MAP_WIDTH + visited->x];
                unsigned short cost = visited->cost + extraCost;
                if (cost < *distance)
                    *distance = cost;
            }
        }
    }
    return heroDanger;
}

int net_value_of_location(hero* current_hero, HeroDestination& destination,
                       long* strategic_map, pathCell* path_cell,
                       searchArray* search_array)
{
    type_point point = destination;
    NewmapCell* cell = gpAdvManager->GetCell(point);
    int type = cell->type;
    if (cell->is_trigger && akAdvObjectTypeTraits[type].m_blocksLanding
        && (GetMapExtra(point) & giCurPlayerBit)) {
        point = path_cell->last_point;
        destination.move_cost -= path_cell->cost;
        // The refund changes the active path cell, not just its cost.
        path_cell = search_array->get_cell(point, false);
        destination.move_cost += path_cell->cost;
    }

    long value = get_danger_cell(strategic_map, point)
        + path_cell->barrier_value;
    if (path_cell->danger_value <= -500000000 && value >= 5000000)
        path_cell->danger_value = -2500000;
    if (value >= -500000000)
        value += path_cell->danger_value;

    type_point monster;
    if (!akAdvObjectTypeTraits[type].m_blocksLanding) {
        point = destination;
        if (gpAdvManager->FindAdjacentMonster(point, monster, point)) {
            if (path_cell->monster != monster
                && value >= -500000000)
                value += AI_value_of_event(current_hero, monster,
                                           destination.move_cost);
        }
    }

    if (destination.x == current_hero->targetX
        && destination.y == current_hero->targetY
        && destination.z == current_hero->targetZ) {
        if (value < 0)
            value = static_cast<float>(value) / 1.5f;
        else
            value = static_cast<float>(value) * 1.5f;
        value += 20;
        if (current_hero->target_is_critical) {
            destination.is_critical = true;
            return value;
        }
        return value;
    }

    int factor = Random(1, 25) + 75;
    if (value <= 0)
        value = 100.0 / factor * value;
    else {
        value = factor * value / 100;
        if (value < 1)
            value = 1;
    }
    return value;
}

void AI_set_hero_bonuses(hero* our_hero);
void AI_build_ship(const hero* our_hero, long x, long y, long z);

static void build_path(hero* current_hero, searchArray* search_array,
                      std::vector<pathCell>& path,
                      HeroDestination& destination);
static bool check_move_spell(hero* current_hero,
                                    std::vector<pathCell>& path,
                                    long step, SpellID spell,
                                    bool already_active);
static bool attempt_teleport(hero* currentHero,
                                     std::vector<pathCell>& path,
                                     long step);

static void ConsiderHidingMouse(hero* current_hero, int direction)
{
    if (gpMouseManager->IsVis()
        && gpAdvManager->GetMoveShowIt(current_hero, direction)) {
        int saveDraw = bShowIt;
        bShowIt = 1;
        gpMouseManager->HidePointer();
        bShowIt = saveDraw;
    }
}

bool attempt_step(hero* current_hero, pathCell& path_cell,
                 bool bStandEnd, bool first_step)
{
    type_point trigger_point;
    int direction = path_cell.direction;
    ConsiderHidingMouse(current_hero, direction);

    trigger_point = path_cell;
    NewmapCell* cell = gpGame->get_cell(trigger_point);

    if (path_cell.in_boat && !(current_hero->flags & hero::HERO_FLAG_IN_BOAT)) {
        if (!(cell->type == BOAT && cell->is_trigger)) {
            gpAdvManager->StopCursor(true);
            if (current_hero->can_summon_boat()) {
                if (first_step)
                    gpAdvManager->CastSpell(eSpellSummonBoat);
                return false;
            }
            if (cell->can_build_ship)
                AI_build_ship(current_hero, trigger_point.x,
                            trigger_point.y, trigger_point.z);
        }
    }

    int savedX = current_hero->targetX;
    int savedY = current_hero->targetY;
    int savedZ = current_hero->targetZ;

    bool retargeted =
        path_cell.flying && path_cell.can_stop && cell->is_trigger;
    if (retargeted) {
        current_hero->targetX = trigger_point.x;
        current_hero->targetY = trigger_point.y;
        current_hero->targetZ = trigger_point.z;
    }

    int bNoMove;
    int bFoughtBattle;
    NewmapCell* eventCell = gpAdvManager->MoveHero(
        path_cell.direction, bStandEnd, trigger_point, &bNoMove, true,
        &bFoughtBattle, false);
    if (retargeted) {
        current_hero->targetX = savedX;
        current_hero->targetY = savedY;
        current_hero->targetZ = savedZ;
    }

    if (current_hero->playerOwner != giCurPlayer)
        return false;

    if (eventCell == NULL) {
        if (bNoMove != 0)
            current_hero->currMobility = 0;
    } else {
        gpAdvManager->DoAIEvent(eventCell, current_hero, trigger_point);
        if (gpCurPlayer->currHero == -1)
            return false;
        if (eventCell->get_map_object() == HUT_OF_MAGI
            && eventCell->cell_is_trigger())
            AI_player[current_hero->playerOwner].clear_magus_hut_value();
        AI_set_hero_bonuses(current_hero);
    }

    return eventCell == NULL && bNoMove == 0 && bFoughtBattle == 0;
}

static void build_path(hero* current_hero, searchArray* search_array,
                      std::vector<pathCell>& path,
                      HeroDestination& destination)
{
    path.clear();
    gpSearchArray->BuildPath(current_hero, 99999);
    long i = gpSearchArray->get_path_steps();
    if (i == 0) {
        current_hero->currMobility = 0;
        return;
    }

    while (i-- > 0) {
        const pathCell* currentPathCell = gpSearchArray->get_step_cell(i);
        if (currentPathCell->flying
            && (abs(currentPathCell->x - currentPathCell->last_point.x) > 1
                || abs(currentPathCell->y - currentPathCell->last_point.y) > 1
                || currentPathCell->z != currentPathCell->last_point.z)) {
            destination.x = currentPathCell->last_point.x;
            destination.y = currentPathCell->last_point.y;
            destination.z = currentPathCell->last_point.z;
            current_hero->targetX = currentPathCell->last_point.x;
            current_hero->targetY = currentPathCell->last_point.y;
            current_hero->targetZ = currentPathCell->last_point.z;
            return;
        }
        path.push_back(*currentPathCell);
    }
}

static bool check_move_spell(hero* current_hero,
                                    std::vector<pathCell>& path,
                                    long step, SpellID spell,
                                    bool already_active)
{
    long i;
    for (i = step; i < path.size(); ++i) {
        if (path[i].can_stop)
            break;
    }

    if (i == path.size()) {
        if (step == 0)
            current_hero->currMobility = 0;
        return false;
    }

    long moveCost = path[i].cost;
    if (step > 0)
        moveCost -= path[step - 1].cost;

    if (current_hero->currMobility < moveCost) {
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

static bool attempt_teleport(hero* current_hero,
                                     std::vector<pathCell>& path,
                                     long step)
{
    static long const_thresholds[6] = {
        1000, 150, 100, 75, 50, 25
    };
    bool atManaSource;
    bool will_teleport;
    type_point start_point;
    long start_cost;
    unsigned char in_boat;
    long best_savings;
    long mana_cost;
    long savings;
    long destination_index;
    long threshold;

    if (!path[step].last_can_stop)
        return false;
    if (!current_hero->SpellIsAvailable(eSpellDimensionDoor))
        return false;
    if (current_hero->getSpecialTerrainObjectType() == CURSED_GROUND)
        return false;

    mana_cost = current_hero->GetManaCost(eSpellDimensionDoor);
    if (mana_cost + 20 > current_hero->mana)
        return false;

    long mastery = current_hero->get_spell_level(eSpellDimensionDoor);
    if (current_hero->dWalkSpellsCast
        >= akSpellTraits[eSpellDimensionDoor].m_mastery_bonus[mastery]) {
        if (path[step].dimension_door) {
            if (step == 0)
                current_hero->currMobility = 0;
            return true;
        }
        return false;
    }

    long castsRemaining = (current_hero->mana - 20) / mana_cost;
    TAdventureObjectType targetType =
        gpGame->get_cell(current_hero->get_target())->type;
    atManaSource = targetType == MAGIC_WELL || targetType == MAGIC_SPRING;
    if (castsRemaining > 6)
        castsRemaining = 6;
    threshold = const_thresholds[castsRemaining - 1]
                * current_hero->maxMobility / 100;
    if (atManaSource && castsRemaining > 1)
        threshold = 200;

    in_boat = (current_hero->flags & hero::HERO_FLAG_IN_BOAT) != 0;
    long pathIndex = step - 1;
    destination_index = -1;
    start_point = current_hero->get_location();
    best_savings = 0;

    do {
        will_teleport = false;
        if (pathIndex < 0)
            start_cost = 200;
        else
            start_cost = path[pathIndex].cost + 200;

        savings = 0;
        long candidateDestination = -1;
        long i;
        for (i = pathIndex + 1; i < path.size(); ++i) {
            if (path[i].dimension_door)
                will_teleport = true;
            if (!path[i].can_stop)
                continue;
            if (abs(path[i].x - start_point.x) > 9
                || abs(path[i].y - start_point.y) > 8
                || path[i].z != start_point.z)
                continue;
            if (gpGame->get_cell(path[i])->is_trigger)
                continue;
            if (path[i].in_boat != in_boat)
                continue;

            savings = path[i].cost - start_cost;
            if (atManaSource && savings > 0 && i + 2 == path.size())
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

        for (++pathIndex; pathIndex < destination_index; ++pathIndex) {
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

    type_point destination = path[destination_index];
    gpAdvManager->TeleportTo(current_hero, destination, NULL, false, true, false);
    current_hero->UseSpell(mana_cost);
    ++current_hero->dWalkSpellsCast;
    return true;
}

static void check_gate_purchase(type_point point)
{
    long town_id = gpGame->GetTownId(point.x, point.y, point.z);
    if (town_id >= 0) {
        town* currentTown = gpGame->GetTown(town_id);
        if (!currentTown->HasBuilding(EXTRA_1_ID, true))
            currentTown->buy_building(EXTRA_1_ID);
    }
}

void AI_AttemptMove(hero* current_hero, HeroDestination& best_point,
                   long& best_raw_value, bool explore_mode)
{
    long total_cost;
    std::vector<pathCell> path;
    bool first_step;
    long max_distance;
    type_point destination;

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
        gpAdvManager->MobilizeCurrHero(0, false, true);
        type_point point = current_hero->get_location();
        NewmapCell* cell = gpGame->get_cell(point);
        gpAdvManager->DoAIEvent(cell, current_hero,
                                current_hero->get_location());
        return;
    }

    max_distance = min(static_cast<long>(path.size()) - 1, 7);
    max_distance = min(path[max_distance].cost, current_hero->currMobility);
    max_distance = max(max_distance, 350);
    first_step = true;
    bool standEnd = false;
    total_cost = 0;

    for (long step = 0; step < path.size(); ++step) {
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
                current_hero->GetManaCost(eSpellTownPortal));
            current_hero->currMobility -=
                current_hero->get_spell_level(eSpellTownPortal)
                        == eMasteryExpert
                    ? 200
                    : 300;
            if (current_hero->currMobility < 0)
                current_hero->currMobility = 0;
            return;
        }

        if (attempt_teleport(current_hero, path, step))
            return;

        // The final path destructor still stays a call.
        if (path[step].flying) {
            if (!check_move_spell(current_hero, path, step, eSpellFly,
                                  current_hero->IsFlying(false)))
                return;
        }

        if (path[step].water_walking) {
            if (!check_move_spell(
                    current_hero, path, step, eSpellWaterWalk,
                    current_hero->IsFlying(false)
                        || current_hero->CanWalkOnWater(false)))
                return;
        }

        if (step + 1 >= path.size()
            || static_cast<long>(path[step + 1].cost) - total_cost
                   > current_hero->currMobility)
            standEnd = true;

        if (!attempt_step(current_hero, path[step], standEnd, first_step))
            return;
        if (standEnd)
            return;

        first_step = false;
        best_point.move_cost -=
            static_cast<long>(path[step].cost) - total_cost;
        if (best_point.move_cost < 0)
            best_point.move_cost = 0;
        total_cost = path[step].cost;

        if (path[step].can_stop
            && current_hero->currMobility >= 100
            && !best_point.is_critical) {
            destination = best_point;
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

static void build_path(hero* current_hero, searchArray* search_array,
                      std::vector<pathCell>& path,
                      HeroDestination& destination);

static bool check_move_spell(hero* current_hero,
                                    std::vector<pathCell>& path,
                                    long step, SpellID spell,
                                    bool already_active);

static bool attempt_teleport(hero* currentHero,
                                     std::vector<pathCell>& path,
                                     long step);

// Replacing it with the compatibility artifact_from_int helper is the negative
// control. The caller gates both recruit ids, so this helper has no
// source-false null guard.
static long total_artifact_value(hero* candidate, long player_id)
{
    long total = 0;
    long slot;
    for (slot = 0; slot < HERO_BACKPACK_CAPACITY; ++slot) {
        type_artifact backpackArtifact(
            candidate->get_backpack(slot).type);
        total += AI_get_value_of_artifact(backpackArtifact, player_id);
    }
    for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
        type_artifact equippedArtifact(
            candidate->get_artifact(TArtifactSlot(slot)).type);
        total += AI_get_value_of_artifact(equippedArtifact, player_id);
    }
    return total;
}

static town* get_shipyard_town(const playerData* player, long x, long y,
                             long z)
{
    for (long i = 0; i < player->numTowns; ++i) {
        town* currentTown = gpGame->GetTown(player->towns[i]);
        if (currentTown->boatX == x && currentTown->boatY == y
            && currentTown->mapZ == z)
            return currentTown;
    }
    return NULL;
}

static bool get_map_shipyard(const playerData* player, long x,
                                    long y, long z)
{
    for (unsigned long i = 0; i < player->shipyards.size(); ++i) {
        if (player->shipyards[i].z == z) {
            NewmapCell* cell = gpGame->get_cell(player->shipyards[i]);
            const ShipyardInfo* shipyard = static_cast<const ShipyardInfo*>(
                static_cast<const void*>(&cell->extraInfo));
            if (shipyard->boatX == x && shipyard->boatY == y)
                return true;
        }
    }
    return false;
}

void AI_build_ship(const hero* our_hero, long x, long y, long z)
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

    if (player->resources[WOOD] < 10 || player->resources[GOLD] < 1000)
        return;
    if (gpGame->CreateBoat(x, y, z, our_hero->playerOwner, false, 1) == -1)
        return;
    player->resources[GOLD] -= 1000;
    player->resources[WOOD] -= 10;
}

long AI_get_ship_cost(const hero* our_hero, type_point point)
{
    playerData* player = &gpGame->player[our_hero->playerOwner];
    town* shipyardTown =
        get_shipyard_town(player, point.x, point.y, point.z);
    int cost[NUM_RESOURCES];
    memset(cost, 0, sizeof cost);

    if (!shipyardTown) {
        if (!get_map_shipyard(player, point.x, point.y, point.z))
            return -200000;
    } else if (!shipyardTown->HasBuilding(DOCK_ID, true)) {
        shipyardTown->get_build_cost(DOCK_ID, cost);
    }

    cost[WOOD] += 10;
    cost[GOLD] += 1000;
    return -AI_resource_cost(player, cost);
}

bool type_AI_player::hire_heroes()
{
    static long hero_limits[5] = { 2, 3, 4, 5, 6 };
    static long global_limits[5] = { 8, 11, 14, 17, 20 };
    playerData* player = &gpGame->player[team];
    hero* first = NULL;
    hero* second = NULL;
    if (player->numHeroes >= playerData::HERO_SLOT_COUNT)
        return false;
    if (player->resources[GOLD] < gHeroGoldCost)
        return false;
    if (player->numHeroes >= hero_limits[gpGame->sSetup.difficulty])
        return false;

    long globalHeroes = 0;
    for (long playerId = 0; playerId < kNumPlayers; ++playerId) {
        if (!gpGame->playerDead[playerId]
            && !gpGame->IsHuman(playerId)) {
            globalHeroes += gpGame->player[playerId].numHeroes;
        }
    }
    if (player->numHeroes > 0
        && globalHeroes >= global_limits[gpGame->sSetup.difficulty]) {
        return false;
    }

    long firstId = player->recruits[0];
    long firstValue;
    if (firstId != -1) {
        first = gpGame->GetHero(firstId);
        firstValue = total_artifact_value(first, team);
    }
    long secondId = player->recruits[1];
    long secondValue;
    if (secondId != -1) {
        second = gpGame->GetHero(secondId);
        secondValue = total_artifact_value(second, team);
    }

    // Retail bug: with the second recruit slot empty, secondValue is read
    // uninitialised; a stale value above firstValue skips the first hero.
    if (first && secondValue <= firstValue) {
        if (!second || secondValue < firstValue)
            return consider_hiring(team, first);
        if (second->get_primary_skill_total()
            > first->get_primary_skill_total()) {
            return consider_hiring(team, second);
        }
        return consider_hiring(team, first);
    }
    if (!second)
        return false;
    return consider_hiring(team, second);
}

// Local prototype, the events.cpp pattern: value_of_hiring's body follows
// consider_hiring below.
static long value_of_hiring(town* current_town, hero* candidate,
                          searchArray& search_array);

static bool consider_hiring(long player_id, hero* candidate)
{
    playerData& player = gpGame->player[player_id];
    long total = total_artifact_value(candidate, player_id);
    int slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        TCreatureType type = candidate->heroArmy.armies[slot];
        if (type != eCreatureNone) {
            const int* creature_cost = akCreatureTypeTraits[type].cost;
            double troops = candidate->heroArmy.numTroops[slot];
            for (int resource = 0; resource < NUM_RESOURCES; ++resource)
                total = static_cast<long>(
                    creature_cost[resource]
                    * player.ai.resource_value[resource] * troops + total);
        }
    }

    town* bestTown = NULL;
    searchArray search_array;
    long bestValue = static_cast<long>(
        static_cast<double>(player.numHeroes)
        * player.ai.resource_value[GOLD] * gHeroGoldCost);
    if (bestValue > total
        && player.resources[GOLD] < player.numHeroes * gHeroGoldCost)
        return false;

    for (int i = 0; i < player.numTowns; ++i) {
        town* currentTown = gpGame->GetTown(player.towns[i]);
        if (currentTown->occupyingHero >= 0)
            continue;
        long base_value = total;
        if (!currentTown->HasBuilding(TAVERN_ID, true)) {
            if (!currentTown->can_build(TAVERN_ID))
                continue;
            if (!CanBuy(currentTown, TAVERN_ID))
                continue;
            base_value -= AI_resource_cost(
                player_id, currentTown->get_build_cost_array(TAVERN_ID));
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

static long value_of_hiring(town* current_town, hero* candidate,
                          searchArray& search_array)
{
    short player_id = current_town->playerOwner;
    playerData* player = &gpGame->player[current_town->playerOwner];
    armyGroup hero_army = candidate->heroArmy;
    armyGroup town_army = current_town->get_army();
    type_AI_creature_purchaser purchaser(player_id, current_town);

    candidate->turnExperienceToRVRatio = 0;
    candidate->playerOwner = static_cast<char>(player_id);
    int resources[NUM_RESOURCES];
    memcpy(resources, player->resources, sizeof(resources));
    short population[TOWN_DWELLING_SLOTS];
    memcpy(population, current_town->population, sizeof(population));
    player->resources[GOLD] -= gHeroGoldCost;

    unsigned char hasAlliance =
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
    long totalValue = 0;
    HeroDestination destination;
    pathCell* monster_cell;
    unsigned int i;
    for (i = 0; i < destinations.size(); ++i) {
        destination = destinations[i];
        pathCell* cell = search_array.get_cell(destination, false);
        NewmapCell* mapCell = gpAdvManager->GetCell(destination);
        if (mapCell->type == HERO && mapCell->is_trigger
            && gpGame->GetHero(mapCell->extraInfo)->playerOwner == player_id) {
            cell->barrier_value = destination.value;
        } else if (cell->barrier_value < 0
                   && cell->monster.x < NO_MONSTER_COORDINATE) {
            monster_cell = search_array.get_cell(cell->monster, false);
            if (monster_cell->visited) {
                monsters.push_back(monster_cell);
                monster_cell->visited = 0;
            }
            monster_cell->barrier_value += destination.value;
        } else {
            totalValue += destination.value;
        }
    }
    for (i = 0; i < monsters.size(); ++i) {
        monster_cell = monsters[i];
        if (monster_cell->barrier_value > 0)
            totalValue += monster_cell->barrier_value;
    }

    long heroes_touched = 1;
    long best_hero_value = 0;
    for (int heroIndex = 0; heroIndex < player->numHeroes; ++heroIndex) {
        hero* other = gpGame->GetHero(player->heroes[heroIndex]);
        if (other->mapZ == candidate->mapZ) {
            pathCell* cell = search_array.get_cell(
                type_point(other->mapX, other->mapY, other->mapZ), false);

            if (cell->visited) {
                ++heroes_touched;
                long value = cell->barrier_value;
                if (cell->monster.x < NO_MONSTER_COORDINATE) {
                    monster_cell = search_array.get_cell(cell->monster, false);
                    if (monster_cell->barrier_value < 0)
                        value += monster_cell->barrier_value;
                }
                if (value > best_hero_value)
                    best_hero_value = value;
            }
        }
    }

    candidate->playerOwner = -1;
    candidate->heroArmy = hero_army;
    memcpy(player->resources, resources, sizeof(resources));
    memcpy(current_town->population, population, sizeof(population));
    return (best_hero_value + totalValue) / heroes_touched;
}

long AI_value_of_observatory(type_point origin, long player_id, long range)
{
    long value = 0;
    type_point point;
    unsigned short bPlayerBit = static_cast<unsigned short>(1 << player_id);
    double distance = static_cast<double>(range) + 0.5;
    RECT rect;
    rect.left = max(origin.x - range, 0);
    rect.right = min(origin.x + range + 1, MAP_WIDTH);
    rect.top = max(origin.y - range, 0);
    rect.bottom = min(origin.y + range + 1, MAP_HEIGHT);
    point.z = origin.z;

    for (point.y = static_cast<short>(rect.top); point.y < rect.bottom;
         ++point.y) {
        for (point.x = static_cast<short>(rect.left); point.x < rect.right;
             ++point.x) {
            if (sqrt(static_cast<double>((point.x - origin.x)
                                        * (point.x - origin.x)
                                        + (point.y - origin.y)
                                          * (point.y - origin.y))) > distance)
                continue;
            // GetMapExtra(point), the by-value overload, changes this body.
            if (GetMapExtra(point.x, point.y, point.z) & bPlayerBit)
                continue;

            ++value;
            NewmapCell* cell = gpGame->get_cell(point);
            if (cell->is_trigger)
                value += AI_event_visibility_values[cell->type];
        }
    }
    return value;
}

std::vector<type_artifact_effect*> const_artifact_effects[kNumArtifacts];

type_artifact_effect::type_artifact_effect()
{
}

type_artifact_effect::~type_artifact_effect()
{
}

long type_scouting_artifact::get_value(const hero* owner, bool, bool) const
{
    return owner->maxMobility * m_bonus / 100;
}

type_combat_artifact::type_combat_artifact(long new_bonus)
{
    m_bonus = new_bonus;
}

long type_combat_artifact::get_value(const hero* owner, bool, bool) const
{
    return owner->heroArmy.get_AI_value() * m_bonus / 100;
}

long type_might_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->heroArmy.get_AI_value() * m_bonus / 40;
}

long type_power_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->get_value_of_power() * m_bonus;
}

long type_knowledge_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->get_value_of_knowledge() * m_bonus;
}

long type_base_necromancy_artifact::get_value(
    const hero* owner, bool equipped, bool) const
{
    long effect = static_cast<long>(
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
    return owner->heroArmy.get_AI_value() * effect / 250;
}

long type_necromancy_artifact::get_value(const hero* owner, bool equipped, bool __formal) const
{
    if (owner->SSLevel[eSecSkillNecromancy] == 0)
        return 0;
    return type_base_necromancy_artifact::get_value(owner, equipped, __formal);
}

long type_movement_artifact::get_value(const hero* owner, bool, bool) const
{
    return (owner->heroArmy.get_AI_value() + 2500) * m_bonus / 100;
}

long type_spellcaster_artifact::get_value(const hero* owner, bool, bool) const
{
    if (owner->get_value_of_power() == 0)
        return 0;
    if (owner->SSLevel[eSecSkillWisdom] == 0)
        return 0;
    return owner->heroArmy.get_AI_value() * m_bonus / 100;
}

// The morale/luck effects weight AI_value_of_morale/AI_value_of_luck by the
// hero's whole-army value. Declared locally here, as philai.cpp does, to avoid
// pulling ai_tactical.h into this TU.
double AI_value_of_morale(long morale, long change);
double AI_value_of_luck(long luck, long change);

long type_morale_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    if (exact)
        return 0;
    int morale = owner->GetMorale(NULL, false, false);
    if (equipped)
        morale -= m_bonus;
    return static_cast<long>(AI_value_of_morale(morale, m_bonus)
                             * owner->heroArmy.get_AI_value());
}

long type_luck_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    if (exact)
        return 0;
    int luck = owner->GetLuck(NULL, false, false);
    if (equipped)
        luck -= m_bonus;
    return static_cast<long>(AI_value_of_luck(luck, m_bonus)
                             * owner->heroArmy.get_AI_value());
}

long type_duration_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->get_value_of_duration() * m_bonus;
}

long type_school_artifact::get_value(const hero* owner, bool equipped,
                                    bool exact) const
{
    if (exact)
        return 0;

    type_spellvalue caster(owner);
    if (!caster.can_cast_spells())
        return 0;

    long power = owner->GetPrimarySkill(ePriSkillPower);

    long best_value = 0;
    long base_value;
    if (equipped) {
        base_value = power;
        power = power * 100 / (m_bonus + 100);
    } else {
        base_value = power * (m_bonus + 100) / 100;
    }

    for (SpellID spell = eSpellSummonBoat; spell < kNumSpells; spell = SpellID(spell + 1)) {
        if (!owner->SpellIsAvailable(spell))
            continue;
        if (!(akSpellTraits[spell].m_school & m_school))
            continue;
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DAMAGE))
            continue;

        caster.set_power(power);
        long value = caster.get_raw_spell_value(spell);
        caster.set_power(base_value);
        value = caster.get_raw_spell_value(spell) - value;
        if (m_bonus < 0)
            best_value = min(value, best_value);
        else
            best_value = max(value, best_value);
    }
    return best_value;
}

long type_antimagic_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    long value;
    if (m_bonus == 0)
        value = owner->heroArmy.get_AI_value() / 5;
    else
        value = owner->heroArmy.get_AI_value() / 8;
    if (exact)
        return value;
    if (!equipped)
        return value;
    if (m_bonus == 0) {
        int m = owner->GetPrimarySkill(ePriSkillPower);
        return value - m * 50;
    }
    int m = owner->GetPrimarySkill(ePriSkillPower);
    return value - m * 25;
}

long type_antimorale_artifact::get_value(const hero* owner, bool, bool exact) const
{
    long army = owner->heroArmy.get_AI_value();
    long result = static_cast<long>(AI_value_of_morale(0, 2) * army);
    if (exact)
        return result;
    int morale = owner->GetMorale(NULL, false, true);
    if (morale > 0)
        result = static_cast<long>(AI_value_of_morale(morale, -morale) * army + result);
    return result;
}

long type_antiluck_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    long army = owner->heroArmy.get_AI_value();
    long result = static_cast<long>(AI_value_of_luck(0, 2) * army);
    if (exact)
        return result;
    int luck = owner->GetLuck(NULL, false, true);
    if (luck > 0)
        result = static_cast<long>(AI_value_of_luck(luck, -luck) * army + result);
    return result;
}

long type_tome_artifact::get_value(const hero* owner, bool equipped,
                                  bool exact) const
{
    if (exact)
        return 0;

    type_spellvalue caster(owner);
    if (!caster.can_cast_spells())
        return 0;

    long best_value = 0;
    for (SpellID spell = eSpellSummonBoat; spell < kNumSpells; spell = SpellID(spell + 1)) {
        if (owner->is_in_spellbook(spell))
            continue;
        if (!equipped && owner->SpellIsAvailable(spell))
            continue;
        if (!(akSpellTraits[spell].m_school & m_school))
            continue;

        long value = caster.get_raw_spell_value(spell);
        best_value = max(value, best_value);
    }
    return best_value;
}

long type_income_artifact::get_value(const hero* owner, bool,
                                    bool) const
{
    return static_cast<long>(
        m_amount * AI_player[owner->playerOwner].get_resource_value(m_resource) * 3.0);
}

long type_creature_growth_artifact::get_value(const hero* owner,
                                             bool equipped,
                                             bool exact) const
{
    long value = 0;
    const playerData& player = gpGame->player[owner->playerOwner];

    if (exact) {
        int townId = gpGame->GetTownId(owner->mapX, owner->mapY, owner->mapZ);
        if (townId < 0)
            return 0;

        town* currentTown = gpGame->GetTown(townId);
        if (!currentTown->HasBuilding(DWELLING_0_ID + m_bonus, true))
            return 0;
        if (currentTown->garrisonHero != owner->id)
            return 1;

        int dwelling = m_bonus;
        if (currentTown->HasBuilding(DWELLING_0_UPG_ID + m_bonus, true))
            dwelling += TOWN_DWELLING_COUNT;
        TCreatureType creature = gDwellingType[currentTown->townType][dwelling];
        return akCreatureTypeTraits[creature].AI_value * m_growthBonus;
    }

    for (int i = 0; i < player.numTowns; ++i) {
        town* currentTown = gpGame->GetTown(player.towns[i]);
        if (!currentTown->HasBuilding(DWELLING_0_ID + m_bonus, true))
            continue;
        int dwelling = m_bonus;
        if (currentTown->HasBuilding(DWELLING_0_UPG_ID + m_bonus, true))
            dwelling += TOWN_DWELLING_COUNT;
        TCreatureType creature = gDwellingType[currentTown->townType][dwelling];
        value = max(
            value, akCreatureTypeTraits[creature].AI_value * m_growthBonus);
    }
    return value;
}

long type_spell_artifact::get_value(const hero* owner, bool equipped,
                                   bool exact) const
{
    if (exact)
        return 0;
    if (owner->is_in_spellbook(SpellID(m_spell)))
        return 0;
    if (!equipped && owner->SpellIsAvailable(m_spell))
        return 0;

    type_spellvalue caster(owner);
    if (!caster.can_cast_spells())
        return 0;
    long value = caster.get_raw_spell_value(m_spell);
    return value;
}

long type_shooter_bonus_artifact::get_value(const hero* owner, bool, bool) const
{
    long total = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType type = owner->heroArmy.armies[i];
        if (type != eCreatureNone
            && (akCreatureTypeTraits[type].attributes & creatureShootingArmy))
            total += akCreatureTypeTraits[type].AI_value * owner->heroArmy.numTroops[i];
    }
    return m_bonus * total / 100;
}

long type_angelic_alliance_artifact::get_value(
    const hero* owner, bool equipped, bool exact) const
{
    std::bitset<kNumTownTypes> alliedAlignments = getAngelicAllianceAlignments();
    playerData* player = &gpGame->player[owner->playerOwner];
    long total = 0;
    int heroIndex = 0;

    for (; heroIndex < player->numHeroes; ++heroIndex) {
        hero* currentHero = gpGame->GetHero(player->heroes[heroIndex]);
        for (int heroSlot = 0;
             heroSlot < armyGroup::ARMY_GROUP_SLOT_COUNT;
             ++heroSlot) {
            TCreatureType creature = currentHero->heroArmy.armies[heroSlot];
            if (creature == eCreatureNone)
                continue;
            int alignment = gpGame->getAlignment(creature);
            if (alignment != -1 && alliedAlignments.test(alignment)) {
                total += akCreatureTypeTraits[creature].AI_value
                         * currentHero->heroArmy.numTroops[heroSlot];
            }
        }
    }

    for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        const armyGroup& townArmy =
            static_cast<const town*>(
                gpGame->GetTown(player->towns[townIndex]))->get_army();
        for (int townSlot = 0;
             townSlot < armyGroup::ARMY_GROUP_SLOT_COUNT;
             ++townSlot) {
            TCreatureType creature = townArmy.armies[townSlot];
            if (creature == eCreatureNone)
                continue;
            int alignment = gpGame->getAlignment(creature);
            if (alignment != -1 && alliedAlignments.test(alignment)) {
                total += akCreatureTypeTraits[creature].AI_value
                         * townArmy.numTroops[townSlot];
            }
        }
    }

    return type_might_artifact::get_value(owner, equipped, exact)
        + total * 5 / 100;
}

long type_undead_king_cloak_artifact::get_value(const hero* owner,
                                               bool equipped,
                                               bool exact) const
{
    if (owner->get_secondary_skill(eSecSkillNecromancy) == eMasteryNone)
        return type_base_necromancy_artifact::get_value(
            owner, equipped, exact);

    TCreatureType creature;
    switch (owner->get_secondary_skill(eSecSkillNecromancy)) {
    case eMasteryBasic:
        creature = eCreatureWalkingDead;
        break;
    case eMasteryAdvanced:
        creature = eCreatureWight;
        break;
    case eMasteryExpert:
        creature = eCreatureLich;
        break;
    }

    float multiplier =
        (static_cast<float>(akCreatureTypeTraits[creature].AI_value) -
         static_cast<float>(akCreatureTypeTraits[eCreatureSkeleton].AI_value)) /
        static_cast<float>(akCreatureTypeTraits[eCreatureSkeleton].AI_value);
    long value = type_base_necromancy_artifact::get_value(
        owner, equipped, exact);
    return static_cast<long>(value * multiplier);
}

long type_elixir_of_life_artifact::get_value(const hero* owner, bool, bool) const
{
    long total = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType type = owner->heroArmy.armies[i];
        if (type != eCreatureNone && (akCreatureTypeTraits[type].attributes & creatureAlive))
            total += akCreatureTypeTraits[type].AI_value * owner->heroArmy.numTroops[i];
    }
    return total / 8;
}

long type_statue_of_legion_artifact::get_value(
    const hero* owner, bool, bool) const
{
    long total = 0;
    playerData* player = &gpGame->player[owner->playerOwner];
    for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        const town* currentTown =
            gpGame->GetTown(player->towns[townIndex]);
        for (int dwelling = 0; dwelling < TOWN_DWELLING_COUNT; ++dwelling) {
            if (!(currentTown->get_building_mask()
                  & bitNumber[DWELLING_0_ID + dwelling])) {
                continue;
            }

            int dwellingSlot = dwelling;
            if (currentTown->get_building_mask()
                & bitNumber[DWELLING_0_UPG_ID + dwelling]) {
                dwellingSlot += TOWN_DWELLING_COUNT;
            }
            TCreatureType creature = gDwellingType[currentTown->townType][dwellingSlot];
            long growth = akCreatureTypeTraits[creature].growthRate;
            growth += currentTown->get_castle_growth_bonus(creature);
            total += akCreatureTypeTraits[creature].AI_value * growth / 2;
        }
    }
    return total;
}

long AI_get_value_of_artifact(type_artifact artifact, const hero* owner, bool equipped, bool exact)
{
    if (artifact.type == eArtifactNone)
        return 0;

    long value = 0;
    switch (artifact.type) {
    case eArtifactSpellScroll: {
        if (owner->is_in_spellbook(SpellID(artifact.spell)))
            return 0;
        if (!equipped && owner->SpellIsAvailable(artifact.spell))
            return 0;
        return AI_get_spell_value(
            owner, (SpellID)artifact.spell);
    }

    case eArtifactHolyGrail:
    case eArtifactCatapult:
        break;

    case eArtifactBallista: {
        value = static_cast<long>(
            sqrt(static_cast<double>(owner->GetPrimarySkill(ePriSkillAttack) + 1))
            * 500.0);
        value += value * owner->get_secondary_skill(
            eSecSkillBattlefieldBallistics) / 2;
        long armyValue =
            owner->heroArmy.get_AI_value()
            * (owner->get_primary_skill_total() + 40)
            / 40;
        return armyValue * value / (armyValue + value);
    }

    case eArtifactAmmoCart: {
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            TCreatureType creature = owner->heroArmy.armies[i];
            if (creature != eCreatureNone
                && (akCreatureTypeTraits[creature].attributes
                    & creatureShootingArmy)) {
                value += akCreatureTypeTraits[creature].AI_value
                         * owner->heroArmy.numTroops[i] / 40;
            }
        }
        return value;
    }

    case eArtifactFirstAidTent: {
        int firstAid = static_cast<int>(
            owner->GetFirstAidFactor() * 25.0f);
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            TCreatureType creature = owner->heroArmy.armies[i];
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
    }

    const std::vector<type_artifact_effect*>& effects =
        const_artifact_effects[artifact.type];
    signed char victoryType = gpGame->sMapHeader.m_victoryCondition.Type;
    if ((victoryType == eVCAquireArtifact
         || victoryType == eVCTransportArtifact)
        && gpGame->sMapHeader.m_victoryCondition.ArtifactNum
               == artifact.type) {
        value = 5000000;
    }

    for (unsigned int i = 0;
         i < effects.size(); ++i) {
        value += effects[i]->get_value(
            owner, equipped, exact);
    }

    int combination = akArtifactTraits[artifact.type].m_comboType;
    if (combination != -1) {
        const std::bitset<kNumArtifacts>& components =
            g_combinationArtifacts[combination].m_components;
        for (int component = 0; component < kNumArtifacts; ++component) {
            if (components[component]) {
                std::vector<type_artifact_effect*>::iterator effect =
                    const_artifact_effects[component].begin();
                while (effect != const_artifact_effects[component].end()) {
                    value += (*effect)->get_value(owner, equipped, exact);
                    ++effect;
                }
            }
        }
    }
    return value;
}

long AI_get_equip_value(type_artifact artifact, const hero* our_hero,
                     bool exact)
{
    int slot;
    for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
        if (const_cast<hero*>(our_hero)->canEquipArtifactInEmptySlot(
                artifact.type, slot)) {
            break;
        }
    }

    long value = max(
        AI_get_value_of_artifact(artifact, our_hero, false, exact), 0);
    if (slot >= kNumArtifactSlots + 1) {
        long replacedValue = 0;
        for (int equippedSlot = 0; equippedSlot < kNumArtifactSlots + 1;
             ++equippedSlot) {
            if (const_cast<hero*>(our_hero)->canReplaceArtifactInSlot(
                    artifact.type, equippedSlot)) {
                replacedValue = AI_get_value_of_artifact(
                    our_hero->get_artifact(TArtifactSlot(equippedSlot)), our_hero, true, exact);
            }
        }
        value = max(0, value - replacedValue);
    }
    return value;
}

long AI_get_value_of_artifact(const type_artifact& artifact, long player_id)
{
    if (artifact.type == eArtifactNone)
        return 0;
    playerData* player = &gpGame->player[player_id];
    long best = 10;
    for (int i = 0; i < player->numHeroes; ++i) {
        hero* bestHero = gpGame->GetHero(player->heroes[i]);
        long value = AI_get_equip_value(artifact, bestHero, false);
        if (value > best)
            best = value;
    }
    return best;
}

static long remove_negative_artifacts(hero* our_hero);
static long get_full_value(const hero* our_hero);
static bool add_artifact(hero* our_hero, type_artifact artifact,
                                 long& base_value, hero* source_hero,
                                 long source_slot, long* source_value,
                                 long best_change);

void AI_equip_artifacts(hero* our_hero)
{
    long base_value = remove_negative_artifacts(our_hero);
    type_artifact artifact;
    int backpackSlot = our_hero->get_last_backpack_index() + 1;
    while (backpackSlot-- > 0) {
        artifact = our_hero->get_backpack(backpackSlot);
        if (artifact.type != eArtifactNone
            && add_artifact(our_hero, artifact, base_value, NULL, 19, NULL, 0)) {
            our_hero->remove_backpack_artifact(backpackSlot);
        }
    }
}

static long remove_negative_artifacts(hero* our_hero)
{
    type_artifact artifact(eArtifactNone);
    long bestValue = get_full_value(our_hero);
    if (our_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        return bestValue;

    // Quirk: this scan, add_artifact's and AI_swap_artifacts' stop at the
    // spellbook, so Complete's fifth misc slot (after it) is never considered.
    for (int slot = 0; slot < eArtifactSlotSpellbook; ++slot) {
        artifact = our_hero->get_artifact(TArtifactSlot(slot));
        if (artifact.type != eArtifactNone) {
            our_hero->remove_artifact(slot);
            long value = get_full_value(our_hero);
            if (value <= bestValue) {
                our_hero->equip_artifact(artifact, slot);
            } else {
                our_hero->add_to_backpack(artifact, -1);
                bestValue = value;
                if (our_hero->get_number_in_backpack(true)
                    >= HERO_BACKPACK_CAPACITY) {
                    return bestValue;
                }
            }
        }
    }
    return bestValue;
}

static long get_full_value(const hero* our_hero)
{
    type_spellvalue caster(our_hero);
    long value = 0;

    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        TCreatureType creature = our_hero->heroArmy.armies[i];
        if (creature != eCreatureNone) {
            unsigned char hasAlliance;
            if (our_hero->playerOwner >= 0)
                hasAlliance = gpGame->player[our_hero->playerOwner]
                                  .hasGivenArtifact(eArtifactAngelicAlliance);
            else
                hasAlliance = our_hero->IsWieldingArtifact(
                    eArtifactAngelicAlliance);

            long morale = our_hero->heroArmy.GetArmyMorale(
                i, our_hero, NULL, -1, hasAlliance, true);
            long luck = our_hero->heroArmy.GetArmyLuck(
                i, our_hero, NULL, -1, true);
            value = static_cast<long>(
                (AI_value_of_morale(0, morale) + 1.0) *
                    (AI_value_of_luck(0, luck) + 1.0) *
                    (akCreatureTypeTraits[creature].AI_value *
                     our_hero->heroArmy.numTroops[i]) +
                value);
        }
    }

    value = static_cast<long>(
        value * our_hero->get_combat_value_modifier());
    value += caster.get_best_spell_value(
        SPELL_FLAG_AI_CLASS_MASK ^ SPELL_FLAG_AI_SPECIAL);
    value += caster.get_best_spell_value(SPELL_FLAG_AI_SPECIAL);

    type_artifact artifact(eArtifactNone);
    for (int slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
        artifact = our_hero->get_artifact(TArtifactSlot(slot));
        if (artifact.type != eArtifactNone)
            value += AI_get_value_of_artifact(artifact, our_hero, true, true);
    }
    return value;
}

static bool add_artifact(hero* our_hero, type_artifact artifact,
                                 long& base_value, hero* source_hero,
                                 long source_slot, long* source_value,
                                 long best_change)
{
    if (our_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        return false;

    type_artifact old_artifact(eArtifactNone);
    int bestSlot = THeroScreenWindow::ARTIFACT_SLOT_COUNT;
    long best_value;
    long best_source_value;
    bool best_is_swap;
    long newSourceValue = 0;

    for (int slot = 0; slot < eArtifactSlotSpellbook; ++slot) {
        if (!our_hero->canReplaceArtifactInSlot(artifact.type, slot))
            continue;

        old_artifact = our_hero->get_artifact(TArtifactSlot(slot));
        long value = 0;
        bool is_swap = false;
        if (source_value)
            newSourceValue = *source_value;

        if (old_artifact.type != eArtifactNone) {
            our_hero->remove_artifact(slot);
            if (source_hero &&
                source_hero->canReplaceArtifactInSlot(old_artifact.type,
                                             source_slot)) {
                source_hero->equip_artifact(old_artifact, source_slot);
                newSourceValue = get_full_value(source_hero);
                if (newSourceValue > *source_value) {
                    value = newSourceValue - *source_value;
                    is_swap = true;
                }
                source_hero->remove_artifact(source_slot);
            }
        }

        our_hero->equip_artifact(artifact, slot);
        long newValue = get_full_value(our_hero);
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

    if (bestSlot == THeroScreenWindow::ARTIFACT_SLOT_COUNT)
        return false;

    old_artifact = our_hero->get_artifact(TArtifactSlot(bestSlot));
    if (old_artifact.type != eArtifactNone) {
        our_hero->remove_artifact(bestSlot);
        if (best_is_swap) {
            source_hero->equip_artifact(old_artifact, source_slot);
            *source_value = best_source_value;
        } else {
            our_hero->add_to_backpack(old_artifact, -1);
        }
    }
    our_hero->equip_artifact(artifact, bestSlot);
    base_value = best_value;
    return true;
}

void AI_swap_artifacts(hero* source, hero* dest)
{
    type_artifact artifact(eArtifactNone);
    long sourceValue = remove_negative_artifacts(source);
    long dest_value = remove_negative_artifacts(dest);

    for (int slot = 0; slot < eArtifactSlotSpellbook; ++slot) {
        artifact = source->get_artifact(TArtifactSlot(slot));
        if (artifact.type != eArtifactNone) {
            source->remove_artifact(slot);
            long new_source_value = get_full_value(source);
            if (add_artifact(dest, artifact, dest_value, source, slot,
                             &new_source_value,
                             sourceValue - new_source_value)) {
                sourceValue = new_source_value;
            } else {
                source->equip_artifact(artifact, -1);
            }
        }
    }

    int backpackSlot = source->get_last_backpack_index() + 1;
    while (backpackSlot-- > 0) {
        artifact = source->get_backpack(backpackSlot);
        if (artifact.type != eArtifactNone
            && add_artifact(dest, artifact, dest_value, NULL, 19, NULL, 0)) {
            source->remove_backpack_artifact(backpackSlot);
        }
    }
}

type_scouting_artifact::type_scouting_artifact(long new_bonus)
{
    m_bonus = new_bonus;
}

type_might_artifact::type_might_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

type_power_artifact::type_power_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

type_knowledge_artifact::type_knowledge_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

type_base_necromancy_artifact::type_base_necromancy_artifact(
    long newBonus)
    : type_combat_artifact(newBonus)
{
}

type_necromancy_artifact::type_necromancy_artifact(long new_bonus)
    : type_base_necromancy_artifact(new_bonus)
{
}

type_movement_artifact::type_movement_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

type_spellcaster_artifact::type_spellcaster_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

type_morale_artifact::type_morale_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

type_luck_artifact::type_luck_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

type_duration_artifact::type_duration_artifact(long new_bonus)
    : type_power_artifact(new_bonus)
{
}

type_school_artifact::type_school_artifact(TSpellSchool new_school,
                                           long new_bonus)
    : type_power_artifact(new_bonus)
{
    m_school = new_school;
}

type_antimagic_artifact::type_antimagic_artifact(long _max_level)
{
    m_bonus = _max_level;
}

type_antimorale_artifact::type_antimorale_artifact()
{
}

type_antiluck_artifact::type_antiluck_artifact()
{
}

type_tome_artifact::type_tome_artifact(TSpellSchool new_school)
    : type_combat_artifact(0)
{
    m_school = new_school;
}

type_income_artifact::type_income_artifact(
    long new_amount, EGameResource new_resource)
{
    m_amount = new_amount;
    m_resource = new_resource;
}

type_creature_growth_artifact::type_creature_growth_artifact(
    long new_level, long new_bonus)
{
    m_bonus = new_level;
    m_growthBonus = new_bonus;
}

type_undead_king_cloak_artifact::type_undead_king_cloak_artifact()
    : type_base_necromancy_artifact(30)
{
}

type_spell_artifact::type_spell_artifact(SpellID newSpell)
    : m_spell(newSpell)
{
}

type_shooter_bonus_artifact::type_shooter_bonus_artifact(long newBonus)
    : type_combat_artifact(newBonus)
{
}

type_angelic_alliance_artifact::type_angelic_alliance_artifact()
    : type_might_artifact(8)
{
}

inline type_elixir_of_life_artifact::type_elixir_of_life_artifact()
{
}

inline type_statue_of_legion_artifact::type_statue_of_legion_artifact()
{
}

static void initialize_artifact_effects();

// Retail bug: the one-use loop marks successive indices 0..36, not the
// listed object types, as both images do. The startup dispatcher is already
// admitted as cinit79.
type_AI_initializer::type_AI_initializer()
{
    static int const_one_use_events[] = {
        5, 6, 9, 10, 12, 13, 16, 22, 24, 29, 37, 39,
        42, 48, 53, 54, 55, 57, 58, 59, 60, 62, 63, 79,
        80, 81, 82, 84, 85, 86, 93, 99, 101, 105, 108, 109,
        112, 0
    };
    // Alternating event/value pairs, ended by a (0, 0) pair.
    static long const_visibility_values[] = {
        2, 1, 4, 100, 5, 200, 6, 400, 8, 100, 10, 500,
        11, 1, 12, 10, 13, 1000, 14, 1, 15, 1, 16, 10,
        17, 10, 20, 10, 22, 1, 23, 100, 24, 10, 25, 10,
        28, 1, 29, 5, 30, 1, 31, 1, 32, 100, 35, 1,
        36, 1000, 37, 200, 38, 1, 39, 1, 41, 400, 42, 10,
        43, 50, 45, 100, 47, 50, 48, 10, 49, 10, 51, 100,
        52, 1, 53, 20, 55, 10, 56, 1, 57, 10, 58, 100,
        60, 100, 61, 100, 62, 200, 63, 10, 64, 1, 78, 10,
        79, 10, 81, 20, 82, 10, 83, 10, 84, 10, 85, 10,
        86, 10, 88, 10, 89, 10, 90, 10, 93, 10, 94, 10,
        96, 1, 98, 200, 100, 50, 101, 20, 102, 100, 104, 50,
        105, 1, 106, 1, 107, 50, 108, 10, 109, 10, 110, 1,
        111, 50, 112, 10, 113, 50, 0, 0
    };
    memset(g_oneUseEvents, 0, sizeof(g_oneUseEvents));
    for (int event = 0; const_one_use_events[event]; ++event)
        g_oneUseEvents[event] = 1;
    memset(AI_event_visibility_values, 0, sizeof(AI_event_visibility_values));
    for (int i = 0; const_visibility_values[i]; ++i) {
        int event = const_visibility_values[i++];
        AI_event_visibility_values[event] = const_visibility_values[i];
    }
}

void AI_initialize()
{
    for (short i = 0; i < kNumPlayers; ++i)
        AI_player[i].init(i);
    initialize_artifact_effects();
}

static void initialize_artifact_effects()
{
    const int* definition = g_aiArtifactEffectDefinitions;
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
                    long amount = *definition++;
                    effect = new type_income_artifact(
                        amount, (EGameResource)*definition++);
                    break;
                }
                case ARTIFACT_EFFECT_CREATURE_GROWTH: {
                    long level = *definition++;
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

void AI_shut_down()
{
    for (int i = 0; i < kNumArtifacts; ++i) {
        for (unsigned int j = 0; j < const_artifact_effects[i].size(); ++j)
            delete const_artifact_effects[i][j];
        const_artifact_effects[i].clear();
    }
}

// The uninitialized fill of type_creature_source records.
