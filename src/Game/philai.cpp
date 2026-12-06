#include "prefs.h"
#include "includes.h"

#include <algorithm>
#include <functional>
#include <math.h>
#include <string.h>

#include "philai.h"
#include "homm3_quotient.h"

#include "advmgr.h"
#include "ai_player.h"
#include "ai_spellvalue.h"
#include "creaturetype.h"
#include "findpath.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "hillfortwindow.h"
#include "kb.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "recruit.h"
#include "soundmgr.h"
#include "terrain.h"
#include "town.h"
#include "tradpost.h"

double AI_value_of_morale(long morale, long change);
double AI_value_of_luck(long luck, long change);
long AI_get_value_of_artifact(type_artifact artifact, const hero* owner,
                              bool equipped, bool exact);
long AI_get_equip_value(type_artifact artifact, const hero* our_hero,
                        bool exact);
void AI_set_hero_bonuses(hero* our_hero);
void AI_equip_artifacts(hero* currentHero);
int AI_choose_destination(hero* current_hero, long max_distance,
                          HeroDestination& best_point,
                          long& best_raw_value,
                          bool allow_spells,
                          bool explore_mode);
void AI_AttemptMove(hero* current_hero, HeroDestination& best_point,
                    long& best_raw_value, bool explore_mode);
static void move_hero(hero* current_hero, unsigned char is_last_hero,
                     bool& explore_mode);
static void MoveHero(hero* current_hero, long* danger_zones,
                     unsigned char is_last_hero, bool& explore_mode);
static hero* DetermineHeroToMove(int player_id, unsigned char* is_last_hero);
static long get_artifact_purchase_price(TArtifact artifact, long market_count,
                                 EGameResource& best_resource);
TCreatureType siege_artifact_to_creature(TArtifact engine);
TCreatureType UpgradedCreatureType(TCreatureType type);

static long get_skill_value(const hero* our_hero, TSecondarySkill skill,
                          bool complex_choice);
static bool wants_skill(const hero* our_hero, TSecondarySkill skill,
                                bool complex_choice);
static long get_school_value(const hero* our_hero, TSecondarySkill skill);

int AI_resource_cost(const playerData* player, const int* resources);
int AI_resource_cost(long player_id, const int* resources);
static long valueOfUniversity(const hero* currentHero,
                         type_university* university,
                         bool mustPay);
static void buy_artifacts(hero* current_hero, town* current_town);
static void buy_siege_engine(hero* current_hero, town* current_town,
                             type_building_id building, TArtifact engine);

long type_AI_creature_swapper::get_swap_value(
    const hero* currentHero, const armyGroup* sourceArmy,
    const hero* secondHero, unsigned char newHasAngelicAlliance);

long AI_value_of_combat(const hero* attacking_hero, const hero* defending_hero,
    const armyGroup& defending_army, const town* defending_town,
    NewmapCell* cell);
static long value_of_reinforcing(const hero* current_hero, town* current_town,
                                 short move_cost);
long valueOfTownVisitBonuses(const hero* currentHero, town* currentTown);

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

void CheckDoMain(int bForceMouseCheck, int bMouseOnly)
{
    static unsigned long iLastFrameRateTimer = GameTime::Get();

    if (GameTime::ElapsedSince(iLastFrameRateTimer) > 15
        || GameTime::IsPast(glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT])) {
        Process1WindowsMessage();
        PollSound();
        if (GameTime::IsPast(glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT])) {
            if (!bMouseOnly)
                bSpecialHideCursor = 0;
            glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] =
                GameTime::Get() + 180;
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

void AI_enter_garrison(hero* current_hero, garrison* our_garrison)
{
    if (current_hero->playerOwner != our_garrison->playerOwner)
        return;
    if (!our_garrison->m_removableTroops)
        return;
    if (gbInCampaign && gpGame->sCampaign.iCurrentCampaign < CAMPAIGN_AB)
        return;

    unsigned char hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    type_AI_creature_swapper swapper;
    swapper.do_swap(current_hero, &our_garrison->garrisonArmy, NULL,
                    hasAngelicAlliance);
}

static void buy_artifacts(hero* current_hero, TArtifact* artifact_list,
                          long market_count);

void AI_visit_black_market(hero* current_hero, TBlackMarket* black_market)
{
    buy_artifacts(current_hero, black_market->artifacts, 5);
}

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
    AI_enter_town(current_hero, gpGame->GetTown(townId));
}

static void upgrade_creatures(hero* current_hero, const town* current_town)
{
    int difference[NUM_RESOURCES];
    long amount;
    long dwelling;
    const int* upgrade_cost;
    const int* base_cost;

    for (dwelling = 0; dwelling < TOWN_DWELLING_COUNT; ++dwelling) {
        if (!current_town->HasBuilding(
                DWELLING_0_UPG_ID + dwelling, true))
            continue;

        TCreatureType upgrade = gDwellingType[current_town->townType][dwelling + TOWN_DWELLING_COUNT];

        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            if (current_hero->heroArmy.armies[slot]
                    != gDwellingType[current_town->townType][dwelling])
                continue;

            base_cost = akCreatureTypeTraits[
                current_hero->heroArmy.armies[slot]].cost;
            upgrade_cost = akCreatureTypeTraits[upgrade].cost;
            amount = current_hero->heroArmy.numTroops[slot];

            int resource;
            for (resource = 0; resource < NUM_RESOURCES; ++resource) {
                difference[resource] =
                    (upgrade_cost[resource] - base_cost[resource]) * amount;
                if (difference[resource]
                        > gpCurPlayer->resources[resource])
                    break;
            }

            if (resource < NUM_RESOURCES)
                continue;

            for (int debitResource = 0; debitResource < NUM_RESOURCES; ++debitResource)
                gpCurPlayer->resources[debitResource] -=
                    difference[debitResource];
            current_hero->heroArmy.armies[slot] = upgrade;
        }
    }
}

static long get_artifact_purchase_value(
    TArtifact artifact, long market_count, long* funds)
{
    if (artifact == eArtifactNone)
        return 0;

    EGameResource resource;
    long price = get_artifact_purchase_price(
        artifact, market_count, resource);
    if (price > funds[resource])
        return 0;

    type_artifact artifactItem(artifact);
    long value = static_cast<long>(
        static_cast<double>(AI_get_value_of_artifact(
            artifactItem, giCurPlayer))
        - static_cast<double>(price)
            * gpCurPlayer->ai.resource_value[resource]);
    if (value < 0)
        value = 0;
    return value;
}

static void buy_artifacts(hero* current_hero, TArtifact* artifact_list,
                          long market_count)
{
    EGameResource resource;
    long bestArtifact;
    do {
        if (current_hero->get_number_in_backpack(true)
                == HERO_BACKPACK_CAPACITY)
            return;
        bestArtifact = -1;
        long i;
        long bestValue = 0;

        for (i = 0; i < 7; i++) {
            if (artifact_list[i] != eArtifactNone) {
                long value = get_artifact_purchase_value(
                    artifact_list[i], market_count,
                    gpCurPlayer->resources);
                if (value > bestValue) {
                    bestValue = value;
                    bestArtifact = i;
                }
            }
        }

        if (bestArtifact >= 0) {
            long price = get_artifact_purchase_price(
                artifact_list[bestArtifact], market_count, resource);
            gpCurPlayer->resources[resource] -= price;

            current_hero->GiveArtifact(artifact_list[bestArtifact], 1, true);
            artifact_list[bestArtifact] = eArtifactNone;
        }
    } while (bestArtifact >= 0);
    AI_equip_artifacts(current_hero);
}

static long value_of_black_market(const hero* current_hero,
                                  const NewmapCell* cell)
{
    if (current_hero->get_number_in_backpack(true)
            == HERO_BACKPACK_CAPACITY)
        return 0;

    const TBlackMarket& market = gpGame->BlackMarkets[cell->extraInfo];
    long value = 0;
    for (int artifact = 0; artifact < 7; ++artifact)
        value += get_artifact_purchase_value(
            market.artifacts[artifact], 5, gpCurPlayer->resources);
    return value;
}

static void buy_special_building(const hero* current_hero, town* current_town)
{
    if (current_hero->playerOwner != current_town->playerOwner
        || gpGame->TownAlreadyBuiltOn(current_town->id))
        return;
    switch (current_town->townType) {
    case TOWN_TOWER: {
        if (!current_town->can_build(EXTRA_2_ID))
            break;
        int* cost = current_town->get_build_cost_array(EXTRA_2_ID);
        if (current_hero->get_value_of_knowledge()
            > AI_resource_cost(current_hero->playerOwner, cost))
            current_town->buy_building(EXTRA_2_ID);
        break;
    }
    case TOWN_INFERNO: {
        if (!current_town->can_build(EXTRA_2_ID))
            break;
        int* cost = current_town->get_build_cost_array(EXTRA_2_ID);
        if (current_hero->get_value_of_power()
            > AI_resource_cost(current_hero->playerOwner, cost))
            current_town->buy_building(EXTRA_2_ID);
        break;
    }
    case TOWN_DUNGEON: {
        if (!current_town->can_build(EXTRA_2_ID))
            break;
        int* cost = current_town->get_build_cost_array(EXTRA_2_ID);
        if (current_hero->turnExperienceToRVRatio * 1000.0f
            > AI_resource_cost(current_hero->playerOwner, cost))
            current_town->buy_building(EXTRA_2_ID);
        break;
    }
    case TOWN_STRONGHOLD: {
        if (!current_town->can_build(EXTRA_2_ID))
            break;
        int* cost = current_town->get_build_cost_array(EXTRA_2_ID);
        long experience = current_hero->GetExperienceIncrement();
        if (static_cast<float>(experience)
            * current_hero->turnExperienceToRVRatio
            > AI_resource_cost(current_hero->playerOwner, cost))
            current_town->buy_building(EXTRA_2_ID);
        break;
    }
    case TOWN_FORTRESS: {
        if (!current_town->can_build(SPECIAL_BUILDING_ID))
            break;
        int* cost = current_town->get_build_cost_array(SPECIAL_BUILDING_ID);
        long experience = current_hero->GetExperienceIncrement();
        if (static_cast<float>(experience)
            * current_hero->turnExperienceToRVRatio
            > AI_resource_cost(current_hero->playerOwner, cost))
            current_town->buy_building(SPECIAL_BUILDING_ID);
        break;
    }
    case TOWN_CONFLUX: {
        if (!current_town->can_build(EXTRA_0_ID))
            break;
        type_university university;
        university.initializeMagicSkills();
        long value = valueOfUniversity(current_hero, &university, false);
        if (value > 0)
            current_town->buy_building(EXTRA_0_ID);
        break;
    }
    }
}

static long value_of_war_factory(const hero* current_hero,
                                 TArtifact engine, long move_cost);

static void visit_war_factory(hero* current_hero, TArtifact engine)
{
    if (value_of_war_factory(current_hero, engine, 0) > 0) {
        TCreatureType creature = siege_artifact_to_creature(engine);
        const int* costs = akCreatureTypeTraits[creature].cost;
        for (int resource = 0; resource < NUM_RESOURCES; resource++)
            gpCurPlayer->resources[resource] -= costs[resource];

        type_artifact artifact(engine);
        current_hero->GiveArtifact(artifact, 1, true);
    }
}

