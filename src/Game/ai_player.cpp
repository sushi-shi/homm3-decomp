// end_turn's marketplace gate is a town::HasBuilding call in the
// Dreamcast body (dc 0x2e7d8 line 452, `mov #14,r5 / mov #1,r6`); see
// town.h for why the inline's visibility is scoped.
// find_all_destinations' grail-spot tail expands the canonical game::get_cell
// wrapper and naturally retains its nested NewfullMap::cell call.
#include "va.h"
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

DATA(0x006604f8) float type_AI_player::attack_computer_bonus = 0.5f;
DATA(0x006604fc) float type_AI_player::attack_human_bonus = 0.5f;
// The current-target scale of net_value_of_location. Retail's 1.5f is no
// float-literal COMDAT: it sits at 0x63ac78 directly ahead of the effect
// table, at the head of this object's own .rdata (the /Od SoD 3.1 game has
// it at the same place, 0x7af9dc), which only a named constant gives; a
// literal would follow the object's vtables. Name inferred.
DATA(0x0063ac78) static const float kTargetDestinationScale = 1.5f;
DATA(0x0063ac7c) const int g_aiArtifactEffectDefinitions[637] = {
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
DATA(0x00692950) type_AI_player AI_player[kNumPlayers];

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

// Rampart's treasury appraisal below tests game::day against game.h's
// DAY_OF_WEEK_SUNDAY.

// AI_resource_cost's long-id overload is philai.obj's (philai.cpp:1040);
// CanBuy (below) is castle.h's free checker.
int AI_resource_cost(long player_id, const int* resources);
int AI_resource_cost(const playerData* player, const int* resources);
long AI_get_spell_value(const hero* our_hero, SpellID spell);
static bool consider_hiring(long player_id, hero* candidate);
// DC records these as (static) procedures of this file; their callers
// precede the bodies.
static bool can_take_town(const hero* attacking_hero,
                                 const town* defending_town);
static long find_magus_hut_value(long player_id, bool explore_mode);
static long find_all_destinations(hero* current_hero,
                                searchArray* search_array,
                                std::vector<HeroDestination>& destinations,
                                long max_distance, bool hiring_hero,
                                bool allow_spells,
                                bool explore_mode);
static int net_value_of_location(hero* current_hero,
                       HeroDestination& destination,
                       long* strategic_map,
                       struct pathCell* path_cell,
                       searchArray* search_array);
const std::bitset<kNumTownTypes>& getAllianceAlignmentSet();
int CanBuy(const town* currTown, int buildingId);
double get_trade_ratio(EGameResource source, EGameResource dest,
                     double efficiency);

// DC source63 has the global initializer's generated call to its ordinary
// constructor (0x37bbc). Retail startup entry0x428070 expands that body.
class type_AI_initializer {
public:
    type_AI_initializer();
};
// Retail keeps the object's one-byte cell (no symbol: nothing names it)
// between the Snow and Rough masks, as Dreamcast's ai_player .bss does.
// Name chosen for its .bss bucket (300), after this file's AI_ globals; no
// native spelling.
DATA(0x006925a0) static type_AI_initializer AI_initializer;

// Retail startup0x428070 clears 232 one-byte flags and 232 long values.
// Name fits retail's .bss order; no native spelling.
DATA(0x00693718)
unsigned char g_oneUseFlags[ADVENTURE_OBJECT_TRAIT_COUNT];
DATA(0x006925ac)
long AI_event_visibility_values[ADVENTURE_OBJECT_TRAIT_COUNT];
// Nothing reads the dword retail keeps between this table and AI_player.
// Name chosen for its .bss bucket; no native spelling.
DATA(0x0069294c) static int g_aiPlayerUnreadValue;

// Retail and Dreamcast both make this an 8-byte strategy object: a
// three-slot vptr followed by the current player id. start_turn inlines
// both constructors and calls check_towns on one base and one derived
// instance. The virtual roster/order comes from the three retail vtable
// entries and the corresponding DC public names.
// Dreamcast's class record (type 0x5a4d) gives the declaration order and
// access below: the constructor and check_towns public, the player id, the
// marking pass and the three virtuals protected.
class type_town_threat_checker {
public:
    DC_ADDRESS(0x02dd40, 0x22)
    MAC_ADDRESS(0x02ae18, 0x10)
    DC_LOC(89, 3)
    type_town_threat_checker(long newPlayer) { current_player_id = newPlayer; }
    void check_towns();

protected:
    long current_player_id;

    void mark_towns(hero* enemy_hero, searchArray* search_array);
    virtual void clear_marks() const;
    virtual bool is_marked(const town* our_town) const;
    virtual void mark_town(town* our_town) const;
};

VA(0x004280e0, 0x171)
DC_ADDRESS(0x02dd64, 0x104)
MAC_ADDRESS(0x02ae28, 0x1d0)
DC_LOC(97, 30)
void type_town_threat_checker::check_towns()
{
    int playerId;
    int heroIndex;
    const playerData* player;
    hero* enemyHero;
    long mobility;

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
                enemyHero, enemyHero->get_location(), type_point(-1, -1, -1),
                mobility, enemyHero->flags & hero::HERO_FLAG_IN_BOAT,
                const_AI_enemy_search, mobility, false);
            mark_towns(enemyHero, gpSearchArray);
        }
    }
}

VA(0x00428260, 0x4E)
DC_ADDRESS(0x02de68, 0x42)
MAC_ADDRESS(0x02aff8, 0x44)
OD_ADDRESS(0x456e20, 0x56)
DC_LOC(134, 5)
void type_town_threat_checker::clear_marks() const
{
    for (unsigned int i = 0; i < gpGame->townPool.size(); ++i)
        gpGame->townPool[i].threatening_heroes = 0;
}

VA(0x004282b0, 0x157)
DC_ADDRESS(0x02deac, 0xf2)
MAC_ADDRESS(0x02b03c, 0x1ac)
DC_LOC(146, 27)
void type_town_threat_checker::mark_towns(hero* enemy_hero,
                                         searchArray* search_array)
{
    playerData& player = gpGame->player[current_player_id];

    int townIndex;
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
        enemy_hero->bounty = 5000000 / player.numTowns;
        mark_town(ourTown);
    }
}

VA(0x00428410, 0x160)
DC_ADDRESS(0x02dc00, 0x140)
MAC_ADDRESS(0x02abe0, 0x238)
OD_ADDRESS(0x456fd0, 0x11b)
DC_LOC(69, 14)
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
    // Dreamcast ai_player.cpp:82 calls the canonical combat-value accessor.
    return attacker.get_total() > 0;
}

// DC returns false at source180 (retail shares a folded false body).
DC_ADDRESS(0x02dfa0, 0x4)
DC_LOC(179, 2)  // DC stub
bool type_town_threat_checker::is_marked(const town* our_town) const
{
    return false;
}

VA(0x00428570, 0x0D)
DC_ADDRESS(0x02dfa4, 0x12)
MAC_ADDRESS(0x02b1f0, 0x10)
OD_ADDRESS(0x457160, 0x24)
DC_LOC(186, 3)
void type_town_threat_checker::mark_town(town* our_town) const
{
    ++our_town->threatening_heroes;
}

class type_garrison_purchaser : public type_town_threat_checker {
public:

    DC_ADDRESS(0x02dfb8, 0x32)
    MAC_ADDRESS(0x02b200, 0x38)
    DC_LOC(195, 2)
    type_garrison_purchaser(long newPlayer)
        : type_town_threat_checker(newPlayer) {}

protected:
    virtual void clear_marks() const;
    virtual bool is_marked(const town* our_town) const;
    virtual void mark_town(town* our_town) const;
};

// The retail slot is the shared empty return.
DC_ADDRESS(0x02dfec, 0x4)
DC_LOC(202, 2)  // DC stub
void type_garrison_purchaser::clear_marks() const
{
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x02b238, 0x4, IMPLICIT_DTOR, type_garrison_purchaser)

// The retail slot shares the folded false body.
DC_ADDRESS(0x02dff0, 0x4)
DC_LOC(209, 2)  // DC stub
bool type_garrison_purchaser::is_marked(const town* our_town) const
{
    return false;
}

VA(0x00428580, 0x121)
DC_ADDRESS(0x02dff4, 0xa0)
MAC_ADDRESS(0x02b244, 0xc0)
OD_ADDRESS(0x457210, 0xbb)
DC_LOC(217, 8)
void type_garrison_purchaser::mark_town(town* our_town) const
{
    type_AI_creature_purchaser purchaser(current_player_id, our_town);
    playerData* player = &gpGame->player[current_player_id];
    unsigned char hasAngelicAlliance = player->hasGivenArtifact(eArtifactAngelicAlliance);
    purchaser.set_subtract_mode(false);
    purchaser.do_purchase(&our_town->get_army(), 3, NULL, player->resources,
                          true, hasAngelicAlliance);
}

VA_COMPGEN(0x004286e0, 0x26, IMPLICIT_DTOR, type_AI_creature_purchaser)
MAC_COMPGEN_ADDRESS(0x02b304, 0x68, IMPLICIT_DTOR, type_AI_creature_purchaser)

// DC235/236 sums seven resources with conversion back to long each turn;
// GetTotalValue calls it at DC1359 and inlines it. The indexed double reads
// are direct: DC 236 has no call to the ai_player.h:278 getter.
// Original DC ?get_resource_value@type_AI_player@@QBAJQAH@Z puts the
// const pointer on the header declaration; DC's CodeView parameter record
// (int *resources) shows this definition without top-level const.
DC_ADDRESS(0x02e094, 0xc8)
MAC_ADDRESS(0x02b36c, 0x78)
DC_LOC(230, 8)
long type_AI_player::get_resource_value(int* resources) const
{
    long value = 0;
    for (int resource = 0; resource < NUM_RESOURCES; ++resource)
        value += resource_value[resource] * resources[resource];
    return value;
}

VA(0x00428710, 0x2D)
DC_ADDRESS(0x02e15c, 0x2c)
MAC_ADDRESS(0x02b3e4, 0x58)
OD_ADDRESS(0x4573d0, 0x47)
DC_LOC(245, 6)
float type_AI_player::get_attack_bonus(short player)
{
    if (player < 0)
        return 0.0f;
    if (gpGame->IsHuman(player))
        return attack_human_bonus;
    return attack_computer_bonus;
}

// E:\gamedcs\ai_player.cpp:258
// Retail establishes the complete economy model: current stock plus two
// turns of production supplies resources; every legal build contributes
// the per-resource maximum cost; all 145 creature records are valued and
// sorted so the strongest three populations contribute recruitment cost;
// Marketplace count selects the trading efficiency; and the resulting
// seven doubles are mirrored into playerData before the six-resource
// running total is divided by five.

// DC's named doubles have distinct uses: total_value (sp+0x3c) is the
// sufficient-supply numerator at lines 381/384; average_value (sp+0x24)
// receives its quotient at 386 and the other branches at 374/390/394.
// Lines 397/398 multiply average_value into this object's resource value,
// then copy that field to playerData (also Mac 0x2ba40..0x2ba50).
// The population loop uses the procedure-scope creature record: DC stores
// its type/amount at sp+0x6c/0x74; Mac uses the same C0/C8 homes before the
// later whole-record copy. This recovers retail's word growth addition and
// the top-three loop's three-dword copy, including its amount-word reload.
// The initialization and valuation loops count in that record's type field:
// DC keeps both counters in creature.m_type (@(40,r14) = sp+0x6c) and Mac in
// its 0xc0 home. The final running sum is an explicit assignment, as in
// get_resource_value. Together they let VC6 expand sort's _Unguarded_insert as
// retail does (the += sum and independent counters keep it out of line).
// The building and dwelling passes count their towns in one townIndex; the
// marketplace pass has its own counter. One shared counter gives retail's
// four spill homes (counter, town, building, this) and, through them, the
// operand order of the 64-bit build-mask test (99.67 -> 100). Sharing the
// resource counters too, or one currentTown, is lower (99.24, 99.16);
// declaration order, for-scoped counters, the mask test's operand order or a
// helper around it, a long cast sum and the efficiency declaration's
// placement are byte-neutral.
// Independent population locals or one collapsed value double lose native
// stores. Direct final-loop reads are supported by DC; an accessor lost score.
VA(0x00428740, 0x68E)
DC_ADDRESS(0x02e188, 0x64e)
MAC_ADDRESS(0x02b43c, 0x704)  // linkorder
DC_LOC(258, 151)
void type_AI_player::calculate_demand()
{
    // Preserve the named DC procedure locals and their separate lifetimes.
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
    // DC 0x2e73c..0x2e7b4, Mac 0x2ba68..0x2baf4 and Windows all convert each
    // sum back to integer before the next resource, then divide by five.
    int resourceTotal = 0;
    int averageResource;
    for (averageResource = 0; averageResource < GOLD; averageResource++)
        resourceTotal = resourceTotal + resource_value[averageResource];
    player->ai.average_resource_value = resourceTotal / 5;
}

VA(0x00428dd0, 0x33E)
DC_ADDRESS(0x02e7d8, 0x248)
MAC_ADDRESS(0x02bba4, 0x3a8)
DC_LOC(414, 85)
void type_AI_player::end_turn()
{
    short i;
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
    for (i = 0; i < player->numTowns; i++) {
        if (gpGame->GetTown(player->towns[i])->HasBuilding(MARKETPLACE_ID, true)) {
            hasMarket = true;
            break;
        }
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
        NormalDialog(msg.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                     -1, 0, -1, 0, -1, 0);
}

// E:\gamedcs\ai_player.cpp:504
// Retail proves both halves of the alliance exchange. Positive surplus is
// capped by the recipient gap, minimum reserves, explicit reservations,
// threshold and five-times-recipient tests. AI recipients refresh demand
// and receive only their shortage; human recipients receive local dialogs
// or the 0x432/0x433 network messages, including negative-surplus requests.
// The request dialog alone observes CTurnDuration and times out at 15000 ms.

// Dreamcast names player as playerData& and calls the by-value min/max
// wrappers in the surplus calculation (lines 519, 522/526, 541); the
// recipient-demand selector uses the ordinary min wrapper too.

// Both dialog-resource records are initialized before IsLocalHuman, then
// shared by the local display and remote-message arms (DC lines 591-600 and
// 622-631).
VA(0x00429110, 0x6AC)
DC_ADDRESS(0x02ea20, 0x5a6)
MAC_ADDRESS(0x02bf4c, 0x6e0)  // linkorder
DC_LOC(504, 155)
void type_AI_player::make_gift(long player_id)
{
    long surplus[NUM_RESOURCES];
    int resource;
    playerData& player = gpGame->player[team];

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
                    surplus[resource] = 0;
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

    if (gpGame->player[player_id].IsHuman()) {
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
                (*GameText)[GENERAL_TEXT_GIFT_RECEIVED_FORMAT],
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

        if (gpGame->player[player_id].IsLocalHuman() && list.size() > 0) {
            if (list.size() == 1) {
                message = format_string(
                    (*GameText)[
                        GENERAL_TEXT_SINGLE_RESOURCE_REQUEST_FORMAT],
                    gColors[team],
                    gResourceNames[list[0].resource]);
            } else {
                message = format_string(
                    (*GameText)[
                        GENERAL_TEXT_MULTIPLE_RESOURCE_REQUEST_FORMAT],
                    gColors[team]);
            }
            int timeout = 0;
            if (g_turnDuration.IsOn())
                timeout = 15000;
            extended_dialog(message.c_str(), list, -1, -1, timeout);
        }
    }
}

VA(0x004297c0, 0x149)
DC_ADDRESS(0x02f148, 0x11e)
MAC_ADDRESS(0x02c7f0, 0x1b0)
DC_LOC(695, 47)
void type_AI_player::start_turn()
{
    playerData* player = &gpGame->player[team];
    hero* currentHero;
    town* currentTown;
    int i;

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
        team, gpGame->sSetup.difficulty > 0 && player->numTowns > 0);

    type_garrison_purchaser purchaser(team);
    purchaser.check_towns();
    type_town_threat_checker checker(team);
    checker.check_towns();

    calculate_reserve();
    calculate_demand();
    player->guess_grail_location(team);
}

VA(0x00429910, 0x195)
DC_ADDRESS(0x02efc8, 0x17e)
MAC_ADDRESS(0x02c62c, 0x1c4)
DC_LOC(664, 24)
static long find_magus_hut_value(long player_id, bool explore_mode)
{
    type_point point;
    long value = 0;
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

VA(0x00429ab0, 0x12)
DC_ADDRESS(0x02f268, 0x18)
MAC_ADDRESS(0x02c9a0, 0x38)
OD_ADDRESS(0x458e00, 0x2a)
DC_LOC(744, 3)
void type_AI_player::reset_magus_hut_value()
{
    magus_hut_value = find_magus_hut_value(team, false);
}

// DC ai_player.cpp:784..788 separates the population load (785), record
// amount store (786), short multiplication (787) and record value store
// (788), hence the short amount and value locals. DC function-scope
// total_cost is long[7], distinct from int cost[7], and creature_info is
// copied into the vector.
VA(0x00429ad0, 0x280)
DC_ADDRESS(0x02f280, 0x22e)
MAC_ADDRESS(0x02c9d8, 0x2ac)  // anchor-callee
DC_LOC(752, 62)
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

// DC ai_player.cpp:895..919 proves this ordinary adjacent helper and its
// long parameter; inlined at both calls in fill_prohibited_array.
DC_ADDRESS(0x02f5fc, 0x98)
MAC_ADDRESS(0x02cf4c, 0xf0)
DC_LOC(895, 25)
static long sum_player_dwellings(long player_id)
{
    int townIndex;
    long value = 0;
    playerData* player = &gpGame->player[player_id];
    town* currentTown;
    TCreatureType creature;
    long growth;
    int dwelling;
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

VA(0x00429d50, 0x3F9)
DC_ADDRESS(0x02f694, 0x20c)
MAC_ADDRESS(0x02d03c, 0x3a8)
DC_LOC(926, 73)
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

    long ownStrength = 0;
    human_strength = 0;
    if (gpGame->sSetup.difficulty == 0) {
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
                        + ownStrength
                        > human_strength) {
                    prohibited[creature] = true;
                }
            }
        }
    }
}

