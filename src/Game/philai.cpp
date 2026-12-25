#include "va.h"
#include "includes.h"

#include <algorithm>
#include <functional>
#include <math.h>
#include <string.h>

#include "philai.h"

#include "terrain.h"
#include "hero.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "ai_player.h"
#include "ai_combat.h"
#include "ai_spellvalue.h"
#include "creaturetype.h"
#include "events.h"
#include "exec.h"
#include "findpath.h"
#include "difficulty.h"
#include "game.h"
#include "seerhut.h"
#include "global.h"
#include "hillfortwindow.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "prefs.h"
#include "recruit.h"
#include "soundmgr.h"
#include "town.h"
#include "townmgr_globals.h"
#include "tradpost.h"

int giCurPlayer;
playerData* gpCurPlayer;
unsigned char giCurWatchPlayerBit;
unsigned char giCurPlayerBit;
int giShowComputerRoute = 0;

// For a trip this long to a friendly dwelling or town, reinforcements
// must add at least a third of the current army's value.
static const int AI_REINFORCEMENT_TRIP_COST = 400;

static long get_skill_value(const hero* our_hero, TSecondarySkill skill,
                          bool complex_choice);
static bool wants_skill(const hero* our_hero, TSecondarySkill first,
                         bool complex_choice);
static void buy_siege_engine(hero* current_hero, town* current_town,
                             type_building_id building, TArtifact engine);

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

static int OnMySide(int iWhichPlayer)
{
    if (iWhichPlayer < 0)
        return 0;
    return gpGame->OnSameTeam(iWhichPlayer, giCurPlayer);
}

// Poll input and sound when more than 15 ms have passed or the adventure
// animation is due. bForceMouseCheck has no effect.
void CheckDoMain(int bForceMouseCheck, int bMouseOnly)
{
    static unsigned long iLastFrameRateTimer = GameTime::Get();

    if (GameTime::ElapsedSince(iLastFrameRateTimer) > 15
        || GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT])) {
        Process1WindowsMessage();
        PollSound();
        if (GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT])) {
            if (!bMouseOnly) {
                // Redundant.
                // No drawing occurs before these visibility settings are
                // restored. Only the final cursor reset takes effect.
                int saveShowIt = bShowIt;
                if (!bShowIt)
                    bSpecialHideCursor = 1;
                if (!gConfig.BlackoutComputer && !gbRemoteOn)
                    bShowIt = 1;
                else
                    bShowIt = 0;
                bShowIt = saveShowIt;
                bSpecialHideCursor = 0;
            }
            glTimers[GLOBAL_ANIMATION_TIMER_SLOT] =
                GameTime::Get() + advManager::ADVENTURE_ANIMATION_INTERVAL;
        }
        iLastFrameRateTimer = GameTime::Get();
    }
}

void ShowStatus()
{
}

philAI::philAI()
{
}

// Advance through the nine phases faster when the player has fewer heroes.
//
// Heroes    Phases after successive calls
//    1      3   6   9
//    2      1   3   5   7   9
//    3      1   2   4   5   7   8   9
//   4+      1   2   3   4   5   6   7   8   9
static void IncrementHourGlass()
{
    int numHeroes = gpCurPlayer->numHeroes;
    ++iCurHourGlassPhase;
    if (numHeroes == philAI::ONE_ACTIVE_HERO) {
        ++iCurHourGlassPhase;
        ++iCurHourGlassPhase;
    }
    if (numHeroes == philAI::TWO_ACTIVE_HEROES
        && iCurHourGlassPhase != philAI::FIRST_HOURGLASS_PHASE)
        ++iCurHourGlassPhase;
    if (numHeroes == philAI::THREE_ACTIVE_HEROES
        && (iCurHourGlassPhase == philAI::THIRD_HOURGLASS_PHASE
            || iCurHourGlassPhase == philAI::SIXTH_HOURGLASS_PHASE))
        ++iCurHourGlassPhase;
    if (iCurHourGlassPhase > philAI::LAST_HOURGLASS_PHASE)
        iCurHourGlassPhase = philAI::LAST_HOURGLASS_PHASE;
}

static void RestoreMouse(bool mouse_was_visible)
{
    if (mouse_was_visible && !gpMouseManager->IsVis()) {
        int saveShowIt = bShowIt;
        bShowIt = 1;
        gpMouseManager->ShowPointer(false);
        bShowIt = saveShowIt;
    }
}

static void check_for_town(hero* current_hero)
{
    int townId = gpGame->GetTownId(current_hero->mapX, current_hero->mapY,
                                    current_hero->mapZ);
    if (townId < 0)
        return;
    town* currentTown = gpGame->GetTown(townId);
    AI_enter_town(current_hero, currentTown);
}

void AI_enter_garrison(hero* current_hero, garrison* our_garrison)
{
    if (current_hero->playerOwner != our_garrison->playerOwner
        || !our_garrison->m_removableTroops)
        return;
    if (gbInCampaign && gpGame->sCampaign.getCurrentCampaign() < CAMPAIGN_AB)
        return;

    bool hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    type_AI_creature_swapper swapper;
    swapper.do_swap(current_hero, &our_garrison->garrisonArmy, NULL,
                    hasAngelicAlliance);
}

// Check the full upgrade price before spending any of the resources.
static void upgrade_creatures(hero* current_hero, const town* current_town)
{
    long dwelling;
    long slot;
    long resource;
    long amount;
    TCreatureType type;
    TCreatureType upgrade;
    const int* base_cost;
    const int* upgrade_cost;
    int difference[NUM_RESOURCES];

    for (dwelling = 0; dwelling < kNumCreatureTypesPerTown; ++dwelling) {
        if (!current_town->HasBuilding(
                DWELLING_0_UPG_ID + dwelling, true))
            continue;

        upgrade = gDwellingType[current_town->townType][dwelling + kNumCreatureTypesPerTown];

        for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            type = current_hero->heroArmy.armies[slot];
            if (type != gDwellingType[current_town->townType][dwelling])
                continue;

            base_cost = akCreatureTypeTraits[type].cost;
            upgrade_cost = akCreatureTypeTraits[upgrade].cost;
            amount = current_hero->heroArmy.numTroops[slot];

            for (resource = 0; resource < NUM_RESOURCES; ++resource) {
                difference[resource] =
                    (upgrade_cost[resource] - base_cost[resource]) * amount;
                if (difference[resource]
                        > gpCurPlayer->resources[resource])
                    break;
            }

            if (resource < NUM_RESOURCES)
                continue;

            for (resource = 0; resource < NUM_RESOURCES; ++resource)
                gpCurPlayer->resources[resource] -= difference[resource];
            current_hero->heroArmy.armies[slot] = upgrade;
        }
    }
}

static long get_artifact_purchase_price(TArtifact artifact, long market_count,
    EGameResource& best_resource)
{
    long price = akArtifactTraits[artifact].m_cost;
    int i;
    long bestPrice;
    long bestValue;
    long value;
    long amount;
    best_resource = GOLD;
    price = static_cast<long>(static_cast<float>(price)
        / fArtifactEfficency[market_count]);
    bestPrice = price;
    bestValue = static_cast<long>(static_cast<double>(bestPrice)
        * gpCurPlayer->ai.resource_value[GOLD]);

    for (i = WOOD; i < GOLD; i++) {
        amount = price * 2
            / get_market_value(static_cast<EGameResource>(i));
        if (amount > gpCurPlayer->resources[i])
            continue;
        value = static_cast<long>(static_cast<double>(amount)
            * gpCurPlayer->ai.resource_value[i]);
        if (value > bestValue)
            continue;
        bestPrice = amount;
        bestValue = value;
        best_resource = static_cast<EGameResource>(i);
    }
    return bestPrice;
}

static long get_artifact_purchase_value(
    TArtifact artifact, long market_count, long* funds)
{
    if (artifact == eArtifactNone)
        return 0;

    EGameResource res_type;
    long price = get_artifact_purchase_price(
        artifact, market_count, res_type);
    if (price > funds[res_type])
        return 0;

    long value = static_cast<long>(
        AI_get_value_of_artifact(type_artifact(artifact), giCurPlayer)
        - price * gpCurPlayer->ai.resource_value[res_type]);
    if (value < 0)
        value = 0;
    return value;
}

// Reprice the remaining offers after each purchase. A full backpack
// ends shopping before the final equipment pass.
static void buy_artifacts(hero* current_hero, TArtifact* artifact_list,
                          long market_count)
{
    long i;
    long value;
    long bestSlot;
    long bestValue;
    EGameResource resource;
    long price;
    do {
        if (current_hero->get_number_in_backpack(true)
                == HERO_BACKPACK_CAPACITY)
            return;
        bestSlot = -1;
        bestValue = 0;

        for (i = 0; i < MARKET_ARTIFACT_COUNT; i++) {
            if (artifact_list[i] == eArtifactNone)
                continue;
            value = get_artifact_purchase_value(
                artifact_list[i], market_count, gpCurPlayer->resources);
            if (value <= bestValue)
                continue;
            bestValue = value;
            bestSlot = i;
        }

        if (bestSlot >= 0) {
            price = get_artifact_purchase_price(
                artifact_list[bestSlot], market_count, resource);
            gpCurPlayer->resources[resource] -= price;

            current_hero->GiveArtifact(
                type_artifact(artifact_list[bestSlot]));
            artifact_list[bestSlot] = eArtifactNone;
        }
    } while (bestSlot >= 0);
    AI_equip_artifacts(current_hero);
}

// Appraise the seven offers at the exchange rate for five marketplaces.
static long value_of_black_market(const hero* current_hero,
                                  const NewmapCell* cell)
{
    if (current_hero->get_number_in_backpack(true)
            == HERO_BACKPACK_CAPACITY)
        return 0;

    const TBlackMarket& market = gpGame->BlackMarkets[cell->extraInfo];
    long value = 0;
    for (int artifact = 0; artifact < MARKET_ARTIFACT_COUNT; ++artifact)
        value += get_artifact_purchase_value(
            market.artifacts[artifact], ADVENTURE_MARKET_COUNT, gpCurPlayer->resources);
    return value;
}

void AI_visit_black_market(hero* current_hero, TBlackMarket* black_market)
{
    buy_artifacts(current_hero, black_market->artifacts, ADVENTURE_MARKET_COUNT);
}

static void buy_artifacts(hero* current_hero, town* current_town)
{
    // Retail bug: a Conflux can have Artifact Merchants too, but the
    // computer never builds them here or buys from them.
    if (current_town->townType != eTownTower
        && current_town->townType != eTownDungeon)
        return;

    long market_count = 0;
    long i;
    for (i = 0; i < gpCurPlayer->numTowns; ++i) {
        if (gpGame->GetTown(gpCurPlayer->towns[i])->HasBuilding(
                MARKETPLACE_ID, true))
            ++market_count;
    }
    if (market_count > MARKETPLACE_COUNT_LIMIT)
        market_count = MARKETPLACE_COUNT_LIMIT;

    if (!current_town->HasBuilding(ARTIFACT_MERCHANTS_ID, true)) {
        if (!current_town->can_build(ARTIFACT_MERCHANTS_ID))
            return;

        long artifactValue = 0;
        long funds[NUM_RESOURCES];
        int* costs =
            current_town->get_build_cost_array(ARTIFACT_MERCHANTS_ID);
        for (i = 0; i < NUM_RESOURCES; ++i) {
            funds[i] = gpCurPlayer->resources[i] - costs[i];
            if (funds[i] < 0)
                return;
        }

        for (i = 0; i < MARKET_ARTIFACT_COUNT; ++i) {
            artifactValue += get_artifact_purchase_value(
                gpGame->marketArtifacts[i], market_count, funds);
        }

        if (artifactValue < AI_resource_cost(giCurPlayer, costs))
            return;
        current_town->buy_building(ARTIFACT_MERCHANTS_ID);
    }

    buy_artifacts(current_hero, gpGame->marketArtifacts, market_count);
}

static long valueOfUniversity(const hero* currentHero,
                              type_university* university,
                              bool mustPay)
{
    int skill;
    if (currentHero->numSSs >= kNumSecSkillsPerHero)
        return 0;
    if (mustPay && gpCurPlayer->resources[GOLD] < UNIVERSITY_TUITION)
        return 0;

    const THeroClassTraits* traits =
        &akHeroClassTraits[currentHero->hero_class];
    int i;
    long total = 0;
    for (i = 0; i < UNIVERSITY_SKILL_COUNT; i++) {
        skill = university->skills[i];
        if (!traits->m_gainSecondarySkillChance[skill])
            continue;
        if (currentHero->SSLevel[skill] > eMasteryNone)
            continue;
        if (!wants_skill(currentHero, TSecondarySkill(skill), true))
            continue;
        total += get_skill_value(currentHero, TSecondarySkill(skill), true);
    }
    return total;
}

static long value_of_university(const hero* current_hero, NewmapCell* cell)
{
    return valueOfUniversity(current_hero, cell->get_university(), true);
}

static void buy_special_building(const hero* current_hero, town* current_town)
{
    int* cost;
    if (current_hero->playerOwner == current_town->playerOwner
        && !gpGame->TownAlreadyBuiltOn(current_town->id)) {
        switch (current_town->townType) {
        case eTownTower:
            if (current_town->can_build(const_wall_of_glyphic_knowledge)) {
                cost = current_town->get_build_cost_array(const_wall_of_glyphic_knowledge);
                if (current_hero->get_value_of_knowledge()
                    > AI_resource_cost(current_hero->playerOwner, cost))
                    current_town->buy_building(const_wall_of_glyphic_knowledge);
            }
            break;
        case eTownInferno:
            if (current_town->can_build(const_order_of_pain)) {
                cost = current_town->get_build_cost_array(const_order_of_pain);
                if (current_hero->get_value_of_power()
                    > AI_resource_cost(current_hero->playerOwner, cost))
                    current_town->buy_building(const_order_of_pain);
            }
            break;
        case eTownDungeon:
            if (current_town->can_build(const_academy_of_battle_scholars)) {
                cost = current_town->get_build_cost_array(const_academy_of_battle_scholars);
                if (current_hero->turnExperienceToRVRatio * 1000.0f
                    > AI_resource_cost(current_hero->playerOwner, cost))
                    current_town->buy_building(const_academy_of_battle_scholars);
            }
            break;
        case eTownStronghold:
            if (current_town->can_build(const_hall_of_valhalla)) {
                cost = current_town->get_build_cost_array(const_hall_of_valhalla);
                if (current_hero->GetExperienceIncrement()
                    * current_hero->turnExperienceToRVRatio
                    > AI_resource_cost(current_hero->playerOwner, cost))
                    current_town->buy_building(const_hall_of_valhalla);
            }
            break;
        case eTownFortress:
            if (current_town->can_build(const_defense_cage)) {
                cost = current_town->get_build_cost_array(const_defense_cage);
                if (current_hero->GetExperienceIncrement()
                    * current_hero->turnExperienceToRVRatio
                    > AI_resource_cost(current_hero->playerOwner, cost))
                    current_town->buy_building(const_defense_cage);
            }
            break;
        case eTownConflux:
            if (current_town->can_build(MAGIC_UNIVERSITY_ID)) {
                t_magic_university university;
                long value = valueOfUniversity(current_hero, &university, false);
                if (value > 0)
                    current_town->buy_building(MAGIC_UNIVERSITY_ID);
            }
            break;
        }
    }
}