static const hero* get_best_hero(long player_id)
{
    const hero* bestHero = NULL;
    int bestSkill = 0;
    playerData* player = &gpGame->player[player_id];
    for (int i = 0; i < player->numHeroes; ++i) {
        hero* candidate = gpGame->GetHero(player->heroes[i]);
        int skill = candidate->get_primary_skill_total();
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
    VictoryConditionStruct& victory = gpGame->sMapHeader.m_victoryCondition;
    if (victory.Type == eVCCaptureTown) {
        int townId = gpGame->GetTownId(victory.TownX, victory.TownY,
                                        victory.TownZ);
        if (townId >= 0 && townId == current_town->id) {
            const hero* bestHero = get_best_hero(giCurPlayer);
            if (current_hero != bestHero)
                return true;
        }
    }
    return false;
}

static void mark_shipyards(playerData* player)
{
    int cost[NUM_RESOURCES];

    if (player->resources[WOOD] < 10
        || player->resources[GOLD] < 1000)
        return;

    for (int townIndex = 0; townIndex < player->numTowns;
         ++townIndex) {
        town* currentTown = gpGame->GetTown(
            player->towns[townIndex]);
        if (currentTown->boatX == town::TOWN_DOCK_SITE_NONE)
            continue;

        NewmapCell* cell = gpGame->worldMap.cell(
            currentTown->boatX, currentTown->boatY,
            currentTown->mapZ);
        unsigned char canBuildShip = 0;
        if (currentTown->HasBuilding(DOCK_ID, true)) {
            canBuildShip = 1;
        } else if (currentTown->can_build(DOCK_ID)) {
            canBuildShip = 1;
            currentTown->get_build_cost(DOCK_ID, cost);
            cost[WOOD] += 10;
            cost[GOLD] += 1000;
            for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
                if (player->resources[resource] < cost[resource])
                    canBuildShip = 0;
            }
        }
        cell->can_build_ship = canBuildShip;
    }

    for (unsigned int shipyardIndex = 0;
         shipyardIndex < player->shipyards.size(); ++shipyardIndex) {
        type_point shipyardPoint = player->shipyards[shipyardIndex];
        NewmapCell* shipyard = gpGame->get_cell(shipyardPoint);
        const ShipyardInfo* info = static_cast<const ShipyardInfo*>(
            static_cast<const void*>(&shipyard->extraInfo));
        if (info->boatX == ShipyardInfo::NO_BOAT)
            continue;

        NewmapCell* boatCell = gpGame->worldMap.cell(
            info->boatX, info->boatY,
            player->shipyards[shipyardIndex].z);
        boatCell->can_build_ship = 1;
    }
}

// The 920/921 absent-boat continue closes before the 925/926 cell update.
static void clear_shipyards(playerData* player)
{
    for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
        town* currentTown = gpGame->GetTown(player->towns[townIndex]);
        if (currentTown->boatX < town::TOWN_DOCK_SITE_NONE
            && currentTown->boatY < town::TOWN_DOCK_SITE_NONE) {
            NewmapCell* cell = gpGame->worldMap.cell(
                currentTown->boatX, currentTown->boatY,
                currentTown->mapZ);
            cell->can_build_ship = 0;
        }
    }

    for (unsigned int shipyardIndex = 0;
         shipyardIndex < player->shipyards.size(); ++shipyardIndex) {
        NewmapCell* shipyard = gpGame->get_cell(
            player->shipyards[shipyardIndex]);
        const ShipyardInfo* info = static_cast<const ShipyardInfo*>(
            static_cast<const void*>(&shipyard->extraInfo));
        if (info->boatX == ShipyardInfo::NO_BOAT)
            continue;

        NewmapCell* boatCell = gpGame->worldMap.cell(
            info->boatX, info->boatY,
            player->shipyards[shipyardIndex].z);
        boatCell->can_build_ship = 0;
    }
}

static int NetValueOfArtifact(const hero* current_hero, int artifact_value,
    int gold_cost, int resource_cost, EGameResource resource_type);
static long value_of_custom_item(const hero* current_hero, NewmapCell* cell,
    long item_value);
static long value_of_learning(const hero* current_hero, SpellID spell);
static long get_artifact_purchase_value(
    TArtifact artifact, long market_count, long* funds);
static long value_of_enemy_town(const hero* current_hero, const town* enemy_town,
                         short move_cost, NewmapCell* cell);

static void move_hero(hero* current_hero, unsigned char is_last_hero,
                     bool& explore_mode)
{
    HeroDestination destination;
    type_point old_target = current_hero->get_target();
    long raw_value;
    type_point original_destination;
    int rv;

    long maximumDistance = 32000;
    if (current_hero->targetX < 0)
        current_hero->target_is_critical = false;
    destination.x = -1;
    destination.is_nearby = false;
    raw_value = 0;

    long maxDistance = 1000;
    if (current_hero->targetX >= 0) {
        maxDistance = max(
            current_hero->currMobility
                + current_hero->target_distance
                + 200,
            1000);
    }
    if (is_last_hero)
        maxDistance = 32000;

    if (current_hero->patrolX != hero::kPatrolNone) {
        maximumDistance = 200
            * (abs(current_hero->mapX - current_hero->patrolX)
               + abs(current_hero->mapY - current_hero->patrolY)
               + current_hero->patrolRadius);
        maxDistance = min(maxDistance, maximumDistance);
    }

    for (int attempt = 0; attempt < 5; ++attempt) {
        rv = AI_choose_destination(current_hero, maxDistance, destination,
                                   raw_value, true, explore_mode);
        if (!((destination.x < 0
               || (rv < 0 && !destination.is_critical))
              && gpSearchArray->limit_was_reached()
              && maxDistance < maximumDistance))
            break;
        maxDistance = min(maxDistance * 2, maximumDistance);
    }

    if (current_hero->maxMobility == current_hero->currMobility)
        IncrementHourGlass();

    if (destination.x < 0) {
        current_hero->targetX = -1;
        current_hero->targetY = -1;
        current_hero->IsSleeping = 1;
        return;
    }

    original_destination = destination;
    bool destinationWasUnvisited =
        !(GetMapExtra(original_destination)
          & giCurPlayerBit);
    int townId = gpGame->GetTownId(current_hero->mapX, current_hero->mapY,
                                    current_hero->mapZ);
    if (townId != -1) {
        gpGame->GetTown(townId);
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
        for (int i = 0; i < gpCurPlayer->numHeroes; ++i)
            gpGame->GetHero(gpCurPlayer->heroes[i])->IsSleeping = 0;
    }
}

static hero* DetermineHeroToMove(int player_id, unsigned char* is_last_hero)
{
    hero* current_hero;
    short skill_sum;
    hero* selectedHero = NULL;
    short lowest_sum = 0;
    playerData* player = &gpGame->player[player_id];
    *is_last_hero = 1;

    for (short heroIndex = 0; heroIndex < player->numHeroes; ++heroIndex) {
        short heroId = player->heroes[heroIndex];
        current_hero = &gpGame->heroPool[heroId];
        if (current_hero->currMobility > 0 && !current_hero->IsSleeping) {
            if (selectedHero)
                *is_last_hero = 0;
            skill_sum = 0;
            for (short skill = 0; skill < kNumPrimarySkills; ++skill)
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
    gpAdvManager->DemobilizeCurrHero(false, true);
    player->currHero = -1;
    if (player->numHeroes < playerData::HERO_SLOT_COUNT) {
        for (short townIndex = 0; townIndex < player->numTowns; ++townIndex) {
            short townId = player->towns[townIndex];
            town* currentTown = gpGame->GetTown(townId);
            short garrisonHeroId = currentTown->garrisonHero;
            if (garrisonHeroId < 0 || currentTown->occupyingHero >= 0)
                continue;
            current_hero = gpGame->GetHero(garrisonHeroId);
            int creatureCount = current_hero->heroArmy.get_creature_total();
            if (!creatureCount)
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

// Each phase owns its own exploration/last-hero flags.
static void move_all_heroes(long player_id, long* danger_zones)
{
    unsigned char is_last_hero = 0;
    bool explore_mode = true;
    if (!gpGame->sSetup.difficulty || !gpCurPlayer->numTowns)
        explore_mode = false;
    hero* currentHero;
    while ((currentHero = DetermineHeroToMove(player_id, &is_last_hero)) != NULL) {
        MoveHero(currentHero, danger_zones, is_last_hero, explore_mode);
        if (gbGameOver)
            break;
    }
    gpAdvManager->DemobilizeCurrHero(false, true);
}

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

static int ComputeUpgradeValue(hero* current_hero, int iSourceType, int iDestType)
{
    int number = current_hero->CreatureTypeCount(iSourceType);
    if (number == 0)
        return 0;
    int value = (akCreatureTypeTraits[iDestType].AI_value
                 - akCreatureTypeTraits[iSourceType].AI_value) * number;
    if (current_hero->CreatureTypeCount(iDestType) != 0)
        value = static_cast<int>(value * 1.2);
    return value;
}

static int ValueOfArena(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->VisitedArena(cell))
        return 0;
    int experienceValue =
        2 * current_hero->GetExperienceIncrement();
    return static_cast<int>(
        experienceValue * current_hero->turnExperienceToRVRatio);
}

static inline int ValueOfMapArtifact(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->get_number_in_backpack(true)
            >= HERO_BACKPACK_CAPACITY)
        return 0;

    type_artifact artifact(cell->GetArtifactIndex());
    int value = AI_get_value_of_artifact(artifact, current_hero->playerOwner);
    if (value < 10)
        value = 10;

    const ExtraInfoUnion* info = static_cast<const ExtraInfoUnion*>(
        static_cast<const void*>(cell));
    if (info->IsCustomized())
        return value_of_custom_item(current_hero, cell, value);

    if (info->IsDefendedArtifact()) {
        armyGroup monsters(info->GetArtifactDefender(),
                           info->artifact_info.guard_qty);
        return AI_value_of_combat(current_hero, NULL, monsters, NULL, cell) + value;
    }

    switch (info->GetArtifactPrice()) {
    case const_free_artifact:
        return value;
    case const_artifact_requires_wisdom:
        if (current_hero->get_secondary_skill(eSecSkillWisdom) > 0)
            return value;
        return 0;
    case const_artifact_requires_leadership:
        if (current_hero->get_secondary_skill(eSecSkillLeadership) > 0)
            return value;
        return 0;
    case const_artifact_costs_2000:
        return NetValueOfArtifact(current_hero, value, 2000, 0, WOOD);
    case const_artifact_costs_2500:
        return NetValueOfArtifact(current_hero, value, 2500, 3,
                                  info->GetArtifactResourceCost());
    case const_artifact_costs_3000:
        return NetValueOfArtifact(current_hero, value, 3000, 5,
                                  info->GetArtifactResourceCost());
    }
    return 0;
}

// SecondarySkills loop: the two tests read the hero's level through separate
// getSecondarySkill calls.
static inline int ValueOfBlackBox(const hero* current_hero, NewmapCell* cell)
{
    // Both native builds initialize value before the data accessor.
    int value = 0;
    BlackBoxData* blackBox = cell->get_black_box();

    if (blackBox->HasCustomGuardians) {
        value = AI_value_of_combat(
            current_hero, NULL, blackBox->Guardians, NULL, cell);
    }

    if (blackBox->ExperienceBonus > 0) {
        value += blackBox->ExperienceBonus
            * current_hero->turnExperienceToRVRatio;
    }

    value += AI_resource_cost(current_hero->playerOwner, blackBox->ResQty);

    int primarySkillValue = static_cast<int>(
        static_cast<float>(current_hero->GetExperienceIncrement())
        * current_hero->turnExperienceToRVRatio);
    for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
        if (blackBox->PrimarySkillBonus[skill] > 0)
            value += blackBox->PrimarySkillBonus[skill]
                * primarySkillValue;
    }

    for (unsigned int secondaryIndex = 0;
         secondaryIndex < blackBox->SecondarySkills.size();
         ++secondaryIndex) {
        TSecondarySkill skill =
            blackBox->SecondarySkills[secondaryIndex].type;
        int level = blackBox->SecondarySkills[secondaryIndex].level;
        if (current_hero->get_secondary_skill(skill) == eMasteryNone
            && current_hero->numSSs < kNumSecSkillsPerHero)
            value += level * primarySkillValue;
        else if (current_hero->get_secondary_skill(skill) > 0
                 && current_hero->get_secondary_skill(skill) < level)
            value += (level - current_hero->get_secondary_skill(skill))
                * primarySkillValue;
    }

    value += blackBox->Artifacts.size()
        * gpCurPlayer->ai.turnValueOfAvgArtifact;

    if (current_hero->IsWieldingArtifact(
            eArtifactSpellbook)) {
        for (unsigned int spell = 0;
             spell < blackBox->Spells.size(); ++spell) {
            value += value_of_learning(current_hero, blackBox->Spells[spell]);
        }
    }

    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        TCreatureType creature = blackBox->Creatures.armies[slot];
        if (creature == eCreatureNone)
            continue;
        if (current_hero->heroArmy.CanJoin(creature)) {
            value += blackBox->Creatures.numTroops[slot]
                * akCreatureTypeTraits[creature].AI_value;
        }
    }
    return value;
}

static long value_of_bank(const hero* current_hero, NewmapCell* cell)
{
    long value;

    ExtraInfoUnion* info = static_cast<ExtraInfoUnion*>(
        static_cast<void*>(cell));
    type_creature_bank& bank = info->get_creature_bank();
    if (cell->extraInfo & 0x2000000)
        return 0;

    value = AI_value_of_combat(current_hero, NULL, bank.guards, NULL, cell);
    if (value <= -500000000)
        return value;

    value += AI_resource_cost(current_hero->playerOwner, bank.resources);

    if (bank.reward_creatures > 0)
        value += bank.reward_creatures
            * akCreatureTypeTraits[bank.reward_creature].AI_value;

    value = bank.artifacts.size()
        * gpCurPlayer->ai.turnValueOfAvgArtifact + value;
    return value;
}

static int ValueOfCampfire(playerData* player, NewmapCell* cell)
{
    short size = cell->GetCampfireSize();
    return static_cast<int>(
        size * 100 * player->ai.resource_value[GOLD]
        + size * player->ai.resource_value[cell->GetCampfireResource()]);
}

static int ValueOfDefenseTower(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->DefenseTowerFlags & (1UL << cell->extraInfo))
        return 0;
    return static_cast<int>(
        current_hero->GetExperienceIncrement()
        * current_hero->turnExperienceToRVRatio);
}