// Original DC public ?get_total_value@type_AI_player@@IAAJJQAH@Z comes
// from the header's int* const; DC's CodeView parameter is plain int*.
VA(0x0042a150, 0x157)
DC_ADDRESS(0x0301c4, 0x11c)
MAC_ADDRESS(0x02df5c, 0x13c)
OD_ADDRESS(0x4591a0, 0x15e)
DC_LOC(1337, 23)
long type_AI_player::get_total_value(long basic_value, int* cost)
{
    int i;
    bool tradeNeeded = false;
    playerData* player = &gpGame->player[team];
    for (i = 0; i < NUM_RESOURCES; i++) {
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

    return basic_value * 1000 / get_resource_value(cost);
}

// Exact: the reserve clamp is a ternary on the reserved-funds load, and the
// supply-minus-demand cap is written inline (no `available` local), which
// makes VC6 base the array addressing on the demand slot as retail does.
// Failed probes: named reserve local with if (85.8), int/bool flags, limit
// declared in-branch, push_back of the expression, postincrement, swapped
// guard order, avail-first local, ternary/min()/max() clamps, negated demand.
// Original DC public IAA_NQBHJQAH... proves the header's const pointer
// parameters; DC's CodeView records the definition's as const int* / int*.
VA(0x0042a2b0, 0x1BF)
DC_ADDRESS(0x030334, 0x196)
MAC_ADDRESS(0x02e1b4, 0x284)  // retail link order + arity
DC_LOC(1383, 56)
bool type_AI_player::check_trade_supply(const int* cost, long number,
                                      int* supply,
                                      std::vector<long>& trade_qty)
{
    int resource;
    bool trade_needed = false;
    bool supplyAvailable = false;
    long limit;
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

VA(0x0042a470, 0x110)
DC_ADDRESS(0x0304cc, 0xe6)
MAC_ADDRESS(0x02e438, 0x148)
OD_ADDRESS(0x4595e0, 0x145)
DC_LOC(1446, 19)
void type_AI_player::trade_resources(const int* cost, long number)
{
    int supply[NUM_RESOURCES];
    std::vector<long> trade_qty;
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

// The Dreamcast public name retains the header's top-level const on both pointers.
// CodeView gives the definition's parameters as const int *cost and int *supply.
VA(0x0042a580, 0x5BE)
DC_ADDRESS(0x0305b4, 0x41e)
MAC_ADDRESS(0x02e580, 0x424)  // retail link order + arity
DC_LOC(1474, 107)
bool type_AI_player::can_trade_resources(const int* cost, int* supply,
                                       std::vector<long>& trade_qty)
{
    // Dreamcast records the long market counts and values, double efficiency,
    // and separate vector<long> constructors and inserts at lines 1505-1506 and 1509-1510.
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
        // Mac 0x2e64c and 0x2e66c count existing and buildable markets separately.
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
            EGameResource resource = H3_ENUM_DECODE(EGameResource, i);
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

VA(0x0042ab40, 0xD1)
DC_ADDRESS(0x0309d4, 0x9a)
MAC_ADDRESS(0x02e9a4, 0x124)  // MAC_ABSTRACTION_FROM(tokens1:fd4723e15545,94.1781): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
DC_LOC(1587, 26)
bool type_AI_player::build_markets(int* supply)
{
    int townIndex;
    playerData* player = &gpGame->player[team];
    town* currentTown;
    bool built = false;
    if (supply[0] < 0 || player->ai.turnProductionResource[0] <= 0)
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

VA(0x0042ac20, 0x1DE)
DC_ADDRESS(0x030a70, 0x2fa)
MAC_ADDRESS(0x02eac8, 0x290)
DC_LOC(1620, 61)
void type_AI_player::do_resource_trade(int* supply)
{
    int source;
    int dest;
    int townIndex;
    int marketCount = 0;
    playerData* player = &gpGame->player[team];
    town* currentTown;
    double efficiency;
    double trade_ratio;
    long traded;
    long limit;
    for (townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (currentTown->HasBuilding(MARKETPLACE_ID, true))
            ++marketCount;
    }

    marketCount = min(marketCount, 10);
    if (marketCount == 0)
        return;

    efficiency = fTradingPostEfficency[marketCount];
    for (source = 0; source < NUM_RESOURCES; ++source) {
        if (supply[source] <= 0)
            continue;
        for (dest = 0; dest < NUM_RESOURCES; ++dest) {
            if (supply[dest] >= 0)
                continue;
            trade_ratio = get_trade_ratio(H3_ENUM_DECODE(EGameResource, source),
                                          H3_ENUM_DECODE(EGameResource, dest),
                                          efficiency);
            traded = static_cast<long>(-supply[dest] * trade_ratio + 0.99999);
            limit = static_cast<long>(
                static_cast<long>(supply[source] / trade_ratio) * trade_ratio);
            if (traded > limit)
                traded = limit;
            supply[source] -= traded;
            player->resources[source] -= traded;
            traded = static_cast<long>(traded / trade_ratio);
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

// Single-call-site static: /Ob2 folds it into value_of_building below,
// which is itself folded into purchase_building - no retail body.
DC_ADDRESS(0x02f998, 0x24)
MAC_ADDRESS(0x02d634, 0x40)
DC_LOC(1045, 4)
static long value_of_silo(town* current_town, playerData* player)
{
    int* income = current_town->get_silo_income();
    return 7 * AI_resource_cost(player, income);
}

// Prices one candidate building for the town, seeding extra_cost with the
// creature costs the dwelling/horde helpers accumulate. -1 refuses
// illegal, built, and Grail slots and every threatened growth building.
// The faction switch keeps retail's source order (Stronghold's arm sits
// between Tower's and Necropolis'). Single call site - no retail body.
DC_ADDRESS(0x02fdac, 0x29c)
MAC_ADDRESS(0x02dacc, 0x290)
DC_LOC(1147, 126)
static long value_of_building(town* current_town, type_building_id building,
                            bool* prohibited_creatures,
                            int* extra_cost)
{
    // One result variable, as the /Od SoD 3.1 body has it (0x45a620): every
    // arm above the default stores into it and breaks, the Necropolis tally
    // reuses it, and only the default's own returns leave early.
    long value = 0;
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
            if (building == EXTRA_1_ID) {
                // DC line 1227 and Mac 0x2dc04 keep this early return 0.
                if (gpGame->day != DAY_OF_WEEK_SUNDAY)
                    return 0;
                return static_cast<long>(
                    player->resources[GOLD]
                    * player->ai.resource_value[GOLD] / 10.0);
            } else if (building == SPECIAL_BUILDING_ID) {
                return 2 * player->ai.average_resource_value;
            }
            break;
        case eTownTower:
            if (building == EXTRA_0_ID)
                return 100;
            break;
        case eTownStronghold:
            if (building == SPECIAL_BUILDING_ID
                && current_town->threatening_heroes
                && current_town->garrisonHero >= 0)
                return 5000;
            break;
        case eTownNecropolis:
            if (building == EXTRA_0_ID) {
                value = 0;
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
        case eTownFortress:
            if ((building == EXTRA_0_ID || building == EXTRA_1_ID)
                && current_town->threatening_heroes)
                // Mac value_of_building calls the mutable getArmy at 0x1b6fdc;
                // Windows folds both overload bodies at 0x5c1460.
                return current_town->get_army().get_AI_value() / 20;
            break;
        }
        return 0;
    }
    return value;
}

// E:\gamedcs\ai_player.cpp:1279
// Chases the requirement chain: starting from the building's own bit,
// every unmet requirement pulls its faction row from gHierarchyMask,
// drops what the town already built or the chain already holds, and
// rescans from zero. Returns the chain, or 0 when a link is not legal
// here. Single call site - no retail body.

// DC CodeView names the working set `prerequisites` and the returned
// chain `requirements`, and records no separate scan index: DC r6 and Mac r4
// keep the `building` parameter itself as the scan, reset at line 1300 and
// stepped at 1303. Scanning the parameter instead of a `k = building` copy
// lets VC6 keep the chain's low word in ECX through get_full_cost as retail
// does (purchase_building 94.13 -> 97.93). The scan must start at `building`:
// a scan reset to 0 before the loop drops the while's top test.
DC_ADDRESS(0x030048, 0x106)
MAC_ADDRESS(0x02dd5c, 0x10c)
DC_LOC(1279, 27)
static __int64 get_requirements(const town* current_town,
                               type_building_id building)
{
    __int64 prerequisites = bitNumber[building];
    __int64 requirements = 0;
    while (building < MAX_BUILDING_TYPE) {
        if (prerequisites & bitNumber[building]) {
            if (!current_town->is_legal_building(H3_ENUM_DECODE(type_building_id, building)))
                return 0;
            requirements |= bitNumber[building];
            prerequisites |= gHierarchyMask[current_town->townType][building];
            prerequisites &= ~current_town->get_building_mask();
            prerequisites &= ~requirements;
            building = H3_ENUM_DECODE(type_building_id, 0);
        } else {
            building = H3_ENUM_DECODE(type_building_id, building + 1);
        }
    }
    return requirements;
}

// Single call site - no retail body.
DC_ADDRESS(0x030150, 0x74)
MAC_ADDRESS(0x02de68, 0xf4)
DC_LOC(1313, 15)
static void get_full_cost(const town* current_town, int* result,
                        __int64 requirements)
{
    for (int k = 0; k < MAX_BUILDING_TYPE; ++k) {
        if (requirements & bitNumber[k]) {
            int* costs = current_town->get_build_cost_array(
                H3_ENUM_DECODE(type_building_id, k));
            for (int i = 0; i < NUM_RESOURCES; ++i)
                result[i] += costs[i];
        }
    }
}

// Single call site - no retail body. `k` is a SIGNED int: retail's
// strength-reduced back edge is `cmp <ptr>, <end> / jl`, and an unsigned
// counter can only ever emit `jb` (97.32 -> 97.42, branches clean).
DC_ADDRESS(0x0302e0, 0x54)
MAC_ADDRESS(0x02e098, 0x11c)
DC_LOC(1367, 8)
static void mark_values(long* full_value, long total_value,
                       __int64 requirements)
{
    for (int k = 0; k < MAX_BUILDING_TYPE; ++k) {
        if (requirements & bitNumber[k])
            full_value[k] += total_value;
    }
}

// E:\gamedcs\ai_player.cpp:1686
// Prices every candidate building in every town: value_of_building seeds
// basic_value/extra_costs per building, get_requirements resolves the
// build chain, get_full_cost adds the chain's resource bill, and
// get_total_value's affordability-scaled score is spread over the chain
// by mark_values. The best buildable-this-turn candidate across all
// towns is bought after a trade pass, gated by CanBuy for the
// hall/marketplace band and by reserved funds everywhere else.

// Residual (97.93%): VC6 CSEs the value_of_building `gpGame` load into the
// faction switch, where retail reloads it inside the RAMPART arm and again
// inside the NECROPOLIS hero scan; that stolen register is also why our scan
// counter spills to the frame where retail keeps it in EDX, and why the
// growth arms' scratch registers are rotated by one against retail's.
// Branches, rets, calls and the frame are all exact. Flat probes: a
// playerData reference, a named hero local, an int Necropolis value, and a
// single-expression prerequisites update.
// DC lines 1710/1776 call game::TownAlreadyBuiltOn and line 1721 calls
// town::HasBuilding. Mac purchase_building at 0:0x2ed58 expands both town
// vector built flags and the active-building mask in those positions.
// Restoring these canonical calls moves the current Windows comparison from
// 84.31% to 84.78% and raises exact CFG blocks from 8 to 30; the changed
// inliner state additionally retains game::GetHero in value_of_building.
// The same direct conversions in get_requirements/get_full_cost raise this
// caller further to 94.1381%; can_trade_resources remains byte-identical when
// its ordinary named resource local is retained.
// Mac passes building IDs directly: the prior memcpy conversions and their
// temporary-only scopes were reconstruction scaffolding. Ordinary enum casts
// retain all game helper calls and recover Windows 84.7770% -> 93.6425%.
// The retained Mac game-call sequence also agrees here (14 calls on each
// side). Its two differing targets are zero-fill runtime calls (`bzero`
// versus `memset`), so changing a game helper cannot resolve those sites.
// DC records build_mask and cost[7] at procedure scope. Retaining those
// lifetimes is byte-flat at Windows 94.1381% and Mac 17.7083%; moving the
// player initialization ahead of bestBuilding is also byte-flat, so its
// recorded acquisition order is retained.
// The table's DC pointer type 0x420 is shared by the native fill, dwelling,
// horde and value-of-building interfaces; retain that chain.
// 2026-12-06 byte-flat in value_of_building: the owner through an inline
// getter (int or signed char), an owner local, the player through inline
// getters taking the game, the town or both, pointer addition, an int switch
// operand, a named hero local, an int Necropolis value and the Rampart test
// inverted. A short Necropolis counter is lower; static helpers for the
// treasury or the Necromancer scan (value or out-parameter) are not
// expanded here and move the whole inline budget (far lower).
VA(0x0042ae00, 0x718)
DC_ADDRESS(0x030d6c, 0x2c2)
MAC_ADDRESS(0x02ed58, 0x420)  // retail callee set + arity
OD_ADDRESS(0x45a130, 0x3b3)
DC_LOC(1686, 113)
bool type_AI_player::purchase_building(
    bool* prohibited_creatures)
{
    // Declarations in the /Od SoD 3.1 body's order (0x45a130); the town id
    // is held in a short of its own and an already built-on town skips the
    // whole body through one if; the one short counter serves both loops.
    short i;
    short townId;
    town* currentTown;
    long best_value = 0;
    town* bestTown = NULL;
    int building;
    int bestBuilding = MAX_BUILDING_TYPE;
    playerData* player = &gpGame->player[team];
    __int64 build_mask;
    int extra_costs[MAX_BUILDING_TYPE][NUM_RESOURCES];
    long basic_value[MAX_BUILDING_TYPE];
    long full_value[MAX_BUILDING_TYPE];
    __int64 requirements;
    long totalValue;
    int cost[NUM_RESOURCES];

    for (i = 0; i < player->numTowns; ++i) {
        townId = player->towns[i];
        currentTown = gpGame->GetTown(townId);
        build_mask = currentTown->get_buildable_mask();
        if (!gpGame->TownAlreadyBuiltOn(currentTown->id)) {
            memset(extra_costs, 0, sizeof(extra_costs));
            for (building = 0; building < MAX_BUILDING_TYPE; ++building) {
                if (!currentTown->is_legal_building(H3_ENUM_DECODE(type_building_id, building))
                    || currentTown->HasBuilding(building, true)
                    || building == HOLY_GRAIL_ID) {
                    basic_value[building] = -1;
                } else {
                    basic_value[building] = value_of_building(
                        currentTown, H3_ENUM_DECODE(type_building_id, building),
                        prohibited_creatures, extra_costs[building]);
                }
            }

            memset(full_value, 0, sizeof(full_value));
            for (building = 0; building < MAX_BUILDING_TYPE; ++building) {
                if (basic_value[building] <= 0)
                    continue;
                requirements = get_requirements(
                    currentTown, H3_ENUM_DECODE(type_building_id, building));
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

    bestTown->get_build_cost(H3_ENUM_DECODE(type_building_id, bestBuilding), cost);
    trade_resources(cost, 1);
    if (gpGame->TownAlreadyBuiltOn(bestTown->id))
        return false;
    if (bestBuilding >= HALL_VILLAGE_ID
        && bestBuilding <= MARKETPLACE_SILO_ID) {
        if (!CanBuy(bestTown, bestBuilding))
            return false;
    } else {
        // MAX 97.8283 was measured with `i != 7` - an unnamed domain compare
        // that fails the cleanliness floor (docs/vc6/behavior-catalog.md D24).
        for (i = 0; i < NUM_RESOURCES; ++i) {
            if (cost[i] + reserved_funds[i] > player->resources[i])
                return false;
        }
    }
    if (!bestTown->buy_building(H3_ENUM_DECODE(type_building_id, bestBuilding)))
        return false;
    calculate_demand();
    return true;
}

VA(0x0042b520, 0x8b)
DC_ADDRESS(0x02f4b0, 0x96)
MAC_ADDRESS(0x02cc84, 0x138)
DC_LOC(834, 24)
static long value_of_dwelling(town* current_town, short dwelling, bool* prohibited, int* extra_cost)
{
    TCreatureType creature = gDwellingType[current_town->townType][dwelling];
    if (prohibited[creature])
        return -1;
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[creature];
    long growth = traits.growthRate;
    if (gpGame->day >= 5) {
        growth *= 2;
        growth += current_town->get_castle_growth_bonus(creature);
    }
    for (int i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += growth * traits.cost[i];
    return traits.AI_value * growth;
}

VA(0x0042b5b0, 0xbe)
DC_ADDRESS(0x02f548, 0xb4)
MAC_ADDRESS(0x02cdbc, 0x190)
DC_LOC(865, 24)
static long value_of_dwelling_upgrade(town* current_town, short dwelling, int* extra_cost)
{
    short baseDwelling = dwelling - TOWN_DWELLING_COUNT;
    TCreatureType creature = gDwellingType[current_town->townType][baseDwelling];
    TCreatureType upgraded = gDwellingType[current_town->townType][dwelling];
    long value;
    int i;
    long amount = current_town->population[baseDwelling];
    if (gpGame->day >= 5)
        amount += current_town->get_growth_rate(baseDwelling);
    const TCreatureTypeTraits& baseTraits = akCreatureTypeTraits[creature];
    const TCreatureTypeTraits& upgradedTraits = akCreatureTypeTraits[upgraded];
    for (i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += amount * (upgradedTraits.cost[i]
                                   - baseTraits.cost[i]);
    value = upgradedTraits.AI_value - baseTraits.AI_value;
    return value * amount;
}

VA(0x0042b670, 0x111)
DC_ADDRESS(0x02f8a0, 0xf8)
MAC_ADDRESS(0x02d478, 0x1bc)  // MAC_ABSTRACTION_FROM(tokens1:26385da3c159,42.5676): original gDwellingType and akCreatureTypeTraits tables replace the flattened dwelling index; masked shape rises from 51 to 72 of 111 instructions.
DC_LOC(1006, 33)
static int value_of_castle_upgrade(town* current_town, int* extra_cost)
{
    short dwelling;
    long value = 0;
    int i;
    const VictoryConditionStruct& victory =
        gpGame->sMapHeader.m_victoryCondition;
    int creature;
    const TCreatureTypeTraits* traits;

    if (victory.Type == eVCUpgradeTown
        && victory.TownX == current_town->mapX
        && victory.TownY == current_town->mapY
        && victory.TownZ == current_town->mapZ
        && !current_town->HasBuilding(CASTLE_FORT_ID + victory.CastleLevel,
                                      true))
        value += 5000000;
    if (gpGame->day < 5)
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

VA(0x0042b790, 0x62)
DC_ADDRESS(0x02f9bc, 0xcc)
MAC_ADDRESS(0x02d674, 0x124)
DC_LOC(1056, 17)
static long value_of_horde(town* current_town, type_building_id building, bool* prohibited, int* extra_cost)
{
    type_horde_effect* horde = current_town->get_horde_effect(building);
    // The SoD 3.1 /Od body (0x45aea0) tests the pointer below zero, an
    // unsigned compare that never holds.
    if (horde < 0)
        return -1;
    if (prohibited[horde->creature])
        return -1;
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[horde->creature];
    for (int i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += horde->bonus * traits.cost[i];
    return horde->bonus * traits.AI_value;
}

VA(0x0042b800, 0xa2)
DC_ADDRESS(0x02fa88, 0xa2)
MAC_ADDRESS(0x02d798, 0x17c)
DC_LOC(1082, 21)
static long value_of_horde_upgrade(town* current_town, type_building_id building, bool* prohibited, int* extra_cost)
{
    type_horde_effect* horde = current_town->get_horde_effect(building);
    if (!horde)
        return -1;
    if (current_town->HasBuilding(building - 1, false))
        return -1;
    if (prohibited[horde->creature])
        return -1;
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[horde->creature];
    for (int i = 0; i < NUM_RESOURCES; i++)
        extra_cost[i] += traits.cost[i] * horde->bonus;
    return horde->bonus * traits.AI_value;
}

VA(0x0042b8b0, 0x130)
DC_ADDRESS(0x02fb2c, 0x280)
MAC_ADDRESS(0x02d914, 0x1b8)
DC_LOC(1109, 30)
static long value_of_hall(town* current_town, type_building_id building)
{
    long value = 0;
    if (current_town->threatening_heroes > 0)
        return -1;
    const VictoryConditionStruct& victory =
        gpGame->sMapHeader.m_victoryCondition;
    if (victory.Type == eVCUpgradeTown
        && victory.TownX == current_town->mapX
        && victory.TownY == current_town->mapY
        && victory.TownZ == current_town->mapZ
        && building >= victory.HallLevel + HALL_TOWN_ID)
        value += 5000000;
    playerData* player = &gpGame->player[current_town->playerOwner];
    switch (building) {
    case HALL_VILLAGE_ID:
        return static_cast<long>(
            value + 3500.0 * player->ai.resource_value[GOLD]);
    case HALL_TOWN_ID:
        return static_cast<long>(
            value + 3500.0 * player->ai.resource_value[GOLD]);
    case HALL_CITY_ID:
        return static_cast<long>(
            value + 7000.0 * player->ai.resource_value[GOLD]);
    case HALL_CAPITOL_ID:
        return static_cast<long>(
            value + 14000.0 * player->ai.resource_value[GOLD]);
    default:
        return value;
    }
}

// (DC 0x31030..0x31092): the static
// MaxBuyableCreatures(const long*, TCreatureType, int). Classic Mac retains
// the same helper at code 0:0x2f178..0x2f20c (0x94 bytes): it calls
// GetMonsterCost at 0:0x2f1a0, loops exactly seven costs, divides positive
// funds by positive costs, and lowers the limit. Both Mac do_best_purchase
// call sites branch to 0:0x2f178. No Windows retail VA is established.
DC_ADDRESS(0x031030, 0x62)
MAC_ADDRESS(0x02f178, 0x94)
DC_LOC(1808, 24)
static int __cdecl MaxBuyableCreatures(
    const long* funds, TCreatureType type, int limit)
{
    int affordable;
    int resources[NUM_RESOURCES];
    GetMonsterCost(type, resources);
    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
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

// Complete extends the prohibited-creature table to 145 entries.
DC_ADDRESS(0x031094, 0x60)
MAC_ADDRESS(0x02f20c, 0x60)
DC_LOC(1838, 6)
void type_AI_player::purchase_buildings()
{
    bool prohibited_creatures[kNumCreatureTypes];
    fill_prohibited_array(&gpGame->player[team], prohibited_creatures);
    while (purchase_building(prohibited_creatures)) {
    }
}

// Retail expands the purchaser ctor, do_swap, both set overloads,
// TownAlreadyBuiltOn (builtThisTurn) and is_human_ally in place while
// keeping set(town-ctor path)/do_purchase/get_purchase_value/AI_arrange_army
// out of line. The dwelling scan walks bitNumber[DWELLING_0_ID..DWELLING_6_ID]
// against get_buildable_mask and prices each candidate through the
// single-candidate set overload with the leftover supply as funds.
VA(0x0042ba60, 0x447)
DC_ADDRESS(0x0310f4, 0x2a2)
MAC_ADDRESS(0x02f26c, 0x3f4)  // retail callee set + arity
DC_LOC(1850, 98)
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

    // DC ai_player.cpp:1869/1873 has two early exits; 1893 records short
    // morale, and amount/funds/traits belong to function scope (amount's
    // scope gives retail's 0x94 frame). Retail retains the player pointer
    // but no separate resources-pointer local: spelling player->resources
    // directly keeps EBX for garrison_hero and the TownAlreadyBuiltOn byte
    // test. DC line 1873 calls
    // is_human_ally(player_number), which expands GetTeam then IsHumanTeam;
    // the retained scan at Windows 0x42b9e0 / Mac 0x2d3e4 is IsHumanTeam.
    // The int building index keeps its natural for-loop scope, which gives
    // VC6's final vector _Destroy expansion; a function-scope index with an
    // enum best_building delays the bitNumber load (and lowers Mac).
    // Byte-flat controls: TownAlreadyBuiltOn, short morale, the other
    // recorded local scopes, the constructor's header/initializer form, and
    // insert(end(), x) for the single-candidate push_back.
    // Mac O3 agrees on all 22 retained calls; its MSL vector destructor is an
    // unresolved library relocation in the matcher. An empty explicit
    // purchaser destructor leaves Mac flat, and modeling the MSL vector as
    // implicit without its base destructor emits an unsupported call, so
    // neither probe is retained.
    // Failed probe (2026-12-13): the SoD 3.1 /Od body (0x45bb20) declares
    // build_mask, value, bestValue, building, best_building, creature, cost,
    // affordable, resource, amount, funds, morale and traits here in that
    // order, tests build_mask directly (no maskPtr) and reuses cost and
    // resource for the purchase. With do_swap's named result and set's
    // indexed loop that is exact at /Od but 92.69% in Complete.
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
            // Mac 0:0x2f4ec increments and sign-extends this index before
            // comparing it with seven; the short spelling gives that loop.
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

VA(0x0042beb0, 0x187)
DC_ADDRESS(0x031398, 0x17c)
MAC_ADDRESS(0x02f660, 0x214)
DC_LOC(1954, 63)
void type_AI_player::buy_mage_guild(hero* current_hero, town* current_town)
{
    int level = current_town->mageLevel;
    int building = level;
    int townIndex;
    town* otherTown;
    playerData* player;

    if (level >= 5)
        return;
    if (level >= current_hero->SSLevel[eSecSkillWisdom] + 2)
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
                && otherTown->mageLevel
                       < current_hero->SSLevel[eSecSkillWisdom] + 2
                && otherTown->can_build(otherTown->mageLevel))
                return;
        }
    }

    int cost[NUM_RESOURCES];
    current_town->get_build_cost(type_building_id(building), cost);
    trade_resources(cost, 1);
    if (!CanBuy(current_town, building))
        return;
    // Dreamcast ai_player.cpp:2011 calls game::TownAlreadyBuiltOn here.
    if (gpGame->TownAlreadyBuiltOn(current_town->id))
        return;
    current_town->buy_building(type_building_id(building));
}

// AddCreatures calls this static ordinary helper at DC2086 and inlines it.
DC_ADDRESS(0x031514, 0xa8)
MAC_ADDRESS(0x02f874, 0x100)
DC_LOC(2022, 34)
static void move_creatures(armyGroup* army, TCreatureType type, short amount)
{
    long value;
    long weakestValue;
    short weakestSlot;
    short candidate;
    const TCreatureTypeTraits* traits;
    TCreatureType creature;

    if (!army)
        return;
    if (army->Add(type, amount, -1))
        return;
    weakestSlot = -1;
    weakestValue = -amount * akCreatureTypeTraits[type].AI_value;
    for (candidate = 0;
         candidate < armyGroup::ARMY_GROUP_SLOT_COUNT; ++candidate) {
        creature = army->armies[candidate];
        traits = &akCreatureTypeTraits[creature];
        value = -traits->AI_value * army->numTroops[candidate];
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

VA(0x0042c040, 0x15)
DC_ADDRESS(0x0315bc, 0x1a)
MAC_ADDRESS(0x02f974, 0x1c)
OD_ADDRESS(0x45c230, 0x45)
DC_LOC(2061, 7)
type_AI_creature_swapper::type_AI_creature_swapper()
{
    army = NULL;
    adjacent_army = NULL;
    morale = 0;
    alignment_count = 0;
    army_value_increase = 0;
}

// Mac retains this Complete-era helper before update_alignments; VC6 inlines it
// at its three call sites. The older DC build has no corresponding named
// helper, so the original spelling is unknown.
MAC_ADDRESS(0x02f990, 0x78)
int type_AI_creature_swapper::normalizeAlignment(int alignment) const
{
    if (m_hasAngelicAlliance) {
        const std::bitset<kNumTownTypes>& alliedAlignments = getAllianceAlignmentSet();
        if (alliedAlignments[alignment]) {
            int firstAlignment;
            for (firstAlignment = 0; !alliedAlignments[firstAlignment];
                 ++firstAlignment)
                ;
            alignment = firstAlignment;
        }
    }
    return alignment;
}

// Refills alignments and alignment_count from the army, counting the
// Angelic Alliance's alignments as one. Returns nothing; no native name.
VA(0x0042c060, 0xC3)
MAC_ADDRESS(0x02fa08, 0xc8)
OD_ADDRESS(0x45c320, 0xc3)
void type_AI_creature_swapper::update_alignments()
{
    alignment_count = army->GetAlignments(alignments);
    if (m_hasAngelicAlliance) {
        for (int alignment = 0; alignment < kNumTownTypes; ++alignment) {
            if (alignments[alignment + 1] == 0)
                continue;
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

VA(0x0042c130, 0x146)
DC_ADDRESS(0x0315d8, 0x92)
MAC_ADDRESS(0x02fad0, 0xe0)
DC_LOC(2074, 17)
void type_AI_creature_swapper::add_creatures(
    TCreatureType type, short amount, short slot)
{
    TCreatureType oldType = army->armies[slot];
    short oldAmount;
    long value;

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

VA(0x0042c280, 0x126)
DC_ADDRESS(0x03166c, 0x168)
MAC_ADDRESS(0x02fbb0, 0x190)
DC_LOC(2096, 68)
long type_AI_creature_swapper::do_best_swap(bool can_take_all)
{
    long best_value = 0;
    short best_slot = -1;
    short best_source_slot = -1;
    short bestAmount = 0;
    update_alignments();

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

// Dreamcast retains this source helper;
// Complete's /Ob2 folds it into both swap entry points. Retail independently
// proves the two short totals, optional subtraction, and zero floor.
// DC declares an ordinary static helper with const hero receivers; retain it.
// Forced inlining was byte-neutral in both standalone swaps but changed the
// buy_creatures expansion, so it stays an ordinary static.
DC_ADDRESS(0x0317d4, 0x34)
MAC_ADDRESS(0x02fd40, 0x5c)
DC_LOC(2171, 8)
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

VA(0x0042c3b0, 0xe3)
DC_ADDRESS(0x031808, 0x5c)
MAC_ADDRESS(0x02fd9c, 0xc4)
DC_LOC(2187, 15)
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
    // Swaps until none improves the army.
    // FLAGGED FOR CLEANUP (accepted for 100%): the plain while loop scores
    // 89.66%. SoD 3.1 /Od 0x45c8d0 tests a named result as do_purchase does.
    // That form matches here but drops the inlining caller buy_creatures to 99.59%.
    do {
    } while (do_best_swap(adjacent_army->GetNumArmies() > 1) > 0);
    AI_arrange_army(*army);
}

// The two 56-byte locals, six helper
// boundaries, and positive-value loop come from the Dreamcast dossier.
// Complete adds the Angelic-Alliance byte used by the three philai callers;
// calculate_improvement and the consolidation helper are inlined here. The
// accumulator is declared before the two army copies.
VA(0x0042c4a0, 0x108)
DC_ADDRESS(0x031864, 0xc0)
MAC_ADDRESS(0x02fe60, 0x19c)  // DC method/locals + Complete parameter
OD_ADDRESS(0x45ca10, 0xca)
DC_LOC(2209, 18)
long type_AI_creature_swapper::get_swap_value(
    const hero* current_hero, const armyGroup* source_army,
    const hero* second_hero, unsigned char newHasAngelicAlliance)
{
    long value = 0;
    long swapValue;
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
    return value;
}

VA(0x0042c5b0, 0xD1)
DC_ADDRESS(0x031924, 0xda)
MAC_ADDRESS(0x02fffc, 0x11c)
DC_LOC(2233, 42)
void type_AI_creature_swapper::dump_extra_creature()
{
    int slot;
    short addSlot;
    TCreatureType type;
    int count;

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
        update_alignments();

        if (value_of_adding_army(type, count, addSlot, false) <= 0) {
            adjacent_army->Add(type, count, -1);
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

// DC proves the identity, parameter roles, and shooter_count local. Retail
// adds the Complete elemental-alignment gate and exposes both shooter-policy
// predicates: preserve a sole shooter, but replace a shooter once there are
// already more than three. Alignment checking admits only a singleton group.
// normalizeAlignment is inlined here; it keeps the incoming alignment and
// the first allied alignment it finds in separate locals.
// The former direct alignment gate was byte-flat; Mac expands the same
// game::getAlignment body here before normalizeAlignment.
// Complete's sole caller supplies the shooter comparison and badMorale bool,
// and uses the returned signed slot (including -1) without a bool conversion.
VA(0x0042c690, 0x192)
DC_ADDRESS(0x031a00, 0xf2)
MAC_ADDRESS(0x030118, 0x198)  // DC method + retail body/caller;
DC_LOC(2282, 60)
long type_AI_creature_swapper::choose_weakest_army(
    bool is_shooter, bool check_alignments)
{
    long shooter_count = 0;
    int slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (army->armies[slot] != eCreatureNone
            && (akCreatureTypeTraits[army->armies[slot]].attributes
                & creatureShootingArmy)) {
            ++shooter_count;
        }
    }

    bool replaceShooter = is_shooter && shooter_count > 3;
    bool preserveShooter = !is_shooter && shooter_count == 1;
    long weakestSlot = -1;
    long value;
    long weakestValue = 0;

    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (army->armies[slot] == eCreatureNone)
            continue;

        const TCreatureTypeTraits& traits = akCreatureTypeTraits[army->armies[slot]];
        if (check_alignments
            && alignments[normalizeAlignment(
                   gpGame->getAlignment(army->armies[slot])) + 1] != 1)
            continue;

        if (replaceShooter && !(traits.attributes & creatureShootingArmy))
            continue;
        if (preserveShooter && (traits.attributes & creatureShootingArmy))
            continue;

        value = traits.AI_value * army->numTroops[slot];
        if (weakestSlot >= 0 && value >= weakestValue)
            continue;
        weakestValue = value;
        weakestSlot = slot;
    }
    return weakestSlot;
}

// DC proves the signature, source-line phases, and both replacement exits.
// Retail adds Complete's elemental and Angelic-Alliance alignment folding.
// A new singleton alignment is rejected when its morale loss outweighs the
// incoming stack; slowing the army also subtracts the proportional movement
// loss before an existing, empty, or weakest slot is selected.
// All five Complete call sites pass true/false and retain the short& slot.
// DC records the min(int,int) wrapper at line 2404. Retail copies the current
// minimum and creature speed to separate temporary homes before choosing
// their addresses, so the call is the by-value min, not the reference-only
// cppMin.
// DC lines 2351/2352 place traits and value before the morale locals.
VA(0x0042c830, 0x33F)
DC_ADDRESS(0x031af4, 0x346)
MAC_ADDRESS(0x0302b0, 0x3d4)  // DC method/callgraph + retail Complete body;
DC_LOC(2350, 104)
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
        // getAlignment carries Complete's version-0 elemental exception;
        // only a Necropolis stack needs the higher morale threshold. The Mac
        // body (0x30354..0x30390) has no game-version arm and re-expands
        // getCreatureAlignment instead, a platform/edition difference.
        int minimumMorale;
        if (gpGame->getAlignment(type) == eTownNecropolis)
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

VA(0x0042cb70, 0x2b9)
DC_ADDRESS(0x031e3c, 0x98)
MAC_ADDRESS(0x030684, 0xe8)
OD_ADDRESS(0x45d3b0, 0xe4)
DC_LOC(2461, 16)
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

VA(0x0042ce30, 0x114)
DC_ADDRESS(0x031ed4, 0x4e)
MAC_ADDRESS(0x0307d0, 0x90)
OD_ADDRESS(0x45d520, 0x82)
DC_LOC(2483, 6)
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
VA(0x0042cf50, 0x25a)
DC_ADDRESS(0x031f24, 0x6e)
MAC_ADDRESS(0x030860, 0x94)
OD_ADDRESS(0x45d5d0, 0x96)
DC_LOC(2495, 6)
type_AI_creature_purchaser::type_AI_creature_purchaser(
    long player, TCreatureType type, short* amount, bool is_free)
{
    player_id = player;
    funds = NULL;
    subtract_cost_mode = true;
    creatures.push_back(type_creature_source(type, amount, is_free));
}

// Failed probe (2026-12-13): the SoD 3.1 /Od body (0x45d690) loops a short
// dwelling over population[dwelling] without the walking pointer. That form
// is exact at /Od and keeps this body exact, but buy_creatures, which
// expands it, drops to 99.59% (its build-mask test reloads through maskPtr).
VA(0x0042d1b0, 0x268)
DC_ADDRESS(0x031f94, 0x68)
MAC_ADDRESS(0x0308f4, 0xa8)
DC_LOC(2506, 12)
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

DC_ADDRESS(0x031ffc, 0x3a)
MAC_ADDRESS(0x03099c, 0x6c)
DC_LOC(2524, 4)
void type_AI_creature_purchaser::set(TCreatureType type,
                                     short* amount)
{
    creatures.clear();
    creatures.push_back(
        type_creature_source(type, amount, false));
}

// DC proves the method, signature, and the add_creatures/value_of_adding_army
// edges. Retail proves the Complete purchaser tail: two independent cost
// arrays, optional resource trading, a seven-resource affordability cap, and
// the three-quarter cap on the cost penalty that selects the best source.
// Its callback `slot` and `best_slot` are function-scope shorts. Reusing
// slot for the final resource deductions reproduces retail; the optimized
// counter alone does not prove its original source type. Free and paid
// purchases consume source stock after their paths rejoin.
VA(0x0042d420, 0x264)
DC_ADDRESS(0x032038, 0x250)
MAC_ADDRESS(0x030a08, 0x2a0)  // DC method/callgraph + exact retail caller;
DC_LOC(2535, 80)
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

    update_alignments();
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
VA(0x0042d690, 0xE1)
DC_ADDRESS(0x032288, 0x70)
MAC_ADDRESS(0x030ca8, 0xa4)
OD_ADDRESS(0x45dc10, 0xc3)
DC_LOC(2626, 21)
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

    // Mac 0x30cd8 loads the stored army. DC ai_player.cpp:2639 assigns
    // the purchase result inside the loop and tests it on line 2640.
    AI_consolidate_army(*army);
    dump_extra_creature();
    long purchase;
    do {
        purchase = do_best_purchase(allow_trade);
    } while (purchase > 0);

    for (short source = 0; source < creatures.size(); ++source)
        *creatures[source].ptr = creatures[source].number;
}

// Complete adds the final Angelic-Alliance byte to the DC signature. Both
// armies and all seven resources are copied, so the valuation can run the
// real purchaser loop without mutating caller-owned state; the adjacent
// local is constructed even when the optional source pointer is null, and
// adjacent_army is assigned in each branch.
VA(0x0042d780, 0xEF)
DC_ADDRESS(0x0322f8, 0xc2)
MAC_ADDRESS(0x030d4c, 0x194)  // DC method/locals + retail Complete tail;
OD_ADDRESS(0x45dd10, 0xe3)
DC_LOC(2657, 29)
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

VA(0x0042d870, 0x67)
DC_ADDRESS(0x0323bc, 0x72)
MAC_ADDRESS(0x030ee0, 0x94)
OD_ADDRESS(0x45de30, 0x90)
DC_LOC(2692, 17)
void AI_consolidate_army(armyGroup& current_army)
{
    int first;
    int duplicate;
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

VA(0x0042d8e0, 0x239)
DC_ADDRESS(0x032430, 0x18a)
MAC_ADDRESS(0x030f74, 0x1dc)
DC_LOC(2718, 53)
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
// DC2820 binds current_army;2823 counts free slots;2880/2939 return when
// the split loops exhaust those slots. Consolidation and final arrangement
// belong to AI_arrange_army_for_combat below, which inlines it.
// DC2832..2834 initializes max value, shooter count, then shooter value.
DC_ADDRESS(0x032670, 0x1ec)
MAC_ADDRESS(0x031248, 0x258)
DC_LOC(2817, 124)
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

    // Retail bug: split_army's limit is a short (DC signature), so the
    // strongest enemy stack's value (five times it here) is cut to 16 bits.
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

// DC2953..2955 calls consolidate, split_armies and arrange in this order.
// events::DoCombat calls this wrapper, not its static splitting helper.
VA(0x0042db20, 0x249)
DC_ADDRESS(0x03285c, 0x36)
MAC_ADDRESS(0x0314a0, 0x60)  // anchor-events DoCombat + canonical wrapper call sequence
OD_ADDRESS(0x45e150, 0x47)
DC_LOC(2952, 5)
void AI_arrange_army_for_combat(hero* current_hero, const hero* enemy_hero,
                            const armyGroup& enemy)
{
    AI_consolidate_army(current_hero->heroArmy);
    split_armies(current_hero, enemy_hero, enemy);
    AI_arrange_army(current_hero->heroArmy);
}

VA(0x0042dd70, 0xdc)
DC_ADDRESS(0x0325bc, 0xb4)
MAC_ADDRESS(0x031150, 0xf8)
DC_LOC(2778, 32)
static long split_army(armyGroup& current_army, short index, short limit,
                      short open_slots)
{
    int slot;
    long per;
    long value;
    int remaining;
    int pieces;
    TCreatureType army_type;

    army_type = current_army.armies[index];
    value = akCreatureTypeTraits[army_type].AI_value
        * current_army.numTroops[index];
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

// CodeView makes mark_danger_zones a static three-argument helper and names
// GetMobility, GetLocation, SeedPosition and the visited-cell accessors.
// Inlined in AI_mark_danger_zones; the outer player/hero census belongs to
// that two-argument wrapper.
DC_ADDRESS(0x032894, 0x164)
MAC_ADDRESS(0x031500, 0x1f4)
DC_LOC(2975, 32)
static void mark_danger_zones(const hero* our_hero, hero* enemy_hero,
                            long* danger_zones)
{
    long visitedIndex;
    pathCell* cell;
    long value = AI_value_of_combat(
        our_hero, enemy_hero, enemy_hero->heroArmy, NULL, NULL);
    if (value >= 0)
        return;
    int mobility = enemy_hero->GetMobility() + 300;
    CheckDoMain(0, 0);
    gpSearchArray->SeedPosition(
        enemy_hero, enemy_hero->get_location(), type_point(-1, -1, -1),
        mobility, enemy_hero->flags & hero::HERO_FLAG_IN_BOAT,
        const_AI_enemy_search, mobility, false);

    visitedIndex = gpSearchArray->get_visited_count();
    while (visitedIndex--) {
        cell = gpSearchArray->get_visited_cell(visitedIndex);
        if (value >= -500000000)
            get_danger_cell(danger_zones, *cell) += value;
        else
            get_danger_cell(danger_zones, *cell) = -1000000000;
    }
}

VA(0x0042de50, 0x25c)
DC_ADDRESS(0x0329f8, 0x8a)
MAC_ADDRESS(0x0316f4, 0x118)  // outer census + MoveHero caller
DC_LOC(3013, 21)
void AI_mark_danger_zones(hero* current_hero, long* danger_zones)
{
    int playerId;
    int heroIndex;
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

// Seeds the hero's own search, then for every OTHER hero of the current
// player seeds a friendly allied search from that hero's path target (or
// position when the target is invalid) and folds each visited cell's cost
// plus the friend's remaining-target cost into the friendly-distance map,
// clipped to that friend's patrol radius. Returns the danger under the
// hero's feet.
// A type_point built from three fresh coordinates is a constructor call,
// not three field assignments: the constructor lets VC6 merge the two
// fields that share the +2 word into retail's single clear-then-or, where
// field stores apply the bitfield xor-trick to each one. Rejected: assigning
// `type_point(a, b, c)` into an existing local (a copy through a temporary),
// and the constructor form on `point`, which retail reassigns in the
// is_valid arm and so declares uninitialised.
// DC lines 3060/3078 read the hero through get_location for the danger
// query and the seed; Complete expands both into separate point temporaries
// at entry. DC line 3053 names level_size; line 3054 calls GetNumMapLevels
// and multiplies by it, then drops the product (the indexed distance map
// keeps its single-level stride). DC 3102 builds the friend's cell point as
// an unnamed get_cell argument from its coordinates, and 3109..3115 fill the
// function-scope point field by field from the path target, then the
// position; get_target()/get_location() accessors for the friend are lower.
// DC 3141 and retail test the FRIEND's patrol radius (r9/esi), not the
// current hero's; DC 3095/3096 are separate rows for the hero id and
// GetHero; DC 3144 forms the distance-slot address before 3146's cost.
// Lower or flat: inlining movePoints, DC local names, point-first
// declarations and a named friendPoint.
VA(0x0042f570, 0x40e)
DC_ADDRESS(0x032a84, 0x3ac)
MAC_ADDRESS(0x03180c, 0x4b4)  // anchor-callee + arity
DC_LOC(3044, 111)
static long mark_destinations(hero* current_hero, long max_distance,
                             searchArray* search_array,
                             unsigned short* friendly_distances,
                             type_search_type search_type)
{
    pathCell* cell;
    hero* friendly;
    NewmapCell* map_cell;
    int i;
    int j;
    int heroId;
    type_point point;
    long level_size = MAP_WIDTH * MAP_HEIGHT;
    // DC 3054 evaluates the whole-map cell count and discards it; the
    // inline accessor leaves no retail code but stays in the body.
    long mapSize = level_size * gpGame->GetNumMapLevels();
    unsigned short extraCost;
    unsigned short cost;
    unsigned short* distance;
    long heroDanger;
    searchArray friendly_search;
    long movePoints = current_hero->currMobility;

    heroDanger = search_array->get_danger_value(
        current_hero->get_location());
    gpAdvManager->advWindow->animate_bottom_view(false);
    search_array->SeedPosition(current_hero, current_hero->get_location(),
                               type_point(-1, -1, -1),
                               max_distance,
                               current_hero->flags & hero::HERO_FLAG_IN_BOAT, search_type,
                               movePoints, false);
    // DC 3090 looks up the hero's own search cell and drops the result;
    // the inline lookup leaves no retail code (byte-flat).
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
                // Retail bug: the test is the reverse of
                // AI_choose_destination's remaining-distance tail. A target
                // beyond this turn's movement adds nothing; a nearer one
                // wraps the unsigned difference.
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
    return heroDanger;
}

// check_holy_grail, mark_strategic_map and unblock_lith are source-visible
// in the Dreamcast line table but folded into their callers by retail VC6
// (check_holy_grail into find_all_destinations, the other two into
// AI_choose_destination). Their boundaries are reconstruction facts: keeping
// them here preserves the same helper calls without manufacturing
// retail-only out-of-line slots.
//
// Evidence: the destination helpers stand in Dreamcast line order
// (mark_destinations 3044, check_holy_grail 3164, find_all_destinations 3225,
// mark_strategic_map 3390, net_value_of_location 3498, unblock_lith 3573,
// AI_choose_destination 3645). The Chinese SoD 3.1 /Od object emits the
// file-static ones behind AI_choose_destination (0x45e9e0) in exactly that
// order (0x45f130 find_all_destinations first, as the first one needed, then
// 0x45f6e0, 0x45fcb0, 0x45ff60, 0x460850, 0x460c90).

// Dreamcast preserves this
// static helper boundary, vector-reference parameter and local `point`;
// Complete adds the build-grail value change but expands the helper into
// its sole caller. DC lines 3181/3205 call game::get_cell and construct the
// typed artifact temporary for AI_get_value_of_artifact. Restoring those
// boundaries plus the caller's two GetMapExtra(point) uses naturally retains
// both retail calls (find_all_destinations +0x694/+0x73f) without a depth pin.
// DC's lexical scopes are all function-level if statements whose bodies are
// lone exits: the helper is a chain of early returns, with `point` declared
// after the first one (its constructor follows the guess test) and the
// friendly-distance test as one expression. That flat form lets the caller
// reload the guess word after the y store as retail does; keeping the
// declaration inside an `if (guess >= 0)` block did not.
DC_ADDRESS(0x032e30, 0x208)
MAC_ADDRESS(0x031cc0, 0x2bc)
DC_LOC(3164, 50)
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
            point.x + point.y * MAP_WIDTH
            + point.z * MAP_HEIGHT * MAP_WIDTH])
        return;
    if (gpGame->sMapHeader.m_victoryCondition.Type
        == eVCBuildHolyGrailStruct) {
        // Windows0x42f4f4 and Mac0x31edc/0x31ee0
        // store the five-million victory objective value.
        point.value = 5000000;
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

// The nine functions below are located by the callee-fingerprint join against
// Dreamcast call targets: for each retail carve row the cross-unit resolved
// calls (homm3 sema disasm) form a set that matches a unique ai_player DC
// callee-set through the RVA scramble. Reciprocal-best pairs; sizes carve-exact
// from config/retail/functions.tsv.
//   0x2edd0 find_all_destinations - 7 shared (game::GetTownId, CheckDoMain,
//           AI_value_of_event, hero::is_in_patrol_radius, ...), marginR=12.
//   0x2f570 mark_destinations - searchArray ctor/dtor + is_in_patrol_radius +
//           type_point::is_valid (6 shared), marginD=7, r=1.10.
//   0x2f980 net_value_of_location - Random + advManager::FindAdjacentMonster
//           are each unique to this fn in both dc-xref and retail (proof).
//   0x2fc50 attempt_step - NewmapCell::cell_is_trigger, ::get_map_object and
//           hero::can_summon_boat are all unique-callee proofs.
//   0x30f80 AI_build_ship - game::CreateBoat + hero::belongs_to_human unique.
//   0x31800 consider_hiring - town::hire unique + 5 more (searchArray, town::*).
//   0x336c0 AI_get_value_of_artifact - hero::GetFirstAidFactor unique.
//   0x33c60 get_full_value - armyGroup::GetArmyLuck/GetArmyMorale and
//           type_spellvalue::get_best_spell_value all unique to this fn.
//   0x33fe0 AI_swap_artifacts - 4 backpack callees (equip/remove_artifact,
//           get_last_backpack_index, remove_backpack_artifact), r=1.03.
// E:\gamedcs\ai_player.cpp:3225
// Builds the candidate-destination list: every visited search cell that is
// a trigger (or an unexplored tile while the player still has towns) inside
// the patrol radius becomes a HeroDestination - valued 100/100000 for
// exploration or by AI_value_of_event, cost-adjusted, with one-use objects
// left to a friendly hero who reaches them more cheaply. Inside a town only enemy
// heroes within this turn's movement qualify (is_critical). The tail adds
// the player's puzzle-guess grail spot, valued 5000000 under the build-grail
// victory or as the Holy Grail artifact otherwise. Returns the danger under
// the hero (mark_destinations' result).
// Dreamcast proves push_back itself; do not replace it with insert.
int AI_value_of_event(const hero* current_hero, type_point point,
                      long& move_cost);

// DC lines 3300/3359 call GetMapExtra(point), not pasted coordinate
// extraction; DC 3300 is one if scope, so the trigger/explored test is one
// condition. Retail loads MAP_WIDTH first for level_size where
// mark_destinations' W*H loads MAP_HEIGHT first, hence H*W here. Byte-flat
// probes: a while loop for j, function-scope cell/mapCell, a nested trigger
// test.
VA(0x0042edd0, 0x79b)
DC_ADDRESS(0x033038, 0x3ca)
MAC_ADDRESS(0x031f7c, 0x558)  // anchor-callee + arity
DC_LOC(3225, 157)
static long find_all_destinations(hero* current_hero, searchArray* search_array,
                                std::vector<HeroDestination>& destinations,
                                long max_distance, bool hiring_hero,
                                bool allow_spells,
                                bool explore_mode)
{
    HeroDestination point;
    pathCell* cell;
    NewmapCell* mapCell;
    unsigned short* friendlyDistances;
    long current_value;
    long levelCells = 0;
    long level_size = MAP_HEIGHT * MAP_WIDTH;

    levelCells = level_size * gpGame->GetNumMapLevels();
    friendlyDistances = new unsigned short[levelCells];
    memset(friendlyDistances, 0xff, levelCells * sizeof(unsigned short));

    type_search_type searchType;
    if (allow_spells) {
        searchType = const_AI_search;
    } else {
        searchType = const_AI_alternate_search;
    }
    current_value = mark_destinations(
        current_hero, max_distance, search_array, friendlyDistances,
        searchType);

    bool protecting_town = false;
    int townId = gpGame->GetTownId(current_hero->mapX, current_hero->mapY,
                                    current_hero->mapZ);
    town* currentTown;
    if (townId >= 0) {
        currentTown = gpGame->GetTown(townId);
        if (currentTown->threatening_heroes > 0) {
            protecting_town = currentTown->threatening_heroes > 0;
            if (currentTown->threatening_heroes > 1) {
                delete[] friendlyDistances;
                return current_value;
            }
        }
    }

    long j = search_array->get_visited_count();
    hero* other;
    while (j--) {
        cell = search_array->get_visited_cell(j);
        if (!allow_spells && cell->cost < cell->adjusted_cost)
            continue;
        mapCell = gpAdvManager->GetCell(*cell);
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
            other = gpGame->GetHero(mapCell->extraInfo);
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
        }
        if (point.value > 0 || (point.value == 0 && current_value < 0))
            destinations.push_back(point);
    }

    if (!protecting_town)
        check_holy_grail(current_hero, search_array, destinations,
                         friendlyDistances);
    delete[] friendlyDistances;
    return current_value;
}

DC_ADDRESS(0x033404, 0x450)
MAC_ADDRESS(0x0324d4, 0x5bc)
DC_LOC(3390, 97)
static void mark_strategic_map(
    hero* current_hero, long* strategic_map,
    std::vector<HeroDestination>& destinations)
{
    short i;
    searchArray currentSearchArray;
    HeroDestination point;
    NewmapCell* cell;
    pathCell* path_cell;
    long j;
    short top_x;
    short top_y;
    short stopX;
    short stopY;
    type_point pt;
    long value;
    int type;
    short nearbyCost;
    long level_size = MAP_WIDTH * MAP_HEIGHT;
    tagRECT rect;
    unsigned char was_trigger = 0;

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
                    path_cell = currentSearchArray.get_cell(pt, false);
                    if (path_cell->cost > nearbyCost)
                        nearbyCost = path_cell->cost;
                }
            }
        }

        j = currentSearchArray.get_visited_count();
        while (j--) {
            path_cell = currentSearchArray.get_visited_cell(j);
            if (path_cell->cost <= nearbyCost) {
                value = point.value;
            } else {
                value = point.value * 3 * 100
                    / (path_cell->cost + 300 - nearbyCost);
            }
            strategic_map[path_cell->x + path_cell->y * MAP_WIDTH
                          + path_cell->z * level_size]
                += value;
        }
    }
}

// Dreamcast line 3539 calls type_point::operator!= after
// FindAdjacentMonster. DC's monster and point locals both belong to function
// scope; currentPathCell is reused after the refund. DC3510 groups the three
// refund guards; its monster local is declared at 3531, after danger
// accumulation.
// Prices one candidate destination: a stop-on-trigger cell already revealed
// to this player (its shroud bit) refunds the final step (move_cost re-based to last_point's
// cost), the strategic map plus the path's barrier/danger fields give the
// base value, an adjacent monster other than the path's own adds its event
// value, and the hero's current path target scales the result by 1.5 (+20)
// where anything else is scaled by Random(1,25)+75 percent.
VA(0x0042f980, 0x2c9)
DC_ADDRESS(0x033854, 0x1f6)
MAC_ADDRESS(0x032a90, 0x454)  // anchor-callee unique (Random, FindAdjacentMonster)
DC_LOC(3498, 69)
static int net_value_of_location(hero* current_hero, HeroDestination& destination,
                       long* strategic_map, pathCell* path_cell,
                       searchArray* search_array)
{
    NewmapCell* cell;
    int type;
    long value;
    type_point point = destination;

    cell = gpAdvManager->GetCell(point);
    type = cell->type;
    if (cell->is_trigger && akAdvObjectTypeTraits[type].m_stopOnTrigger
        && (GetMapExtra(point) & giCurPlayerBit)) {
        point = path_cell->last_point;
        destination.move_cost -= path_cell->cost;
        // The refund changes the active path cell, not just its cost.
        path_cell = search_array->get_cell(point, false);
        destination.move_cost += path_cell->cost;
    }

    value = strategic_map[point.x
                          + (point.y + point.z * MAP_HEIGHT) * MAP_WIDTH]
        + path_cell->barrier_value;
    if (path_cell->danger_value <= -500000000 && value >= 5000000)
        path_cell->danger_value = -2500000;
    if (value >= -500000000)
        value += path_cell->danger_value;

    type_point monster;
    if (!akAdvObjectTypeTraits[type].m_stopOnTrigger
        && gpAdvManager->FindAdjacentMonster(destination, monster,
                                             destination)
        && path_cell->monster != monster
        && value >= -500000000)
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
        int factor = Random(1, 25) + 75;
        if (value <= 0)
            value = value * (100.0 / factor);
        else {
            value = value * factor / 100;
            if (value < 1)
                value = 1;
        }
    }
    return value;
}

DC_ADDRESS(0x033a4c, 0x2ac)
MAC_ADDRESS(0x032ee4, 0x414)
DC_LOC(3573, 62)
static void unblock_lith(hero* current_hero,
                        HeroDestination& destination,
                        long& best_distance)
{
    // Complete snapshots the underlying byte directly (`mov cl,[hero+6] /
    // mov [ebp+0x17],cl` at 0x42e3f0); `is_on_map()`'s bool facade
    // normalizes it through `setne` and cannot produce that pair. Same
    // later-revision spelling search.cpp:581 already carries.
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

    long direction;
    type_point point;
    pathCell* currentPathCell;
    long closest = 0;
    point.z = current_hero->mapZ;
    for (direction = 0; direction < MAP_DIRECTION_COUNT; ++direction) {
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

// Retail corroborates the full helper/statement skeleton and folds
// mark_strategic_map plus unblock_lith.
// Source facts kept here. Ordinary static helpers, the original
// game::get_cell call and searchArray's tagRECT assignment replace forced
// inlining and eight statement pins (four separate bounds assignments are
// lower; header and out-of-class aggregate assignments emit identical
// bytes). The bounds call the by-value int max/min wrappers with the map
// limit first, as DC 3437..3440 and 3458..3461 do (`?max@@YAHHH@Z`,
// `?min@@YAHHH@Z`, MAP_WIDTH in r4); retail stores the coordinate operand
// in the second argument's home.
// mark_strategic_map reads cell->type before GetMapExtra, and unblock_lith
// snapshots m_valid directly. unblock_lith's loop cell lookup is direct (DC
// 0x33bd6 calls NewfullMap::cell(x, y, z) with no inline scope, while line
// 3578 calls game::GetCell), and its direction loop calls the
// three-coordinate GetMapExtra, as DC unblock_lith block B15 does; the
// mark_strategic_map wrapper call stays (its three-coordinate form is lower).
// In net_value_of_location, DC line 3746 queries GetMapExtra(point) and
// divides a positive value by ten when the current
// player's visibility bit is absent; Complete omits that older penalty:
// retail's positive-value normalization arm and Mac 0x33854..0x3387c go
// directly from movement-cost division to the minimum value test (the
// audit's missing GetMapExtra here is a platform difference). The
// zero-count destination vector is the native fill constructor, not a
// default constructor (Mac 0x33328..0x3335c, DC constructor 0x38c3c).
// Retail and DC agree on the nearby tests: the best point is nearby when
// its path starts at the hero or its cell cost is within nearby_cost (DC
// 3708, no move-cost term); a candidate needs BOTH cell cost and move cost
// within it (DC 3728, retail `jg` twice at 0x42ea68); and both are cleared
// when the player has NO towns (DC 3711/3730 and retail 0x42e95a test the
// flag set, not clear). The trigger test reads the candidate's own cell
// (`mov eax,[ebx]` at 0x42ea12; DC 3725 loads the pathCell's x/y at +0),
// not last_point. The value block (DC 3736..3752) and the nearby/continue
// ladder (DC 3764..3782) keep DC's if/else shapes, which place retail's
// positive-value arm and both continue paths. unblock_lith assigns
// destination x, y and z separately (DC 3626..3628; retail 0x42e7ea..
// 0x42e847 merges each bitfield), not as one type_point copy; that also
// gives its wasOnMap byte retail's memory home and keeps the four
// obscure_cell tails distinct. With these the loop's game::get_cell expands
// inline as retail's does (with the last_point argument that site missed
// C2's remaining budget by two units).
// One function-scope `cell` serves the best point's lookup and every loop
// candidate: DC keeps both results in r13 (3706 and the get_cell before
// 3723). Separate bestCell/currentPathCell locals left the second word of
// `start` in EBX instead of retail's ECX, rotating the scratch registers of
// the start packing, the else branch and the loop head (97.59%); the shared
// variable gives retail's allocation and the exact body.
// Failed probes at 83.37%: non-static unblock_lith 64.63%, non-static
// mark_strategic_map 41.50%, mapCells after find_all_destinations 81.48%.
// Byte-flat: static or non-static find_all_destinations, bool wasOnMap /
// no_towns / isNearby, const wasOnMap, declaration swaps (start/destinations,
// cell before wasOnMap), and in unblock_lith a scope ending the initial
// cell before the direction loop.
// At 97.59% (before the shared cell): DC's statement order for the accept
// block (raw_value first, best_point copy fourth) adds a mismatch there;
// byte-flat were a function-scope candidateRaw, operand swaps of the start
// comparisons, `numTowns == 0`, DC's local order in mark_strategic_map and
// spellings of the get_cell argument (casts, explicit type_point copy).
// Flatter forms of the selection ladder (2026-12-06): an if/else-if chain
// 99.30%, a replacesBest(...) helper 83.31%, the nearby arm's two distance
// tests merged into one condition 97.63%; only the distant arm's else-if
// keeps the exact body.
VA(0x0042e0b0, 0xb6e)
DC_ADDRESS(0x033cf8, 0x46a)
MAC_ADDRESS(0x0332f8, 0x71c)  // anchor-caller move_hero + order bracket
DC_LOC(3645, 162)
int AI_choose_destination(hero* current_hero, long max_distance,
                        HeroDestination& best_point,
                        long& best_raw_value,
                        bool allow_spells,
                        bool explore_mode)
{
    std::vector<HeroDestination> destinations(0);
    HeroDestination point;
    long mapCells = MAP_WIDTH * MAP_HEIGHT * gpGame->GetNumMapLevels();
    long raw_value = find_all_destinations(current_hero, gpSearchArray,
                                           destinations, max_distance, false,
                                           allow_spells, explore_mode);
    long* strategicMap = new long[mapCells];
    memset(strategicMap, 0, mapCells * sizeof(long));
    mark_strategic_map(current_hero, strategicMap, destinations);

    short i;
    // Direct initialization: the copy-initialized spelling compiles to the
    // same SoD /Od body but gives the function eight fewer intermediate
    // bytes, which leaves the inliner enough budget to expand the loop's
    // type_point::operator== that the game calls.
    type_point start(current_hero->get_location());
    bool isNearby;
    long nearby_cost = current_hero->maxMobility * 21 / 100;
    long best_distance = 0x7fff;
    long value;
    long candidateRaw;
    bool no_towns = false;
    pathCell* cell;
    // Retail forms the player record from the global index here, not from
    // the cached pointer: 0x42e397 loads gpGame and reads
    // [eax + 8*edx + 0x20b0e] with edx = 45 * gNetLocalGamePos, i.e.
    // players[gNetLocalGamePos].numTowns at the 360-byte stride.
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
            raw_value = best_raw_value * 100 / best_point.move_cost;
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
        isNearby = false;
        if (cell->last_point == start
            && gpGame->get_cell(*cell)->is_trigger) {
            isNearby = true;
        }
        if (cell->cost <= nearby_cost
            && point.move_cost <= nearby_cost)
            isNearby = true;
        if (cell->adjusted_cost > cell->cost || no_towns)
            isNearby = false;

        candidateRaw = net_value_of_location(
            current_hero, point, strategicMap, cell, gpSearchArray);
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
        raw_value = value;
        best_raw_value = candidateRaw;
        best_point.is_nearby = isNearby;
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

// DC3815 calls IsVis/GetMoveShowIt;3819..3822 saves, enables, hides and
// restores the drawing flag. AttemptStep calls this ordinary static helper
// at DC3838 and inlines it.
DC_ADDRESS(0x034164, 0x90)
MAC_ADDRESS(0x033a78, 0x80)
DC_LOC(3813, 12)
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

VA(0x0042fc50, 0x285)
DC_ADDRESS(0x0341f4, 0x1ce)
MAC_ADDRESS(0x033af8, 0x300)
DC_LOC(3832, 71)
bool attempt_step(hero* current_hero, pathCell& path_cell,
                 bool bStandEnd, bool first_step)
{
    NewmapCell* cell;
    int bNoMove;
    int bFoughtBattle;
    type_point trigger_point;
    ConsiderHidingMouse(current_hero, path_cell.direction);

    trigger_point = path_cell;
    cell = gpGame->get_cell(trigger_point);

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

    cell = gpAdvManager->MoveHero(
        path_cell.direction, bStandEnd, trigger_point, &bNoMove, true,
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
        if (gpCurPlayer->currHero == -1)
            return false;
        if (cell->get_map_object() == HUT_OF_MAGI
            && cell->cell_is_trigger())
            AI_player[current_hero->playerOwner].clear_magus_hut_value();
        AI_set_hero_bonuses(current_hero);
    }

    return cell == NULL && bNoMove == 0 && bFoughtBattle == 0;
}

DC_ADDRESS(0x0343c4, 0x142)
DC_LOC(3910, 35)
static void build_path(hero* current_hero, searchArray* search_array,
                      std::vector<pathCell>& path,
                      HeroDestination& destination)
{
    const pathCell* currentPathCell;
    path.clear();
    gpSearchArray->BuildPath(current_hero, 99999);
    long i = gpSearchArray->get_path_steps();
    if (i == 0) {
        current_hero->currMobility = 0;
        return;
    }

    while (i-- > 0) {
        currentPathCell = gpSearchArray->get_step_cell(i);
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

DC_ADDRESS(0x034508, 0x126)
DC_LOC(3951, 42)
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

    long mobility = current_hero->currMobility;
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


// DC4145 copies the destination point to its own stack slot (sp+0x44),
// separate from start_point (sp+0x24); DC's local list is a lower bound.
// A named destination copy reproduces all 1217 retail bytes, including the
// EDX mana-cost argument after TeleportTo; passing the path cell's point
// directly leaves that argument in EAX. Keep the recorded DC local spellings.
DC_ADDRESS(0x034630, 0x44a)
DC_LOC(4000, 148)
static bool attempt_teleport(hero* current_hero,
                                     std::vector<pathCell>& path,
                                     long step)
{
    // E:\gamedcs\ai_player.cpp:4000: Dreamcast's local static.
    DATA(0x00660500) static long const_thresholds[6] = {
        1000, 150, 100, 75, 50, 25
    };
    bool targetIsManaSource;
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
    targetIsManaSource = targetType == MAGIC_WELL || targetType == MAGIC_SPRING;
    if (castsRemaining > 6)
        castsRemaining = 6;
    threshold = const_thresholds[castsRemaining - 1]
                * current_hero->maxMobility / 100;
    if (targetIsManaSource && castsRemaining > 1)
        threshold = 200;

    in_boat = (current_hero->flags & hero::HERO_FLAG_IN_BOAT) != 0;
    // Dreamcast decrements this index in get_location's call delay slot. Its
    // placement immediately before that call also reproduces retail VC6's
    // interleaved lifetime; moving it after the call falls to 96.3350%.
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

// An ordinary static helper: Mac AI_attempt_move calls its retained body
// twice (0x34b4c/0x34b58), which CodeWarrior does only for a non-inline
// function; VC6 still expands both sites (byte-flat against `inline`).
DC_ADDRESS(0x034a7c, 0x8c)
MAC_ADDRESS(0x034618, 0xbc)
DC_LOC(4155, 18)
static void check_gate_purchase(type_point point)
{
    long town_id = gpGame->GetTownId(point.x, point.y, point.z);
    if (town_id < 0)
        return;
    town* currentTown = gpGame->GetTown(town_id);
    if (currentTown->HasBuilding(EXTRA_1_ID, true))
        return;
    currentTown->buy_building(EXTRA_1_ID);
}

// Keep the philai.cpp declaration equal. The body lies after attempt_step and immediately before the Town.h COMDAT band.
// Residual (84.83%, 2026-09-01): the Dreamcast statement groups now recover
// the compound puzzle-guess test, both check_gate_purchase -> game::GetTown
// boundaries, the Complete-only can-stop map lookup and its fresh location
// temporary, and the unsigned vector-size loop exits. predict-inline is down
// to one backend divergence: candidate shares one operator-delete tail where
// retail emits two calls. The signed size casts are a measured negative
// control (84.18% and signed jge instead of retail/DC's unsigned jae/cmp-hi);
// flattening GetTown or NewfullMap::cell removes retained retail calls and the
// sixth point constructor. Preserve these positive source facts across the
// remaining VC6 tail-merging/register-allocation wall.
// LOCALISED 2026-09-06: the structural half of the residual is one
// cross-jump.  Retail gives the puzzle-guess early return its OWN inline
// vector teardown - `_Destroy` + `operator delete` + epilogue at
// 0x42fee0+0x11c..0x14f, reached by the ProcessSearch arm's `jmp` and the
// movePoints=0 arm's fall-through - so it carries THREE `ret 8`s against our
// two; we cross-jump both arms into the can-stop return's tail instead.
// That is the merged-return class (both predecessors are jumps) and the
// duplicate cannot be spelled, because the block IS a destructor.
// 98.83%: DC line 4234 is one town-portal statement subtracting the expert
// 200/300 ternary (retail's sbb select); both CFGs now have 81 blocks.
// 99.63%: the distance limit is three statements (size clamp, mobility
// clamp, 350 floor): retail copies the mobility clamp's result into
// max_distance's home before the floor compare, which the nested
// max(min(...), 350) of DC line 4207 (by-value min/max there) does not do
// through VC6's reference min/max. The rebuild arm resets step, total_cost
// and first_step in retail's store order.
// Residual: the total_cost/standEnd slot pair swaps (retail homes standEnd
// with the mobility temporary at -0x14 and total_cost with the 350 constant
// at -0x18), plus the inlined puzzle-guess comparison's register order
// (retail xors the returned location with the guess). Byte-flat:
// an unconverted m_cost argument to min, a function-scope standEnd,
// total_cost declared at its first store, after the path or last, standEnd
// declared first, either comparison's operands swapped in the first test
// (the second swapped is lower), a braced standEnd arm; an unsigned char
// standEnd is lower. total_cost = 0 before standEnd was 98.72%. 2026-12-05:
// release pointer and bound checks to cb 1147 (window 1140..1175) expand
// the final path destructor as retail does but reorder the tail: 84.80%.
// Not adopted.
// 2026-12-07 state oracle: real C2 is flat at 99.63 over root costs
// 1098..1142 (this body 1110) and falls to 86.40 from 1143, where the path
// destructor expands; no root cost gives retail's expansion alone.
VA(0x0042fee0, 0x6b8)
DC_ADDRESS(0x034b08, 0x4b0)
MAC_ADDRESS(0x0346d4, 0x938)  // anchor-caller move_hero + order bracket
OD_ADDRESS(0x461550, 0x626)
DC_LOC(4179, 135)
void AI_AttemptMove(hero* current_hero, HeroDestination& best_point,
                   long& best_raw_value, bool explore_mode)
{
    // Declarations in the /Od SoD 3.1 body's order (0x461550): path,
    // max_distance, step (it first holds the look-ahead index), the
    // trigger arm's cell, then first_step, standEnd and total_cost where
    // they are first set; destination is a copy made in the loop.
    std::vector<pathCell> path;
    long max_distance;
    long step;

    // Dreamcast line 4188 groups both comparisons and all four accessors in
    // one short-circuit statement; retail likewise constructs get_target's
    // temporary before the second get_location temporary.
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
        NewmapCell* cell = gpGame->get_cell(current_hero->get_location());
        gpAdvManager->DoAIEvent(cell, current_hero,
                                current_hero->get_location());
        return;
    }

    step = min(static_cast<long>(path.size()) - 1, 7);
    max_distance = min(path[step].cost, current_hero->currMobility);
    max_distance = max(max_distance, 350);
    // DC's lowered byte local is ambiguous; retail passes first_step and
    // standEnd straight to attempt_step's proven bool parameters.
    bool first_step = true;
    bool standEnd = false;
    long total_cost = 0;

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

        // Dreamcast retains attempt_teleport as a source-real static helper,
        // and Complete keeps the same out-of-line boundary at 0x00430ab0.
        if (attempt_teleport(current_hero, path, step))
            return;

        // Dreamcast nests both move-spell tests under braced flag tests
        // (lines 4246/4247 and 4254/4255 sit at scope depths 6 and 7). The
        // final path destructor still stays a call: retail expands it, which
        // needs a root cb of 1165..1188 against 1111 here (1097 before).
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

        if (step + 1 >= path.size())
            standEnd = true;
        else if (static_cast<long>(path[step + 1].cost) - total_cost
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

VA(0x00430610, 0x384)
MAC_ADDRESS(0x033df8, 0x1a8)
OD_ADDRESS(0x461d00, 0x1f1)
static void build_path(hero* current_hero, searchArray* search_array,
                      std::vector<pathCell>& path,
                      HeroDestination& destination);

VA(0x004309a0, 0x103)
MAC_ADDRESS(0x033fa0, 0x104)
static bool check_move_spell(hero* current_hero,
                                    std::vector<pathCell>& path,
                                    long step, SpellID spell,
                                    bool already_active);

// E:\gamedcs\ai_player.cpp:4000. The definition remains in the proven
// source order above AI_AttemptMove; this redeclaration records VC6's later
// retained emission slot.
VA(0x00430ab0, 0x4c1)
MAC_ADDRESS(0x0340a4, 0x574)  // caller/callee/body bridge
static bool attempt_teleport(hero* currentHero,
                                     std::vector<pathCell>& path,
                                     long step);

// Dreamcast proves two lexical artifact
// loops, with construction and valuation grouped in each statement, and the
// source helper remains real even though Complete inlines both calls below.
// The direct TArtifact construction preserves Dreamcast's proved field type.
// Replacing it with the compatibility artifact_from_int helper is the negative
// control: CFG stays 77/77 exact but the caller frame is four bytes short
// (99.97449%). The caller gates both recruit ids, so this helper has no
// source-false null guard.
// The /Od SoD 3.1 body (od 0x462ee0) declares the two loop indices ahead of
// total and gives each loop its own. One shared index is one value-numbered
// `index + 1` fewer in consider_hiring, where this body is expanded, and
// that count decides the operand order of its resource product.
DC_ADDRESS(0x035400, 0xbc)
MAC_ADDRESS(0x035864, 0xa8)
DC_LOC(4457, 13)
static long total_artifact_value(hero* candidate, long player_id)
{
    long i;
    long j;
    long total = 0;
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        type_artifact backpackArtifact(
            candidate->get_backpack(i).type);
        total += AI_get_value_of_artifact(backpackArtifact, player_id);
    }
    for (j = 0; j < kNumArtifactSlots + 1; ++j) {
        type_artifact equippedArtifact(
            candidate->get_artifact(TArtifactSlot(j)).type);
        total += AI_get_value_of_artifact(equippedArtifact, player_id);
    }
    return total;
}

// The Dreamcast roster marks both coordinate lookups static, and its
// AI_build_ship xrefs mark both calls inlined. Retail retains those two
// source-level passes: owned town docks first, then claimed map shipyards.
DC_ADDRESS(0x0357ec, 0x9c)
MAC_ADDRESS(0x035e34, 0x84)
DC_LOC(4565, 12)
static town* get_shipyard_town(const playerData* player, long x, long y,
                             long z)
{
    town* currentTown;
    for (long i = 0; i < player->numTowns; ++i) {
        currentTown = gpGame->GetTown(player->towns[i]);
        if (currentTown->boatX == x && currentTown->boatY == y
            && currentTown->mapZ == z)
            return currentTown;
    }
    return NULL;
}

DC_ADDRESS(0x035888, 0x86)
MAC_ADDRESS(0x035eb8, 0xc4)
DC_LOC(4583, 15)
static bool get_map_shipyard(const playerData* player, long x,
                                    long y, long z)
{
    NewmapCell* cell;
    for (unsigned long i = 0; i < player->shipyards.size(); ++i) {
        if (player->shipyards[i].z != z)
            continue;
        cell = gpGame->get_cell(player->shipyards[i]);
        if (cell->shipyard_info.boatX == x && cell->shipyard_info.boatY == y)
            return true;
    }
    return false;
}

VA(0x00430f80, 0x1d2)
DC_ADDRESS(0x035910, 0xfe)
MAC_ADDRESS(0x035f7c, 0x14c)  // MAC_ABSTRACTION_FROM(tokens1:ecd84a2fe231,100.0000): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
OD_ADDRESS(0x4627d0, 0x133)
DC_LOC(4607, 31)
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

VA(0x00431160, 0x1f3)
DC_ADDRESS(0x035a10, 0xb6)
MAC_ADDRESS(0x0360c8, 0x12c)  // MAC_ABSTRACTION_FROM(tokens1:43a2ba7d1807,51.3158): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
OD_ADDRESS(0x462ad0, 0x119)
DC_LOC(4643, 20)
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

VA(0x00431360, 0x463)
DC_ADDRESS(0x035ac8, 0x178)
MAC_ADDRESS(0x0361f4, 0x240)
DC_LOC(4670, 50)
bool type_AI_player::hire_heroes()
{
    // Dreamcast's local statics; retail .data holds them right behind
    // attempt_teleport's const_thresholds (0x660518 / 0x66052c).
    DATA(0x00660518) static long hero_limits[5] = { 2, 3, 4, 5, 6 };
    DATA(0x0066052c) static long global_limits[5] = { 8, 11, 14, 17, 20 };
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

    long heroId = player->recruits[0];
    long firstValue;
    long secondValue;
    if (heroId != -1) {
        first = gpGame->GetHero(heroId);
        firstValue = total_artifact_value(first, team);
    }
    heroId = player->recruits[1];
    if (heroId != -1) {
        second = gpGame->GetHero(heroId);
        secondValue = total_artifact_value(second, team);
    }

    // Retail bug: with the second recruit slot empty, secondValue is read
    // uninitialised; a stale value above firstValue skips the first hero.
    if (!first || secondValue > firstValue) {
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

// Local prototype, the events.cpp pattern: value_of_hiring's body follows
// consider_hiring below (retail 0x431bd0).
static long value_of_hiring(town* current_town, hero* candidate,
                          searchArray& search_array);

// The body is the /Od SoD 3.1 one (od 0x462fc0, byte-equal at /ZI): the
// scalars declared ahead of the player reference, one index for the slot
// and town loops, the troop count multiplied in place (Mac 0x35980 converts
// it in every unrolled iteration, so there is no double local), the town id
// and the tavern cost row named. With town.h's sized bitNumber declaration
// it is exact only in this form together with total_artifact_value's two
// indices; the earlier `double troops` local fitted the unsized state.
VA(0x00431800, 0x3c2)
DC_ADDRESS(0x0354bc, 0x32e)
MAC_ADDRESS(0x03590c, 0x528)  // MAC_ABSTRACTION_FROM(tokens1:a1e94b485a5a,25.3030): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
OD_ADDRESS(0x462fc0, 0x33d)
DC_LOC(4476, 83)
static bool consider_hiring(long player_id, hero* candidate)
{
    long total;
    long i;
    long j;
    long townId;
    town* currentTown;
    const int* creature_cost;
    TCreatureType type;
    playerData& player = gpGame->player[player_id];
    long base_value;
    long bestValue;
    town* bestTown;
    int* cost;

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

// value_of_hiring (1094 B static) grew to retail's 1611 B.
// Double anchor: consider_hiring calls it at 0x432bce with (town ECX,
// candidate EDX, &searchArray stacked) - the DC three-argument signature -
// and its own body calls AI_arrange_army at 0x431d9d (inside the expanded
// do_swap). Simulates hiring the candidate at this town: army and funds are
// staged on copies, the candidate is teleported onto the town square, and
// find_all_destinations prices what the new hero could reach - shared
// against every own hero whose cell the search touched.
// Raw NB11 places all thirteen named DC locals in the procedure scope and
// names the mutable town::get_army overload in the older Dreamcast build.
// Mac 0:0x35070 calls the retained mutable overload at 0:0x1b6fdc. Complete's
// normalized Windows target labels the shared ICF-folded body as const.
// Historical residual (99.95219%): all 56 blocks and 481 instructions agree; two
// stack-color classes differ. Retail uses {player_id,-0x14; i,-0x1c} where
// our CL swaps them (their later best-value/touched partners follow), and
// {-0x28 point temp; -0x20 monster_cell} where ours uses {-0x24;-0x28}.
// The guided why-reg sweep tried all 17 applicable mutations without a gain.
// Also rejected: declaration/initializer splits and hoists (byte-flat),
// separate and for-scoped destination indices (byte-flat), swapping the
// two hero-counter initializers (99.70), unifying all three indices (98.20),
// and block-scoping cell/monster_cell per loop (94.40).
// DC's local-procedure record proves static ownership and searchArray&;
// the sole Complete caller supplies its live search-array object. Keep the
// reference boundary; only find_all_destinations still requires its address.
// With the type_point-base HeroDestination (98.19%), the first loop's inline
// getCell(destination, 0) slices through an extra temporary that reshapes
// the hero loop's point store; a base-reference cast restores 99.95% but is
// codegen-only. DC line 4422 constructs the other hero's type_point
// directly (no get_location call, unlike AI_choose_destination); byte-flat.
// The cast on either getCell call alone gives the same 99.95. DC line 4373
// reads destination.value between the two cell lookups; a `long value`
// local there is byte-flat (98.19) and cancels the cast's gain. A named
// `type_point point = destination` or `const type_point& point` passed to
// both lookups also gives 99.95 and is cancelled the same way; Mac
// 0x35300/0x35370 reads both arguments from destination's own storage, so
// neither local is adopted.
// 2026-12-06 byte-flat (98.19): a separate, for-scoped or int destination
// counter, destination / monster_cell / i declared first, a named hero point,
// a long or short hero counter, either hero-counter order, and the player
// indexed by player_id or declared before it.
VA(0x00431bd0, 0x64b)
DC_ADDRESS(0x034fb8, 0x446)
MAC_ADDRESS(0x035070, 0x770)  // anchor-callee (consider_hiring 0x432bce + AI_arrange_army 0x431d9d)
OD_ADDRESS(0x4633d0, 0x67a)
DC_LOC(4320, 131)
static long value_of_hiring(town* current_town, hero* candidate,
                          searchArray& search_array)
{
    // Declarations and statements in the /Od SoD 3.1 body's order
    // (0x4633d0): the two saved arrays ahead of the purchaser; i, mapCell,
    // cell and monster_cell declared ahead of destination; one value local
    // for both loops; the best hero's value added to the total.
    short player_id = current_town->playerOwner;
    playerData* player = &gpGame->player[current_town->playerOwner];
    armyGroup hero_army = candidate->heroArmy;
    armyGroup town_army = current_town->get_army();
    int resources[NUM_RESOURCES];
    short population[TOWN_DWELLING_SLOTS];
    type_AI_creature_purchaser purchaser(player_id, current_town);

    candidate->playerOwner = static_cast<char>(player_id);
    candidate->turnExperienceToRVRatio = 0;
    memcpy(resources, player->resources, sizeof(resources));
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
    int i;
    NewmapCell* mapCell;
    pathCell* cell;
    pathCell* monster_cell;
    HeroDestination destination;
    long value;
    long totalValue = 0;
    for (i = 0; i < destinations.size(); ++i) {
        destination = destinations[i];
        cell = search_array.get_cell(destination, false);
        value = destination.value;
        mapCell = gpAdvManager->GetCell(destination);
        if (mapCell->type == HERO && mapCell->is_trigger
            && gpGame->GetHero(mapCell->extraInfo)->playerOwner == player_id) {
            cell->barrier_value = value;
            continue;
        }
        if (cell->barrier_value < 0
            && cell->monster.x < NO_MONSTER_COORDINATE) {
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

    long heroes_touched = 1;
    hero* other = NULL;
    long best_hero_value = 0;
    for (i = 0; i < player->numHeroes; ++i) {
        other = gpGame->GetHero(player->heroes[i]);
        if (other->mapZ != candidate->mapZ)
            continue;
        cell = search_array.get_cell(
            type_point(other->mapX, other->mapY, other->mapZ), false);

        if (cell->visited) {
            ++heroes_touched;
            value = cell->barrier_value;
            if (cell->monster.x < NO_MONSTER_COORDINATE) {
                monster_cell = search_array.get_cell(cell->monster, false);
                if (monster_cell->barrier_value < 0)
                    value += monster_cell->barrier_value;
            }
            if (value > best_hero_value)
                best_hero_value = value;
        }
    }
    totalValue += best_hero_value;

    candidate->playerOwner = -1;
    candidate->heroArmy = hero_army;
    memcpy(player->resources, resources, sizeof(resources));
    memcpy(current_town->population, population, sizeof(population));
    return totalValue / heroes_touched;
}

VA(0x00432220, 0x233)
DC_ADDRESS(0x035c40, 0x210)
MAC_ADDRESS(0x036434, 0x314)
DC_LOC(4728, 36)
long AI_value_of_observatory(type_point origin, long player_id, long range)
{
    type_point point;
    unsigned short bPlayerBit = static_cast<unsigned short>(1 << player_id);
    double distance = static_cast<double>(range) + 0.5;
    long value = 0;
    NewmapCell* cell;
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
            if (sqrt(static_cast<double>((point.y - origin.y)
                                        * (point.y - origin.y)
                                        + (point.x - origin.x)
                                          * (point.x - origin.x))) > distance)
                continue;
            // GetMapExtra(point), the by-value overload, changes this body.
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

// Dreamcast names the 144 vector rows and Complete's initializer passes this
// address, count and 16-byte stride to the vector-constructor iterator.
// Retail runs that initializer (0x432460) after AI_initializer's and emits
// it between AI_value_of_observatory and the artifact-effect classes: VC6 emits
// a dynamic initializer where its object is defined.
DATA(0x00692e18)
std::vector<type_artifact_effect*> const_artifact_effects[kNumArtifacts];

VA_COMPGEN(0x004324b0, 0x18, DEFAULT_CTOR_CLOSURE, type_artifact_effect)

VA_COMPGEN(0x004324d0, 0x23, SCALAR_DELETING_DTOR, type_artifact_effect)

// Native ai_player.cpp:5043 precedes the combat-derived constructor at
// 5073; Mac 0x36bfc likewise precedes 0x36cc0. Keep the ordinary base body
// visible before the derived constructors and their initialization caller.
// This source-order recovery is byte-flat.
DC_ADDRESS(0x0361c8, 0x2c)
MAC_ADDRESS(0x036bfc, 0xc)
DC_LOC(5043, 2)
type_artifact_effect::type_artifact_effect()
{
}

VA(0x00432500, 0x7)
DC_ADDRESS(0x0361f4, 0x20)
MAC_ADDRESS(0x036c08, 0x48)
OD_ADDRESS(0x464110, 0x1c)
DC_LOC(5050, 2)
type_artifact_effect::~type_artifact_effect()
{
}

// Complete keeps the DC artifact-effect class boundaries but expands these
// tiny construction helpers into initialize_artifact_effects. DC also proves
// the explicit type_artifact_effect default constructor (line 5043); spelling
// it here is byte-flat but preserves that real source/inliner boundary.
// Retail writes the concrete vtable before the member stores for scouting,
// school, antimagic, tome, income, and creature growth. Assigning those
// members in the constructor bodies reproduces that order. The recovered
// no-data necromancy base accounts for the two retained combat-base calls.
// Mac initialize_artifact_effects retains these ordinary constructors;
// VC6 still expands their calls in the Windows body. The two unpaired elixir
// and statue constructors remain inline: Mac retains their effect-base calls.
// Each constructor stands directly ahead of its class's get_value, as
// Dreamcast's lines (5057 ctor, 5065 get_value, 5073, 5081, 5090, ...) and
// the /Od SoD 3.1 game (0x464140..0x466620) have them. VC6 emits a vtable
// where the first constructor is compiled, so this order is retail's .rdata
// vtable order (scouting ahead of combat, 0x63b6b8/0x63b6c0).
DC_ADDRESS(0x036214, 0x44)
MAC_ADDRESS(0x036c50, 0x48)
DC_LOC(5057, 3)
type_scouting_artifact::type_scouting_artifact(long new_bonus)
{
    m_bonus = new_bonus;
}

VA(0x00432510, 0x24)
DC_ADDRESS(0x036258, 0x1c)
MAC_ADDRESS(0x036c98, 0x28)
OD_ADDRESS(0x464200, 0x2a)
DC_LOC(5065, 2)
long type_scouting_artifact::get_value(const hero* owner, bool, bool) const
{
    return owner->maxMobility * m_bonus / 100;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039f5c, 0x60, IMPLICIT_DTOR, type_scouting_artifact)

VA(0x00432540, 0x15)
DC_ADDRESS(0x036274, 0x44)
MAC_ADDRESS(0x036cc0, 0x48)
OD_ADDRESS(0x464240, 0x32)
DC_LOC(5073, 3)
type_combat_artifact::type_combat_artifact(long new_bonus)
{
    m_bonus = new_bonus;
}

VA(0x00432560, 0x32)
DC_ADDRESS(0x0362b8, 0x26)
MAC_ADDRESS(0x036d08, 0x50)
OD_ADDRESS(0x464300, 0x32)
DC_LOC(5081, 2)
long type_combat_artifact::get_value(const hero* owner, bool, bool) const
{
    return owner->heroArmy.get_AI_value() * m_bonus / 100;
}

DC_ADDRESS(0x0362e0, 0x40)
MAC_ADDRESS(0x036d58, 0x38)
DC_LOC(5090, 2)
type_might_artifact::type_might_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

VA(0x004325a0, 0x40)
DC_ADDRESS(0x036320, 0x2e)
MAC_ADDRESS(0x036df0, 0x60)
OD_ADDRESS(0x464400, 0x42)
DC_LOC(5098, 3)
long type_might_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->heroArmy.get_AI_value() * m_bonus / 40;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x0381cc, 0x6c, IMPLICIT_DTOR, type_might_artifact)

DC_ADDRESS(0x036350, 0x40)
MAC_ADDRESS(0x036e50, 0x38)
DC_LOC(5109, 2)
type_power_artifact::type_power_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

VA(0x004325e0, 0x21)
DC_ADDRESS(0x036390, 0x24)
MAC_ADDRESS(0x036e88, 0x20)
DC_LOC(5116, 3)
long type_power_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->get_value_of_power() * m_bonus;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x037478, 0x6c, IMPLICIT_DTOR, type_power_artifact)

DC_ADDRESS(0x0363b4, 0x3c)
MAC_ADDRESS(0x036ea8, 0x38)
DC_LOC(5127, 2)
type_knowledge_artifact::type_knowledge_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

VA(0x00432610, 0x21)
DC_ADDRESS(0x0363f0, 0x24)
MAC_ADDRESS(0x036ee0, 0x20)
DC_LOC(5134, 3)
long type_knowledge_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->get_value_of_knowledge() * m_bonus;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039ef0, 0x6c, IMPLICIT_DTOR, type_knowledge_artifact)

MAC_ADDRESS(0x036f00, 0x38)
type_base_necromancy_artifact::type_base_necromancy_artifact(
    long newBonus)
    : type_combat_artifact(newBonus)
{
}

// Mac retains this evaluator as a base-class call from both necromancy
// artifacts; inlined in their getValue bodies.
MAC_ADDRESS(0x036f38, 0xfc)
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
    return effect * owner->heroArmy.get_AI_value() / 250;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x03706c, 0x6c, IMPLICIT_DTOR, type_base_necromancy_artifact)

DC_ADDRESS(0x036414, 0x3c)
MAC_ADDRESS(0x037034, 0x38)
DC_LOC(5145, 2)
type_necromancy_artifact::type_necromancy_artifact(long new_bonus)
    : type_base_necromancy_artifact(new_bonus)
{
}

// DC's older body contains the calculation directly; its std::min call
// corroborates the shared evaluator's minimum operation.
VA(0x00432640, 0x97)
DC_ADDRESS(0x036450, 0x8a)
MAC_ADDRESS(0x0370d8, 0x34)  // artifact get_value cluster order-map + get_AI_value
OD_ADDRESS(0x464920, 0x3b)
DC_LOC(5152, 20)
long type_necromancy_artifact::get_value(const hero* owner, bool equipped, bool __formal) const
{
    if (owner->SSLevel[eSecSkillNecromancy] == 0)
        return 0;
    return type_base_necromancy_artifact::get_value(owner, equipped, __formal);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039e78, 0x78, IMPLICIT_DTOR, type_necromancy_artifact)

DC_ADDRESS(0x0364dc, 0x50)
MAC_ADDRESS(0x03710c, 0x38)
DC_LOC(5182, 2)
type_movement_artifact::type_movement_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

VA(0x004326e0, 0x38)
DC_ADDRESS(0x03652c, 0x2a)
MAC_ADDRESS(0x037144, 0x54)
OD_ADDRESS(0x464a30, 0x37)
DC_LOC(5189, 2)
long type_movement_artifact::get_value(const hero* owner, bool, bool) const
{
    return (owner->heroArmy.get_AI_value() + 2500) * m_bonus / 100;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039e0c, 0x6c, IMPLICIT_DTOR, type_movement_artifact)

DC_ADDRESS(0x036558, 0x44)
MAC_ADDRESS(0x037198, 0x38)
DC_LOC(5198, 2)
type_spellcaster_artifact::type_spellcaster_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

VA(0x00432720, 0x54)
DC_ADDRESS(0x03659c, 0x46)
MAC_ADDRESS(0x0371d0, 0x78)
OD_ADDRESS(0x464b40, 0x54)
DC_LOC(5205, 5)
long type_spellcaster_artifact::get_value(const hero* owner, bool, bool) const
{
    if (owner->get_value_of_power() == 0)
        return 0;
    if (owner->SSLevel[eSecSkillWisdom] == 0)
        return 0;
    return owner->heroArmy.get_AI_value() * m_bonus / 100;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039da0, 0x6c, IMPLICIT_DTOR, type_spellcaster_artifact)

// The morale/luck effects weight AI_value_of_morale/AI_value_of_luck (fastcall
// free functions defined in philai.cpp, declared there and in ai_tactical.h)
// by the hero's whole-army value. Declared locally here, as philai.cpp does,
// to avoid pulling ai_tactical.h into this TU.
double AI_value_of_morale(long morale, long change);
double AI_value_of_luck(long luck, long change);

DC_ADDRESS(0x0365e4, 0x48)
MAC_ADDRESS(0x037248, 0x38)
DC_LOC(5219, 2)
type_morale_artifact::type_morale_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

VA(0x00432780, 0x68)
DC_ADDRESS(0x03662c, 0xaa)
MAC_ADDRESS(0x037280, 0xc4)
DC_LOC(5226, 10)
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039d34, 0x6c, IMPLICIT_DTOR, type_morale_artifact)

DC_ADDRESS(0x0366d8, 0x48)
MAC_ADDRESS(0x037344, 0x38)
DC_LOC(5243, 2)
type_luck_artifact::type_luck_artifact(long new_bonus)
    : type_combat_artifact(new_bonus)
{
}

VA(0x004327f0, 0x68)
DC_ADDRESS(0x036720, 0xaa)
MAC_ADDRESS(0x03737c, 0xc4)
DC_LOC(5250, 10)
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039cc8, 0x6c, IMPLICIT_DTOR, type_luck_artifact)

DC_ADDRESS(0x0367cc, 0x48)
MAC_ADDRESS(0x037440, 0x38)
DC_LOC(5267, 2)
type_duration_artifact::type_duration_artifact(long new_bonus)
    : type_power_artifact(new_bonus)
{
}

VA(0x00432860, 0x21)
DC_ADDRESS(0x036814, 0x24)
MAC_ADDRESS(0x0374e4, 0x20)
DC_LOC(5274, 3)
long type_duration_artifact::get_value(const hero* owner, bool, bool exact) const
{
    if (exact)
        return 0;
    return owner->get_value_of_duration() * m_bonus;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039c50, 0x78, IMPLICIT_DTOR, type_duration_artifact)

DC_ADDRESS(0x036838, 0x44)
MAC_ADDRESS(0x037504, 0x4c)
DC_LOC(5285, 3)
type_school_artifact::type_school_artifact(TSpellSchool new_school,
                                           long new_bonus)
    : type_power_artifact(new_bonus)
{
    m_school = new_school;
}

VA(0x00432890, 0x1b2)
DC_ADDRESS(0x03687c, 0x160)
MAC_ADDRESS(0x037550, 0x1e4)
DC_LOC(5293, 48)
long type_school_artifact::get_value(const hero* owner, bool equipped,
                                    bool exact) const
{
    if (exact)
        return 0;

    type_spellvalue caster(owner);
    if (!caster.can_cast_spells())
        return 0;

    SpellID spell;
    long value;
    long change;
    long power = owner->GetPrimarySkill(ePriSkillPower);
    long base_value;
    long best_value = 0;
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039bd8, 0x78, IMPLICIT_DTOR, type_school_artifact)

DC_ADDRESS(0x0369dc, 0x40)
MAC_ADDRESS(0x037734, 0x48)
DC_LOC(5347, 3)
type_antimagic_artifact::type_antimagic_artifact(long _max_level)
{
    m_maxLevel = _max_level;
}

VA(0x00432a50, 0xc3)
DC_ADDRESS(0x036a1c, 0x98)
MAC_ADDRESS(0x03777c, 0x110)
DC_LOC(5355, 16)
long type_antimagic_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    long value;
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039b78, 0x60, IMPLICIT_DTOR, type_antimagic_artifact)

DC_ADDRESS(0x036ab4, 0x48)
MAC_ADDRESS(0x03788c, 0x38)
DC_LOC(5380, 2)
type_antimorale_artifact::type_antimorale_artifact()
{
}

VA(0x00432b20, 0x78)
DC_ADDRESS(0x036afc, 0x142)
MAC_ADDRESS(0x0378c4, 0xe4)
DC_LOC(5387, 13)
long type_antimorale_artifact::get_value(const hero* owner, bool, bool exact) const
{
    long army = owner->heroArmy.get_AI_value();
    long result = static_cast<long>(army * AI_value_of_morale(0, 2));
    if (exact)
        return result;
    int morale = owner->GetMorale(NULL, false, true);
    if (morale > 0)
        result = static_cast<long>(result + army * AI_value_of_morale(morale, -morale));
    return result;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039b18, 0x60, IMPLICIT_DTOR, type_antimorale_artifact)

DC_ADDRESS(0x036c40, 0x50)
MAC_ADDRESS(0x0379a8, 0x38)
DC_LOC(5406, 2)
type_antiluck_artifact::type_antiluck_artifact()
{
}

VA(0x00432ba0, 0x78)
DC_ADDRESS(0x036c90, 0x142)
MAC_ADDRESS(0x0379e0, 0xe4)
DC_LOC(5413, 13)
long type_antiluck_artifact::get_value(const hero* owner, bool equipped, bool exact) const
{
    long army = owner->heroArmy.get_AI_value();
    long result = static_cast<long>(army * AI_value_of_luck(0, 2));
    if (exact)
        return result;
    int luck = owner->GetLuck(NULL, false, true);
    if (luck > 0)
        result = static_cast<long>(result + army * AI_value_of_luck(luck, -luck));
    return result;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039ab8, 0x60, IMPLICIT_DTOR, type_antiluck_artifact)

DC_ADDRESS(0x036dd4, 0x54)
MAC_ADDRESS(0x037ac4, 0x4c)
DC_LOC(5433, 3)
type_tome_artifact::type_tome_artifact(TSpellSchool new_school)
    : type_combat_artifact(0)
{
    m_school = new_school;
}

VA(0x00432c20, 0xf5)
DC_ADDRESS(0x036e28, 0xbe)
MAC_ADDRESS(0x037b10, 0x130)
OD_ADDRESS(0x4658b0, 0x145)
DC_LOC(5441, 30)
long type_tome_artifact::get_value(const hero* owner, bool equipped,
                                  bool exact) const
{
    if (exact)
        return 0;

    type_spellvalue caster(owner);
    if (!caster.can_cast_spells())
        return 0;

    SpellID spell;
    long value;
    long best_value = 0;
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039a4c, 0x6c, IMPLICIT_DTOR, type_tome_artifact)

DC_ADDRESS(0x036ee8, 0x6c)
MAC_ADDRESS(0x037c40, 0x58)
DC_LOC(5477, 4)
type_income_artifact::type_income_artifact(
    long new_amount, EGameResource new_resource)
{
    m_amount = new_amount;
    m_resource = new_resource;
}

VA(0x00432d20, 0x49)
DC_ADDRESS(0x036f54, 0x96)
MAC_ADDRESS(0x037c98, 0x64)
DC_LOC(5486, 2)
long type_income_artifact::get_value(const hero* owner, bool,
                                    bool) const
{
    return static_cast<long>(
        AI_player[owner->playerOwner].get_resource_value(m_resource)
        * m_amount * 3.0);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x0399ec, 0x60, IMPLICIT_DTOR, type_income_artifact)

DC_ADDRESS(0x036fec, 0x60)
MAC_ADDRESS(0x037cfc, 0x58)
DC_LOC(5495, 4)
type_creature_growth_artifact::type_creature_growth_artifact(
    long new_level, long new_bonus)
{
    m_level = new_level;
    m_bonus = new_bonus;
}

VA(0x00432d70, 0x219)
DC_ADDRESS(0x03704c, 0x148)
MAC_ADDRESS(0x037d54, 0x278)  // MAC_ABSTRACTION_FROM(tokens1:948ededbbe52,51.5823): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
DC_LOC(5505, 45)
long type_creature_growth_artifact::get_value(const hero* owner,
                                             bool equipped,
                                             bool exact) const
{
    int playerId = owner->playerOwner;
    int townIndex;
    int dwelling;
    long value = 0;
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
            dwelling += TOWN_DWELLING_COUNT;
        creature = gDwellingType[currentTown->townType][dwelling];
        return akCreatureTypeTraits[creature].AI_value * m_bonus;
    }

    for (townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (!currentTown->HasBuilding(DWELLING_0_ID + m_level, true))
            continue;
        dwelling = m_level;
        if (currentTown->HasBuilding(DWELLING_0_UPG_ID + m_level, true))
            dwelling += TOWN_DWELLING_COUNT;
        creature = gDwellingType[currentTown->townType][dwelling];
        value = max(
            value, akCreatureTypeTraits[creature].AI_value * m_bonus);
    }
    return value;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x03998c, 0x60, IMPLICIT_DTOR, type_creature_growth_artifact)

MAC_ADDRESS(0x037fcc, 0x48)
type_spell_artifact::type_spell_artifact(SpellID newSpell)
    : m_spell(newSpell)
{
}

// Complete extends initialize_artifact_effects from DC's effect kinds 0..17
// to 0..23; the six new kinds construct these concrete effects, each with
// the shared deleting destructor at slot 0 and its getValue at slot 1.
// Class names are provisional semantic names.
VA(0x00432f90, 0xe4)
MAC_ADDRESS(0x038014, 0xd4)  // vtable-slot 0x63b750 + get_raw_spell_value, retail-only
OD_ADDRESS(0x465ff0, 0xf1)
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
    return caster.get_raw_spell_value(m_spell);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x03992c, 0x60, IMPLICIT_DTOR, type_spell_artifact)

VA_COMPGEN(0x00433080, 0x21, SCALAR_DELETING_DTOR, type_combat_artifact)
MAC_COMPGEN_ADDRESS(0x036d90, 0x60, SCALAR_DELETING_DTOR, type_combat_artifact)

MAC_ADDRESS(0x0380e8, 0x38)
type_shooter_bonus_artifact::type_shooter_bonus_artifact(long newBonus)
    : type_combat_artifact(newBonus)
{
}

VA(0x004330b0, 0x73)
MAC_ADDRESS(0x038120, 0x70)
OD_ADDRESS(0x4661e0, 0x9d)
long type_shooter_bonus_artifact::get_value(const hero* owner, bool, bool) const
{
    long total = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType type = owner->heroArmy.armies[i];
        if (type != eCreatureNone
            && (akCreatureTypeTraits[type].attributes & creatureShootingArmy))
            total += akCreatureTypeTraits[type].AI_value * owner->heroArmy.numTroops[i];
    }
    return total * m_bonus / 100;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x0398c0, 0x6c, IMPLICIT_DTOR, type_shooter_bonus_artifact)

MAC_ADDRESS(0x038190, 0x3c)
type_angelic_alliance_artifact::type_angelic_alliance_artifact()
    : type_might_artifact(8)
{
}

// The alignment tests index the copy: the /Od SoD 3.1 body (0x466370) calls
// bitset<9>'s non-const operator[] and the reference's bool conversion, and
// retail emits bitset<9>::_Xran a batch round behind bitset<144>'s (0x434ad0).
VA(0x00433130, 0x26f)
MAC_ADDRESS(0x038238, 0x26c)
long type_angelic_alliance_artifact::get_value(
    const hero* owner, bool equipped, bool exact) const
{
    std::bitset<kNumTownTypes> alliedAlignments = getAllianceAlignmentSet();
    int playerId = owner->playerOwner;
    playerData* player = &gpGame->player[playerId];
    long total = 0;

    for (int heroIndex = 0; heroIndex < player->numHeroes; ++heroIndex) {
        hero* currentHero = gpGame->GetHero(player->heroes[heroIndex]);
        for (int heroSlot = 0;
             heroSlot < armyGroup::ARMY_GROUP_SLOT_COUNT;
             ++heroSlot) {
            TCreatureType creature = currentHero->heroArmy.armies[heroSlot];
            if (creature == eCreatureNone)
                continue;
            int alignment = gpGame->getAlignment(creature);
            if (alignment == -1 || !alliedAlignments[alignment])
                continue;
            total += akCreatureTypeTraits[creature].AI_value
                     * currentHero->heroArmy.numTroops[heroSlot];
        }
    }

    for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        const town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        const armyGroup& townArmy = currentTown->get_army();
        for (int townSlot = 0;
             townSlot < armyGroup::ARMY_GROUP_SLOT_COUNT;
             ++townSlot) {
            TCreatureType creature = townArmy.armies[townSlot];
            if (creature == eCreatureNone)
                continue;
            int alignment = gpGame->getAlignment(creature);
            if (alignment == -1 || !alliedAlignments[alignment])
                continue;
            total += akCreatureTypeTraits[creature].AI_value
                     * townArmy.numTroops[townSlot];
        }
    }

    return total * 5 / 100
        + type_might_artifact::get_value(owner, equipped, exact);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039848, 0x78, IMPLICIT_DTOR, type_angelic_alliance_artifact)

MAC_ADDRESS(0x0384a4, 0x3c)
type_undead_king_cloak_artifact::type_undead_king_cloak_artifact()
    : type_base_necromancy_artifact(30)
{
}

// Mac calls the shared base evaluator twice, once for each mastery path.
VA(0x004333a0, 0x174)
MAC_ADDRESS(0x0384e0, 0x104)  // vtable slot 0x63b768, Mac 0:0x384e0
long type_undead_king_cloak_artifact::get_value(const hero* owner,
                                               bool equipped,
                                               bool exact) const
{
    if (owner->SSLevel[eSecSkillNecromancy] == eMasteryNone)
        return type_base_necromancy_artifact::get_value(
            owner, equipped, exact);

    TCreatureType creature;
    switch (owner->SSLevel[eSecSkillNecromancy]) {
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

    float skeletonValue = akCreatureTypeTraits[eCreatureSkeleton].AI_value;
    float creatureValue = akCreatureTypeTraits[creature].AI_value;
    float multiplier = (creatureValue - skeletonValue) / skeletonValue;
    return static_cast<long>(type_base_necromancy_artifact::get_value(
                                 owner, equipped, exact)
                             * multiplier);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x0397d0, 0x78, IMPLICIT_DTOR, type_undead_king_cloak_artifact)

VA(0x00433520, 0x5a)
MAC_ADDRESS(0x0385e4, 0x58)
OD_ADDRESS(0x4667e0, 0x95)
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039770, 0x60, IMPLICIT_DTOR, type_elixir_of_life_artifact)

VA(0x00433580, 0x13a)
MAC_ADDRESS(0x03863c, 0x160)
long type_statue_of_legion_artifact::get_value(
    const hero* owner, bool, bool) const
{
    long total = 0;
    int playerId = owner->playerOwner;
    playerData* player = &gpGame->player[playerId];
    for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        const town* currentTown =
            gpGame->GetTown(player->towns[townIndex]);
        for (int dwelling = 0; dwelling < TOWN_DWELLING_COUNT; ++dwelling) {
            if (!currentTown->HasBuilding(DWELLING_0_ID + dwelling, true))
                continue;

            int dwellingSlot = dwelling;
            if (currentTown->HasBuilding(DWELLING_0_UPG_ID + dwelling, true))
                dwellingSlot += TOWN_DWELLING_COUNT;
            TCreatureType creature = gDwellingType[currentTown->townType][dwellingSlot];
            long growth = akCreatureTypeTraits[creature].growthRate;
            growth += currentTown->get_castle_growth_bonus(creature);
            total += akCreatureTypeTraits[creature].AI_value * growth / 2;
        }
    }
    return total;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x039710, 0x60, IMPLICIT_DTOR, type_statue_of_legion_artifact)

// The contiguous 1..6 jump table separates the scroll and three war-machine
// appraisals from the ordinary effect-vector path; Dreamcast independently
// names the function, its four parameters and const_artifact_effects. The
// effects row and the component bitset are ordinary references. DC line
// 5578 calls hero::get_secondary_skill(20), and DC line 5620 calls the
// by-value max(int,int).
VA(0x004336c0, 0x320)
DC_ADDRESS(0x037194, 0x2d0)
MAC_ADDRESS(0x03879c, 0x428)  // anchor-callee unique (hero::GetFirstAidFactor)
DC_LOC(5557, 80)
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
            owner, H3_ENUM_DECODE(SpellID, artifact.spell));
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

VA(0x004339e0, 0xb8)
DC_ADDRESS(0x037464, 0xae)
MAC_ADDRESS(0x038bc4, 0x130)
DC_LOC(5643, 35)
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

VA(0x00433aa0, 0x9e)
DC_ADDRESS(0x037514, 0x72)
MAC_ADDRESS(0x038cf4, 0xc4)
OD_ADDRESS(0x467090, 0xa4)
DC_LOC(5684, 18)
long AI_get_value_of_artifact(const type_artifact& artifact, long player_id)
{
    if (artifact.type == eArtifactNone)
        return 0;
    playerData* player = &gpGame->player[player_id];
    int i;
    hero* currentHero;
    long value;
    long best = 10;
    for (i = 0; i < player->numHeroes; ++i) {
        currentHero = gpGame->GetHero(player->heroes[i]);
        value = AI_get_equip_value(artifact, currentHero, false);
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

VA(0x00433b40, 0x6d)
DC_ADDRESS(0x037a58, 0x74)
MAC_ADDRESS(0x039344, 0xb8)
OD_ADDRESS(0x467160, 0x9e)
DC_LOC(5940, 21)
void AI_equip_artifacts(hero* our_hero)
{
    long base_value = remove_negative_artifacts(our_hero);
    type_artifact artifact;
    int backpackSlot = our_hero->get_last_backpack_index() + 1;
    while (backpackSlot-- > 0) {
        artifact = our_hero->get_backpack(backpackSlot);
        if (artifact.type == eArtifactNone)
            continue;
        if (add_artifact(our_hero, artifact, base_value, NULL, 19, NULL, 0))
            our_hero->remove_backpack_artifact(backpackSlot);
    }
}

// DC 0x377f0, 0x37898 and 0x37acc call the TArtifact(-1) constructor for
// these artifact locals.
VA(0x00433bb0, 0xad)
DC_ADDRESS(0x0377f0, 0xa8)
MAC_ADDRESS(0x038ffc, 0x100)
DC_LOC(5792, 33)
static long remove_negative_artifacts(hero* our_hero)
{
    int slot;
    type_artifact artifact(eArtifactNone);
    long value;
    long bestValue = get_full_value(our_hero);
    if (our_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        return bestValue;

    // Quirk: this scan, add_artifact's and AI_swap_artifacts' stop at the
    // spellbook, so Complete's fifth misc slot (after it) is never considered.
    for (slot = 0; slot < eArtifactSlotSpellbook; ++slot) {
        artifact = our_hero->get_artifact(TArtifactSlot(slot));
        if (artifact.type == eArtifactNone)
            continue;
        our_hero->remove_artifact(TArtifactSlot(slot));
        value = get_full_value(our_hero);
        if (value <= bestValue) {
            our_hero->equip_artifact(artifact, slot);
        } else {
            our_hero->add_to_backpack(artifact, -1);
            bestValue = value;
            if (our_hero->get_number_in_backpack(true)
                >= HERO_BACKPACK_CAPACITY)
                return bestValue;
        }
    }
    return bestValue;
}

VA(0x00433c60, 0x1b3)
DC_ADDRESS(0x037588, 0x266)
MAC_ADDRESS(0x038db8, 0x244)
DC_LOC(5708, 42)
static long get_full_value(const hero* our_hero)
{
    type_spellvalue caster(our_hero);
    long value = 0;
    long morale;
    long luck;
    int i;
    TCreatureType creature;
    unsigned char hasAlliance;
    int slot;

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
            i, our_hero, NULL, -1, hasAlliance, true);
        luck = our_hero->heroArmy.GetArmyLuck(
            i, our_hero, NULL, -1, true);
        value += akCreatureTypeTraits[creature].AI_value
                 * our_hero->heroArmy.numTroops[i]
                 * (AI_value_of_morale(0, morale) + 1.0)
                 * (AI_value_of_luck(0, luck) + 1.0);
    }

    value = static_cast<long>(
        value * our_hero->get_combat_value_modifier());
    value += caster.get_best_spell_value(
        SPELL_FLAG_AI_CLASS_MASK ^ SPELL_FLAG_AI_SPECIAL);
    value += caster.get_best_spell_value(SPELL_FLAG_AI_SPECIAL);

    // DC 0x37758 constructs this artifact with -1 before the slot loop; its
    // initial value is dead, but the source lifetime spans the loop.
    type_artifact artifact(eArtifactNone);
    for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
        artifact = our_hero->get_artifact(TArtifactSlot(slot));
        if (artifact.type != eArtifactNone)
            value += AI_get_value_of_artifact(artifact, our_hero, true, true);
    }
    return value;
}

VA(0x00433e20, 0x1bf)
DC_ADDRESS(0x037898, 0x1c0)
MAC_ADDRESS(0x0390fc, 0x248)
DC_LOC(5835, 98)
static bool add_artifact(hero* our_hero, type_artifact artifact,
                                 long& base_value, hero* source_hero,
                                 long source_slot, long* source_value,
                                 long best_change)
{
    if (our_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        return false;

    type_artifact old_artifact(eArtifactNone);
    int slot;
    int bestSlot = THeroScreenWindow::ARTIFACT_SLOT_COUNT;
    long best_value;
    long newValue;
    long newSourceValue = 0;
    long value;
    long best_source_value;
    bool is_swap;
    bool best_is_swap;

    for (slot = 0; slot < eArtifactSlotSpellbook; ++slot) {
        if (!our_hero->canReplaceArtifactInSlot(artifact.type, slot))
            continue;

        old_artifact = our_hero->get_artifact(TArtifactSlot(slot));
        is_swap = false;
        value = 0;
        if (source_value)
            newSourceValue = *source_value;

        if (old_artifact.type != eArtifactNone) {
            our_hero->remove_artifact(TArtifactSlot(slot));
            if (source_hero &&
                source_hero->canReplaceArtifactInSlot(old_artifact.type,
                                             source_slot)) {
                source_hero->equip_artifact(old_artifact, source_slot);
                newSourceValue = get_full_value(source_hero);
                if (newSourceValue > *source_value) {
                    is_swap = true;
                    value += newSourceValue - *source_value;
                }
                source_hero->remove_artifact(TArtifactSlot(source_slot));
            }
        }

        our_hero->equip_artifact(artifact, slot);
        newValue = get_full_value(our_hero);
        value += newValue - base_value;
        our_hero->remove_artifact(TArtifactSlot(slot));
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
        our_hero->remove_artifact(TArtifactSlot(bestSlot));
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

VA(0x00433fe0, 0xf5)
DC_ADDRESS(0x037acc, 0xee)
MAC_ADDRESS(0x0393fc, 0x164)
DC_LOC(5967, 41)
void AI_swap_artifacts(hero* source, hero* dest)
{
    long sourceValue;
    long dest_value;
    int slot;
    type_artifact artifact(eArtifactNone);
    long new_source_value;
    int backpackSlot;

    sourceValue = remove_negative_artifacts(source);
    dest_value = remove_negative_artifacts(dest);
    for (slot = 0; slot < eArtifactSlotSpellbook; ++slot) {
        artifact = source->get_artifact(TArtifactSlot(slot));
        if (artifact.type == eArtifactNone)
            continue;
        source->remove_artifact(TArtifactSlot(slot));
        new_source_value = get_full_value(source);
        if (add_artifact(dest, artifact, dest_value, source, slot,
                         &new_source_value,
                         sourceValue - new_source_value))
            sourceValue = new_source_value;
        else
            source->equip_artifact(artifact, -1);
    }

    backpackSlot = source->get_last_backpack_index() + 1;
    while (backpackSlot-- > 0) {
        artifact = source->get_backpack(backpackSlot);
        if (artifact.type == eArtifactNone)
            continue;
        if (add_artifact(dest, artifact, dest_value, NULL, 19, NULL, 0))
            source->remove_backpack_artifact(backpackSlot);
    }
}

inline type_elixir_of_life_artifact::type_elixir_of_life_artifact()
{
}

inline type_statue_of_legion_artifact::type_statue_of_legion_artifact()
{
}

static void initialize_artifact_effects();

// DC6014/6034/6039/6087..6090 and retail startup0x428070 prove the two
// zero-fills and sentinel-table loops. Table contents come from the pinned
// retail .data allocations0x660540/0x6605d8; bounds232 are the retail clear
// extents. Retail bug: the one-use loop marks successive indices 0..36,
// not the listed object types, as both images do.
// The startup dispatcher is already admitted as cinit79; this constructor
// has no separately claimed retained retail body.
DC_ADDRESS(0x037bbc, 0x7a)
DC_LOC(6012, 80)
type_AI_initializer::type_AI_initializer()
{
    DATA(0x00660540)
    static TAdventureObjectType const_one_use_events[] = {
        ARTIFACT, BLACK_BOX, BORDER_GUARD, BORDER_TENT, CAMPFIRE,
        CARTOGRAPHER, CREATURE_BANK, DEAD_GUY, DERELICT_SHIP, FLOTSAM,
        HUT_OF_MAGI, LEAN_TO, LIGHTHOUSE, MAGIC_SPRING, MINE, MONSTER,
        MYSTICAL_GARDEN, OBELISK, OBSERVATORY, OCEAN_BOTTLE, PILLAR_OF_FIRE,
        PRISON, PYRAMID, RESOURCE, SANCTUARY, SCHOLAR, SEA_CHEST, SEPULCHER,
        SHIPWRECK, SHIPWRECK_SURVIVOR, SPELL_SCROLL, TRADING_POST,
        TREASURE_CHEST, WAGON, WARRIOR_TOMB, WATER_WHEEL, WINDMILL, NOTHING
    };
    // Alternating event/value pairs,
    // ended by a (0, 0) pair: Windows and the Mac data section both store
    // the second zero directly after the first, before the next object.
    DATA(0x006605d8)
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
    int i;
    memset(g_oneUseFlags, 0, sizeof(g_oneUseFlags));
    for (i = 0; const_one_use_events[i]; ++i)
        g_oneUseFlags[i] = 1;
    memset(AI_event_visibility_values, 0, sizeof(AI_event_visibility_values));
    for (i = 0; const_visibility_values[i]; ++i) {
        int event = const_visibility_values[i++];
        AI_event_visibility_values[event] = const_visibility_values[i];
    }
}

VA(0x004340e0, 0x20)
DC_ADDRESS(0x037c38, 0x36)
MAC_ADDRESS(0x039624, 0x64)
OD_ADDRESS(0x467b60, 0x4e)
DC_LOC(6096, 7)
void AI_initialize()
{
    for (short i = 0; i < kNumPlayers; ++i)
        AI_player[i].init(i);
    initialize_artifact_effects();
}

// Retail .rdata 0x63ac7c is a sentinel-delimited stream: artifact id,
// effect-kind/arguments..., -1, repeated, and a final -1. The switch and
// every argument-consumption site are directly visible in the separately
// framed 0x434100 body. DC names the same helper and places a
// vector::clear before the inner loop. Flattening the helper into
// AI_initialize is the boundary negative control (it fit only an old retail
// inventory that coalesced both functions).
// Retail never folds the two stream reads of a two-argument arm into one
// pointer bump: the SCHOOL, INCOME and CREATURE_GROWTH arms read the first
// datum before `operator new` and keep it in a callee-saved register
// (0x434dd1..0x434df6 for CREATURE_GROWTH), so the source binds it to a
// named local ahead of the new-expression; a single
// `new T(*definition++, *definition++)` merges both bumps into `add esi,8`.
// Constructor-body assignments reproduce retail's vtable-before-member
// stores, and the no-data type_base_necromancy_artifact base (named by the
// recovered Complete type inventory) gives both necromancy paths retail's
// type_combat_artifact call. A combat-artifact member initializer moves the
// bonus store before the derived vptr (constructor 100 -> 96.12); in-class
// and ordinary constructor definitions and an explicit base initializer
// with the body assignment are byte-flat.
// DC gives the artifact read (4938) and the clear (4941) separate rows with
// no reference line between them, and push_back (5031) reuses the CSE'd
// vector address: a TArtifact id local indexing the table at clear and
// push_back reproduces retail (the table base folds into the first _Last
// load). Its typed cast also gives the Angelic Alliance arm the nested
// inline budget its combat base needs, while the undead-cloak arm keeps
// retail's decision. An int id swaps that decision to the cloak arm; the
// TArtifact id plus a vector reference regresses the first block. Six
// vector-reference/pointer and effect-local lifetime combinations emit
// identical objects. No force-inline or pragma is retained
// (inline_depth(255) is flat).
VA(0x00434100, 0x490)
DC_ADDRESS(0x035f08, 0x2be)
MAC_ADDRESS(0x036748, 0x4b4)  // tail target/fresh frame + DC helper
OD_ADDRESS(0x467c00, 0xb77)
DC_LOC(4930, 106)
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

VA(0x00434590, 0x62)
DC_ADDRESS(0x037c70, 0xbc)
MAC_ADDRESS(0x039688, 0x88)
OD_ADDRESS(0x468bc0, 0xa9)
DC_LOC(6105, 9)
void AI_shut_down()
{
    for (int i = 0; i < kNumArtifacts; ++i) {
        for (unsigned int j = 0; j < const_artifact_effects[i].size(); ++j)
            delete const_artifact_effects[i][j];
        const_artifact_effects[i].clear();
    }
}

// COMDAT pairing: vector<type_creature_source>::size.
VA_COMPGEN(0x00434600, 0x20, VECTOR_SIZE, type_creature_source)

VA_COMPGEN(0x00434620, 0x23, VECTOR_SIZE, pathCell)

// The element destructor const_artifact_effects' eh vector iterators
// register (0x432460, 0x432490); nothing calls it. Every vector<pathCell>
// destruction calls the folded copy at 0x46a650 (73 call sites).
VA_COMPGEN(0x00434650, 0x26, VECTOR_DTOR, type_artifact_effect)

VA_COMPGEN(0x00434680, 0x4D, VECTOR_ERASE, type_creature_source)

VA_COMPGEN(0x00434ba0, 0x43, VECTOR_UCOPY, type_creature_source)

// The retained uninitialized fill of type_creature_source records.
VA_COMPGEN(0x0054d580, 0x3A, VECTOR_UFILL, type_creature_source)

// COMDAT pairing: vector<pathCell>::_Ucopy.
VA_COMPGEN(0x00434bf0, 0x3D, VECTOR_UCOPY, pathCell)

// COMDAT pairing: std::_Sort<type_creature_value, greater>.
VA_COMPGEN(0x00434ce0, 0x199, STD_SORT, type_creature_value_greater)

// COMDAT pairing: std::_Sort<type_creature_value>.
VA_COMPGEN(0x00434e80, 0x191, STD_SORT, type_creature_value)

// COMDAT pairing: std::_Sort<long>.
VA_COMPGEN(0x00435070, 0xCF, STD_SORT, long)

// COMDAT pairing: std::_Insertion_sort_1<type_creature_value, greater>.
VA_COMPGEN(0x00435160, 0xD5, INSERTION_SORT_1, type_creature_value_greater)

// COMDAT pairing: std::_Insertion_sort_1<type_creature_value>.
VA_COMPGEN(0x00435310, 0xD5, INSERTION_SORT_1, type_creature_value)

// COMDAT pairing: std::_Insertion_sort_1<long>.
VA_COMPGEN(0x004353f0, 0x67, INSERTION_SORT_1, long)

// COMDAT pairing: std::_Unguarded_partition<type_creature_value, greater>.
VA_COMPGEN(0x00435290, 0x78, STD_UNGUARDED_PARTITION, type_creature_value_greater)

// COMDAT pairing: std::_Median<type_creature_value, greater>.
VA_COMPGEN(0x00435240, 0x4E, STD_MEDIAN, type_creature_value_greater)

// COMDAT pairing: bitset<144>::_Xran.
VA_COMPGEN(0x004346d0, 0xCB, BITSET_XRAN, Bitset144)

// COMDAT pairing: bitset<9>::_Xran.
VA_COMPGEN(0x00434ad0, 0xCB, BITSET_XRAN, Bitset9)

VA_COMPGEN(0x00435020, 0x42, STD_UNGUARDED_INSERT, type_creature_value)

// COMDAT pairing: std::_Unguarded_insert<long>.
VA_COMPGEN(0x00435140, 0x1C, STD_UNGUARDED_INSERT, long)