// What one war machine is worth to this hero, less its price once the trip
// costs more than 500 movement points.
static long value_of_war_factory(const hero* current_hero,
                                 TArtifact engine, long move_cost)
{
    if (current_hero->HasArtifact(engine)
        || gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY)
        return 0;

    long artifactValue = AI_get_value_of_artifact(
        type_artifact(engine), current_hero, false, true);
    TCreatureType creature = siege_artifact_to_creature(engine);
    const int* costs = akCreatureTypeTraits[creature].cost;
    long resourceCost = 0;
    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (gpCurPlayer->resources[resource] < costs[resource])
            return 0;
        resourceCost += gpCurPlayer->ai.resource_value[resource]
            * costs[resource];
    }

    if (move_cost <= 500)
        resourceCost = 0;
    if (resourceCost > artifactValue)
        return 0;
    return artifactValue - resourceCost;
}

static long value_of_war_factory(const hero* current_hero, long move_cost)
{
    return value_of_war_factory(current_hero, eArtifactBallista, move_cost)
        + value_of_war_factory(current_hero, eArtifactFirstAidTent,
                               move_cost)
        + value_of_war_factory(current_hero, eArtifactAmmoCart, move_cost);
}

static void visit_war_factory(hero* current_hero, TArtifact engine)
{
    long value = value_of_war_factory(current_hero, engine, 0);
    if (value <= 0)
        return;
    TCreatureType creature = siege_artifact_to_creature(engine);
    const int* costs = akCreatureTypeTraits[creature].cost;
    for (int resource = 0; resource < NUM_RESOURCES; resource++)
        gpCurPlayer->resources[resource] -= costs[resource];

    current_hero->GiveArtifact(type_artifact(engine));
}

static const hero* get_best_hero(long player_id)
{
    int i;
    const hero* bestHero = NULL;
    hero* candidate;
    int skill;
    int bestSkill = 0;
    playerData* player = &gpGame->player[player_id];
    for (i = 0; i < player->numHeroes; ++i) {
        candidate = gpGame->GetHero(player->heroes[i]);
        skill = candidate->get_primary_skill_total();
        if (skill >= bestSkill) {
            bestSkill = skill;
            bestHero = candidate;
        }
    }
    return bestHero;
}

static bool should_garrison_town(const hero* current_hero,
                                 const town* current_town)
{
    int townId;
    if (gpGame->sMapHeader.m_victoryCondition.Type != eVCCaptureTown)
        return false;
    townId = gpGame->GetTownId(gpGame->sMapHeader.m_victoryCondition.TownX,
                               gpGame->sMapHeader.m_victoryCondition.TownY,
                               gpGame->sMapHeader.m_victoryCondition.TownZ);
    if (townId < 0)
        return false;
    if (townId != current_town->id)
        return false;
    if (current_hero == get_best_hero(giCurPlayer))
        return false;
    return true;
}

// Mark the boat sites this hero can afford for the duration of the search.
// Towns without a dock have to cover its cost as well.
static void mark_shipyards(playerData* player)
{
    int i;
    int resource;
    town* currentTown;
    unsigned char canBuildShip;
    int cost[NUM_RESOURCES];
    NewmapCell* cell;
    NewmapCell* shipyard;

    if (player->resources[WOOD] < BOAT_WOOD_COST
        || player->resources[GOLD] < BOAT_GOLD_COST)
        return;

    for (i = 0; i < player->numTowns; ++i) {
        currentTown = gpGame->GetTown(player->towns[i]);
        if (currentTown->boatX == town::TOWN_DOCK_SITE_NONE)
            continue;

        cell = gpGame->worldMap.cell(
            currentTown->boatX, currentTown->boatY,
            currentTown->mapZ);
        canBuildShip = 0;
        if (currentTown->HasBuilding(DOCK_ID, true)) {
            canBuildShip = 1;
        } else if (currentTown->can_build(DOCK_ID)) {
            canBuildShip = 1;
            currentTown->get_build_cost(DOCK_ID, cost);
            cost[WOOD] += BOAT_WOOD_COST;
            cost[GOLD] += BOAT_GOLD_COST;
            for (resource = 0; resource < NUM_RESOURCES; ++resource) {
                if (player->resources[resource] < cost[resource])
                    canBuildShip = 0;
            }
        }
        cell->can_build_ship = canBuildShip;
    }

    for (i = 0; i < player->shipyards.size(); ++i) {
        shipyard = gpGame->get_cell(player->shipyards[i]);
        // Retail bug: while a hero stands on the shipyard, the tile holds
        // the hero's number instead of the place for the ship. The computer
        // then plans with a wrong tile.
        if (shipyard->shipyard_info.boatX == ShipyardInfo::NO_BOAT)
            continue;

        cell = gpGame->worldMap.cell(
            shipyard->shipyard_info.boatX, shipyard->shipyard_info.boatY,
            player->shipyards[i].z);
        cell->can_build_ship = 1;
    }
}

static void clear_shipyards(playerData* player)
{
    int i;
    town* currentTown;
    NewmapCell* cell;
    NewmapCell* shipyard;

    for (i = 0; i < player->numTowns; ++i) {
        currentTown = gpGame->GetTown(player->towns[i]);
        if (currentTown->boatX < town::TOWN_DOCK_SITE_NONE
            && currentTown->boatY < town::TOWN_DOCK_SITE_NONE) {
            cell = gpGame->worldMap.cell(
                currentTown->boatX, currentTown->boatY,
                currentTown->mapZ);
            cell->can_build_ship = 0;
        }
    }

    for (i = 0; i < player->shipyards.size(); ++i) {
        shipyard = gpGame->get_cell(player->shipyards[i]);
        if (shipyard->shipyard_info.boatX == ShipyardInfo::NO_BOAT)
            continue;

        cell = gpGame->worldMap.cell(
            shipyard->shipyard_info.boatX, shipyard->shipyard_info.boatY,
            player->shipyards[i].z);
        cell->can_build_ship = 0;
    }
}

static long value_of_learning(const hero* current_hero, SpellID spell);

static void move_hero(hero* current_hero, unsigned char is_last_hero,
                     bool& explore_mode)
{
    int rv;
    HeroDestination destination;
    long raw_value;
    // Never read.
    // The movement flag, old target and distance go unused.
    bool heroMoved = false;
    type_point old_target = current_hero->get_target();
    int oldDistance = current_hero->target_distance;

    long maximumDistance = 32000;
    if (current_hero->targetX < 0)
        current_hero->target_is_critical = false;
    destination.x = -1;
    destination.is_nearby = false;
    raw_value = 0;

    long maxDistance = 1000;
    if (current_hero->targetX >= 0) {
        maxDistance = max(
            current_hero->target_distance
                + current_hero->currMobility
                + 200,
            maxDistance);
    }
    if (is_last_hero)
        maxDistance = 32000;

    if (current_hero->patrolX != hero::kPatrolNone) {
        // Each retry can double maxDistance up to maximumDistance.
        // On patrol, allow 200 movement points per horizontal or
        // vertical step to the farthest tile.
        //
        //        .        P patrol center, radius 2
        //      . . .      H hero one step east
        //    F . P H .    F far edge, three steps from H
        //      . . .      limit = (1 + 2) * 200 = 600
        //        .
        maximumDistance =
            (abs(current_hero->mapX - current_hero->patrolX)
             + abs(current_hero->mapY - current_hero->patrolY)
             + current_hero->patrolRadius)
            * 200;
        maxDistance = min(maxDistance, maximumDistance);
    }

    for (int attempt = 0; attempt < 5; ++attempt) {
        rv = AI_choose_destination(current_hero, maxDistance, destination,
                                   raw_value, true, explore_mode);
        if (destination.x >= 0 && (rv >= 0 || destination.is_critical))
            break;
        if (!gpSearchArray->limit_was_reached())
            break;
        if (maxDistance >= maximumDistance)
            break;
        maxDistance = min(maxDistance * 2, maximumDistance);
    }

    if (current_hero->maxMobility == current_hero->currMobility) {
        heroMoved = false;
        IncrementHourGlass();
    }

    if (destination.x < 0) {
        current_hero->targetX = NO_HERO_TARGET;
        current_hero->targetY = NO_HERO_TARGET;
        current_hero->IsSleeping = 1;
        return;
    }

    bool destinationWasUnvisited;
    int townId;
    type_point original_destination = destination;
    destinationWasUnvisited =
        !(GetMapExtra(destination) & giCurPlayerBit);
    townId = gpGame->GetTownId(current_hero->mapX, current_hero->mapY,
                               current_hero->mapZ);
    if (townId != NO_TOWN_ID) {
        // Never read.
        // The game still calls GetTown and discards its result.
        town* currentTown = gpGame->GetTown(townId);
        if (rv < 75
            && gpGame->day == DAY_OF_WEEK_SUNDAY) {
            current_hero->IsSleeping = 1;
            return;
        }
    }

    giShowComputerRoute = 1;
    AI_AttemptMove(current_hero, destination, raw_value, explore_mode);

    if (destinationWasUnvisited && explore_mode
        && (GetMapExtra(original_destination)
            & giCurPlayerBit)) {
        AI_player[giCurPlayer].reset_magus_hut_value();
        explore_mode = false;
        for (int i = 0; i < gpCurPlayer->numHeroes; ++i) {
            hero* sleeper = gpGame->GetHero(gpCurPlayer->heroes[i]);
            sleeper->IsSleeping = 0;
        }
    }
}

static void MoveHero(hero* current_hero, long* danger_zones,
                     unsigned char is_last_hero, bool& explore_mode)
{
    bool mouse_was_visible = gpMouseManager->IsVis();
    int playerId = current_hero->playerOwner;
    playerData* player = &gpGame->player[playerId];

    check_for_town(current_hero);
    if (current_hero->patrolX != hero::kPatrolNone
        && current_hero->patrolRadius == 0) {
        current_hero->currMobility = 0;
        return;
    }
    if (gbGameOver)
        return;

    giShowComputerRoute = 0;
    gpAdvManager->advWindow->animate_bottom_view(false);
    if (current_hero->currMobility > 0) {
        if (!gConfig.BlackoutComputer && !gbRemoteOn
            && MapExtraPosAndAdjacentsSet(
                current_hero->mapX, current_hero->mapY, current_hero->mapZ,
                giCurWatchPlayerBit))
            bShowIt = 1;
        else
            bShowIt = 0;

        if (gpGame->GetCurrHero() == current_hero) {
            is_last_hero = 0;
        } else {
            gpAdvManager->DemobilizeCurrHero();
            gpAdvManager->SetHeroContext(current_hero->id, DURING_HERO_MOVE);
            long levelSize = MAP_WIDTH * MAP_HEIGHT;
            long mapSize = levelSize * gpGame->GetNumMapLevels();
            memset(danger_zones, 0, mapSize * sizeof(long));
            if (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY
                || gpGame->is_human_ally(giCurPlayer))
                AI_mark_danger_zones(current_hero, danger_zones);
        }

        mark_shipyards(player);
        gpSearchArray->set_danger_zones(danger_zones);
        move_hero(current_hero, is_last_hero, explore_mode);
        gpSearchArray->set_danger_zones(NULL);
        clear_shipyards(player);
    }

    if (current_hero->playerOwner >= 0
        && (current_hero->currMobility <= 0 || current_hero->IsSleeping)) {
        int townId = gpGame->GetTownId(current_hero->mapX, current_hero->mapY,
                                        current_hero->mapZ);
        if (townId >= 0) {
            town* currentTown = gpGame->GetTown(townId);
            gpAdvManager->DemobilizeCurrHero();
            if (currentTown->playerOwner == current_hero->playerOwner) {
                if (currentTown->garrisonHero < 0) {
                    player->add_garrison_hero(currentTown);
                } else {
                    hero* garrisonHero = gpGame->GetHero(
                        currentTown->garrisonHero);
                    if ((garrisonHero->currMobility > 0
                         && !garrisonHero->IsSleeping)
                        || (currentTown->get_army().get_creature_total() > 0
                            && currentTown->get_army().get_AI_value()
                                   < current_hero->heroArmy.get_AI_value()))
                        currentTown->SwapHeroes();
                }
            }
        }
    }

    RestoreMouse(mouse_was_visible);
}

// Move heroes free to travel before those on patrol. Within each group,
// send the weakest first. Once all are done, try to bring out a garrison
// hero if the player has a free hero slot.
static hero* DetermineHeroToMove(int player_id, unsigned char* is_last_hero)
{
    hero* current_hero = NULL;
    hero* selectedHero = NULL;
    short lowest_sum = 0;
    playerData* player = &gpGame->player[player_id];
    short id;
    short i;
    short skill;
    short skill_sum;
    town* currentTown;
    *is_last_hero = 1;

    for (i = 0; i < player->numHeroes; ++i) {
        id = player->heroes[i];
        current_hero = &gpGame->heroPool[id];
        if (current_hero->currMobility > 0 && !current_hero->IsSleeping) {
            if (selectedHero)
                *is_last_hero = 0;
            skill_sum = 0;
            for (skill = 0; skill < kNumPrimarySkills; ++skill)
                skill_sum += current_hero->GetPrimarySkill(skill);
            if (selectedHero) {
                if (current_hero->patrolX != hero::kPatrolNone
                    && selectedHero->patrolX == hero::kPatrolNone)
                    continue;
                if (!(current_hero->patrolX == hero::kPatrolNone
                      && selectedHero->patrolX != hero::kPatrolNone)
                    && skill_sum >= lowest_sum)
                    continue;
            }
            selectedHero = current_hero;
            lowest_sum = skill_sum;
        }
    }

    if (selectedHero)
        return selectedHero;
    *is_last_hero = 0;
    gpAdvManager->DemobilizeCurrHero();
    player->currHero = eHeroNone;
    if (player->numHeroes < playerData::HERO_SLOT_COUNT) {
        for (i = 0; i < player->numTowns; ++i) {
            id = player->towns[i];
            currentTown = gpGame->GetTown(id);
            id = currentTown->garrisonHero;
            if (id < 0 || currentTown->occupyingHero >= 0)
                continue;
            current_hero = gpGame->GetHero(id);
            if (!current_hero->heroArmy.get_creature_total())
                continue;
            if (!current_hero->currMobility || current_hero->IsSleeping)
                continue;
            currentTown->remove_garrison_hero();
            selectedHero = current_hero;
            break;
        }
    }
    return selectedHero;
}

// Start each pass with a fresh exploration flag.
static void move_all_heroes(long player_id, long* danger_zones)
{
    hero* currentHero;
    unsigned char is_last_hero = 0;
    bool explore_mode = true;
    if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY || !gpCurPlayer->numTowns)
        explore_mode = false;
    while ((currentHero = DetermineHeroToMove(player_id, &is_last_hero)) != NULL) {
        MoveHero(currentHero, danger_zones, is_last_hero, explore_mode);
        if (gbGameOver)
            break;
    }
    gpAdvManager->DemobilizeCurrHero();
}

long hero::get_value_of_skill(TSecondarySkill skill, TSkillMastery level) const
{
    if (SSLevel[skill] >= level)
        return 0;
    if (SSLevel[skill] == eMasteryNone) {
        if (numSSs >= kNumSecSkillsPerHero)
            return 0;
        if (!wants_skill(this, skill, true))
            return 0;
    }
    return get_skill_value(this, skill, true);
}

// Both fractions count all passable non-rock cells in the denominator.
// Each Pathfinding entry counts land still costing over 100 movement
// points at that skill level. Water contributes only to the water share.
// AI_examine_map recomputes all four for each new or loaded game; the
// initial 1.0 values are only defaults.
static double g_aiPathfindingMapFactor[eMasteryExpert] = {1.0, 1.0, 1.0};
static double g_aiWaterMapFraction = 1.0;