static long value_of_garrison(const hero* current_hero, NewmapCell* cell)
{
    garrison* currentGarrison = gpGame->GetGarrison(cell->extraInfo);
    if (currentGarrison->playerOwner == current_hero->playerOwner
        && currentGarrison->m_removableTroops) {
        if (gbInCampaign && gpGame->sCampaign.iCurrentCampaign < CAMPAIGN_AB)
            return 0;

        unsigned char hasAngelicAlliance =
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

// The day tests sit in a braced `moveCost <= movePoints` block that the
// earlier guard makes always true.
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
    return static_cast<long>(
        AI_value_of_morale(current_hero->GetMorale(NULL, false, true), 1)
        + AI_value_of_luck(current_hero->GetLuck(NULL, false, true), 1) / 2);
}

static int ValueOfFlotsam(playerData* player)
{
    return static_cast<int>(
        player->ai.resource_value[GOLD] * 175.0
        + player->ai.resource_value[WOOD] * 5.0);
}

// A visited Garden of Revelation is worth nothing; otherwise its one
// knowledge point is worth the hero's cached knowledge value.
static int ValueOfGarden(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->GardenOfRevelationFlags & (1UL << cell->extraInfo))
        return 0;
    return current_hero->get_value_of_knowledge();
}

static int ValueOfLeanTo(NewmapCell* cell, playerData* player)
{
    const ExtraInfoUnion* info = static_cast<const ExtraInfoUnion*>(
        static_cast<const void*>(cell));
    if (player->LeanToFlags & (1UL << info->GetItemId()))
        return 0;
    return 3 * player->ai.average_resource_value;
}

static long value_of_hero_event(const hero* current_hero,
                                       NewmapCell* cell, short x, short y,
                                       short z, short move_cost)
{
    hero* second_hero = gpGame->GetHero(cell->extraInfo);
    if (second_hero->playerOwner != current_hero->playerOwner) {
        if (gpGame->OnSameTeam(second_hero->playerOwner, current_hero->playerOwner))
            return 0;

        short townId = static_cast<short>(gpGame->GetTownId(x, y, z));
        long value = AI_value_of_combat(
            current_hero, second_hero, second_hero->heroArmy, NULL, cell);
        if (move_cost <= current_hero->currMobility)
            value = static_cast<long>(
                static_cast<float>(value)
                + static_cast<float>(second_hero->bounty + 10000)
                    * type_AI_player::get_attack_bonus(second_hero->playerOwner));

        if (townId < 0)
            return value;
        town* currentTown = gpGame->GetTown(townId);
        if (value <= -500000000) {
            if (current_hero->get_player()->numTowns > 0)
                return value;
            value = -1250000;
        }
        return value_of_enemy_town(
            current_hero, currentTown, move_cost, cell) + value;
    }

    if (!gpGame->sSetup.difficulty)
        return 0;

    type_AI_creature_swapper swapper;
    short currentSkill =
        current_hero->get_primary_skill_total();
    short secondSkill = second_hero->get_primary_skill_total();
    if (secondSkill < currentSkill) {
        unsigned char hasAngelicAlliance =
            gpGame->player[current_hero->playerOwner].hasGivenArtifact(
                eArtifactAngelicAlliance);
        long value = swapper.get_swap_value(
            current_hero, &second_hero->heroArmy, second_hero,
            hasAngelicAlliance) / 2;
        if (move_cost >= current_hero->maxMobility
            && swapper.get_army_increase()
                   < current_hero->heroArmy.get_AI_value())
            return 0;
        return value;
    }
    if (secondSkill > currentSkill) {
        unsigned char hasAngelicAlliance =
            gpGame->player[second_hero->playerOwner].hasGivenArtifact(
                eArtifactAngelicAlliance);
        return swapper.get_swap_value(
            second_hero, &current_hero->heroArmy, current_hero,
            hasAngelicAlliance);
    }
    return 0;
}

static long value_of_hill_fort(const hero* current_hero,
                                      long move_cost)
{
    int funds[NUM_RESOURCES];
    memcpy(funds, gpCurPlayer->resources, sizeof(funds));
    long cost[NUM_RESOURCES];
    long value = 0;

    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        TCreatureType creature = current_hero->heroArmy.armies[slot];
        if (creature == eCreatureNone)
            continue;

        TCreatureType upgrade = gpGame->upgradedCreatureType(creature);
        if (upgrade == eCreatureNone)
            continue;

        get_upgrade_cost(creature, upgrade,
                         current_hero->heroArmy.numTroops[slot], cost);
        cost[GOLD] = static_cast<int>(
            static_cast<float>(cost[GOLD])
            * hill_fort_discount[akCreatureTypeTraits[creature].level]);

        int resource;
        for (resource = 0; resource <= GOLD; ++resource) {
            if (cost[resource] > funds[resource])
                break;
        }
        if (resource <= GOLD)
            continue;

        value += current_hero->heroArmy.numTroops[slot]
            * (akCreatureTypeTraits[upgrade].AI_value
               - akCreatureTypeTraits[creature].AI_value);
        for (resource = 0; resource <= GOLD; ++resource)
            funds[resource] -= cost[resource];
    }

    if (move_cost > 500
        && 3 * value < current_hero->heroArmy.get_AI_value())
        return 0;
    return value;
}

static int ValueOfLibrary(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->LibraryFlags & (1UL << cell->extraInfo))
        return 0;
    if (current_hero->Level
            + 2 * current_hero->get_secondary_skill(eSecSkillDiplomacy)
        < 10)
        return 0;
    long power = current_hero->get_value_of_power();
    long knowledge = current_hero->get_value_of_knowledge();
    return 2 * power + 2 * knowledge
        + current_hero->heroArmy.get_AI_value() * 4 / 40;
}

// The source helper indexes the lighthouse's mine record, tests its owner
// through OnSameTeam, and returns 1,000 only for an enemy lighthouse.
static int ValueOfLighthouse(NewmapCell* cell)
{
    if (gpGame->OnSameTeam(
            gpGame->GetMine(cell->extraInfo)->playerOwner,
            giCurPlayer))
        return 0;
    return 1000;
}

// An already visited Mercenary Camp is worthless; otherwise it grants one
// level increment, converted through the hero's current
// experience-to-resource ratio.
static int ValueOfMercenaryCamp(const hero* current_hero,
                                       NewmapCell* cell)
{
    if (current_hero->MercCampFlags & (1UL << cell->extraInfo))
        return 0;
    return static_cast<int>(
        current_hero->GetExperienceIncrement()
        * current_hero->turnExperienceToRVRatio);
}

static int value_of_move_source(const hero* current_hero, long flag,
                                short increase, long& move_cost)
{
    if (current_hero->flags & flag)
        return 0;
    if (move_cost >= increase) {
        move_cost -= increase;
        return const_cast<hero*>(current_hero)->MoraleIncreaseValue(1);
    }
    move_cost = 0;
    return 10000;
}

static long value_of_magus_hut(long player_id)
{
    return AI_player[player_id].get_magus_hut_value();
}

static int ValueOfSkeleton(const hero* current_hero, NewmapCell* cell)
{
    const ExtraInfoUnion* info = static_cast<const ExtraInfoUnion*>(
        static_cast<const void*>(cell));
    unsigned long visited = 1UL << info->GetItemId();
    if (gpCurPlayer->DeadGuyFlags & visited)
        return 0;

    playerData* player = current_hero->get_player();
    if (current_hero->get_number_in_backpack(true)
            < HERO_BACKPACK_CAPACITY)
        return static_cast<int>(player->ai.turnValueOfAvgArtifact / 5.0f);
    return static_cast<int>(player->ai.resource_value[GOLD] * 200.0);
}

// The helper reads the shrine spell through its named packed-cell
// accessor and prices learning it.
static int ValueOfShrine(const hero* current_hero, NewmapCell* cell)
{
    const ExtraInfoUnion* info = static_cast<const ExtraInfoUnion*>(
        static_cast<const void*>(cell));
    return value_of_learning(current_hero, info->GetShrineSpell());
}

// The gold price is one reused local.
static long get_artifact_purchase_price(TArtifact artifact, long market_count,
    EGameResource& best_resource)
{
    long price = akArtifactTraits[artifact].m_cost;
    best_resource = GOLD;
    price = static_cast<long>(static_cast<float>(price)
        / fArtifactEfficency[market_count]);
    long bestPrice = price;
    long bestValue = static_cast<long>(static_cast<double>(price)
        * gpCurPlayer->ai.resource_value[GOLD]);

    for (int i = WOOD; i < GOLD; i++) {
        EGameResource resource = (EGameResource)i;
        long amount = price * 2 / get_market_value(resource);
        if (amount <= gpCurPlayer->resources[i]) {
            long value = static_cast<long>(static_cast<double>(amount)
                * gpCurPlayer->ai.resource_value[i]);
            if (value <= bestValue) {
                bestValue = value;
                bestPrice = amount;
                best_resource = resource;
            }
        }
    }
    return bestPrice;
}

int hero::getSeerSkillRewardValue(int skill, int level)
{
    int typedSkill;
    typedSkill = skill;

    if (SSLevel[skill] >= level)
        return 0;
    if (SSLevel[skill] == 0) {
        if (numSSs >= kNumSecSkillsPerHero)
            return 0;
        if (!wants_skill(this, TSecondarySkill(typedSkill), true))
            return 0;
    }
    return get_skill_value(
        this, TSecondarySkill(typedSkill), static_cast<unsigned char>(1));
}

// Map factors AI_examine_map fills and get_skill_value reads: per Pathfinding
// level, the share of passable land whose terrain still costs more than
// 100 at that level, and the water share of the passable cells.
static double g_aiPathfindingMapFactor[eMasteryExpert] = {1.0, 1.0, 1.0};
static double g_aiWaterMapFraction = 1.0;

static long get_school_value(const hero* our_hero, TSecondarySkill skill)
{
    type_spellvalue caster(our_hero);
    long baseValue = caster.get_best_spell_value(SPELL_FLAG_AI_CLASS_MASK);

    signed char level = our_hero->get_secondary_skill(skill);
    int oldLevel = level;
    if (oldLevel == 0)
        const_cast<hero*>(our_hero)->SSLevel[skill] = 3;
    else
        const_cast<hero*>(our_hero)->SSLevel[skill] = level + 1;

    long schoolValue =
        caster.get_best_spell_value(SPELL_FLAG_AI_CLASS_MASK) - baseValue;
    const_cast<hero*>(our_hero)->SSLevel[skill] = oldLevel;
    return schoolValue;
}