// Estimate a new school at expert mastery and an existing one at the
// next level. Restore the hero's actual level after rescoring the spells.
static long get_school_value(const hero* our_hero, TSecondarySkill skill)
{
    hero* testHero = const_cast<hero*>(our_hero);
    type_spellvalue caster(testHero);
    long baseValue = caster.get_best_spell_value(SPELL_FLAG_AI_CLASS_MASK);

    int oldLevel = testHero->SSLevel[skill];
    if (oldLevel == eMasteryNone)
        testHero->SSLevel[skill] = eMasteryExpert;
    else
        testHero->SSLevel[skill]++;

    long schoolValue = caster.get_best_spell_value(SPELL_FLAG_AI_CLASS_MASK);
    schoolValue -= baseValue;
    testHero->SSLevel[skill] = oldLevel;
    return schoolValue;
}

// What one more level of a secondary skill is worth to this hero.
static long get_skill_value(const hero* our_hero, TSecondarySkill skill,
                     bool complex_choice)
{
    if (our_hero->SSLevel[skill] == eMasteryExpert)
        return 0;
    if (our_hero->SSLevel[skill] == eMasteryNone
        && our_hero->numSSs == kNumSecSkillsPerHero)
        return 0;

    long armyValue = 1000;
    long rangedValue = 500;
    if (complex_choice) {
        int group;
        long value;
        TCreatureType creature;
        const TCreatureTypeTraits* traits;
        for (group = 0; group < armyGroup::ARMY_GROUP_SLOT_COUNT; group++) {
            creature = our_hero->heroArmy.armies[group];
            if (creature != eCreatureNone) {
                traits = &akCreatureTypeTraits[creature];
                value = traits->AI_value
                    * our_hero->heroArmy.numTroops[group];
                armyValue += value;
                if (traits->attributes & creatureShootingArmy)
                    rangedValue += value;
            }
        }
    }

    switch (skill) {
    case eSecSkillPathfinding:
        return static_cast<long>(
            g_aiPathfindingMapFactor[our_hero->SSLevel[skill]] * armyValue / 4.0);
    case eSecSkillArchery: {
        static const int const_archery_value[eMasteryExpert] = {16, 7, 11};
        return const_archery_value[our_hero->SSLevel[skill]] * rangedValue / 100;
    }
    case eSecSkillLogistics:
        return armyValue / 10;
    case eSecSkillScouting:
        return armyValue / 20;
    case eSecSkillDiplomacy:
        return armyValue / 100;
    case eSecSkillNavigation:
        return static_cast<long>(
            g_aiWaterMapFraction * armyValue / 2.0);
    case eSecSkillLeadership:
        return armyValue / 50;
    case eSecSkillWisdom:
        if (complex_choice)
            return our_hero->get_value_of_power()
                * our_hero->GetPrimarySkill(ePriSkillPower) / 2;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 25;
    case eSecSkillMysticism:
        if (complex_choice)
            return our_hero->get_value_of_knowledge() / 10;
        return 1;
    case eSecSkillLuck:
        return armyValue / 50;
    case eSecSkillSiegeBallistics:
        return armyValue / 8;
    case eSecSkillEagleEye:
        if (!our_hero->SSLevel[eSecSkillWisdom])
            return 0;
        if (complex_choice)
            return our_hero->get_value_of_power() / 5;
        return 2;
    case eSecSkillNecromancy:
        return armyValue / 20;
    case eSecSkillEstates: {
        static const long const_estate_value[eMasteryExpert] = {725, 725, 1550};
        if (complex_choice)
            return static_cast<long>(
                AI_player[our_hero->playerOwner].get_resource_value(GOLD)
                * const_estate_value[our_hero->SSLevel[skill]]);
        return const_estate_value[our_hero->SSLevel[skill]];
    }
    case eSecSkillSchoolOfFireMagic:
        if (complex_choice)
            return get_school_value(our_hero, skill);
        if (!our_hero->SSLevel[eSecSkillWisdom])
            return 0;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 10;
    case eSecSkillSchoolOfAirMagic:
        if (complex_choice)
            return get_school_value(our_hero, skill);
        if (!our_hero->SSLevel[eSecSkillWisdom])
            return 25;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 10;
    case eSecSkillSchoolOfWaterMagic:
        if (complex_choice)
            return get_school_value(our_hero, skill);
        if (!our_hero->SSLevel[eSecSkillWisdom])
            return 3;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 10;
    case eSecSkillSchoolOfEarthMagic:
        if (complex_choice)
            return get_school_value(our_hero, skill);
        if (!our_hero->SSLevel[eSecSkillWisdom])
            return 30;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 10;
    case eSecSkillMagicScholar:
        if (!our_hero->SSLevel[eSecSkillWisdom])
            return 0;
        if (complex_choice)
            return our_hero->get_value_of_power()
                * our_hero->GetPrimarySkill(ePriSkillPower) / 10;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 5;
    case eSecSkillBattleTactics:
        return armyValue / 50;
    case eSecSkillBattlefieldBallistics:
        if (complex_choice
            && !our_hero->IsWieldingArtifact(
                   eArtifactBallista))
            return 0;
        return our_hero->GetPrimarySkill(ePriSkillAttack) * 10;
    case eSecSkillLearning:
        return armyValue / 20;
    case eSecSkillOffense:
        return armyValue * 7 / 100;
    case eSecSkillDefense:
        return armyValue * 7 / 100;
    case eSecSkillIntelligence:
        if (complex_choice)
            return our_hero->get_value_of_knowledge()
                * our_hero->GetPrimarySkill(ePriSkillKnowledge) / 4;
        return our_hero->GetPrimarySkill(ePriSkillKnowledge) * 10;
    case eSecSkillSorcery:
        if (complex_choice)
            return our_hero->get_value_of_power()
                * our_hero->GetPrimarySkill(ePriSkillPower) / 20;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 2;
    case eSecSkillMagicResistance:
        return armyValue / 40;
    case eSecSkillFirstAid:
        if (complex_choice
            && !our_hero->IsWieldingArtifact(
                   eArtifactFirstAidTent))
            return 0;
        return 250;
    }

    return 0;
}

static bool wants_skill(const hero* our_hero, TSecondarySkill first,
                         bool complex_choice)
{
    long skill_value[kNumSecSkills];
    TSecondarySkill skill_index[kNumSecSkills];
    int i;
    int j;
    int k;

    for (i = 0; i < kNumSecSkills; i++) {
        if (our_hero->SSLevel[i] > eMasteryNone
            || (!akHeroClassTraits[our_hero->hero_class]
                     .m_gainSecondarySkillChance[i]
                && first != i))
            skill_value[i] = 0;
        else
            skill_value[i] = get_skill_value(our_hero, TSecondarySkill(i), complex_choice);
        skill_index[i] = TSecondarySkill(i);
    }

    for (j = 0; j < kNumSecSkills - 1; j++) {
        for (k = j + 1; k < kNumSecSkills; k++) {
            if (skill_value[skill_index[j]] > skill_value[skill_index[k]])
                std::swap(skill_index[j], skill_index[k]);
        }
    }

    k = kNumSecSkillsPerHero - our_hero->numSSs;
    for (j = kNumSecSkills; j-- > 0;) {
        i = skill_index[j];
        if (our_hero->SSLevel[i] == eMasteryNone) {
            if (i == first)
                return true;
            if (--k <= 0)
                return false;
        }
    }
    return true;
}

void AI_visit_university(hero* current_hero, type_university* university)
{
    int skill;
    int bestSkill;
    if (current_hero->numSSs >= kNumSecSkillsPerHero)
        return;
    if (gpCurPlayer->resources[GOLD] < UNIVERSITY_TUITION)
        return;

    const THeroClassTraits& traits = akHeroClassTraits[current_hero->hero_class];
    int i;
    long value;
    long bestValue = 0;
    do {
        bestSkill = -1;
        bestValue = 0;

        for (i = 0; i < UNIVERSITY_SKILL_COUNT; i++) {
            skill = university->skills[i];
            if (!traits.m_gainSecondarySkillChance[skill])
                continue;
            if (current_hero->SSLevel[skill] > eMasteryNone)
                continue;
            if (!wants_skill(current_hero, TSecondarySkill(skill), true))
                continue;
            value = get_skill_value(current_hero, TSecondarySkill(skill), true);
            if (value < bestValue)
                continue;
            bestValue = value;
            bestSkill = skill;
        }

        if (bestSkill == -1)
            return;
        // Retail bug: After learning the eighth skill, the AI can keep
        // choosing a zero-value offer and paying even when GiveSS fails.
        // Nor does it ever weigh the price against the value of a skill.
        current_hero->GiveSS(bestSkill, 1);
        gpCurPlayer->resources[GOLD] -= UNIVERSITY_TUITION;
    } while (gpCurPlayer->resources[GOLD] >= UNIVERSITY_TUITION);
}

void AI_visit_war_factory(hero* current_hero)
{
    visit_war_factory(current_hero, eArtifactBallista);
    visit_war_factory(current_hero, eArtifactFirstAidTent);
    visit_war_factory(current_hero, eArtifactAmmoCart);
}

void consider_garrisoning(hero* current_hero, town* current_town)
{
    if (gpCurPlayer->numHeroes < 2 || gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY)
        return;
    if (current_town->threatening_heroes > 0)
        return;

    hero* secondHero = NULL;
    if (current_town->garrisonHero != eHeroNone)
        secondHero = gpGame->GetHero(current_town->garrisonHero);
    if (secondHero
        && secondHero->get_primary_skill_total()
               >= current_hero->get_primary_skill_total())
        return;

    if (!should_garrison_town(current_hero, current_town))
        return;

    current_hero->currMobility = 0;
    bool hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    type_AI_creature_swapper swapper;
    swapper.do_swap(current_hero, &current_town->get_army(),
                   secondHero, hasAngelicAlliance);

    if (secondHero)
        return;
    current_hero->heroArmy.merge_armies(current_town->get_army());
    current_town->get_army().Initialize();
}

// Visiting heroes can buy a spell book and learn guild spells even in
// allied towns. Only the owner can recruit and upgrade troops here.
void AI_enter_town(hero* current_hero, town* current_town)
{
    if (current_hero->HasArtifact(eArtifactHolyGrail)
        && !current_town->HasBuilding(HOLY_GRAIL_ID, false)
        && current_town->is_legal_building(HOLY_GRAIL_ID)) {
        current_hero->remove_artifact(eArtifactHolyGrail);
        current_town->BuildBuilding(HOLY_GRAIL_ID, true, true);
        if (gpGame->sMapHeader.m_victoryCondition.CheckForGrailBuildingWin())
            CheckEndGame(END_GAME_FORCE_NONE);
    }

    hero* garrisonHero = NULL;
    if (current_town->garrisonHero != eHeroNone)
        garrisonHero = gpGame->GetHero(current_town->garrisonHero);

    if (current_hero->playerOwner == current_town->playerOwner) {
        consider_garrisoning(current_hero, current_town);
        if (current_hero->currMobility > 0) {
            AI_player[current_hero->playerOwner].buy_creatures(
                current_hero, current_town);
            AI_player[current_hero->playerOwner].buy_mage_guild(
                current_hero, current_town);
        }
    }

    playerData* player = &gpGame->player[current_hero->playerOwner];
    if (player->resources[GOLD] >= SPELLBOOK_GOLD_COST
        && current_town->HasBuilding(MAGE_GUILD_ID, true)
        && !current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        type_artifact artifact(eArtifactSpellbook);
        current_hero->GiveArtifact(artifact);
        player->resources[GOLD] -= SPELLBOOK_GOLD_COST;
    }
    current_town->GiveSpells(current_hero);

    if (current_hero->currMobility > 0
        && current_hero->playerOwner == current_town->playerOwner) {
        upgrade_creatures(current_hero, current_town);
        buy_special_building(current_hero, current_town);

        buy_artifacts(current_hero, current_town);

        if (gpGame->sSetup.difficulty != GAME_DIFFICULTY_EASY) {
            if (garrisonHero) {
                AI_swap_artifacts(current_hero, garrisonHero);
                AI_swap_artifacts(garrisonHero, current_hero);
            }

            buy_siege_engine(current_hero, current_town, BLACKSMITH_ID,
                           blacksmithArtifactType[current_town->townType].type);
            if (current_town->townType == eTownStronghold)
                buy_siege_engine(current_hero, current_town, const_ballista_works,
                                 eArtifactBallista);
        }
    }

    if (current_town->townType == eTownConflux) {
        if (current_town->HasBuilding(MAGIC_UNIVERSITY_ID, true)) {
            t_magic_university university;
            AI_visit_university(current_hero, &university);
        }
    }

    gpAdvManager->DemobilizeCurrHero(false, false);
    if (garrisonHero)
        current_town->ApplySpecialBuildingEffect(garrisonHero);
    if (current_town->occupyingHero != eHeroNone) {
        current_town->ApplySpecialBuildingEffect(
            gpGame->GetHero(current_town->occupyingHero));
    }
}

static void buy_siege_engine(hero* current_hero, town* current_town,
                             type_building_id building, TArtifact engine)
{
    if (current_hero->HasArtifact(engine))
        return;

    long value = AI_get_value_of_artifact(
        type_artifact(engine), current_hero, false, true);
    TCreatureType creature = siege_artifact_to_creature(engine);
    const int* costs = akCreatureTypeTraits[creature].cost;
    if (!value)
        return;

    int resource;
    for (resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (gpCurPlayer->resources[resource] < costs[resource])
            return;
    }

    if (!current_town->HasBuilding(building, true)) {
        if (!current_town->buy_building(building))
            return;
        for (resource = 0; resource < NUM_RESOURCES; ++resource) {
            if (gpCurPlayer->resources[resource] < costs[resource])
                return;
        }
    }

    for (resource = 0; resource < NUM_RESOURCES; ++resource)
        gpCurPlayer->resources[resource] -= costs[resource];

    current_hero->GiveArtifact(type_artifact(engine));
}

void AI_friendly_hero_meeting(hero* current_hero, hero* second_hero)
{
    short currentSkill;
    short secondSkill;
    type_AI_creature_swapper swapper;
    currentSkill = current_hero->get_primary_skill_total();
    secondSkill = second_hero->get_primary_skill_total();

    if (currentSkill > secondSkill) {
        bool hasAngelicAlliance =
            gpGame->player[current_hero->playerOwner].hasGivenArtifact(
                eArtifactAngelicAlliance);
        swapper.do_swap(current_hero, &second_hero->heroArmy, second_hero,
                        hasAngelicAlliance);
    } else if (secondSkill > currentSkill) {
        bool hasAngelicAlliance =
            gpGame->player[second_hero->playerOwner].hasGivenArtifact(
                eArtifactAngelicAlliance);
        swapper.do_swap(second_hero, &current_hero->heroArmy, current_hero,
                        hasAngelicAlliance);
    }

    AI_swap_artifacts(current_hero, second_hero);
    AI_swap_artifacts(second_hero, current_hero);
}

// Give the heroes another chance to move after the player's end-of-turn
// decisions. Both passes share the same danger map.
void philAI::DoAI(int whichPlayer)
{
    PollSound();
    gpAdvManager->UpdBottomView(false, true, true);
    if (!gbGameOver) {
        if (!giLimitPlayer || whichPlayer == giLimitPlayer) {
            long levelSize = MAP_WIDTH * MAP_HEIGHT;
            long mapSize = levelSize * gpGame->GetNumMapLevels();
            long* dangerZones = new long[mapSize];
            AI_player[whichPlayer].start_turn();
            GetTurnAIVars(whichPlayer);
            ShowStatus();
            IncrementHourGlass();
            move_all_heroes(whichPlayer, dangerZones);
            AI_player[whichPlayer].end_turn();
            move_all_heroes(whichPlayer, dangerZones);
            delete [] dangerZones;
        }
    }
    gpGame->CheckHeroConsistency();
    gpMouseManager->ShowPointer(true);
}

int AI_resource_cost(const playerData* player, const int resources[])
{
    int value = 0;
    for (int resource = 0; resource < NUM_RESOURCES; resource++)
        value += player->ai.resource_value[resource] * resources[resource];
    return value;
}

int AI_resource_cost(long player_id, const int resources[])
{
    return AI_resource_cost(&gpGame->player[player_id], resources);
}

// Towns can trade for missing resources before paying for construction.
void AI_trade_resources(int playerId, const int* costs, int number)
{
    AI_player[playerId].trade_resources(costs, number);
}

// The adventure AI prices a hero's damage spell as a multiple of the
// hero's own army value. The input is one ratio,
//
//     d = 10 * damage per cast / army value
//
// which counts a point of damage as ten points of army value, so d is
// the enemy value one cast removes, measured in armies. The table gives
// two estimates of what the spell is worth and the game uses the lower.
//
//   - a kill made by cast k counts (5/6)^k: each round a sixth less;
//   - before every cast the hero's troops remove a fifth of the enemy
//     that is left;
//   - the enemy is worth two armies plus the spell's own value.
//
//     value = sum of (5/6)^k * x[k]          x[k] = kill of cast k
//     the enemy is gone when
//             sum of (5/4)^k * x[k] = 2 + value
//
//   m_castCurve[n], the hero's mana pays for n casts (0..13):
//       value = d * m_castCurve[n],  m_castCurve[n] = 5 * (1 - (5/6)^n)
//
//       casts   1     2     3     4     5   ...   13
//       total  0.83  1.53  2.11  2.59  2.99      4.53
//
//   Row n of the other three columns, mana does not run out: n casts
//   land in full and cast n+1 finishes the enemy.
//       g[k]           = (5/4)^k - (5/6)^k     what a kill by cast k
//                                              takes from the "2"
//       G[n]           = g[1] + ... + g[n]
//       m_threshold[n] = 2 / G[n+1]            least d that needs only
//                                              n+1 casts
//       m_intercept[n] = 2 / (1.5^(n+1) - 1)   value of cast n+1 alone
//       m_slope[n]     = m_castCurve[n] - G[n] / (1.5^(n+1) - 1)
//       value          = d * m_slope[n] + m_intercept[n]
//
//     Row 0: one cast kills everything, from d = 4.8, worth 4.0, the
//     most a damage spell can be worth. Row 13 ends the table: thirteen
//     full casts and no remainder.
//
//       4.0 |                  .-----------------
//           |            .--'
//           |        .-'
//           |     .'
//           |   .'
//           |  /
//         0 +-+------+-------+--------+---------> d
//             0    0.75    1.56      4.8
//
// Retail bug: row 9's slope is 3.353 and the formula gives 3.533, two
// digits exchanged. For d from 0.054 up to 0.071 the estimate is up to
// 4% low.
static const struct {
    double m_castCurve;
    double m_threshold;
    double m_slope;
    double m_intercept;
} g_spellValueCurve[] = {
    { 0.0,  4.8,   0.0,   4.0   },
    { 0.83, 1.557, 0.5,   1.6   },
    { 1.53, 0.752, 0.987, 0.842 },
    { 2.11, 0.433, 1.452, 0.492 },
    { 2.59, 0.275, 1.888, 0.303 },
    { 2.99, 0.186, 2.291, 0.192 },
    { 3.33, 0.131, 2.657, 0.124 },
    { 3.6,  0.095, 2.986, 0.081 },
    { 3.84, 0.071, 3.277, 0.053 },
    { 4.03, 0.054, 3.353, 0.035 },
    { 4.19, 0.041, 3.755, 0.023 },
    { 4.33, 0.032, 3.947, 0.016 },
    { 4.44, 0.025, 4.112, 0.01  },
    { 4.53, 0.0,   4.53,  0.0 }
};

const int g_spellValueRowCount =
    sizeof(g_spellValueCurve) / sizeof(g_spellValueCurve[0]);
const int g_lastSpellValueRow = g_spellValueRowCount - 1;
const int g_armyValuePerDamage = 10;

type_spellvalue::type_spellvalue(const hero* new_hero)
{
    our_hero = new_hero;
    if (!our_hero->IsWieldingArtifact(eArtifactSpellbook)
        || our_hero->IsWieldingArtifact(eArtifactOrbOfInhibition)) {
        power = 0;
        duration = 0;
        mana = 0;
        stack_value = 0;
    } else {
        stack_value = our_hero->heroArmy.get_AI_value();
        power = our_hero->GetPrimarySkill(ePriSkillPower);
        duration = power
            + our_hero->GetSpellDurationBonus();
        mana = our_hero->GetMaxMana();
        fill_creature_value_list();
    }
}

long type_spellvalue::get_damage_spell_value(SpellID spell, TSkillMastery mastery,
    long times_castable, long combat_value) const
{
    double damage_ratio;
    long damage;
    long row;
    double power_limit;
    double knowledge_limit;
    damage = akSpellTraits[spell].m_AI_value[mastery]
        * (power + mastery);
    if (spell == eSpellTitansLightningBolt)
        damage = akSpellTraits[eSpellTitansLightningBolt].m_mastery_bonus[eMasteryNone];
    damage = our_hero->modify_spell_damage(spell, damage, NULL);

    damage_ratio = static_cast<double>(damage * g_armyValuePerDamage);
    damage_ratio /= static_cast<double>(combat_value);

    // Read the same curve twice. For mass damage, combat value counts
    // only the part of the army expected to resist the spell.
    //
    // ratio --+-- row by damage threshold --> power limit --+
    //         |                                             +--> use the lower
    //         +-- row by number of casts ---> mana limit ---+
    if (times_castable >= g_spellValueRowCount)
        times_castable = g_lastSpellValueRow;

    for (row = 0; row < g_lastSpellValueRow; row++) {
        if (damage_ratio >= g_spellValueCurve[row].m_threshold)
            break;
    }

    power_limit = damage_ratio * g_spellValueCurve[row].m_slope
        + g_spellValueCurve[row].m_intercept;
    knowledge_limit = damage_ratio * g_spellValueCurve[times_castable].m_castCurve;
    if (power_limit > knowledge_limit)
        return static_cast<long>(static_cast<double>(combat_value) * knowledge_limit);
    return static_cast<long>(static_cast<double>(combat_value) * power_limit);
}

long type_spellvalue::get_mass_damage_spell_value(SpellID spell, TSkillMastery mastery,
    long times_castable) const
{
    long immune_value = 0;
    int i;
    TCreatureType creature;
    double effect;
    long value;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        creature = our_hero->heroArmy.armies[i];
        if (creature == eCreatureNone)
            continue;
        effect = get_spell_work_chance(spell, creature, our_hero, NULL);
        immune_value += (1.0 - effect)
            * akCreatureTypeTraits[creature].AI_value
            * our_hero->heroArmy.numTroops[i];
    }
    if (immune_value == 0)
        return 0;

    value = immune_value - stack_value;
    value += get_damage_spell_value(spell, mastery, times_castable, immune_value);
    if (value < 0)
        return 0;
    return value;
}

// Four casts lasting four rounds each give 16 rounds to spend.
// A single-target spell gets two full sets of seven, starting with
// the most valuable stacks. Here all three stacks are eligible.
//
//    rounds credited     best stack    next    last
//    single target           7           7       0
//    whole army              7           7       7
//
// At seven rounds an AI value of 20 gives a fifth of the stack's
// value (7 * 20 / 700).
long type_spellvalue::get_enchantment_value(SpellID spell, TSkillMastery mastery,
    long times_castable) const
{
    const int roundsPerStack = 7;
    const TSpellTraits& traits = akSpellTraits[spell];
    bool coversWholeArmy = false;
    long casts;
    long totalDuration;
    long i;
    long total;
    coversWholeArmy = !SpellTargetsASingleArmy(spell, mastery);
    totalDuration = times_castable * duration;
    if (coversWholeArmy) {
        casts = list.size();
        if (totalDuration > roundsPerStack)
            totalDuration = roundsPerStack;
    } else if (totalDuration < roundsPerStack) {
        casts = 1;
    } else {
        casts = totalDuration / roundsPerStack;
        if (casts > duration)
            casts = duration;
        totalDuration = roundsPerStack;
    }

    total = 0;
    for (i = 0; i < list.size() && i < casts; i++) {
        if (traits.m_karma > 0
            && get_spell_work_chance(spell, list[i].type, our_hero, NULL) == 0.0)
            continue;
        total += traits.m_AI_value[mastery] * list[i].value
            * totalDuration;
    }
    return total / (roundsPerStack * 100);
}

long type_spellvalue::get_summoning_value(long damage, long times_castable) const
{
    const double maxArmiesPerCast = 0.9;
    const double maxArmiesSummoned = 3.9;
    double damage_ratio = static_cast<double>(damage * g_armyValuePerDamage);
    damage_ratio /= static_cast<double>(stack_value);
    if (damage_ratio > maxArmiesPerCast)
        damage_ratio = maxArmiesPerCast;
    if (times_castable >= g_spellValueRowCount)
        times_castable = g_lastSpellValueRow;
    double knowledge_limit =
        damage_ratio * g_spellValueCurve[times_castable].m_castCurve;
    if (knowledge_limit > maxArmiesSummoned)
        knowledge_limit = maxArmiesSummoned;
    return static_cast<long>(static_cast<double>(stack_value) * knowledge_limit);
}

long type_spellvalue::get_raw_spell_value(SpellID spell) const
{
    const TSpellTraits* traits = &akSpellTraits[spell];
    // Retail bug: this takes the magic of the ground the hero stands on. On
    // Magic Plains every school already counts as Expert, so learning one
    // looks worthless and scrolls look too good until the hero steps off.
    TSkillMastery mastery = our_hero->get_spell_level(spell);
    long timesCastable;
    int cost = our_hero->GetManaCost(spell, NULL, MAGIC_TERRAIN_INVALID);
    if (cost > mana)
        return 0;

    const int castsForFreeSpell = 1000;
    timesCastable = cost > 0 ? mana / cost : castsForFreeSpell;
    switch (traits->m_flags & SPELL_FLAG_AI_CLASS_MASK) {
    case SPELL_FLAG_AI_DAMAGE:
        return get_damage_spell_value(spell, mastery, timesCastable, stack_value);
    case SPELL_FLAG_AI_DAMAGE_ONCE:
        return get_damage_spell_value(spell, mastery, 1, stack_value);
    case SPELL_FLAG_AI_MASS_DAMAGE:
        return get_mass_damage_spell_value(spell, mastery, timesCastable);
    case SPELL_FLAG_AI_ENCHANTMENT:
        return get_enchantment_value(spell, mastery, timesCastable);
    case SPELL_FLAG_AI_SUMMONING:
        return get_summoning_value(
            (power + mastery) * traits->m_AI_value[mastery], timesCastable);
    case SPELL_FLAG_AI_SPECIAL:
        return static_cast<long>(stack_value * traits->m_AI_value[mastery]
            * (sqrt(static_cast<double>(timesCastable)) * 0.001 + 0.009));
    }
    return 1;
}

void type_spellvalue::fill_creature_value_list()
{
    int i;
    type_creature_value creature;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        creature.type = our_hero->heroArmy.armies[i];
        if (creature.type != eCreatureNone) {
            creature.amount = our_hero->heroArmy.numTroops[i];
            creature.value = akCreatureTypeTraits[creature.type].AI_value
                * creature.amount;
            list.push_back(creature);
        }
    }
    std::sort(list.begin(), list.end(),
              std::greater<type_creature_value>());
}

long type_spellvalue::get_best_spell_value(long bits) const
{
    int spell;
    long value;
    long best = 0;
    bool capped = false;
    if (our_hero->IsWieldingArtifact(eArtifactRecantersCloak))
        capped = true;
    if (power == 0)
        return 0;

    for (spell = 0; spell < kNumSpells; spell++) {
        if (!our_hero->SpellIsAvailable(spell))
            continue;
        if (!(akSpellTraits[spell].m_flags & bits))
            continue;
        if (capped && akSpellTraits[spell].m_level > MAX_SPELL_LEVEL_WITH_RECANTERS_CLOAK)
            continue;
        value = get_raw_spell_value(SpellID(spell));
        if (value > best)
            best = value;
    }
    return best;
}

long AI_get_spell_value(const hero* our_hero, SpellID spell)
{
    type_spellvalue caster(our_hero);
    if (!caster.can_cast_spells())
        return 0;

    long raw = caster.get_raw_spell_value(spell);
    long damageClass = akSpellTraits[spell].m_flags & SPELL_FLAG_AI_ANY_DAMAGE;
    if (damageClass == 0)
        return raw;

    long best = caster.get_best_spell_value(damageClass);
    if (best >= raw)
        return 1;
    return raw - best;
}

// Change one or more attributes temporarily and score the improvement
// over the best spell the hero could cast before the change.
long type_spellvalue::get_value_of_increase(long base_value,
    long power_change, long duration_change, long mana_change)
{
    power += power_change;
    duration += duration_change;
    mana += mana_change;
    long increased = get_best_spell_value(SPELL_FLAG_AI_CLASS_MASK);
    power -= power_change;
    duration -= duration_change;
    mana -= mana_change;
    return increased - base_value;
}

float value_of_experience(const hero* current_hero, const armyGroup& current_army)
{
    int increment = current_hero->GetExperienceIncrement();
    float armyValue = float(current_army.get_AI_value());
    return (float(gHeroGoldCost) + armyValue) / float(increment * 40);
}

void AI_set_hero_bonuses(hero* our_hero)
{
    type_spellvalue caster(our_hero);

    our_hero->turnExperienceToRVRatio =
        value_of_experience(our_hero, our_hero->heroArmy);

    long baseValue = caster.get_best_spell_value(SPELL_FLAG_AI_CLASS_MASK);
    long value = caster.get_value_of_increase(baseValue, 1, 1, 0);
    value = max(value, 10);
    our_hero->set_value_of_power(value);
    value = caster.get_value_of_increase(baseValue, 0, 1, 0);
    our_hero->set_value_of_duration(value);
    value = caster.get_value_of_increase(baseValue, 0, 0, 30) / 3;
    value = max(value, 10);
    our_hero->set_value_of_knowledge(value);

    long initialMana = caster.get_mana();
    caster.set_mana(our_hero->mana);
    baseValue = caster.get_best_spell_value(SPELL_FLAG_AI_CLASS_MASK);

    if (our_hero->mana >= initialMana)
        our_hero->set_value_of_well(0);
    else
        our_hero->set_value_of_well(caster.get_value_of_increase(
            baseValue, 0, 0, initialMana - our_hero->mana));

    if (our_hero->mana >= 2 * initialMana)
        our_hero->set_value_of_spring(0);
    else
        our_hero->set_value_of_spring(caster.get_value_of_increase(
            baseValue, 0, 0, 2 * initialMana - our_hero->mana));
}