// One case per skill in id order, each with its own return, and the fall-out
// `return 0` after the switch, not a `default:` inside it. C2 then
// cross-jumps the identical arms (Scouting, Necromancy and Learning;
// Leadership and Luck; the Archery and Defense `/ 100` tails). Grouped case
// labels or a shared `scaled / 100` tail reproduce the layout but drop those
// divisions and leave the Logistics and Eagle Eye scratch one step off. With
// `default: return 0;` inside the switch the same arms merge the other way
// round.
//
// Source facts the body keeps:
// - The level and getPrimarySkill locals stay bytes: int promotions lowered
//   the function.
static long get_skill_value(const hero* our_hero, TSecondarySkill skill,
                     bool complex_choice)
{
    signed char level = our_hero->get_secondary_skill(skill);
    if (level == eMasteryExpert)
        return 0;
    if (level == eMasteryNone
        && our_hero->numSSs == kNumSecSkillsPerHero)
        return 0;

    long armyValue = 1000;
    long rangedValue = 500;
    if (complex_choice) {
        for (int group = 0; group < armyGroup::ARMY_GROUP_SLOT_COUNT;
             group++) {
            TCreatureType creature = our_hero->heroArmy.armies[group];
            if (creature != eCreatureNone) {
                const TCreatureTypeTraits& traits = akCreatureTypeTraits[creature];
                long value = traits.AI_value
                    * our_hero->heroArmy.numTroops[group];
                armyValue += value;
                if (traits.attributes & creatureShootingArmy)
                    rangedValue += value;
            }
        }
    }

    switch (skill) {
    case eSecSkillPathfinding:
        return static_cast<long>(
            armyValue * g_aiPathfindingMapFactor[level] / 4.0);
    case eSecSkillArchery: {
        static const int const_archery_value[eMasteryExpert] = {16, 7, 11};
        return rangedValue * const_archery_value[level] / 100;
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
        if (!our_hero->get_secondary_skill(eSecSkillWisdom))
            return 0;
        if (complex_choice)
            return our_hero->get_value_of_power() / 5;
        return 2;
    case eSecSkillNecromancy:
        return armyValue / 20;
    case eSecSkillEstates: {
        static const long const_estate_value[eMasteryExpert] = {725, 725, 1550};
        if (complex_choice) {
            double goldValue =
                AI_player[our_hero->playerOwner].get_resource_value(GOLD);
            return static_cast<long>(const_estate_value[level] * goldValue);
        }
        return const_estate_value[level];
    }
    case eSecSkillSchoolOfFireMagic:
        if (complex_choice)
            return get_school_value(our_hero, skill);
        if (!our_hero->get_secondary_skill(eSecSkillWisdom))
            return 0;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 10;
    case eSecSkillSchoolOfAirMagic:
        if (complex_choice)
            return get_school_value(our_hero, skill);
        if (!our_hero->get_secondary_skill(eSecSkillWisdom))
            return 25;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 10;
    case eSecSkillSchoolOfWaterMagic:
        if (complex_choice)
            return get_school_value(our_hero, skill);
        if (!our_hero->get_secondary_skill(eSecSkillWisdom))
            return 3;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 10;
    case eSecSkillSchoolOfEarthMagic:
        if (complex_choice)
            return get_school_value(our_hero, skill);
        if (!our_hero->get_secondary_skill(eSecSkillWisdom))
            return 30;
        return our_hero->GetPrimarySkill(ePriSkillPower) * 10;
    case eSecSkillMagicScholar:
        if (!our_hero->get_secondary_skill(eSecSkillWisdom))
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

    int openSlots;
    int i;
    for (i = 0; i < kNumSecSkills; i++) {
        if (our_hero->get_secondary_skill(TSecondarySkill(i)) <= 0
            && (akHeroClassTraits[our_hero->hero_class]
                    .m_gainSecondarySkillChance[i]
                || first == i))
            skill_value[i] = get_skill_value(our_hero, TSecondarySkill(i), complex_choice);
        else
            skill_value[i] = 0;
        skill_index[i] = TSecondarySkill(i);
    }

    for (i = 0; i < kNumSecSkills - 1; i++) {
        for (int j = i + 1; j < kNumSecSkills; j++) {
            if (skill_value[skill_index[i]] > skill_value[skill_index[j]])
                std::swap(skill_index[i], skill_index[j]);
        }
    }

    openSlots = kNumSecSkillsPerHero - our_hero->numSSs;
    for (i = kNumSecSkills; i-- > 0;) {
        int skill = skill_index[i];
        if (our_hero->get_secondary_skill(TSecondarySkill(skill)) == eMasteryNone) {
            if (skill == first)
                return true;
            if (--openSlots <= 0)
                return false;
        }
    }
    return true;
}

void AI_visit_university(hero* current_hero, type_university* university)
{
    if (current_hero->numSSs >= kNumSecSkillsPerHero)
        return;
    if (gpCurPlayer->resources[GOLD] < 2000)
        return;

    const THeroClassTraits& traits = akHeroClassTraits[current_hero->hero_class];
    do {
        int bestSkill = -1;
        long bestValue = 0;

        for (int i = 0; i < 4; i++) {
            int skill = university->skills[i];
            if (traits.m_gainSecondarySkillChance[skill]
                && current_hero->get_secondary_skill(TSecondarySkill(skill)) <= 0
                && wants_skill(current_hero, TSecondarySkill(skill), true)) {
                long value = get_skill_value(current_hero, TSecondarySkill(skill), true);
                if (value >= bestValue) {
                    bestValue = value;
                    bestSkill = skill;
                }
            }
        }

        if (bestSkill == -1)
            return;
        current_hero->GiveSS(bestSkill, 1);
        gpCurPlayer->resources[GOLD] -= 2000;
    } while (gpCurPlayer->resources[GOLD] >= 2000);
}

void AI_visit_war_factory(hero* current_hero)
{
    visit_war_factory(current_hero, eArtifactBallista);
    visit_war_factory(current_hero, eArtifactFirstAidTent);
    visit_war_factory(current_hero, eArtifactAmmoCart);
}

static long value_of_war_factory(const hero* current_hero,
                                 TArtifact engine, long move_cost)
{
    if (current_hero->HasArtifact(engine) || !gpGame->sSetup.difficulty)
        return 0;

    long artifactValue = AI_get_value_of_artifact(
        type_artifact(engine), current_hero, false, true);
    TCreatureType creature = siege_artifact_to_creature(engine);
    const int* costs = akCreatureTypeTraits[creature].cost;
    long resourceCost = 0;
    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (gpCurPlayer->resources[resource] < costs[resource])
            return 0;
        resourceCost += costs[resource]
            * gpCurPlayer->ai.resource_value[resource];
    }

    if (move_cost <= 500)
        resourceCost = 0;
    if (resourceCost > artifactValue)
        return 0;
    return artifactValue - resourceCost;
}

void consider_garrisoning(hero* current_hero, town* current_town)
{
    if (gpCurPlayer->numHeroes < 2
        || !gpGame->sSetup.difficulty
        || current_town->threatening_heroes > 0)
        return;

    hero* secondHero = NULL;
    if (current_town->garrisonHero != -1)
        secondHero = gpGame->GetHero(current_town->garrisonHero);
    if (secondHero
        && secondHero->get_primary_skill_total()
               >= current_hero->get_primary_skill_total())
        return;

    if (!should_garrison_town(current_hero, current_town))
        return;

    current_hero->currMobility = 0;
    unsigned char hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    type_AI_creature_swapper swapper;
    swapper.do_swap(current_hero, &current_town->get_army(),
                   secondHero, hasAngelicAlliance);

    if (!secondHero) {
        current_hero->heroArmy.merge_armies(current_town->get_army());
        current_town->get_army().Initialize();
    }
}

// The Conflux building check is nested. upgradeCreatures uses a separate
// debit-loop index.
void AI_enter_town(hero* current_hero, town* current_town)
{
    if (current_hero->HasArtifact(eArtifactHolyGrail)
        && !current_town->HasBuilding(HOLY_GRAIL_ID, false)
        && current_town->is_legal_building(HOLY_GRAIL_ID)) {
        current_hero->remove_artifact(eArtifactHolyGrail);
        current_town->BuildBuilding(HOLY_GRAIL_ID, true, true);
        if (gpGame->sMapHeader.m_victoryCondition.CheckForGrailBuildingWin())
            CheckEndGame(0);
    }

    hero* garrisonHero = NULL;
    if (current_town->garrisonHero != -1)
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
    if (player->resources[GOLD] >= 500
        && current_town->HasBuilding(MAGE_GUILD_ID, true)
        && !current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        type_artifact artifact(eArtifactSpellbook);
        current_hero->GiveArtifact(artifact, 1, true);
        player->resources[GOLD] -= 500;
    }
    current_town->GiveSpells(current_hero);

    if (current_hero->currMobility > 0
        && current_hero->playerOwner == current_town->playerOwner) {
        upgrade_creatures(current_hero, current_town);
        buy_special_building(current_hero, current_town);

        buy_artifacts(current_hero, current_town);

        if (gpGame->sSetup.difficulty) {
            if (garrisonHero) {
                AI_swap_artifacts(current_hero, garrisonHero);
                AI_swap_artifacts(garrisonHero, current_hero);
            }

            buy_siege_engine(current_hero, current_town, BLACKSMITH_ID,
                           blacksmithArtifactType[current_town->townType].type);
            if (current_town->townType == TOWN_STRONGHOLD)
                buy_siege_engine(current_hero, current_town, EXTRA_1_ID,
                                 eArtifactBallista);
        }
    }

    if (current_town->townType == TOWN_CONFLUX) {
        if (current_town->HasBuilding(EXTRA_0_ID, true)) {
            type_university university;
            university.initializeMagicSkills();
            AI_visit_university(current_hero, &university);
        }
    }

    gpAdvManager->DemobilizeCurrHero(false, false);
    if (garrisonHero)
        current_town->ApplySpecialBuildingEffect(garrisonHero);
    if (current_town->occupyingHero != -1) {
        hero* visitingHero = gpGame->GetHero(current_town->occupyingHero);
        current_town->ApplySpecialBuildingEffect(visitingHero);
    }
}

static void buy_artifacts(hero* current_hero, town* current_town)
{
    if (current_town->townType != TOWN_TOWER
        && current_town->townType != TOWN_DUNGEON)
        return;

    long market_count = 0;
    for (long townIndex = 0; townIndex < gpCurPlayer->numTowns;
         ++townIndex) {
        town* ownedTown = gpGame->GetTown(
            gpCurPlayer->towns[townIndex]);
        if (ownedTown->HasBuilding(MARKETPLACE_ID, true))
            ++market_count;
    }
    if (market_count > 10)
        market_count = 10;

    if (!current_town->HasBuilding(SPECIAL_BUILDING_ID, true)) {
        if (!current_town->can_build(SPECIAL_BUILDING_ID))
            return;

        long artifactValue = 0;
        int* costs =
            current_town->get_build_cost_array(SPECIAL_BUILDING_ID);
        long funds[NUM_RESOURCES];
        for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
            funds[resource] =
                gpCurPlayer->resources[resource] - costs[resource];
            if (funds[resource] < 0)
                return;
        }

        for (int artifactIndex = 0; artifactIndex < 7;
             ++artifactIndex) {
            artifactValue += get_artifact_purchase_value(
                gpGame->marketArtifacts[artifactIndex],
                market_count, funds);
        }

        if (artifactValue < AI_resource_cost(giCurPlayer, costs))
            return;
        current_town->buy_building(SPECIAL_BUILDING_ID);
    }

    buy_artifacts(current_hero, gpGame->marketArtifacts, market_count);
}

static long valueOfUniversity(const hero* currentHero,
                         type_university* university,
                         bool mustPay)
{
    if (currentHero->numSSs >= kNumSecSkillsPerHero)
        return 0;
    if (mustPay && gpCurPlayer->resources[GOLD] < 2000)
        return 0;

    const THeroClassTraits* traits =
        &akHeroClassTraits[currentHero->hero_class];
    long total = 0;
    for (int i = 0; i < 4; i++) {
        int skill = university->skills[i];
        if (traits->m_gainSecondarySkillChance[skill]) {
            if (currentHero->get_secondary_skill(TSecondarySkill(skill)) <= 0) {
                if (wants_skill(currentHero, TSecondarySkill(skill), true))
                    total += get_skill_value(currentHero, TSecondarySkill(skill), true);
            }
        }
    }
    return total;
}