// Average the enabled artifacts after the war machines.
void philAI::GetTurnAIVars(int whichPlayer)
{
    iCurHourGlassPhase = 0;
    iSandAnim = 0;

    int heroIndex;
    // Never read.
    // Cleared with the two artifact totals.
    int unused;
    hero* currentHero;
    int artifactId;
    long artifactCount;
    long totalArtifactValue;

    for (heroIndex = 0; heroIndex < gpCurPlayer->numHeroes; ++heroIndex) {
        currentHero = gpGame->GetHero(gpCurPlayer->heroes[heroIndex]);
        AI_set_hero_bonuses(currentHero);
    }

    unused = 0;
    artifactCount = 0;
    totalArtifactValue = 0;
    for (artifactId = eArtifactFirstAidTent + 1;
         artifactId < kNumArtifacts; ++artifactId) {
        if (akArtifactTraits[artifactId].m_disabled)
            continue;
        ++artifactCount;
        type_artifact artifact(static_cast<TArtifact>(artifactId));
        totalArtifactValue +=
            AI_get_value_of_artifact(artifact, whichPlayer);
    }
    gpCurPlayer->ai.turnValueOfAvgArtifact = static_cast<float>(
        (static_cast<double>(totalArtifactValue)) / artifactCount);

    if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY) {
        type_AI_player::set_attack_bonuses(1.0f, -0.4f);
    } else {
        type_AI_player::set_attack_bonuses(
            0.75f - gpGame->sSetup.difficulty * 0.25f,
            gpGame->sSetup.difficulty * 0.25f + 0.25f);
    }
}

long hero::get_value_of_spell(SpellID spell) const
{
    return value_of_learning(this, spell);
}

static int NetValueOfArtifact(const hero* current_hero, int artifact_value,
    int gold_cost, int resource_cost, EGameResource resource_type)
{
    playerData* player = &gpGame->player[current_hero->playerOwner];
    long* funds = player->resources;
    if (funds[GOLD] < gold_cost || funds[resource_type] < resource_cost)
        return 0;
    return static_cast<int>(
        static_cast<double>(artifact_value)
        - static_cast<double>(gold_cost) * player->ai.resource_value[GOLD]
        - static_cast<double>(resource_cost)
            * player->ai.resource_value[resource_type]);
}

// An existing stack of the upgraded creature adds a 20 percent premium.
static int ComputeUpgradeValue(hero* current_hero, int iSourceType, int iDestType)
{
    int number = current_hero->CreatureTypeCount(iSourceType);
    if (number == 0)
        return 0;
    int value = number * (akCreatureTypeTraits[iDestType].AI_value
                          - akCreatureTypeTraits[iSourceType].AI_value);
    if (current_hero->CreatureTypeCount(iDestType) != 0)
        value = static_cast<int>(value * 1.2);
    return value;
}

// Price the two skill points as two levels of experience.
static int ValueOfArena(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->VisitedArena(cell))
        return 0;
    int experienceValue =
        2 * current_hero->GetExperienceIncrement();
    return static_cast<int>(
        experienceValue * current_hero->turnExperienceToRVRatio);
}

static long value_of_custom_item(const hero* current_hero, NewmapCell* cell, long item_value)
{
    TreasureData* treasure = gpAdvManager->get_treasure_data(cell);
    if (treasure->HasCustomGuardians)
        return item_value
            + AI_value_of_combat(current_hero, NULL, treasure->Guardians,
                                 NULL, cell);
    return item_value;
}

// Price custom and guarded artifacts separately. An ordinary artifact
// may be free, require a skill or cost resources.
static int ValueOfMapArtifact(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->get_number_in_backpack(true)
            >= HERO_BACKPACK_CAPACITY)
        return 0;

    TArtifact artifactId = cell->GetArtifactIndex();
    int value = AI_get_value_of_artifact(artifactId, current_hero->playerOwner);
    const int minimumArtifactValue = 10;
    if (value < minimumArtifactValue)
        value = minimumArtifactValue;

    if (cell->IsCustomized())
        return value_of_custom_item(current_hero, cell, value);

    if (cell->IsDefendedArtifact()) {
        TCreatureType defender = cell->GetArtifactDefender();
        short quantity = cell->artifact_info.guard_qty;
        int combatValue = 0;
        armyGroup monsters(defender, quantity);
        combatValue = value
            + AI_value_of_combat(current_hero, NULL, monsters, NULL, cell);
        return combatValue;
    }

    switch (cell->GetArtifactPrice()) {
    case const_free_artifact:
        return value;
    case const_artifact_requires_wisdom:
        if (current_hero->SSLevel[eSecSkillWisdom] > eMasteryNone)
            return value;
        return 0;
    case const_artifact_requires_leadership:
        if (current_hero->SSLevel[eSecSkillLeadership] > eMasteryNone)
            return value;
        return 0;
    case const_artifact_costs_2000:
        return NetValueOfArtifact(current_hero, value, 2000, 0, WOOD);
    case const_artifact_costs_2500:
        return NetValueOfArtifact(current_hero, value, 2500, 3,
                                  cell->GetArtifactResourceCost());
    case const_artifact_costs_3000:
        return NetValueOfArtifact(current_hero, value, 3000, 5,
                                  cell->GetArtifactResourceCost());
    }
    return 0;
}

// The caller checks Wisdom before asking what the spell is worth.
static int ValueOfSpell(const hero* current_hero, SpellID spell)
{
    if (current_hero->is_in_spellbook(spell)
        || !current_hero->IsWieldingArtifact(eArtifactSpellbook))
        return 0;
    return AI_get_spell_value(current_hero, spell);
}

static long value_of_learning(const hero* current_hero, SpellID spell)
{
    if (akSpellTraits[spell].m_level > current_hero->SSLevel[eSecSkillWisdom]
                                          + MAX_SPELL_LEVEL_WITHOUT_WISDOM)
        return 0;
    return ValueOfSpell(current_hero, spell);
}

static int ValueOfBlackBox(const hero* current_hero, NewmapCell* cell)
{
    int i;
    int value = 0;
    BlackBoxData* blackBox = cell->get_black_box();
    int primarySkillValue;
    TSecondarySkill skill;
    int level;
    TCreatureType creature;

    if (blackBox->HasCustomGuardians) {
        value = AI_value_of_combat(
            current_hero, NULL, blackBox->Guardians, NULL, cell);
    }

    if (blackBox->ExperienceBonus > 0) {
        value += blackBox->ExperienceBonus
            * current_hero->turnExperienceToRVRatio;
    }

    value += AI_resource_cost(current_hero->playerOwner, blackBox->ResQty);

    primarySkillValue = static_cast<int>(
        current_hero->GetExperienceIncrement()
        * current_hero->turnExperienceToRVRatio);
    for (i = 0; i < kNumPrimarySkills; ++i) {
        if (blackBox->PrimarySkillBonus[i] > 0)
            value += blackBox->PrimarySkillBonus[i]
                * primarySkillValue;
    }

    for (i = 0; i < blackBox->SecondarySkills.size(); ++i) {
        skill = blackBox->SecondarySkills[i].type;
        level = blackBox->SecondarySkills[i].level;
        if (current_hero->SSLevel[skill] == eMasteryNone
            && current_hero->numSSs < kNumSecSkillsPerHero)
            value += level * primarySkillValue;
        else if (current_hero->SSLevel[skill] > eMasteryNone
                 && current_hero->SSLevel[skill] < level)
            value += (level - current_hero->SSLevel[skill])
                * primarySkillValue;
    }

    value += blackBox->Artifacts.size()
        * gpCurPlayer->ai.turnValueOfAvgArtifact;

    if (current_hero->IsWieldingArtifact(
            eArtifactSpellbook)) {
        for (i = 0; i < blackBox->Spells.size(); ++i) {
            value += value_of_learning(current_hero, blackBox->Spells[i]);
        }
    }

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        creature = blackBox->Creatures.armies[i];
        if (creature == eCreatureNone)
            continue;
        if (current_hero->heroArmy.CanJoin(creature)) {
            value += akCreatureTypeTraits[creature].AI_value
                * blackBox->Creatures.numTroops[i];
        }
    }
    return value;
}

static long value_of_bank(const hero* current_hero, NewmapCell* cell)
{
    type_creature_bank& bank = cell->get_creature_bank();
    if (cell->creature_bank_info.empty)
        return 0;

    long value = 0;
    value = AI_value_of_combat(current_hero, NULL, bank.guards, NULL, cell);
    if (value <= AI_DEFEAT_CUTOFF)
        return value;

    value += AI_resource_cost(current_hero->playerOwner, bank.resources);

    if (bank.reward_creatures > 0)
        value += bank.reward_creatures
            * akCreatureTypeTraits[bank.reward_creature].AI_value;

    value += bank.artifacts.size() * gpCurPlayer->ai.turnValueOfAvgArtifact;
    return value;
}

// Campfire size determines both the gold and the other resources.
static int ValueOfCampfire(playerData* player, NewmapCell* cell)
{
    short size = cell->GetCampfireSize();
    return static_cast<int>(
        size * CAMPFIRE_GOLD_PER_RESOURCE * player->ai.resource_value[GOLD]
        + size * player->ai.resource_value[cell->GetCampfireResource()]);
}

static int ValueOfGenerator(const hero* current_hero, int x, int y, int z, NewmapCell* cell, int move_cost)
{
    short generatorId;
    generator current_generator;
    long value = 0;
    generatorId = gpGame->GetGeneratorId(x, y, z);
    current_generator = gpGame->generatorPool[generatorId];

    if (current_generator.get_owner() != giCurPlayer
        && gpGame->OnSameTeam(current_generator.get_owner(),
                              giCurPlayer))
        return 0;
    if (current_generator.get_owner() != giCurPlayer
        && current_generator.guards.HasCreatures()) {
        value = AI_value_of_combat(current_hero, NULL,
                                   current_generator.guards, NULL, cell);
        if (value <= AI_DEFEAT_CUTOFF)
            return value;
    }

    type_AI_creature_purchaser purchaser(current_hero->playerOwner,
                                          &current_generator);
    long purchaseValue;
    bool hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    purchaseValue = purchaser.get_purchase_value(
        &current_hero->heroArmy,
        current_hero->GetMorale(NULL, false, true), NULL,
        gpCurPlayer->resources, hasAngelicAlliance);

    if (move_cost >= AI_REINFORCEMENT_TRIP_COST
        && current_generator.get_owner() == giCurPlayer
        && purchaser.get_army_increase()
               < current_hero->heroArmy.get_AI_value() / 3)
        purchaseValue = 0;
    value += purchaseValue;

    if (gpGame->sMapHeader.m_victoryCondition.applies_to_player(giCurPlayer)
        && gpGame->sMapHeader.m_victoryCondition.Type == eVCFlagAllCreatureGenerators) {
        if (!gpGame->OnSameTeam(current_generator.get_owner(), giCurPlayer)
            && gpGame->get_creature_alignment(current_generator.type[0]) != eTownNeutral)
            value += AI_OBJECTIVE_VALUE / gpGame->generatorPool.size();
    }
    return value;
}

void AI_PurchaseCreatures(hero* current_hero, generator* current_generator)
{
    type_AI_creature_purchaser purchaser(current_hero->playerOwner,
                                         current_generator);
    bool hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    purchaser.do_purchase(&current_hero->heroArmy,
                          current_hero->GetMorale(NULL, false, true), NULL,
                          gpCurPlayer->resources, true,
                          hasAngelicAlliance);
}

static int ValueOfDefenseTower(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->DefenseTowerFlags & (1UL << cell->extraInfo))
        return 0;
    return static_cast<int>(
        current_hero->GetExperienceIncrement()
        * current_hero->turnExperienceToRVRatio);
}

static long value_of_recruiting(const hero* current_hero, TCreatureType creature,
                                short amount)
{
    type_AI_creature_purchaser purchaser(
        current_hero->playerOwner, creature, &amount, false);
    bool hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    return purchaser.get_purchase_value(
        &current_hero->heroArmy,
        current_hero->GetMorale(NULL, false, true), NULL,
        gpCurPlayer->resources, hasAngelicAlliance);
}

static long value_of_garrison(const hero* current_hero, NewmapCell* cell)
{
    garrison* currentGarrison = gpGame->GetGarrison(cell->extraInfo);
    if (currentGarrison->playerOwner == current_hero->playerOwner
        && currentGarrison->m_removableTroops) {
        if (gbInCampaign && gpGame->sCampaign.getCurrentCampaign() < CAMPAIGN_AB)
            return 0;

        bool hasAngelicAlliance =
            gpGame->player[current_hero->playerOwner].hasGivenArtifact(
                eArtifactAngelicAlliance);
        type_AI_creature_swapper swapper;
        return swapper.get_swap_value(
            current_hero, &currentGarrison->garrisonArmy, NULL,
            hasAngelicAlliance);
    }

    if (gpGame->OnSameTeam(currentGarrison->playerOwner,
                           current_hero->playerOwner))
        return 0;
    return AI_value_of_combat(
        current_hero, NULL, currentGarrison->garrisonArmy, NULL, cell);
}

// Retail bug: The idol's luck and morale bonuses are fractions of army
// value. Converting the fractions directly to long gives zero even on
// Sunday, when both bonuses apply.
static long value_of_idol(const hero* current_hero, long move_cost)
{
    if (current_hero->flags & hero::HERO_FLAG_IDOL_LUCK)
        return 0;
    if (current_hero->flags & hero::HERO_FLAG_IDOL_MORALE)
        return 0;
    if (move_cost > current_hero->currMobility)
        return 0;

    if (move_cost <= current_hero->currMobility) {
        if (gpGame->day == DAY_OF_WEEK_SUNDAY)
            return static_cast<long>(
                AI_value_of_morale(
                    current_hero->GetMorale(NULL, false, true), 1)
                + AI_value_of_luck(
                    current_hero->GetLuck(NULL, false, true), 1));
        if (gpGame->day & 1)
            return static_cast<long>(AI_value_of_luck(
                current_hero->GetLuck(NULL, false, true), 1));
        return static_cast<long>(AI_value_of_morale(
            current_hero->GetMorale(NULL, false, true), 1));
    }
    // Unreachable.
    // The first movement check already ruled out longer trips.
    return static_cast<long>(
        AI_value_of_morale(current_hero->GetMorale(NULL, false, true), 1)
        + AI_value_of_luck(current_hero->GetLuck(NULL, false, true), 1) / 2);
}

// Expected haul from flotsam is 175 gold and five wood.
static int ValueOfFlotsam(playerData* player)
{
    return static_cast<int>(
        175.0 * player->ai.resource_value[GOLD]
        + 5.0 * player->ai.resource_value[WOOD]);
}

static int ValueOfGarden(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->GardenOfRevelationFlags & (1UL << cell->extraInfo))
        return 0;
    return current_hero->get_value_of_knowledge();
}

static int ValueOfLeanTo(NewmapCell* cell, playerData* player)
{
    if (player->LeanToFlags & (1UL << cell->GetItemId()))
        return 0;
    return 3 * player->ai.average_resource_value;
}

// AI_value_of_combat gives -1000000000 for a defeat. At -500000000
// or worse, skip the rest of the valuation unless the player has no
// towns. Then even two predicted defeats can leave a gain.
//
//    town bonus                            +5000000
//    garrison fight                        -2500000
//    visiting hero (value_of_hero_event)   -1250000
//    before income and other bonuses       +1250000
static long value_of_enemy_town(const hero* current_hero, const town* enemy_town, short move_cost, NewmapCell* cell)
{
    long townValue = 0;
    playerData* player = current_hero->get_player();
    hero* defendingHero = NULL;
    long combatValue;
    int* siloIncome;
    bool include_growth;
    int dwelling;
    long population;
    long profit;
    int creature_cost[NUM_RESOURCES];
    TCreatureType creature;
    if (enemy_town->garrisonHero >= 0)
        defendingHero = gpGame->GetHero(enemy_town->garrisonHero);

    combatValue = AI_value_of_combat(
        current_hero, defendingHero, enemy_town->get_army(), enemy_town,
        cell);
    if (combatValue <= AI_DEFEAT_CUTOFF) {
        if (player->numTowns > 0)
            return combatValue;
        combatValue = -AI_OBJECTIVE_VALUE / 2;
    }

    townValue = static_cast<long>(
        enemy_town->get_gold_income(false) * player->ai.resource_value[GOLD] * 3.0);
    if (enemy_town->HasBuilding(MARKETPLACE_SILO_ID, false)) {
        siloIncome = enemy_town->get_silo_income();
        townValue += 3 * AI_resource_cost(player, siloIncome);
    }

    include_growth = false;
    if (gpGame->day
            + (move_cost - current_hero->currMobility)
                / current_hero->maxMobility
        >= DAY_OF_WEEK_SUNDAY)
        include_growth = true;
    for (dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; dwelling++) {
        population = enemy_town->population[dwelling];
        if (include_growth)
            population += enemy_town->get_growth_rate(dwelling);

        if (population > 0) {
            creature = gDwellingType[enemy_town->townType][dwelling];
            GetMonsterCost(creature, creature_cost);
            profit = akCreatureTypeTraits[creature].AI_value
                - AI_resource_cost(player, creature_cost);
            if (profit > 0)
                townValue += population * profit;
        }
    }

    townValue += townValue
        * type_AI_player::get_attack_bonus(enemy_town->playerOwner);
    if (player->numTowns == 0)
        townValue += AI_OBJECTIVE_VALUE;
    else
        townValue += AI_OBJECTIVE_VALUE / gpGame->townPool.size();

    const LossConditionStruct& loss = gpGame->sMapHeader.m_lossCondition;
    if (loss.Type == eLCLoseTown
        && loss.TownX == enemy_town->mapX
        && loss.TownY == enemy_town->mapY
        && loss.TownZ == enemy_town->mapZ)
        townValue += AI_OBJECTIVE_VALUE;

    townValue += combatValue;
    return townValue;
}

// A player with no towns will take greater risks to capture one.
// Visits to the player's own heroes are worth a possible troop exchange.
static long value_of_hero_event(const hero* current_hero,
                                       NewmapCell* cell, short x, short y,
                                       short z, short move_cost)
{
    short currentSkill;
    short secondSkill;
    long value;
    hero* second_hero = gpGame->GetHero(cell->extraInfo);
    if (second_hero->playerOwner != current_hero->playerOwner) {
        if (gpGame->OnSameTeam(second_hero->playerOwner, current_hero->playerOwner))
            return 0;

        short townId = static_cast<short>(gpGame->GetTownId(x, y, z));
        long fightValue = AI_value_of_combat(
            current_hero, second_hero, second_hero->heroArmy, NULL, cell);
        if (move_cost <= current_hero->currMobility)
            fightValue = static_cast<long>(
                static_cast<float>(fightValue)
                + static_cast<float>(second_hero->bounty + 10000)
                    * type_AI_player::get_attack_bonus(second_hero->playerOwner));

        if (townId < 0)
            return fightValue;
        town* currentTown = gpGame->GetTown(townId);
        if (fightValue <= AI_DEFEAT_CUTOFF) {
            if (current_hero->get_player()->numTowns > 0)
                return fightValue;
            fightValue = -AI_OBJECTIVE_VALUE / 4;
        }
        return fightValue + value_of_enemy_town(
            current_hero, currentTown, move_cost, cell);
    }

    if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY)
        return 0;

    type_AI_creature_swapper swapper;
    currentSkill = current_hero->get_primary_skill_total();
    secondSkill = second_hero->get_primary_skill_total();
    if (currentSkill > secondSkill) {
        bool hasAngelicAlliance =
            gpGame->player[current_hero->playerOwner].hasGivenArtifact(
                eArtifactAngelicAlliance);
        value = swapper.get_swap_value(
            current_hero, &second_hero->heroArmy, second_hero,
            hasAngelicAlliance) / 2;
        if (move_cost >= current_hero->maxMobility
            && swapper.get_army_increase()
                   < current_hero->heroArmy.get_AI_value())
            return 0;
        return value;
    }
    if (secondSkill > currentSkill) {
        bool hasAngelicAlliance =
            gpGame->player[second_hero->playerOwner].hasGivenArtifact(
                eArtifactAngelicAlliance);
        return swapper.get_swap_value(
            second_hero, &current_hero->heroArmy, current_hero,
            hasAngelicAlliance);
    }
    return 0;
}

// Spend a copy of the player's resources so two upgrades cannot claim
// the same funds. Visiting the fort repeats the checks with real funds.
static long value_of_hill_fort(const hero* current_hero,
                                      long move_cost)
{
    int funds[NUM_RESOURCES];
    int slot;
    int resource;
    long value;
    TCreatureType creature;
    TCreatureType upgrade;
    long cost[NUM_RESOURCES];

    memcpy(funds, gpCurPlayer->resources, sizeof(funds));
    value = 0;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        creature = current_hero->heroArmy.armies[slot];
        if (creature == eCreatureNone)
            continue;

        upgrade = gpGame->get_upgraded_creature_type(creature);
        if (upgrade == eCreatureNone)
            continue;

        get_upgrade_cost(creature, upgrade,
                         current_hero->heroArmy.numTroops[slot], cost);
        cost[GOLD] = static_cast<int>(
            static_cast<float>(cost[GOLD])
            * hill_fort_discount[akCreatureTypeTraits[creature].level]);

        for (resource = 0; resource <= GOLD; ++resource) {
            if (cost[resource] > funds[resource])
                break;
        }
        if (resource <= GOLD)
            continue;

        value += (akCreatureTypeTraits[upgrade].AI_value
                  - akCreatureTypeTraits[creature].AI_value)
            * current_hero->heroArmy.numTroops[slot];
        for (resource = 0; resource <= GOLD; ++resource)
            funds[resource] -= cost[resource];
    }

    if (move_cost > 500
        && 3 * value < current_hero->heroArmy.get_AI_value())
        return 0;
    return value;
}

void AI_visit_hill_fort(hero* current_hero)
{
    long i;
    int resource;
    TCreatureType creature;
    TCreatureType upgrade;
    long cost[NUM_RESOURCES];

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        creature = current_hero->heroArmy.armies[i];
        if (creature == eCreatureNone)
            continue;
        upgrade = gpGame->get_upgraded_creature_type(creature);
        if (upgrade == eCreatureNone)
            continue;

        get_upgrade_cost(creature, upgrade,
                         current_hero->heroArmy.numTroops[i], cost);
        cost[GOLD] = static_cast<int>(static_cast<float>(cost[GOLD])
            * hill_fort_discount[akCreatureTypeTraits[creature].level]);

        for (resource = 0; resource <= GOLD; resource++) {
            if (cost[resource] > gpCurPlayer->resources[resource])
                break;
        }
        if (resource <= GOLD)
            continue;

        for (resource = 0; resource <= GOLD; resource++)
            gpCurPlayer->resources[resource] -= cost[resource];
        current_hero->heroArmy.armies[i] = upgrade;
    }
}

// Price two points each of power and knowledge plus a tenth of army value.
static int ValueOfLibrary(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->LibraryFlags & (1UL << cell->extraInfo))
        return 0;
    if (current_hero->Level
            + LIBRARY_LEVELS_PER_DIPLOMACY * current_hero->SSLevel[eSecSkillDiplomacy]
        < LIBRARY_REQUIRED_LEVEL)
        return 0;
    return current_hero->heroArmy.get_AI_value() * 4 / AI_PRIMARY_SKILL_SCALE
        + current_hero->get_value_of_power() * 2
        + current_hero->get_value_of_knowledge() * 2;
}

static int ValueOfLighthouse(NewmapCell* cell)
{
    if (gpGame->OnSameTeam(
            gpGame->minePool[cell->extraInfo].playerOwner,
            giCurPlayer))
        return 0;
    return 1000;
}

TPrimarySkill AI_ChooseMagicSkill(hero* current_hero)
{
    long power = current_hero->get_value_of_power();
    long knowledge = current_hero->get_value_of_knowledge();
    if (power >= knowledge)
        return ePriSkillPower;
    return ePriSkillKnowledge;
}

static int ValueOfMagicSchool(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->MagicSchoolFlags & (1 << cell->extraInfo))
        return 0;
    playerData* player = current_hero->get_player();
    if (player->resources[GOLD] < SCHOOL_TUITION_GOLD)
        return 0;

    long powerValue = current_hero->get_value_of_power();
    long knowledgeValue = current_hero->get_value_of_knowledge();
    return static_cast<int>(max(powerValue, knowledgeValue)
        - SCHOOL_TUITION_GOLD * player->ai.resource_value[GOLD]);
}

// The AI values the attack point like one level of experience.
static int ValueOfMercenaryCamp(const hero* current_hero,
                                       NewmapCell* cell)
{
    if (current_hero->MercCampFlags & (1UL << cell->extraInfo))
        return 0;
    return static_cast<int>(
        current_hero->GetExperienceIncrement()
        * current_hero->turnExperienceToRVRatio);
}

static int ValueOfMine(const hero* current_hero, NewmapCell* cell)
{
    unsigned long mineId = cell->extraInfo;
    mine* currentMine = &gpGame->minePool[mineId];
    int mineType = currentMine->type;
    long value = 0;
    if (OnMySide(currentMine->playerOwner))
        return 0;

    if (currentMine->m_guards.HasCreatures()) {
        value = AI_value_of_combat(current_hero, NULL, currentMine->m_guards, NULL,
                                   cell);
        if (value <= AI_DEFEAT_CUTOFF)
            return value;
    }

    playerData* player = current_hero->get_player();
    int income = static_cast<int>(
        static_cast<double>(gMineCharacteristics[mineType])
        * player->ai.resource_value[mineType] * 2.0);
    income = static_cast<int>(income + income
        * type_AI_player::get_attack_bonus(currentMine->playerOwner));
    value += income;

    if (gpGame->sMapHeader.m_victoryCondition.Type
            == eVCFlagAllMines)
        value += AI_OBJECTIVE_VALUE / gpGame->minePool.size();
    return value;
}

static long value_of_monsters(const hero* current_hero, NewmapCell* cell, type_point point)
{
    TCreatureType type = TCreatureType(cell->objectIndex);
    short quantity = cell->monster_info.qty;
    long value;
    armyGroup monsters(type, quantity);
    value = AI_value_of_combat(current_hero, NULL, monsters, NULL, cell);
    if (value <= AI_DEFEAT_CUTOFF)
        return value;

    const VictoryConditionStruct& victory = gpGame->sMapHeader.m_victoryCondition;
    if (victory.Type == eVCDefeatMonster
        && victory.MonsterX == point.x
        && victory.MonsterY == point.y
        && victory.MonsterZ == point.z)
        value += AI_OBJECTIVE_VALUE;
    return value;
}

long hero::get_value_of_morale(int value) const
{
    if (heroArmy.HasAllUndead())
        return 0;

    double value_added = AI_value_of_morale(GetMorale(NULL, false, true), value);
    value_added *= heroArmy.get_AI_value()
                   * (get_primary_skill_total() + AI_PRIMARY_SKILL_SCALE)
                   / AI_PRIMARY_SKILL_SCALE;
    return static_cast<long>(value_added);
}

// The AI credits half the movement granted by the visit. If that still
// exceeds the trip cost, the stop is worth 10,000 points before other bonuses.
static int value_of_move_source(const hero* current_hero, long flag,
                                short increase, long& move_cost)
{
    if (current_hero->flags & flag)
        return 0;
    if (move_cost >= increase) {
        move_cost -= increase;
    } else {
        move_cost = 0;
        return 10000;
    }
    return current_hero->get_value_of_morale(1);
}

// Retail bug: If a bonus would exceed +3, the AI replaces the hero's
// current luck with the room left under the cap. A hero already at +3
// gets credit for a gain from zero.
long hero::get_value_of_luck(int value) const
{
    int luck = GetLuck(NULL, false, true);
    if (value + luck > MORALE_LUCK_LIMIT) {
        luck = MORALE_LUCK_LIMIT - luck;
        if (value <= 0)
            return 0;
    }

    double value_added = AI_value_of_luck(luck, value);
    value_added *= heroArmy.get_AI_value()
                   * (get_primary_skill_total() + AI_PRIMARY_SKILL_SCALE)
                   / AI_PRIMARY_SKILL_SCALE;
    return static_cast<long>(value_added);
}

static int value_of_obelisk(NewmapCell* cell, long player_id)
{
    playerData* player;
    long value;
    if (gpGame->obeliskPool[cell->extraInfo] & (1 << player_id))
        return 0;
    if (!gpGame->ultimateValid)
        return 0;

    player = &gpGame->player[player_id];
    if (player->puzzle_guess.x == gpGame->ultimateX
        && player->puzzle_guess.y == gpGame->ultimateY
        && player->puzzle_guess.z
            == static_cast<short>(gpGame->ultimateZ))
        return 0;

    type_artifact grailArtifact(eArtifactHolyGrail);
    value = AI_get_value_of_artifact(grailArtifact, player_id);
    return value / gpGame->numObelisks;
}

static long value_of_magus_hut(long player_id)
{
    return AI_player[player_id].get_magus_hut_value();
}

static int ValueOfPowerSchool(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->PowerSchoolFlags & (1 << cell->extraInfo))
        return 0;
    return current_hero->get_value_of_power();
}

static int ValueOfPrison(NewmapCell* cell, playerData* player)
{
    int heroId;
    long armyValue;
    hero* prisoner;
    if (gpCurPlayer->numHeroes >= playerData::HERO_SLOT_COUNT)
        return 0;
    heroId = cell->extraInfo;
    prisoner = &gpGame->heroPool[heroId];
    armyValue = prisoner->heroArmy.get_AI_value();
    return static_cast<int>(armyValue
        + static_cast<double>(DEFAULT_HERO_GOLD_COST) * player->ai.resource_value[GOLD]);
}

static long value_of_pyramid(const hero* current_hero, NewmapCell* cell)
{
    if (cell->PlayerKnowsCell(current_hero->playerOwner)
        && !cell->pyramid_is_guarded())
        return 0;

    armyGroup monsters;
    long value = 0;
    long count = 0;
    monsters.Add(eCreatureGoldGolem, PYRAMID_GOLD_GOLEMS);
    monsters.Add(eCreatureDiamondGolem, PYRAMID_DIAMOND_GOLEMS);

    if (current_hero->SSLevel[eSecSkillWisdom] >= eMasteryExpert) {
        for (int spell = 0; spell < kNumSpells; spell++) {
            if (akSpellTraits[spell].m_level == PYRAMID_SPELL_LEVEL) {
                if (!current_hero->SpellIsAvailable(spell)) {
                    value += ValueOfSpell(current_hero, SpellID(spell));
                }
                count++;
            }
        }
        value = value / count;
    }

    return AI_value_of_combat(current_hero, NULL, monsters, NULL, cell) + value;
}

static long get_value_of_well(const hero* current_hero, unsigned short move_cost)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_MAGIC_WELL)
        return 0;

    type_point target = current_hero->get_target();
    if (target.is_valid() && move_cost > 300) {
        NewmapCell* cell = gpGame->get_cell(target);
        if (cell->type != MAGIC_WELL && cell->type != MAGIC_SPRING)
            return 0;
    }
    return current_hero->get_value_of_well();
}

// Retail bug: Only the movement appraisal includes army value. The extra
// luck and morale fractions are too small to raise the integer score.
static int ValueOfRallyFlag(const hero* current_hero, long& move_cost)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_RALLY_FLAG)
        return 0;

    return static_cast<int>(
        value_of_move_source(current_hero, hero::HERO_FLAG_VISITED_RALLY_FLAG,
                             RALLY_FLAG_MOVEMENT / 2, move_cost)
        + AI_value_of_luck(
            current_hero->GetLuck(NULL, false, true), 1)
        + AI_value_of_morale(
            current_hero->GetMorale(NULL, false, true), 1));
}