// It calls ExtraInfoUnion::get_university and then the three-argument
// appraisal with mustPay=1.
static long value_of_university(const hero* current_hero, NewmapCell* cell)
{
    ExtraInfoUnion* info = static_cast<ExtraInfoUnion*>(
        static_cast<void*>(cell));
    return valueOfUniversity(current_hero, info->get_university(), true);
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

    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (gpCurPlayer->resources[resource] < costs[resource])
            return;
    }

    if (!current_town->HasBuilding(building, true)) {
        if (!current_town->buy_building(building))
            return;
        for (int checkResource = 0; checkResource < NUM_RESOURCES; ++checkResource) {
            if (gpCurPlayer->resources[checkResource]
                    < costs[checkResource])
                return;
        }
    }

    for (int costResource = 0; costResource < NUM_RESOURCES; ++costResource)
        gpCurPlayer->resources[costResource] -= costs[costResource];

    current_hero->GiveArtifact(type_artifact(engine), 1, true);
}

void AI_friendly_hero_meeting(hero* current_hero, hero* second_hero)
{
    type_AI_creature_swapper swapper;
    short currentSkill = current_hero->get_primary_skill_total();
    short secondSkill = second_hero->get_primary_skill_total();

    if (secondSkill < currentSkill) {
        unsigned char hasAngelicAlliance =
            gpGame->player[current_hero->playerOwner].hasGivenArtifact(
                eArtifactAngelicAlliance);
        swapper.do_swap(current_hero, &second_hero->heroArmy, second_hero,
                        hasAngelicAlliance);
    } else if (secondSkill > currentSkill) {
        unsigned char hasAngelicAlliance =
            gpGame->player[second_hero->playerOwner].hasGivenArtifact(
                eArtifactAngelicAlliance);
        swapper.do_swap(second_hero, &current_hero->heroArmy, current_hero,
                        hasAngelicAlliance);
    }

    AI_swap_artifacts(current_hero, second_hero);
    AI_swap_artifacts(second_hero, current_hero);
}