static int ValueOfRefugeeCamp(const hero* current_hero, NewmapCell* cell)
{
    TCreatureType creature = static_cast<TCreatureType>(cell->objectIndex);
    short amount = static_cast<short>(cell->extraInfo);
    return value_of_recruiting(current_hero, creature, amount);
}

void AI_RecruitRefugees(hero* current_hero, TCreatureType type, short& number)
{
    type_AI_creature_purchaser purchaser(current_hero->playerOwner, type, &number,
                                         false);
    bool hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    purchaser.do_purchase(&current_hero->heroArmy,
                          current_hero->GetMorale(NULL, false, true), NULL,
                          gpCurPlayer->resources, true,
                          hasAngelicAlliance);
}

static long ValueOfResource(const hero* current_hero, NewmapCell* cell, playerData* player)
{
    int type = cell->objectIndex;
    long amount;
    long combatValue = 0;
    if (!cell->IsCustomized()) {
        amount = cell->extraInfo;
    } else {
        TreasureData* treasure = gpAdvManager->get_treasure_data(cell);
        amount = cell->custom_resource_info.qty;
        if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies())
            combatValue = AI_value_of_combat(current_hero, NULL,
                treasure->Guardians, NULL, cell);
    }
    if (type == GOLD)
        amount *= GOLD_PER_PILE_UNIT;
    combatValue += amount * player->ai.resource_value[type];
    return combatValue;
}

static int ValueOfSeaChest(const hero* current_hero, NewmapCell* cell)
{
    playerData* player = current_hero->get_player();
    if (current_hero->get_number_in_backpack(true)
            < HERO_BACKPACK_CAPACITY)
        return static_cast<int>(player->ai.turnValueOfAvgArtifact / 10.0f
            + 1200.0 * player->ai.resource_value[GOLD]);
    return static_cast<int>(1200.0 * player->ai.resource_value[GOLD]);
}

// A full backpack changes the estimate from a one-in-five chance of
// an artifact to the value of 200 gold.
static int ValueOfSkeleton(const hero* current_hero, NewmapCell* cell)
{
    unsigned long visited = 1UL << cell->GetItemId();
    if (gpCurPlayer->DeadGuyFlags & visited)
        return 0;

    playerData* player = current_hero->get_player();
    if (current_hero->get_number_in_backpack(true)
            < HERO_BACKPACK_CAPACITY)
        return static_cast<int>(player->ai.turnValueOfAvgArtifact / 5.0f);
    return static_cast<int>(200.0 * player->ai.resource_value[GOLD]);
}

static int ValueOfScroll(const hero* current_hero, NewmapCell* cell)
{
    SpellID spell;
    if (current_hero->get_number_in_backpack(true)
            >= HERO_BACKPACK_CAPACITY)
        return 0;

    int value = 10;
    if (cell->IsCustomized()) {
        TreasureData* treasure = gpAdvManager->get_treasure_data(cell);
        spell = SpellID(cell->custom_spell_scroll_info.spell);
        if (treasure->HasCustomGuardians
                && treasure->Guardians.GetNumArmies() != 0)
            value += AI_value_of_combat(current_hero, NULL,
                treasure->Guardians, NULL, cell);
    } else
        spell = SpellID(cell->extraInfo);

    type_artifact artifact(spell);
    if (!current_hero->SpellIsAvailable(spell))
        value += AI_get_value_of_artifact(artifact, current_hero, false, false);
    return value;
}

static int ValueOfShrine(const hero* current_hero, NewmapCell* cell)
{
    SpellID spell = cell->GetShrineSpell();
    return value_of_learning(current_hero, spell);
}

int AI_VisitSirens(const hero* current_hero, armyGroup& army)
{
    short i;
    TCreatureType creature;
    int troops;
    long total = 0;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        creature = army.armies[i];
        if (creature != eCreatureNone) {
            troops = army.numTroops[i];
            if (troops > 1) {
                army.numTroops[i] = static_cast<short>(
                    static_cast<float>(troops) * 0.7);
                total += akCreatureTypeTraits[creature].hitPoints
                    * (troops - army.numTroops[i]);
            }
        }
    }
    total = static_cast<long>(total
        * current_hero->GetExperienceBonusFactor());
    return total;
}

static int ValueOfSirens(const hero* current_hero)
{
    int experience;
    int oldValue;
    int newValue;
    int value;
    armyGroup army = current_hero->heroArmy;
    oldValue = army.get_AI_value();
    experience = AI_VisitSirens(current_hero, army);
    newValue = army.get_AI_value();
    value = oldValue - newValue;
    value = value
        * (current_hero->get_primary_skill_total() + AI_PRIMARY_SKILL_SCALE)
        / AI_PRIMARY_SKILL_SCALE;
    if (current_hero->turnExperienceToRVRatio == 0.0f)
        return -value;
    return static_cast<int>(experience
        * value_of_experience(current_hero, army) - value);
}

static int ValueOfStables(const hero* current_hero, long& move_cost)
{
    int value = 0;
    if (!(current_hero->flags & hero::HERO_FLAG_VISITED_STABLES)) {
        short movementValue = static_cast<short>(
            stables_bonus * (DAYS_PER_WEEK + 1 - gpGame->day) / 2);
        if (move_cost >= movementValue) {
            move_cost -= movementValue;
            value = 50;
        } else {
            move_cost = 0;
            value = 10000;
        }
    }

    return value + ComputeUpgradeValue(const_cast<hero*>(current_hero),
                                       eCreatureCavalier, eCreatureChampion);
}

static long value_of_reinforcing(const hero* current_hero, town* current_town, short move_cost)
{
    long swapValue;
    long purchaseValue;
    playerData* player = &gpGame->player[current_hero->playerOwner];
    type_AI_creature_purchaser purchaser(current_hero->playerOwner,
                                         current_town);

    hero* garrisonHero = NULL;
    if (current_town->garrisonHero >= 0)
        garrisonHero = gpGame->GetHero(current_town->garrisonHero);

    bool hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    swapValue = purchaser.get_swap_value(
        current_hero,
        &current_town->get_army(), garrisonHero,
        hasAngelicAlliance);
    purchaseValue = purchaser.get_purchase_value(
        &current_hero->heroArmy, current_hero->GetMorale(NULL, false, true),
        &current_town->get_army(), player->resources,
        hasAngelicAlliance);

    if (move_cost >= AI_REINFORCEMENT_TRIP_COST) {
        if (purchaser.get_army_increase()
            < current_hero->heroArmy.get_AI_value() / 3)
            return 0;
    }

    return swapValue / 2 + purchaseValue;
}

// An allied town can teach spells and skills too. Each hero can collect
// the town's permanent attribute bonus only once.
static long valueOfTownVisitBonuses(const hero* currentHero, town* currentTown)
{
    long value = 0;
    if (currentTown->townType == eTownConflux
        && currentTown->HasBuilding(MAGIC_UNIVERSITY_ID, true)) {
        t_magic_university university;
        value += valueOfUniversity(currentHero, &university, true);
    }

    if (currentTown->HasBuilding(MAGE_GUILD_ID, true)) {
        if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
            if (gpCurPlayer->resources[GOLD] >= SPELLBOOK_GOLD_COST)
                value += 1000;
        } else {
            // Retail bug: a Conflux with the Aurora Borealis teaches every
            // spell, but only those of the Mage Guild are counted.
            for (int level = 0;
                 level < currentHero->SSLevel[eSecSkillWisdom]
                             + MAX_SPELL_LEVEL_WITHOUT_WISDOM
                 && level <= currentTown->mageLevel;
                 level++) {
                for (int slot = 0;
                     slot < currentTown->maxTownSpellAvailable[level];
                     slot++) {
                    SpellID spell = currentTown->townSpells[level][slot];
                    if (!currentHero->is_in_spellbook(spell))
                        value += AI_get_spell_value(currentHero, spell);
                }
            }
        }
    }

    if (!currentHero->TownSpecialGrantedMask[currentTown->id]) {
        switch (currentTown->townType) {
        case eTownTower:
            if (currentTown->HasBuilding(const_wall_of_glyphic_knowledge, true))
                value += currentHero->get_value_of_knowledge();
            break;
        case eTownInferno:
            if (currentTown->HasBuilding(const_order_of_pain, true))
                value += currentHero->get_value_of_power();
            break;
        case eTownDungeon:
            if (currentTown->HasBuilding(const_academy_of_battle_scholars, true))
                value += currentHero->turnExperienceToRVRatio * 1000.0f;
            break;
        case eTownStronghold:
            if (currentTown->HasBuilding(const_hall_of_valhalla, true))
                value += currentHero->GetExperienceIncrement()
                    * currentHero->turnExperienceToRVRatio;
            break;
        case eTownFortress:
            if (currentTown->HasBuilding(const_defense_cage, true))
                value += currentHero->GetExperienceIncrement()
                    * currentHero->turnExperienceToRVRatio;
            break;
        }
    }
    return value;
}

static long value_of_town(const hero* current_hero, int x, int y, int z, short move_cost)
{
    short town_id = static_cast<short>(gpGame->GetTownId(x, y, z));
    NewmapCell* cell = gpGame->get_cell(
        type_point(static_cast<short>(x), static_cast<short>(y),
                   static_cast<short>(z)));
    if (town_id < 0)
        return 0;

    town* currentTown = gpGame->GetTown(town_id);
    if (currentTown->playerOwner != current_hero->playerOwner) {
        // Never read.
        // The game appraises combat with the visiting hero and discards the score.
        long combatValue = 0;
        if (OnMySide(currentTown->playerOwner))
            return valueOfTownVisitBonuses(current_hero, currentTown);

        if (currentTown->occupyingHero >= 0) {
            hero* visitingHero =
                gpGame->GetHero(currentTown->occupyingHero);
            combatValue = AI_value_of_combat(current_hero, visitingHero,
                                             visitingHero->heroArmy, NULL,
                                             cell);
        }
        return value_of_enemy_town(current_hero, currentTown, move_cost,
                                   cell);
    }

    long value = value_of_reinforcing(current_hero, currentTown, move_cost);
    value += valueOfTownVisitBonuses(current_hero, currentTown);

    VictoryConditionStruct& victory = gpGame->sMapHeader.m_victoryCondition;
    if (current_hero->HasArtifact(eArtifactHolyGrail)
        && currentTown->is_legal_building(HOLY_GRAIL_ID)
        && !currentTown->HasBuilding(HOLY_GRAIL_ID, false)) {
        if (victory.Type == eVCBuildHolyGrailStruct) {
            if (victory.TownX == currentTown->mapX
                && victory.TownY == currentTown->mapY
                && victory.TownZ == currentTown->mapZ) {
                value += AI_OBJECTIVE_VALUE;
            }
        } else {
            value += AI_get_value_of_artifact(eArtifactHolyGrail,
                                              current_hero->playerOwner);
        }
    }

    if (victory.Type == eVCTransportArtifact
        && victory.applies_to_player(giCurPlayer)
        && victory.TownX == currentTown->mapX
        && victory.TownY == currentTown->mapY
        && victory.TownZ == currentTown->mapZ
        && current_hero->HasArtifact(victory.ArtifactNum)) {
        value += AI_OBJECTIVE_VALUE;
    }

    if (currentTown->threatening_heroes > 0) {
        if (victory.Type == eVCCaptureTown
            && victory.TownX == currentTown->mapX
            && victory.TownY == currentTown->mapY
            && victory.TownZ == currentTown->mapZ) {
            value += AI_OBJECTIVE_VALUE;
        } else {
            value += AI_OBJECTIVE_VALUE / gpGame->townPool.size();
        }
    }

    hero* garrisonHero = NULL;
    if (currentTown->garrisonHero >= 0)
        garrisonHero = gpGame->GetHero(currentTown->garrisonHero);

    if (garrisonHero) {
        // A garrison hero can use Legion artifacts to increase recruitment.
        static const TArtifact legion_artifacts[5] = {
            eArtifactLegsOfLegion, eArtifactHipsOfLegion,
            eArtifactTorsoOfLegion, eArtifactArmsOfLegion,
            eArtifactHeadOfLegion
        };
        for (int i = 0; i < 5; ++i) {
            if (current_hero->HasArtifact(legion_artifacts[i])) {
                value += AI_get_equip_value(
                    type_artifact(legion_artifacts[i]), garrisonHero, true);
            }
        }
    }

    if (gpCurPlayer->numHeroes > 1 && gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY
        && (!garrisonHero
            || garrisonHero->get_primary_skill_total() * 5 / 4
               < current_hero->get_primary_skill_total())
        && should_garrison_town(current_hero, currentTown)) {
        if (victory.Type == eVCCaptureTown
            && victory.TownX == currentTown->mapX
            && victory.TownY == currentTown->mapY
            && victory.TownZ == currentTown->mapZ) {
            value += AI_OBJECTIVE_VALUE;
        } else {
            value += AI_OBJECTIVE_VALUE / gpGame->townPool.size();
        }
    }

    value = min(value, AI_OBJECTIVE_VALUE);
    return value;
}

bool AI_bribe_monsters(const hero* current_hero, NewmapCell* cell,
    TCreatureType type, short amount, long gold_cost)
{
    long fightWorth;
    long bribeWorth;
    armyGroup monsters(type, amount);
    playerData* player = current_hero->get_player();
    bribeWorth = static_cast<long>(monsters.get_AI_value()
        - gold_cost * player->ai.resource_value[GOLD]);
    fightWorth = AI_value_of_combat(current_hero, NULL, monsters, NULL, cell);
    return bribeWorth > fightWorth;
}

bool AI_choose_resource_or_experience(const hero* current_hero,
    EGameResource resource, int amount, int experience)
{
    experience = static_cast<int>(
        experience * current_hero->turnExperienceToRVRatio);
    amount = static_cast<int>(
        amount * current_hero->get_player()->ai.resource_value[resource]);
    return amount > experience;
}

static int ValueOfTreasure(const hero* current_hero)
{
    int experiencePart;
    int goldPart;
    int value = 0;
    playerData* player = current_hero->get_player();
    experiencePart = static_cast<int>(
        160.0f * current_hero->turnExperienceToRVRatio);
    goldPart = static_cast<int>(320.0 * player->ai.resource_value[GOLD]);
    if (experiencePart > goldPart)
        value = experiencePart;
    else
        value = goldPart;
    experiencePart = static_cast<int>(
        320.0f * current_hero->turnExperienceToRVRatio);
    goldPart = static_cast<int>(480.0 * player->ai.resource_value[GOLD]);
    if (experiencePart > goldPart)
        value += experiencePart;
    else
        value += goldPart;

    experiencePart = static_cast<int>(
        465.0f * current_hero->turnExperienceToRVRatio);
    goldPart = static_cast<int>(620.0 * player->ai.resource_value[GOLD]);
    if (experiencePart > goldPart)
        value += experiencePart;
    else
        value += goldPart;
    value = static_cast<int>(value
        + player->ai.turnValueOfAvgArtifact / 20.0f);
    return value;
}

// An unknown tree has three possible prices, including a free visit.
// Cap the expected fee at two thirds of the value of a level. Once
// the price is known, check whether the player can actually pay it.
static int ValueOfTree(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->TreeOfKnowledgeFlags & (1 << cell->GetItemId()))
        return 0;

    int levelValue = current_hero->GetExperienceIncrement();
    playerData* player = current_hero->get_player();
    levelValue = static_cast<int>(static_cast<float>(levelValue)
        * current_hero->turnExperienceToRVRatio);

    if (cell->PlayerKnowsCell(current_hero->playerOwner)) {
        switch (cell->GetTreePrice()) {
        case const_tree_wants_gold:
            if (gpCurPlayer->resources[GOLD] < TREE_OF_KNOWLEDGE_GOLD_COST)
                return 0;
            return static_cast<int>(levelValue
                - TREE_OF_KNOWLEDGE_GOLD_COST * player->ai.resource_value[GOLD]);
        case const_tree_wants_gems:
            if (gpCurPlayer->resources[GEMS] < TREE_OF_KNOWLEDGE_GEM_COST)
                return 0;
            return static_cast<int>(levelValue
                - TREE_OF_KNOWLEDGE_GEM_COST * player->ai.resource_value[GEMS]);
        default:
            return levelValue;
        }
    }

    int expectedPrice = static_cast<int>(
        (TREE_OF_KNOWLEDGE_GOLD_COST * player->ai.resource_value[GOLD]
         + TREE_OF_KNOWLEDGE_GEM_COST * player->ai.resource_value[GEMS])
        / const_tree_price_count);
    if (expectedPrice > levelValue * 2 / 3)
        expectedPrice = levelValue * 2 / 3;
    return levelValue - expectedPrice;
}

static int value_of_wagon(NewmapCell* cell, long player_id)
{
    if (cell->PlayerKnowsCell(static_cast<short>(player_id)))
        return 0;
    playerData* player = &gpGame->player[player_id];
    return static_cast<int>(
        gpCurPlayer->ai.turnValueOfAvgArtifact * 2.0f / 5.0f
        + player->ai.average_resource_value * 7 / 4);
}

static int value_of_war_school(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->WarSchoolFlags & (1 << cell->extraInfo))
        return 0;
    playerData* player = current_hero->get_player();
    if (player->resources[GOLD] < SCHOOL_TUITION_GOLD)
        return 0;
    return static_cast<int>(
        static_cast<float>(
            current_hero->GetExperienceIncrement())
        * current_hero->turnExperienceToRVRatio
        - SCHOOL_TUITION_GOLD * player->ai.resource_value[GOLD]);
}

static long get_value_of_spring(const hero* current_hero, const NewmapCell* cell,
                         unsigned short move_cost)
{
    if (!cell->MagicSpringIsFull())
        return 0;

    type_point target = current_hero->get_target();
    if (target.is_valid() && move_cost > 300) {
        NewmapCell* destination = gpGame->get_cell(target);
        if (destination->type != MAGIC_WELL
            && destination->type != MAGIC_SPRING)
            return 0;
    }
    return current_hero->get_value_of_spring();
}

static int value_of_witch_hut(const hero* current_hero, NewmapCell* cell)
{
    if (cell->PlayerKnowsCell(current_hero->playerOwner)) {
        if (current_hero->numSSs >= kNumSecSkillsPerHero)
            return 0;
        int skill = cell->get_witch_skill();
        if (skill == eSecSkillNone)
            return 0;
        if (current_hero->SSLevel[skill] != eMasteryNone)
            return 0;
        if (!wants_skill(current_hero, TSecondarySkill(skill), true))
            return 0;
        return get_skill_value(current_hero, TSecondarySkill(skill), true);
    }
    return static_cast<int>(
        static_cast<float>(
            current_hero->GetExperienceIncrement())
        * current_hero->turnExperienceToRVRatio);
}

// Estimate a visit to a map object. Some stops also adjust the movement
// cost passed back to the route search.
long AI_value_of_event(const hero* current_hero, type_point point,
                       long& move_cost)
{
    NewmapCell* cell;
    playerData* player = current_hero->get_player();
    cell = gpAdvManager->GetCell(point);
    if (cell->is_trigger) {
        switch (cell->type) {
        case ARENA:
            return ValueOfArena(current_hero, cell);
        case ARTIFACT:
            return ValueOfMapArtifact(current_hero, cell);
        case BLACK_BOX:
            return ValueOfBlackBox(current_hero, cell);
        case BLACK_MARKET:
            return value_of_black_market(current_hero, cell);

        case BORDER_TENT:
            if (gpGame->GuardFlags[cell->objectIndex]
                & giCurPlayerBit)
                return 0;
            return 5000;
        case BUOY:
            if (current_hero->flags & hero::HERO_FLAG_VISITED_BUOY)
                return 0;
            if (move_cost > current_hero->currMobility)
                return 0;
            return current_hero->get_value_of_morale(1);
        case CAMPFIRE:
            return ValueOfCampfire(player, cell);
        case CLOVER_FIELD:
            if (current_hero->flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD)
                return 0;
            if (move_cost > current_hero->currMobility)
                return 0;
            if (move_cost + 200 < current_hero->currMobility)
                return 0;
            move_cost = max(move_cost, current_hero->currMobility);
            return current_hero->get_value_of_luck(2);
        case CREATURE_BANK:
            return value_of_bank(current_hero, cell);
        case CREATURE_GENERATOR_1:
        case CREATURE_GENERATOR_4:
            return ValueOfGenerator(current_hero, point.x, point.y, point.z,
                                    cell, move_cost);
        case DEAD_GUY:
            return ValueOfSkeleton(current_hero, cell);
        case DEFENSE_TOWER:
            return ValueOfDefenseTower(current_hero, cell);
        case DERELICT_SHIP:
        case DRAGON_CITY:
            return value_of_bank(current_hero, cell);
        case FAERIE_RING:
            if (current_hero->flags & hero::HERO_FLAG_VISITED_FAERIE_RING)
                return 0;
            if (move_cost > current_hero->currMobility)
                return 0;
            return current_hero->get_value_of_luck(1);
        case FLOTSAM:
            return ValueOfFlotsam(player);

        case FOUNTAIN_OF_FORTUNE:
            if (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
                return 0;
            if (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1)
                return 0;
            if (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2)
                return 0;
            if (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3)
                return 0;
            if (move_cost > current_hero->currMobility)
                return 0;
            // Retail bug: The luck change is a fraction of army value.
            // Converting it directly to long makes the fountain worth zero.
            if (cell->PlayerKnowsCell(current_hero->playerOwner))
                return static_cast<long>(AI_value_of_luck(
                    current_hero->GetLuck(NULL, false, true),
                    cell->fountain_of_fortune_info.luck_bonus));
            return static_cast<long>(AI_value_of_luck(
                current_hero->GetLuck(NULL, false, true), 1));
        case FOUNTAIN_OF_YOUTH:
            return value_of_move_source(
                current_hero, hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH,
                FOUNTAIN_OF_YOUTH_MOVEMENT / 2, move_cost);

        case GARDEN_OF_REVELATION:
            return ValueOfGarden(current_hero, cell);
        case GARRISON:
            return value_of_garrison(current_hero, cell);
        case IDOL_OF_FORTUNE:
            return value_of_idol(current_hero, move_cost);
        case HERO:
            return value_of_hero_event(current_hero, cell, point.x, point.y,
                                       point.z, static_cast<short>(move_cost));
        case HILL_FORT:
            return value_of_hill_fort(current_hero, move_cost);
        case HUT_OF_MAGI:
            return value_of_magus_hut(current_hero->playerOwner);
        case LEAN_TO:
            return ValueOfLeanTo(cell, player);
        case LIBRARY:
            return ValueOfLibrary(current_hero, cell);
        case LIGHTHOUSE:
            return ValueOfLighthouse(cell);
        case MAGIC_SCHOOL:
            return ValueOfMagicSchool(current_hero, cell);
        case MAGIC_SPRING:
            return get_value_of_spring(
                current_hero, cell,
                static_cast<unsigned short>(move_cost));
        case MAGIC_WELL:
            return get_value_of_well(
                current_hero, static_cast<unsigned short>(move_cost));
        case MERC_CAMP:
            return ValueOfMercenaryCamp(current_hero, cell);
        case MERMAID:
            if (current_hero->flags & hero::HERO_FLAG_VISITED_MERMAID)
                return 0;
            if (move_cost > current_hero->currMobility)
                return 0;
            return current_hero->get_value_of_luck(1);
        case MINE:
            return ValueOfMine(current_hero, cell);
        case MONSTER:
            return value_of_monsters(current_hero, cell, point);

        case MYSTICAL_GARDEN:
            if (cell->GardenIsFull())
                return static_cast<long>(
                    (500.0 * player->ai.resource_value[GOLD]
                     + 5.0 * player->ai.resource_value[GEMS])
                    / 2.0);
            return 0;

        case OASIS:
            return value_of_move_source(
                current_hero, hero::HERO_FLAG_VISITED_OASIS,
                OASIS_MOVEMENT / 2, move_cost);
        case OBELISK:
            return value_of_obelisk(cell, current_hero->playerOwner);
        case OBSERVATORY:
        case PILLAR_OF_FIRE:
            return AI_value_of_observatory(point, current_hero->playerOwner,
                                           OBSERVATORY_VISIBILITY_RADIUS);
        case POWER_SCHOOL:
            return ValueOfPowerSchool(current_hero, cell);
        case PRISON:
            return ValueOfPrison(cell, player);
        case PYRAMID:
            return value_of_pyramid(current_hero, cell);
        case RALLY_FLAG:
            if (move_cost > current_hero->currMobility)
                return 0;
            return ValueOfRallyFlag(current_hero, move_cost);
        case REFUGEE_CAMP:
            return ValueOfRefugeeCamp(current_hero, cell);
        case RESOURCE:
            return ValueOfResource(current_hero, cell, player);
        case SCHOLAR:
            return static_cast<long>(
                current_hero->GetExperienceIncrement()
                * current_hero->turnExperienceToRVRatio);
        case SEA_CHEST:
            return ValueOfSeaChest(current_hero, cell);
        case SEER: {
            TSeerHut& hut = gpGame->worldMap.SeerHutList[cell->extraInfo];
            return hut.get_AI_value(current_hero);
        }
        case SEPULCHER:
        case SHIPWRECK:
            return value_of_bank(current_hero, cell);
        case SHIPWRECK_SURVIVOR:
            if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY)
                return static_cast<long>(gpCurPlayer->ai.turnValueOfAvgArtifact);
            return 0;
        case SHIPYARD:
            if (gpGame->OnSameTeam(
                    cell->shipyard_info.owner, giCurPlayer))
                return 0;
            return 1000;
        case SHRINE1:
        case SHRINE2:
        case SHRINE3:
            return ValueOfShrine(current_hero, cell);
        case SIREN:
            return ValueOfSirens(current_hero);
        case SPELL_SCROLL:
            return ValueOfScroll(current_hero, cell);
        case STABLES:
            return ValueOfStables(current_hero, move_cost);
        case TEMPLE:
            if (current_hero->flags & hero::HERO_FLAG_VISITED_TEMPLE)
                return 0;
            if (current_hero->flags & hero::HERO_FLAG_TEMPLE_SUNDAY)
                return 0;
            if (move_cost > current_hero->currMobility)
                return 0;
            return current_hero->get_value_of_morale(2);
        case TOWN:
            return value_of_town(
                current_hero, point.x, point.y, point.z,
                static_cast<short>(move_cost));
        case TRAINING_GROUNDS:
            if (current_hero->TrainingGroundFlags
                & (1UL << cell->GetItemId()))
                return 0;
            return static_cast<long>(
                1000.0f * current_hero->turnExperienceToRVRatio);
        case TREASURE_CHEST:
            return ValueOfTreasure(current_hero);
        case TREE_OF_KNOWLEDGE:
            return ValueOfTree(current_hero, cell);
        case UNIVERSITY:
            return value_of_university(current_hero, cell);
        case WAGON:
            return value_of_wagon(cell, current_hero->playerOwner);
        case WAR_MACHINE_FACTORY:
            return value_of_war_factory(current_hero, move_cost);
        case WAR_SCHOOL:
            return value_of_war_school(current_hero, cell);
        case WARRIOR_TOMB:
            if (cell->PlayerKnowsCell(giCurPlayer)
                || current_hero->get_number_in_backpack(true)
                       >= HERO_BACKPACK_CAPACITY)
                return 0;
            return static_cast<long>(gpCurPlayer->ai.turnValueOfAvgArtifact);
        case WATER_WHEEL:
            if (cell->PlayerKnowsCell(giCurPlayer))
                return static_cast<long>(
                    cell->get_wheel_gold() * player->ai.resource_value[GOLD]);
            return static_cast<long>(
                1000.0 * player->ai.resource_value[GOLD]);
        case WATERING_HOLE:
            return value_of_move_source(
                current_hero, hero::HERO_FLAG_VISITED_WATERING_HOLE,
                WATERING_HOLE_MOVEMENT / 2, move_cost);
        case WINDMILL:
            if (cell->PlayerKnowsCell(giCurPlayer)
                && cell->get_windmill_amount() == 0)
                return 0;
            return gpCurPlayer->ai.average_resource_value * 9 / 2;
        case WITCH_HUT:
            return value_of_witch_hut(current_hero, cell);
        }
    }
    return 0;
}

void AI_examine_map()
{
    int cost;
    type_point point;
    NewmapCell* cell;
    int skill;
    long passableCells = 0;
    long waterCells = 0;
    long extra_movement[eMasteryExpert] = {0, 0, 0};

    for (point.z = 0; point.z < gpGame->GetNumMapLevels(); point.z++) {
        for (point.x = 0; point.x < MAP_WIDTH; point.x++) {
            for (point.y = 0; point.y < MAP_HEIGHT; point.y++) {
                cell = gpGame->get_cell(point);
                if (!cell->Passable || cell->GroundSet == eTerrainRock)
                    continue;
                passableCells++;
                if (cell->GroundSet == eTerrainWater) {
                    waterCells++;
                    continue;
                }
                for (skill = eMasteryNone; skill < eMasteryExpert; skill++) {
                    // Price a straight step with ample movement left.
                    cost = CalcTerrainCost(cell, MAP_DIRECTION_NORTH, 9999,
                            static_cast<TSkillMastery>(skill), eRoadNone,
                            eMasteryInvalid, eMasteryInvalid, eTerrainNone, false);
                    // Higher Pathfinding ranks cannot reduce the base cost.
                    if (cost <= BASE_TERRAIN_COST)
                        break;
                    extra_movement[skill]++;
                }
            }
        }
    }

    g_aiWaterMapFraction = static_cast<double>(waterCells)
        / passableCells;
    for (skill = eMasteryNone; skill < eMasteryExpert; skill++)
        g_aiPathfindingMapFactor[skill]
            = static_cast<double>(extra_movement[skill]) / passableCells;
}

TSecondarySkill AI_choose_secondary_skill(const hero* our_hero,
    TSecondarySkill first, TSecondarySkill second,
    bool complex_choice)
{
    if ((our_hero->SSLevel[first] > eMasteryNone)
            == (our_hero->SSLevel[second] > eMasteryNone)) {
        if (get_skill_value(our_hero, first, complex_choice)
                >= get_skill_value(our_hero, second, complex_choice))
            return first;
        return second;
    }

    if (our_hero->SSLevel[second] == eMasteryNone)
        std::swap(first, second);
    if (wants_skill(our_hero, first, complex_choice))
        return first;
    return second;
}

void AI_join_decision(hero* current_hero, TCreatureType creature,
                      short amount)
{
    type_AI_creature_purchaser purchaser(current_hero->playerOwner, creature,
                                         &amount, true);
    bool hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    purchaser.do_purchase(&current_hero->heroArmy,
                          current_hero->GetMorale(NULL, false, false), NULL,
                          gpCurPlayer->resources, false,
                          hasAngelicAlliance);
}

long AI_value_of_event(const hero* current_hero, type_point point)
{
    long move_cost = 0;
    return AI_value_of_event(current_hero, point, move_cost);
}