void philAI::DoAI(int whichPlayer)
{
    PollSound();
    gpAdvManager->UpdBottomView(false, true, true);
    if (!gbGameOver) {
        if (!giLimitPlayer || whichPlayer == giLimitPlayer) {
            int mapSize = (MAP_WIDTH * MAP_HEIGHT) * gpGame->GetNumMapLevels();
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

static void MoveHero(hero* current_hero, long* danger_zones,
                     unsigned char is_last_hero, bool& explore_mode)
{
    bool mouse_was_visible = gpMouseManager->IsVis();
    playerData* player = &gpGame->player[current_hero->playerOwner];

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
            gpAdvManager->DemobilizeCurrHero(false, true);
            gpAdvManager->SetHeroContext(current_hero->id, 1, false, true);
            memset(danger_zones, 0,
                   MAP_WIDTH * MAP_HEIGHT * gpGame->GetNumMapLevels()
                       * sizeof(long));
            if (gpGame->sSetup.difficulty > 0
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
            gpAdvManager->DemobilizeCurrHero(false, true);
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

static void move_hero(hero* current_hero, unsigned char is_last_hero,
                     bool& explore_mode);

static hero* DetermineHeroToMove(int player_id, unsigned char* is_last_hero);

int AI_resource_cost(const playerData* player, const int* resources)
{
    int value = 0;
    for (int resource = 0; resource < NUM_RESOURCES; resource++)
        value += resources[resource] * player->ai.resource_value[resource];
    return value;
}

int AI_resource_cost(long player_id, const int* resources)
{
    return AI_resource_cost(&gpGame->player[player_id], resources);
}

// Complete's computer-owner purchase wrapper; its declaration belongs to
// philai.h with this definition.
void tradePlayerResources(int playerId, int* costs, int number)
{
    AI_player[playerId].trade_resources(costs, number);
}

// The curve is defined here, with the class that reads it. The AI's
// spell-appraisal curve, one 32-byte row per "times castable" step. Rows
// 1..12 of the slope/intercept pair are continuous at their own
// thresholds, which is what makes this a piecewise-linear curve rather
// than four unrelated tables.
static const struct {
    double m_castCurve;
    double m_threshold;
    double m_slope;
    double m_intercept;
} g_spellValueCurve[14] = {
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

// Both builds cap the damage ratio, then the cast-count curve contribution.
long type_spellvalue::get_summoning_value(long damage, long times_castable) const
{
    double damage_ratio = static_cast<double>(damage * 10);
    damage_ratio /= static_cast<double>(stack_value);
    if (damage_ratio > 0.9)
        damage_ratio = 0.9;
    if (times_castable >= 14)
        times_castable = 13;
    double knowledge_limit = damage_ratio * g_spellValueCurve[times_castable].m_castCurve;
    if (knowledge_limit > 3.9)
        knowledge_limit = 3.9;
    return static_cast<long>(static_cast<double>(stack_value) * knowledge_limit);
}

void type_spellvalue::fill_creature_value_list()
{
    type_creature_value creature;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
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

type_spellvalue::type_spellvalue(const hero* new_hero)
{
    our_hero = new_hero;
    if (!new_hero->IsWieldingArtifact(
            eArtifactSpellbook)
        || our_hero->IsWieldingArtifact(
            eArtifactOrbOfInhibition)) {
        power = 0;
        duration = 0;
        mana = 0;
        stack_value = 0;
    } else {
        stack_value = our_hero->heroArmy.get_AI_value();
        power = our_hero->GetPrimarySkill(ePriSkillPower);
        duration = power
            + our_hero->GetSpellDurationBonus();
        mana = const_cast<hero*>(our_hero)->GetMaxMana();
        fill_creature_value_list();
    }
}

long type_spellvalue::get_damage_spell_value(SpellID spell, TSkillMastery mastery,
    long times_castable, long combat_value) const
{
    long damage = akSpellTraits[spell].m_AI_value[mastery]
        * (power + mastery);
    if (spell == eSpellTitansLightningBolt)
        damage = akSpellTraits[eSpellTitansLightningBolt].m_mastery_bonus[0];
    damage = const_cast<hero*>(our_hero)->modify_spell_damage(spell, damage, NULL);

    double damage_ratio = static_cast<double>(damage * 10);
    damage_ratio /= static_cast<double>(combat_value);
    if (times_castable >= 14)
        times_castable = 13;

    long row = 0;
    while (row < 13 && damage_ratio < g_spellValueCurve[row].m_threshold)
        row++;

    double byRatio = damage_ratio * g_spellValueCurve[row].m_slope
        + g_spellValueCurve[row].m_intercept;
    double byCount = damage_ratio * g_spellValueCurve[times_castable].m_castCurve;
    if (byRatio > byCount)
        return static_cast<long>(static_cast<double>(combat_value) * byCount);
    return static_cast<long>(static_cast<double>(combat_value) * byRatio);
}

long type_spellvalue::get_mass_damage_spell_value(SpellID spell, TSkillMastery mastery,
    long times_castable) const
{
    long total = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType creature = our_hero->heroArmy.armies[i];
        if (creature != eCreatureNone) {
            double effect = get_spell_work_chance(SpellID(spell), creature, our_hero, NULL);
            total = static_cast<long>(
                static_cast<double>(akCreatureTypeTraits[creature].AI_value)
                * static_cast<double>(our_hero->heroArmy.numTroops[i])
                * (1.0 - effect)
                + static_cast<double>(total));
        }
    }
    if (total == 0)
        return 0;

    long value = total - stack_value;
    value += get_damage_spell_value(spell, mastery, times_castable, total);
    return value < 0 ? 0 : value;
}

long type_spellvalue::get_enchantment_value(SpellID spell, TSkillMastery mastery,
    long times_castable) const
{
    const TSpellTraits& traits = akSpellTraits[spell];
    bool coversWholeArmy = !SpellTargetsASingleArmy(spell, mastery);
    long totalDuration = duration * times_castable;
    if (coversWholeArmy) {
        times_castable = list.size();
        if (totalDuration > 7)
            totalDuration = 7;
    } else if (totalDuration < 7) {
        times_castable = 1;
    } else {
        times_castable = totalDuration / 7;
        if (times_castable > duration)
            times_castable = duration;
        totalDuration = 7;
    }

    long total = 0;
    for (long i = 0; i < list.size() && i < times_castable; i++) {
        if (traits.m_karma > 0
            && get_spell_work_chance(SpellID(spell), list[i].type, our_hero, NULL) == 0.0)
            continue;
        total += traits.m_AI_value[mastery] * list[i].value
            * totalDuration;
    }
    return total / 700;
}

long type_spellvalue::get_raw_spell_value(SpellID spell) const
{
    const TSpellTraits* traits = &akSpellTraits[spell];
    hero* caster = const_cast<hero*>(our_hero);
    int mastery = caster->get_spell_level(spell);
    int cost = const_cast<hero*>(our_hero)->GetManaCost(spell, NULL, -1);
    if (cost > mana)
        return 0;

    long timesCastable = cost > 0 ? mana / cost : 1000;
    switch (traits->m_flags & SPELL_FLAG_AI_CLASS_MASK) {
    case SPELL_FLAG_AI_DAMAGE:
        return get_damage_spell_value(spell, TSkillMastery(mastery), timesCastable,
                                      stack_value);
    case SPELL_FLAG_AI_DAMAGE_ONCE:
        return get_damage_spell_value(spell, TSkillMastery(mastery), 1,
                                   stack_value);
    case SPELL_FLAG_AI_MASS_DAMAGE:
        return get_mass_damage_spell_value(spell, TSkillMastery(mastery),
                                       timesCastable);
    case SPELL_FLAG_AI_ENCHANTMENT:
        return get_enchantment_value(spell, TSkillMastery(mastery),
                                   timesCastable);
    case SPELL_FLAG_AI_SUMMONING: {
        long damage = traits->m_AI_value[mastery] * (power + mastery);
        return get_summoning_value(damage, timesCastable);
    }
    case SPELL_FLAG_AI_SPECIAL:
        return static_cast<long>(
            (sqrt(static_cast<double>(timesCastable)) * 0.001 + 0.009)
            * static_cast<double>(traits->m_AI_value[mastery]
                                  * stack_value));
    }
    return 1;
}

long type_spellvalue::get_best_spell_value(long bits) const
{
    long best = 0;
    bool capped = false;
    if (our_hero->IsWieldingArtifact(eArtifactRecantersCloak))
        capped = true;
    if (power == 0)
        return 0;

    for (int spell = 0; spell < kNumSpells; spell++) {
        if (!our_hero->SpellIsAvailable(spell))
            continue;
        if (!(akSpellTraits[spell].m_flags & bits))
            continue;
        if (capped && akSpellTraits[spell].m_level > 2)
            continue;
        long value = get_raw_spell_value(SpellID(spell));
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
    long value =
        max(caster.get_value_of_increase(baseValue, 1, 1, 0), 10);
    our_hero->set_value_of_power(value);
    value = caster.get_value_of_increase(baseValue, 0, 1, 0);
    our_hero->set_value_of_duration(value);
    value = max(
        caster.get_value_of_increase(baseValue, 0, 0, 30) / 3, 10);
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

void philAI::GetTurnAIVars(int whichPlayer)
{
    iCurHourGlassPhase = 0;
    iSandAnim = 0;

    for (int heroIndex = 0;
         heroIndex < gpCurPlayer->numHeroes; ++heroIndex) {
        AI_set_hero_bonuses(
            gpGame->GetHero(gpCurPlayer->heroes[heroIndex]));
    }

    long artifactCount = 0;
    long totalArtifactValue = 0;
    for (int artifactId = eArtifactFirstAidTent + 1;
         artifactId < kNumArtifacts; ++artifactId) {
        if (!akArtifactTraits[artifactId].m_disabled) {
            ++artifactCount;
            // The loop walks ordinal storage; type_artifact consumes the
            // artifact enum at this revision boundary.
            type_artifact artifact((TArtifact)artifactId);
            totalArtifactValue +=
                AI_get_value_of_artifact(artifact, whichPlayer);
        }
    }
    gpCurPlayer->ai.turnValueOfAvgArtifact =
        static_cast<float>(quotient(static_cast<double>(totalArtifactValue),
                                    static_cast<double>(artifactCount)));

    signed char difficulty = gpGame->sSetup.difficulty;
    if (!difficulty) {
        type_AI_player::set_attack_bonuses(1.0f, -0.4f);
        return;
    }

    float difficultyValue = static_cast<float>(difficulty);
    float humanBonus = (difficultyValue + 1.0f) * 0.25f;
    float computerBonus = 0.75f - difficultyValue * 0.25f;

    type_AI_player::set_attack_bonuses(computerBonus, humanBonus);
}

int hero::valueOfSpell(SpellID spell) const
{
    return value_of_learning(this, spell);
}

void AI_PurchaseCreatures(hero* current_hero, generator* current_generator)
{
    type_AI_creature_purchaser purchaser(current_hero->playerOwner,
                                         current_generator);
    unsigned char hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    purchaser.do_purchase(&current_hero->heroArmy,
                          current_hero->GetMorale(NULL, false, true), NULL,
                          gpCurPlayer->resources, true,
                          hasAngelicAlliance);
}

void AI_visit_hill_fort(hero* current_hero)
{
    long cost[NUM_RESOURCES];

    for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType creature = current_hero->heroArmy.armies[i];
        if (creature == eCreatureNone)
            continue;
        TCreatureType upgrade = gpGame->upgradedCreatureType(creature);
        if (upgrade == eCreatureNone)
            continue;

        get_upgrade_cost(creature, upgrade,
                         current_hero->heroArmy.numTroops[i], cost);
        cost[GOLD] = static_cast<int>(static_cast<float>(cost[GOLD])
            * hill_fort_discount[akCreatureTypeTraits[creature].level]);

        int resource;
        for (resource = 0; resource <= GOLD; resource++) {
            if (cost[resource] > gpCurPlayer->resources[resource])
                break;
        }

        if (resource > GOLD) {
            for (resource = 0; resource <= GOLD; resource++)
                gpCurPlayer->resources[resource] -= cost[resource];
            current_hero->heroArmy.armies[i] = upgrade;
        }
    }
}

TPrimarySkill AI_ChooseMagicSkill(hero* current_hero)
{
    return current_hero->get_value_of_power() < current_hero->get_value_of_knowledge()
        ? ePriSkillKnowledge : ePriSkillPower;
}

int hero::MoraleIncreaseValue(int value)
{
    if (heroArmy.HasAllUndead())
        return 0;

    double value_added = AI_value_of_morale(GetMorale(NULL, false, true), value);
    value_added *= (get_primary_skill_total() + 40)
                   * heroArmy.get_AI_value() / 40;
    return static_cast<int>(value_added);
}

int hero::LuckIncreaseValue(int value)
{
    int luck = GetLuck(NULL, false, true);
    if (luck + value > 3) {
        luck = 3 - luck;
        if (value <= 0)
            return 0;
    }

    double value_added = AI_value_of_luck(luck, value);
    value_added *= (get_primary_skill_total() + 40)
                   * heroArmy.get_AI_value() / 40;
    return static_cast<int>(value_added);
}

void AI_RecruitRefugees(hero* current_hero, TCreatureType type, short& number)
{
    type_AI_creature_purchaser purchaser(current_hero->playerOwner, type, &number,
                                         false);
    unsigned char hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    purchaser.do_purchase(&current_hero->heroArmy,
                          current_hero->GetMorale(NULL, false, true), NULL,
                          gpCurPlayer->resources, true,
                          hasAngelicAlliance);
}

int AI_VisitSirens(const hero* current_hero, armyGroup& army)
{
    long total = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType creature = army.armies[i];
        if (creature != eCreatureNone) {
            int troops = army.numTroops[i];
            if (troops > 1) {
                short sacrifice = static_cast<short>(
                    static_cast<float>(troops) * 0.7);
                army.numTroops[i] = sacrifice;
                total += akCreatureTypeTraits[creature].hitPoints
                    * (troops - sacrifice);
            }
        }
    }
    return static_cast<int>(total
        * const_cast<hero*>(current_hero)->GetExperienceBonusFactor());
}

bool AI_bribe_monsters(const hero* current_hero, NewmapCell* cell,
    TCreatureType type, short amount, long gold_cost)
{
    armyGroup monsters(type, amount);
    playerData* player = current_hero->get_player();
    long bribeWorth = static_cast<long>(monsters.get_AI_value()
        - gold_cost * player->ai.resource_value[GOLD]);
    long fightWorth = AI_value_of_combat(current_hero, NULL, monsters, NULL, cell);
    return bribeWorth > fightWorth;
}

bool AI_choose_resource_or_experience(const hero* current_hero,
    EGameResource resource, int amount, int experience)
{
    long experienceValue = static_cast<long>(
        static_cast<float>(experience)
        * current_hero->turnExperienceToRVRatio);
    playerData* player = current_hero->get_player();
    long resourceValue = static_cast<long>(
        static_cast<double>(amount) * player->ai.resource_value[resource]);
    return resourceValue > experienceValue;
}

long AI_value_of_event(const hero* current_hero, type_point point,
                   long& move_cost);

static long get_artifact_purchase_value(
    TArtifact artifact, long market_count, long* funds);

static long value_of_war_factory(const hero* current_hero, long move_cost)
{
    return value_of_war_factory(current_hero, eArtifactFirstAidTent,
                                move_cost)
        + value_of_war_factory(current_hero, eArtifactAmmoCart, move_cost)
        + value_of_war_factory(current_hero, eArtifactBallista, move_cost);
}

static int NetValueOfArtifact(const hero* current_hero, int artifact_value,
    int gold_cost, int resource_cost, EGameResource resource_type)
{
    playerData* player = &gpGame->player[current_hero->playerOwner];
    if (player->resources[GOLD] < gold_cost
        || player->resources[resource_type] < resource_cost)
        return 0;
    return static_cast<int>(
        static_cast<double>(artifact_value)
        - static_cast<double>(gold_cost) * player->ai.resource_value[GOLD]
        - static_cast<double>(resource_cost)
            * player->ai.resource_value[resource_type]);
}

static long value_of_custom_item(const hero* current_hero, NewmapCell* cell, long item_value)
{
    TreasureData* treasure = gpAdvManager->get_treasure_data(cell);
    if (treasure->HasCustomGuardians)
        return AI_value_of_combat(current_hero, NULL, treasure->Guardians, NULL, cell)
            + item_value;
    return item_value;
}

// The hero member above is a distinct Complete entry point with the
// wisdom check included.
static int ValueOfSpell(const hero* current_hero, SpellID spell)
{
    if (!current_hero->is_in_spellbook(spell)
        && current_hero->IsWieldingArtifact(eArtifactSpellbook))
        return AI_get_spell_value(current_hero, spell);
    return 0;
}

static long value_of_learning(const hero* current_hero, SpellID spell)
{
    if (akSpellTraits[spell].m_level
        > current_hero->get_secondary_skill(eSecSkillWisdom) + 2)
        return 0;
    return ValueOfSpell(current_hero, spell);
}

static long value_of_bank(const hero* current_hero, NewmapCell* cell);

static int ValueOfGenerator(const hero* current_hero, int x, int y, int z, NewmapCell* cell, int move_cost)
{
    generator current_generator;
    long value = 0;
    short generatorId = gpGame->GetGeneratorId(x, y, z);
    current_generator = gpGame->generatorPool[generatorId];

    if (current_generator.get_owner() != giCurPlayer
        && gpGame->OnSameTeam(current_generator.get_owner(),
                              giCurPlayer))
        return 0;
    if (current_generator.get_owner() != giCurPlayer
        && current_generator.guards.HasCreatures()) {
        value = AI_value_of_combat(current_hero, NULL,
                                   current_generator.guards, NULL, cell);
    }

    if (value <= -500000000)
        return value;

    type_AI_creature_purchaser purchaser(current_hero->playerOwner,
                                          &current_generator);
    unsigned char hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    long purchaseValue = purchaser.get_purchase_value(
        &current_hero->heroArmy,
        current_hero->GetMorale(NULL, false, true), NULL,
        gpCurPlayer->resources, hasAngelicAlliance);

    if (move_cost >= 400
        && current_generator.get_owner() == giCurPlayer
        && purchaser.get_army_increase()
               < current_hero->heroArmy.get_AI_value() / 3)
        purchaseValue = 0;
    value += purchaseValue;

    if (static_cast<unsigned char>(
            gpGame->sMapHeader.m_victoryCondition.applies_to_player(
                giCurPlayer))
        && gpGame->sMapHeader.m_victoryCondition.Type
               == eVCFlagAllCreatureGenerators
        && !gpGame->OnSameTeam(current_generator.get_owner(),
                               giCurPlayer)
        && gpGame->getAlignment(current_generator.type[0]) != -1) {
        value += 5000000 / gpGame->generatorPool.size();
    }
    return value;
}

static long value_of_enemy_town(const hero* current_hero, const town* enemy_town, short move_cost, NewmapCell* cell)
{
    int creature_cost[NUM_RESOURCES];
    bool include_growth;
    TCreatureType creature;
    hero* defendingHero;
    playerData* player = current_hero->get_player();
    defendingHero = NULL;
    if (enemy_town->garrisonHero >= 0)
        defendingHero = gpGame->GetHero(enemy_town->garrisonHero);

    long townValue = 0;
    long combatValue = AI_value_of_combat(
        current_hero, defendingHero, enemy_town->get_army(), enemy_town,
        cell);
    if (combatValue <= -500000000) {
        if (player->numTowns > 0)
            return combatValue;
        combatValue = -2500000;
    }

    townValue = static_cast<long>(
        enemy_town->get_gold_income(false) * player->ai.resource_value[GOLD] * 3.0);
    if (enemy_town->HasBuilding(MARKETPLACE_SILO_ID, false)) {
        int* siloIncome = enemy_town->get_silo_income();
        townValue += 3 * AI_resource_cost(player, siloIncome);
    }

    include_growth = false;
    if ((move_cost - current_hero->currMobility)
                / current_hero->maxMobility
            + gpGame->day
        >= DAY_OF_WEEK_SUNDAY)
        include_growth = true;
    for (int dwelling = 0; dwelling < TOWN_DWELLING_SLOTS; dwelling++) {
        long population = enemy_town->population[dwelling];
        if (include_growth)
            population += const_cast<town*>(enemy_town)->get_growth_rate(
                dwelling);

        if (population > 0) {
            creature = gDwellingType[enemy_town->townType][dwelling];
            GetMonsterCost(creature, creature_cost);
            long profit = akCreatureTypeTraits[creature].AI_value
                - AI_resource_cost(player, creature_cost);
            if (profit > 0)
                townValue += profit * population;
        }
    }

    townValue = static_cast<long>(
        (type_AI_player::get_attack_bonus(enemy_town->playerOwner) + 1.0f)
        * townValue);
    if (player->numTowns == 0)
        townValue += 5000000;
    else
        townValue += 5000000 / gpGame->townPool.size();

    LossConditionStruct& loss = gpGame->sMapHeader.m_lossCondition;
    if (loss.Type == eLCLoseTown
        && loss.TownX == enemy_town->mapX
        && loss.TownY == enemy_town->mapY
        && loss.TownZ == enemy_town->mapZ)
        townValue += 5000000;

    return combatValue + townValue;
}

static int ValueOfMagicSchool(const hero* current_hero, NewmapCell* cell)
{
    if ((1 << cell->extraInfo) & current_hero->MagicSchoolFlags)
        return 0;
    playerData* player = current_hero->get_player();
    if (player->resources[GOLD] < 1000)
        return 0;

    long powerValue = current_hero->get_value_of_power();
    long knowledgeValue = current_hero->get_value_of_knowledge();
    return static_cast<int>(max(powerValue, knowledgeValue)
        - player->ai.resource_value[GOLD] * 1000.0);
}

static int ValueOfMine(const hero* current_hero, NewmapCell* cell)
{
    mine* currentMine = gpGame->GetMine(cell->extraInfo);
    long value = 0;
    int mineType = currentMine->type;
    int sameTeam = OnMySide(currentMine->playerOwner);
    if (sameTeam)
        return 0;

    if (currentMine->m_guards.HasCreatures()) {
        value = AI_value_of_combat(current_hero, NULL, currentMine->m_guards, NULL,
                                   cell);
        if (value <= -500000000)
            return value;
    }

    playerData* player = current_hero->get_player();
    int income = static_cast<int>(
        static_cast<double>(gMineCharacteristics[mineType])
        * player->ai.resource_value[mineType] * 2.0);
    value += static_cast<int>(static_cast<float>(income)
        * (type_AI_player::get_attack_bonus(currentMine->playerOwner)
           + 1.0f));

    if (gpGame->sMapHeader.m_victoryCondition.Type
            == eVCFlagAllMines)
        value += 5000000 / gpGame->minePool.size();
    return value;
}

static long value_of_monsters(const hero* current_hero, NewmapCell* cell, type_point point)
{
    int typedCreature;
    typedCreature = cell->objectIndex;
    TCreatureType type = TCreatureType(typedCreature);
    armyGroup monsters(type,
        static_cast<unsigned short>(cell->extraInfo) & 0xfff);
    long value = AI_value_of_combat(current_hero, NULL, monsters, NULL, cell);
    if (value <= -500000000)
        return value;

    VictoryConditionStruct& victory = gpGame->sMapHeader.m_victoryCondition;
    if (victory.Type == eVCDefeatMonster
        && victory.MonsterX == point.x
        && victory.MonsterY == point.y
        && victory.MonsterZ == point.z)
        value += 5000000;
    return value;
}

static int value_of_move_source(const hero* current_hero, long flag,
                         short increase, long& move_cost);

static int value_of_obelisk(NewmapCell* cell, long player_id)
{
    if (gpGame->obeliskPool[cell->extraInfo] & (1 << player_id))
        return 0;
    if (!gpGame->ultimateValid)
        return 0;

    playerData* player = &gpGame->player[player_id];
    if (player->puzzle_guess.x == gpGame->ultimateX
        && player->puzzle_guess.y == gpGame->ultimateY
        && player->puzzle_guess.z
            == static_cast<short>(gpGame->ultimateZ))
        return 0;

    type_artifact grailArtifact(eArtifactHolyGrail);
    return AI_get_value_of_artifact(grailArtifact, player_id)
        / gpGame->numObelisks;
}

static int ValueOfPowerSchool(const hero* current_hero, NewmapCell* cell)
{
    if ((1 << cell->extraInfo) & current_hero->PowerSchoolFlags)
        return 0;
    return current_hero->get_value_of_power();
}

static int ValueOfPrison(NewmapCell* cell, playerData* player)
{
    if (gpCurPlayer->numHeroes >= playerData::HERO_SLOT_COUNT)
        return 0;
    hero& prisoner = gpGame->heroPool[cell->extraInfo];
    long armyValue = prisoner.heroArmy.get_AI_value();
    return static_cast<int>(player->ai.resource_value[GOLD] * 2500.0
        + armyValue);
}

const int g_pyramidSpellLevel = 5;

static long value_of_pyramid(const hero* current_hero, NewmapCell* cell)
{
    short owner = current_hero->playerOwner;
    if (cell->PlayerKnowsCell(owner) && !cell->pyramid_is_guarded())
        return 0;

    armyGroup monsters;
    long value = 0;
    long count = 0;
    monsters.Add(eCreatureGoldGolem, 40, -1);
    monsters.Add(eCreatureDiamondGolem, 20, -1);

    if (current_hero->get_secondary_skill(eSecSkillWisdom) >= eMasteryExpert) {
        for (int spell = 0; spell < kNumSpells; spell++) {
            if (akSpellTraits[spell].m_level == g_pyramidSpellLevel) {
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

static int ValueOfRallyFlag(const hero* current_hero, long& move_cost)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_RALLY_FLAG)
        return 0;

    return static_cast<int>(
        value_of_move_source(current_hero, 0x10000, 200, move_cost)
        + AI_value_of_luck(
            current_hero->GetLuck(NULL, false, true), 1)
        + AI_value_of_morale(
            current_hero->GetMorale(NULL, false, true), 1));
}

static long value_of_recruiting(const hero* current_hero, TCreatureType creature,
                                short amount);

static int ValueOfRefugeeCamp(const hero* current_hero, NewmapCell* cell)
{
    TCreatureType creature = (TCreatureType)cell->objectIndex;
    return value_of_recruiting(current_hero, creature,
        static_cast<short>(cell->extraInfo));
}

static long value_of_recruiting(const hero* current_hero, TCreatureType creature,
                                short amount)
{
    type_AI_creature_purchaser purchaser(
        current_hero->playerOwner, creature, &amount, false);
    unsigned char hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    return purchaser.get_purchase_value(
        &current_hero->heroArmy,
        current_hero->GetMorale(NULL, false, true), NULL,
        gpCurPlayer->resources, hasAngelicAlliance);
}

static long ValueOfResource(const hero* current_hero, NewmapCell* cell, playerData* player)
{
    long combatValue = 0;
    long amount;
    int type = cell->objectIndex;
    if (!cell->IsCustomized()) {
        amount = cell->extraInfo;
    } else {
        TreasureData* treasure = gpAdvManager->get_treasure_data(cell);
        amount = cell->extraInfo & 0x7ffff;
        if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies())
            combatValue = AI_value_of_combat(current_hero, NULL,
                treasure->Guardians, NULL, cell);
    }
    if (type == GOLD)
        amount *= 100;
    return static_cast<long>(static_cast<double>(amount)
            * player->ai.resource_value[type]
        + static_cast<double>(combatValue));
}

static int ValueOfSeaChest(const hero* current_hero, NewmapCell* cell)
{
    playerData* player = current_hero->get_player();
    if (current_hero->get_number_in_backpack(true)
            < HERO_BACKPACK_CAPACITY)
        return static_cast<int>(player->ai.turnValueOfAvgArtifact / 10.0f
            + player->ai.resource_value[GOLD] * 1200.0);
    return static_cast<int>(player->ai.resource_value[GOLD] * 1200.0);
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
        spell = SpellID(cell->extraInfo & 0xff);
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

static int ValueOfSirens(const hero* current_hero)
{
    armyGroup army = current_hero->heroArmy;
    int oldValue = army.get_AI_value();
    int experience = AI_VisitSirens(current_hero, army);
    int value = oldValue - army.get_AI_value();
    value = value
        * (current_hero->get_primary_skill_total() + 40)
        / 40;
    if (current_hero->turnExperienceToRVRatio == 0.0f)
        return -value;
    return static_cast<int>(value_of_experience(current_hero, army)
        * experience - value);
}

static int ValueOfStables(const hero* current_hero, long& move_cost)
{
    int value = 0;
    if (!(current_hero->flags & hero::HERO_FLAG_VISITED_STABLES)) {
        short movementValue = static_cast<short>(
            (8 - gpGame->day) * stables_bonus / 2);
        if (move_cost >= movementValue) {
            move_cost -= movementValue;
            value = 50;
        } else {
            move_cost = 0;
            value = 10000;
        }
    }

    return ComputeUpgradeValue(const_cast<hero*>(current_hero),
                               eCreatureCavalier, eCreatureChampion) + value;
}

static long value_of_town(const hero* current_hero, int x, int y, int z, short move_cost)
{
    short town_id = static_cast<short>(gpGame->GetTownId(x, y, z));
    type_point point(static_cast<short>(x), static_cast<short>(y),
                     static_cast<short>(z));
    NewmapCell* cell = gpGame->get_cell(point);
    if (town_id < 0)
        return 0;

    town* currentTown = gpGame->GetTown(town_id);
    if (currentTown->playerOwner != current_hero->playerOwner) {
        if (OnMySide(currentTown->playerOwner))
            return valueOfTownVisitBonuses(current_hero, currentTown);

        if (currentTown->occupyingHero >= 0) {
            hero* visitingHero =
                gpGame->GetHero(currentTown->occupyingHero);
            AI_value_of_combat(current_hero, visitingHero,
                               visitingHero->heroArmy, NULL, cell);
        }
        return value_of_enemy_town(current_hero, currentTown, move_cost,
                                   cell);
    }

    long value = value_of_reinforcing(
        const_cast<hero*>(current_hero), currentTown, move_cost);
    value += valueOfTownVisitBonuses(current_hero, currentTown);

    VictoryConditionStruct& victory = gpGame->sMapHeader.m_victoryCondition;
    if (current_hero->HasArtifact(eArtifactHolyGrail)
        && currentTown->is_legal_building(HOLY_GRAIL_ID)
        && !currentTown->HasBuilding(HOLY_GRAIL_ID, false)) {
        if (victory.Type == eVCBuildHolyGrailStruct) {
            if (victory.TownX == currentTown->mapX
                && victory.TownY == currentTown->mapY
                && victory.TownZ == currentTown->mapZ) {
                value += 5000000;
            }
        } else {
            type_artifact grail(eArtifactHolyGrail);
            value += AI_get_value_of_artifact(grail,
                                                   current_hero->playerOwner);
        }
    }

    if (victory.Type == eVCTransportArtifact
        && static_cast<unsigned char>(
               victory.applies_to_player(giCurPlayer))
        && victory.TownX == currentTown->mapX
        && victory.TownY == currentTown->mapY
        && victory.TownZ == currentTown->mapZ
        && current_hero->HasArtifact(
               victory.ArtifactNum)) {
        value += 5000000;
    }

    if (currentTown->threatening_heroes > 0) {
        if (victory.Type == eVCCaptureTown
            && victory.TownX == currentTown->mapX
            && victory.TownY == currentTown->mapY
            && victory.TownZ == currentTown->mapZ) {
            value += 5000000;
        } else {
            value += 5000000 / gpGame->townPool.size();
        }
    }

    hero* garrisonHero = NULL;
    if (currentTown->garrisonHero >= 0)
        garrisonHero = gpGame->GetHero(currentTown->garrisonHero);

    if (garrisonHero) {
        static const TArtifact legion_artifacts[5] = {
            eArtifactLegsOfLegion, eArtifactHipsOfLegion,
            eArtifactTorsoOfLegion, eArtifactArmsOfLegion,
            eArtifactHeadOfLegion
        };
        for (int i = 0; i < 5; ++i) {
            if (current_hero->HasArtifact(
                    legion_artifacts[i])) {
                type_artifact artifact(legion_artifacts[i]);
                value += AI_get_equip_value(artifact, garrisonHero, true);
            }
        }
    }

    if (gpCurPlayer->numHeroes > 1 && gpGame->sSetup.difficulty > 0
        && (!garrisonHero
            || garrisonHero->get_primary_skill_total() * 5 / 4
                   < current_hero
                         ->get_primary_skill_total())
        && should_garrison_town(current_hero, currentTown)) {
        if (victory.Type == eVCCaptureTown
            && victory.TownX == currentTown->mapX
            && victory.TownY == currentTown->mapY
            && victory.TownZ == currentTown->mapZ) {
            value += 5000000;
        } else {
            value += 5000000 / gpGame->townPool.size();
        }
    }

    // The by-value includes.h wrapper, not the bare selector.
    return min(value, 5000000);
}

static long value_of_reinforcing(const hero* current_hero, town* current_town, short move_cost)
{
    long playerId = current_hero->playerOwner;
    playerData* player = &gpGame->player[playerId];
    type_AI_creature_purchaser purchaser(playerId, current_town);

    hero* garrisonHero = NULL;
    if (current_town->garrisonHero >= 0)
        garrisonHero = gpGame->GetHero(current_town->garrisonHero);

    unsigned char hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    long swapValue = purchaser.get_swap_value(
        current_hero,
        &current_town->get_army(), garrisonHero,
        hasAngelicAlliance);
    long purchaseValue = purchaser.get_purchase_value(
        &current_hero->heroArmy, current_hero->GetMorale(NULL, false, true),
        &current_town->get_army(), player->resources,
        hasAngelicAlliance);

    if (move_cost >= 400) {
        if (purchaser.get_army_increase()
            < current_hero->heroArmy.get_AI_value() / 3)
            return 0;
    }

    return purchaseValue + swapValue / 2;
}

long valueOfTownVisitBonuses(const hero* currentHero, town* currentTown)
{
    long value = 0;
    if (currentTown->townType == TOWN_CONFLUX
        && currentTown->HasBuilding(EXTRA_0_ID, true)) {
        type_university university;
        university.initializeMagicSkills();
        value = valueOfUniversity(currentHero, &university, true);
    }

    if (currentTown->HasBuilding(MAGE_GUILD_ID, true)) {
        if (!currentHero->IsWieldingArtifact(
                eArtifactSpellbook)) {
            if (gpCurPlayer->resources[GOLD] >= 500)
                value += 1000;
        } else {
            for (int level = 0;
                 level < currentHero->get_secondary_skill(eSecSkillWisdom) + 2; level++) {
                if (level > currentTown->mageLevel)
                    break;
                for (int slot = 0;
                     slot < currentTown->maxTownSpellAvailable[level];
                     slot++) {
                    int spell = currentTown->townSpells[level][slot];
                    if (!currentHero->is_in_spellbook(SpellID(spell)))
                        value += AI_get_spell_value(currentHero, SpellID(spell));
                }
            }
        }
    }

    if (const_cast<hero*>(currentHero)->TownSpecialGrantedMask.test(
            currentTown->id))
        return value;

    switch (currentTown->townType) {
    case TOWN_TOWER:
        if (currentTown->HasBuilding(EXTRA_2_ID, true))
            value += currentHero->get_value_of_knowledge();
        break;
    case TOWN_INFERNO:
        if (currentTown->HasBuilding(EXTRA_2_ID, true))
            value += currentHero->get_value_of_power();
        break;
    case TOWN_DUNGEON:
        if (currentTown->HasBuilding(EXTRA_2_ID, true))
            value = static_cast<long>(
                currentHero->turnExperienceToRVRatio * 1000.0f
                + static_cast<float>(value));
        break;
    case TOWN_STRONGHOLD:
        if (currentTown->HasBuilding(EXTRA_2_ID, true))
            value = static_cast<long>(
                static_cast<float>(currentHero->GetExperienceIncrement())
                * currentHero->turnExperienceToRVRatio
                + static_cast<float>(value));
        break;
    case TOWN_FORTRESS:
        if (currentTown->HasBuilding(SPECIAL_BUILDING_ID, true))
            value = static_cast<long>(
                static_cast<float>(currentHero->GetExperienceIncrement())
                * currentHero->turnExperienceToRVRatio
                + static_cast<float>(value));
        break;
    }
    return value;
}

static int ValueOfTreasure(const hero* current_hero)
{
    playerData* player = current_hero->get_player();
    int experiencePart = static_cast<int>(
        current_hero->turnExperienceToRVRatio * 160.0f);
    int goldPart =
        static_cast<int>(player->ai.resource_value[GOLD] * 320.0);
    int value;
    if (experiencePart > goldPart)
        value = experiencePart;
    else
        value = goldPart;
    experiencePart = static_cast<int>(
        current_hero->turnExperienceToRVRatio * 320.0f);
    goldPart = static_cast<int>(player->ai.resource_value[GOLD] * 480.0);
    if (experiencePart > goldPart)
        value += experiencePart;
    else
        value += goldPart;

    experiencePart = static_cast<int>(
        current_hero->turnExperienceToRVRatio * 465.0f);
    goldPart = static_cast<int>(player->ai.resource_value[GOLD] * 620.0);
    if (experiencePart > goldPart)
        value += experiencePart;
    else
        value += goldPart;
    return static_cast<int>(player->ai.turnValueOfAvgArtifact / 20.0f
        + static_cast<float>(value));
}

// A Tree of Knowledge: one level's worth of experience, once per hero per
// tree, less the tree's price - free, 2,000 gold or 10 gems when this
// player has already learned which, or the three-way expected price
// (capped at two thirds of the level's worth) when he has not.
static int ValueOfTree(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->TreeOfKnowledgeFlags & (1 << cell->GetItemId()))
        return 0;

    int increment = current_hero->GetExperienceIncrement();
    playerData* player = current_hero->get_player();
    int levelValue = static_cast<int>(static_cast<float>(increment)
        * current_hero->turnExperienceToRVRatio);

    if (cell->PlayerKnowsCell(current_hero->playerOwner)) {
        switch (cell->GetTreePrice()) {
        case const_tree_wants_gold:
            if (gpCurPlayer->resources[GOLD] < 2000)
                return 0;
            return static_cast<int>(levelValue
                - player->ai.resource_value[GOLD] * 2000.0);
        case const_tree_wants_gems:
            if (gpCurPlayer->resources[GEMS] < 10)
                return 0;
            return static_cast<int>(levelValue
                - player->ai.resource_value[GEMS] * 10.0);
        default:
            return levelValue;
        }
    }

    int expectedPrice = static_cast<int>(
        (player->ai.resource_value[GOLD] * 2000.0
         + player->ai.resource_value[GEMS] * 10.0) / 3.0);
    int priceCap = levelValue * 2 / 3;
    if (expectedPrice > priceCap)
        expectedPrice = priceCap;
    return levelValue - expectedPrice;
}

static int value_of_wagon(NewmapCell* cell, long player_id)
{
    if (cell->PlayerKnowsCell(static_cast<short>(player_id)))
        return 0;
    int resourcePart =
        gpGame->player[player_id].ai.average_resource_value * 7 / 4;
    return static_cast<int>(
        gpCurPlayer->ai.turnValueOfAvgArtifact * 2.0f / 5.0f
        + static_cast<float>(resourcePart));
}

static int value_of_war_school(const hero* current_hero, NewmapCell* cell)
{
    if ((1 << cell->extraInfo) & current_hero->WarSchoolFlags)
        return 0;
    playerData* player = current_hero->get_player();
    if (player->resources[GOLD] < 1000)
        return 0;
    return static_cast<int>(
        static_cast<float>(
            current_hero->GetExperienceIncrement())
        * current_hero->turnExperienceToRVRatio
        - player->ai.resource_value[GOLD] * 1000.0);
}

static long get_value_of_spring(const hero* current_hero, const NewmapCell* cell,
                         unsigned short move_cost)
{
    const ExtraInfoUnion* info = static_cast<const ExtraInfoUnion*>(
        static_cast<const void*>(cell));
    if (!info->MagicSpringIsFull())
        return 0;

    type_point target;
    target = current_hero->get_target();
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
    ExtraInfoUnion* info =
        static_cast<ExtraInfoUnion*>(static_cast<void*>(cell));
    if (cell->PlayerKnowsCell(current_hero->playerOwner)) {
        if (current_hero->numSSs >= kNumSecSkillsPerHero)
            return 0;
        int skill = info->get_witch_skill();
        if (skill == -1)
            return 0;
        if (current_hero->get_secondary_skill(TSecondarySkill(skill)))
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

// The per-map-object event valuator: a giant object-type dispatch.
long AI_value_of_event(const hero* current_hero, type_point point,
                       long& move_cost)
{
    playerData* player = current_hero->get_player();
    NewmapCell* cell = gpAdvManager->GetCell(point);
    if (!cell->is_trigger)
        return 0;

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
        return const_cast<hero*>(current_hero)->MoraleIncreaseValue(1);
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
        return const_cast<hero*>(current_hero)->LuckIncreaseValue(2);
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
        return const_cast<hero*>(current_hero)->LuckIncreaseValue(1);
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
        if (cell->PlayerKnowsCell(current_hero->playerOwner))
            return static_cast<int>(AI_value_of_luck(
                current_hero->GetLuck(NULL, false, true),
                cell->fountain_of_fortune_info.luck_bonus));
        return static_cast<int>(AI_value_of_luck(
            current_hero->GetLuck(NULL, false, true), 1));
    case FOUNTAIN_OF_YOUTH:
        return value_of_move_source(
            current_hero, 0x4000, 200, move_cost);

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
        return
            const_cast<hero*>(current_hero)->LuckIncreaseValue(1);
    case MINE:
        return ValueOfMine(current_hero, cell);
    case MONSTER:
        return value_of_monsters(current_hero, cell, point);

    case MYSTICAL_GARDEN:
        if (!cell->GardenIsFull())
            return 0;
        return static_cast<long>(
            (player->ai.resource_value[GOLD] * 500.0
             + player->ai.resource_value[GEMS] * 5.0)
            / 2.0);

    case OASIS:
        return value_of_move_source(
            current_hero, 0x80, 400, move_cost);
    case OBELISK:
        return value_of_obelisk(cell, current_hero->playerOwner);
    // Windows maps objects 58 and 60 to one arm.
    case OBSERVATORY:
    case PILLAR_OF_FIRE:
        return
            AI_value_of_observatory(point, current_hero->playerOwner, 20);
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
        return static_cast<int>(
            current_hero->GetExperienceIncrement()
            * current_hero->turnExperienceToRVRatio);
    case SEA_CHEST:
        return ValueOfSeaChest(current_hero, cell);
    case SEER:
        return gpGame->worldMap.SeerHutList[cell->extraInfo].getValue(
            const_cast<hero*>(current_hero));
    case SEPULCHER:
    case SHIPWRECK:
        return value_of_bank(current_hero, cell);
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
        return
            const_cast<hero*>(current_hero)->MoraleIncreaseValue(2);
    case TOWN:
        return value_of_town(
            current_hero, point.x, point.y, point.z,
            static_cast<short>(move_cost));
    case TRAINING_GROUNDS:
        if (current_hero->TrainingGroundFlags
            & (1UL << cell->GetItemId()))
            return 0;
        return static_cast<int>(
            current_hero->turnExperienceToRVRatio * 1000.0f);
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
        if (cell->PlayerKnowsCell(giCurPlayer))
            return 0;
        // fall through: an unvisited tomb shares the survivor appraisal
        // below.
    case SHIPWRECK_SURVIVOR:
        if (current_hero
                ->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
            return 0;
        return static_cast<int>(gpCurPlayer->ai.turnValueOfAvgArtifact);
    case WATER_WHEEL:
        if (cell->PlayerKnowsCell(giCurPlayer))
            return static_cast<long>(
                cell->get_wheel_gold() * player->ai.resource_value[GOLD]);
        return static_cast<long>(
            player->ai.resource_value[GOLD] * 1000.0);
    case WATERING_HOLE:
        return value_of_move_source(
            current_hero, 0x40, 200, move_cost);
    case WINDMILL:
        if (cell->PlayerKnowsCell(giCurPlayer)
            && cell->get_windmill_amount() == 0)
            return 0;
        return gpCurPlayer->ai.average_resource_value * 9 / 2;
    case WITCH_HUT:
        return value_of_witch_hut(current_hero, cell);
    }
    return 0;
}

void __cdecl AI_examine_map()
{
    type_point point;
    point.z = 0;
    long passableCells = 0;
    long waterCells = 0;
    long extra_movement[eMasteryExpert] = {0, 0, 0};

    for (; point.z < gpGame->GetNumMapLevels(); point.z++) {
        for (point.x = 0; point.x < MAP_WIDTH; point.x++) {
            for (point.y = 0; point.y < MAP_HEIGHT; point.y++) {
                NewmapCell* cell = gpGame->get_cell(point);
                if (cell->Passable
                        && cell->GroundSet != eTerrainRock) {
                    passableCells++;
                    if (cell->GroundSet == eTerrainWater) {
                        waterCells++;
                    } else {
                        for (int skill = eMasteryNone; skill < eMasteryExpert; skill++) {
                            if (CalcTerrainCost(cell, 0, 9999, static_cast<TSkillMastery>(skill),
                                    eRoadNone, eMasteryInvalid, eMasteryInvalid, eTerrainNone, false) <= 100)
                                break;
                            extra_movement[skill]++;
                        }
                    }
                }
            }
        }
    }

    g_aiWaterMapFraction = static_cast<double>(waterCells)
        / passableCells;
    for (int skill = eMasteryNone; skill < eMasteryExpert; skill++)
        g_aiPathfindingMapFactor[skill]
            = static_cast<double>(extra_movement[skill]) / passableCells;
}

TSecondarySkill AI_choose_secondary_skill(const hero* our_hero,
    TSecondarySkill first, TSecondarySkill second,
    bool complex_choice)
{
    if ((our_hero->get_secondary_skill(first) > 0)
            == (our_hero->get_secondary_skill(second) > 0)) {
        if (get_skill_value(our_hero, first, complex_choice)
                >= get_skill_value(our_hero, second, complex_choice))
            return first;
        return second;
    }

    if (our_hero->get_secondary_skill(second) == eMasteryNone) {
        TSecondarySkill known = first;
        first = second;
        second = known;
    }
    if (wants_skill(our_hero, first, complex_choice))
        return first;
    return second;
}

void AI_join_decision(hero* current_hero, TCreatureType creature,
                      short amount)
{
    type_AI_creature_purchaser purchaser(current_hero->playerOwner, creature,
                                         &amount, true);
    unsigned char hasAngelicAlliance =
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
