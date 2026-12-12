#include "prefs.h"
#include "va.h"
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
// The current player: philai.obj's in Dreamcast and in retail's .bss.
DATA(0x0069cca8) int giCurPlayer;
DATA(0x0069ccb0) playerData* gpCurPlayer;
DATA(0x0069ccbc) unsigned char giCurWatchPlayerBit;
DATA(0x0069ccc4) unsigned char giCurPlayerBit;
// Defined with a zero: philai.obj's in Dreamcast (.data) and in retail,
// behind the walk-ordered .bss.
DATA(0x0069ccd4) int giShowComputerRoute = 0;

static void move_hero(hero* current_hero, unsigned char is_last_hero,
                     bool& explore_mode);
static void MoveHero(hero* current_hero, long* danger_zones,
                     unsigned char is_last_hero, bool& explore_mode);
static hero* DetermineHeroToMove(int player_id, unsigned char* is_last_hero);
static long get_artifact_purchase_price(TArtifact artifact, long market_count,
                                 EGameResource& best_resource);
TCreatureType siege_artifact_to_creature(TArtifact engine);
TCreatureType UpgradedCreatureType(TCreatureType type);

// DC local-procedure records prove this appraisal chain belongs to philai.cpp.
// All callers are in this TU; keep ordinary static helpers in native order.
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
static long valueOfTownVisitBonuses(const hero* currentHero, town* currentTown);

// Not this compiland's (src/Game/playvideo.cpp defines it): retail CRT root 0x52bda0
// default-constructs a 16-byte object at 0x69ccd8 (allocator byte, then
// three zeroed words) and registers cleanup 0x52bdd0, which deletes the
// first word and zeroes all three. That cleanup is a vector's, not a
// string's (VC6's string _Tidy tests the reference count first), and VC6
// emits it without a frame only for an internal-linkage `static
// std::vector<T>` of a trivially destructible T; an external vector keeps a
// frame. Each game compiland here is laid out as its terrain.h cinit block,
// its own code, then its template tail and locale-id guard: path's block
// 0x5236c0 precedes 0x5239d0 and its guard is 0x523ee0, philAI's block
// 0x523f00 precedes 0x5242d0 and its guard 0x52bd30 is followed by its
// sort helper 0x52bd50 (called at 0x527005), and puzzlewindow's block
// 0x52be10 precedes 0x52c1e0. The root, its cleanup and guard 0x52bdf0 are
// therefore one further compiland between philai and puzzlewindow, with no
// terrain.h block, no .data or .rdata (philAI's 0x681878 abuts
// puzzlewindow's 0x681880) and only this object in .bss (philAI's statics
// end at 0x69ccd7; puzzlewindow's masks start at 0x69cce8). All its code was
// dead-stripped. `#include <string>` with `#include <vector>` (vector alone
// emits no guard) and `static std::vector<int> v;` reproduce the root,
// cleanup, guard and both .CRT$XCU slots byte for byte, and so does any
// trivially destructible element type. No retail code reads the object,
// Dreamcast's only compiland in that link slot is playvideo.obj (a WinCE
// video DLL loader with no vector), and Mac's bare-vector global
// registrations belong to mapcell, drawing and the seer-hut text, so the
// element type is unknown. src/Game/playvideo.cpp holds the object under a
// placeholder element type and name, in Dreamcast's unit for that slot.

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

DC_ADDRESS(0x10d458, 0x22)
MAC_ADDRESS(0x13d554, 0x64)
DC_LOC(58, 3)
static int OnMySide(int iWhichPlayer)
{
    if (iWhichPlayer < 0)
        return 0;
    return gpGame->OnSameTeam(iWhichPlayer, giCurPlayer);
}

VA(0x005242d0, 0x82)
DC_ADDRESS(0x10d47c, 0x92)
MAC_ADDRESS(0x13d5b8, 0xc8)
DC_LOC(67, 33)
void CheckDoMain(int bForceMouseCheck, int bMouseOnly)
{
    // Dreamcast's local static; its dynamic initializer is the guard bit
    // test at entry.
    DATA_COMPGEN_GUARD(0x0069cca4, iLastFrameRateTimerGuard, iLastFrameRateTimer)
    DATA(0x0069ccac) static unsigned long iLastFrameRateTimer = GameTime::Get();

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

// The Mac body is also a single return, called by philAI::DoAI; inlined at
// its sole call site.
DC_ADDRESS(0x10d510, 0x4)
MAC_ADDRESS(0x13d680, 0x4)
DC_LOC(102, 2)  // DC stub
void ShowStatus()
{
}

VA(0x00524360, 0x3)
DC_ADDRESS(0x10d514, 0x4)
MAC_ADDRESS(0x13d684, 0x4)
DC_LOC(115, 3)  // DC stub
philAI::philAI()
{
}

VA(0x00524370, 0x73)
DC_ADDRESS(0x10d640, 0x42)
MAC_ADDRESS(0x13d804, 0xd4)
DC_LOC(182, 20)
void AI_enter_garrison(hero* current_hero, garrison* our_garrison)
{
    if (current_hero->playerOwner != our_garrison->playerOwner)
        return;
    if (!our_garrison->m_removableTroops)
        return;
    if (gbInCampaign && gpGame->sCampaign.getCurrentCampaign() < CAMPAIGN_AB)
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

VA(0x005243f0, 0x8)
DC_ADDRESS(0x10db64, 0x10)
MAC_ADDRESS(0x13de98, 0x24)
DC_LOC(389, 3)
void AI_visit_black_market(hero* current_hero, TBlackMarket* black_market)
{
    buy_artifacts(current_hero, black_market->artifacts, 5);
}

// Inlined at both known calls; DC marks IncrementHourGlass static.
DC_ADDRESS(0x10d518, 0x62)
MAC_ADDRESS(0x13d688, 0x9c)
DC_LOC(123, 21)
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

// DC retains this ordinary static helper; inlined at MoveHero's sole call
// site.
DC_ADDRESS(0x10d57c, 0x38)
MAC_ADDRESS(0x13d724, 0x64)
DC_LOC(150, 10)
static void RestoreMouse(bool mouse_was_visible)
{
    if (mouse_was_visible && !gpMouseManager->IsVis()) {
        int saveShowIt = bShowIt;
        bShowIt = 1;
        gpMouseManager->ShowPointer(false);
        bShowIt = saveShowIt;
    }
}

// DC retains this ordinary static helper; the 170/171 negative-ID return
// closes before GetTown/AI_enter_town. Inlined.
DC_ADDRESS(0x10d5b4, 0x8c)
MAC_ADDRESS(0x13d788, 0x7c)
DC_LOC(165, 12)
static void check_for_town(hero* current_hero)
{
    int townId = gpGame->GetTownId(current_hero->mapX, current_hero->mapY,
                                    current_hero->mapZ);
    if (townId < 0)
        return;
    AI_enter_town(current_hero, gpGame->GetTown(townId));
}

// Inlined into AI_enter_town. Dreamcast proves
// the helper boundary and its five named locals; Complete widens the two
// cost rows from short to int.
// The body is the /Od SoD 3.1 one (od 0x5e5610, byte-equal at /ZI): nine
// locals declared at the top, the slot's creature named, one index for the
// affordability and the debit loop. AI_enter_town is exact with it under
// town.h's sized bitNumber declaration (the separate debit index and the
// unnamed creature left the debit loop's [player + index] address the other
// way round, 99.96%).
DC_ADDRESS(0x10d684, 0x132)
MAC_ADDRESS(0x13d8d8, 0x1d0)
DC_LOC(207, 47)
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

    for (dwelling = 0; dwelling < TOWN_DWELLING_COUNT; ++dwelling) {
        if (!current_town->HasBuilding(
                DWELLING_0_UPG_ID + dwelling, true))
            continue;

        upgrade = gDwellingType[current_town->townType][dwelling + TOWN_DWELLING_COUNT];

        for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            type = current_hero->heroArmy.armies[slot];
            if (type != gDwellingType[current_town->townType][dwelling])
                continue;

            // DC :232/:236 retains base_cost and upgrade_cost as pointers
            // into akCreatureTypeTraits.cost. Complete widens cost entries
            // from short to int; retail proves +0x20 in a 116-byte record.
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

// CodeView records internal linkage.
DC_ADDRESS(0x10d91c, 0x114)
DC_LOC(298, 20)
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

// DC line 355 prices the tray entry; line 358 reloads it and attributes the
// converting type_artifact constructor and GiveArtifact to the same line.
// DC 334 checks capacity at each iteration's entry; 361 repeats the
// selected artifact test at the tail, then 362 equips on exit.
VA(0x00524400, 0x149)
DC_ADDRESS(0x10da30, 0xb8)
MAC_ADDRESS(0x13dce4, 0x108)  // anchor-global
DC_LOC(326, 38)
static void buy_artifacts(hero* current_hero, TArtifact* artifact_list,
                          long market_count)
{
    // DC records the resource output at function scope.
    EGameResource resource;
    long bestSlot;
    do {
        if (current_hero->get_number_in_backpack(true)
                == HERO_BACKPACK_CAPACITY)
            return;
        bestSlot = -1;
        long i;
        long bestValue = 0;

        for (i = 0; i < 7; i++) {
            if (artifact_list[i] != eArtifactNone) {
                long value = get_artifact_purchase_value(
                    artifact_list[i], market_count,
                    gpCurPlayer->resources);
                if (value > bestValue) {
                    bestValue = value;
                    bestSlot = i;
                }
            }
        }

        if (bestSlot >= 0) {
            long price = get_artifact_purchase_price(
                artifact_list[bestSlot], market_count, resource);
            gpCurPlayer->resources[resource] -= price;

            current_hero->GiveArtifact(artifact_list[bestSlot], 1, true);
            artifact_list[bestSlot] = eArtifactNone;
        }
    } while (bestSlot >= 0);
    AI_equip_artifacts(current_hero);
}

// Dreamcast gives this six-statement helper
// and Complete expands it into AI_value_of_event's BLACK_MARKET arm: reject
// a full backpack, select the cell's seven-artifact market record, and sum
// the five-marketplace purchase value of every slot.
// Mac AI_value_of_event retains this helper and the Campfire, Defense Tower,
// Flotsam, Garden and Skeleton helpers. Their definitions restore the
// candidate call boundaries; VC6 still expands them in the Windows dispatcher.
// Dreamcast emits this and the other AI_value_of_event appraisals below
// (value_of_garrison ... ValueOfShrine) as S_LPROC32 file-static procedures,
// so they are declared only by their philai.cpp bodies.
DC_ADDRESS(0x10dae8, 0x7c)
MAC_ADDRESS(0x13ddec, 0xac)
DC_LOC(370, 13)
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

// Inlined into AI_enter_town; Dreamcast records the helper call immediately
// before buy_artifacts at lines 778/779.
DC_ADDRESS(0x10dcc4, 0x1e2)
MAC_ADDRESS(0x13ed50, 0x324)
DC_LOC(445, 68)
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

DC_ADDRESS(0x10e064, 0x94)
MAC_ADDRESS(0x13f254, 0x118)
DC_LOC(561, 17)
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

DC_ADDRESS(0x10e22c, 0x6a)
MAC_ADDRESS(0x13f628, 0xb0)
DC_LOC(636, 19)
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

DC_ADDRESS(0x10e298, 0x9a)
MAC_ADDRESS(0x13f6d8, 0xac)
DC_LOC(662, 15)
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

// Inlined into MoveHero. The loops and `cost` local are fixed by the
// Dreamcast line/scope table. DC: the resource return (839/840), absent dock
// (851/852), and absent boat (882/883) all end before the following work;
// DC 887/888 separate the boat-cell call and flag write.
DC_ADDRESS(0x10e6e8, 0x1aa)
MAC_ADDRESS(0x13fd54, 0x2ec)
DC_LOC(833, 57)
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

// Inlined into MoveHero immediately after the second set_danger_zones
// statement. DC: the 920/921 absent-boat continue closes before the 925/926
// cell update.
DC_ADDRESS(0x10e894, 0x114)
MAC_ADDRESS(0x140040, 0x198)
DC_LOC(896, 32)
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

// Source-order declarations for helpers whose retained Complete bodies live
// later in retail RVA order.
static int NetValueOfArtifact(const hero* current_hero, int artifact_value,
    int gold_cost, int resource_cost, EGameResource resource_type);
static long value_of_custom_item(const hero* current_hero, NewmapCell* cell,
    long item_value);
static long value_of_learning(const hero* current_hero, SpellID spell);
static long get_artifact_purchase_value(
    TArtifact artifact, long market_count, long* funds);
static long value_of_enemy_town(const hero* current_hero, const town* enemy_town,
                         short move_cost, NewmapCell* cell);

// DC records both helpers as file-static with explore_mode by reference.
DC_ADDRESS(0x10e9a8, 0x2b0)
DC_LOC(934, 110)
static void move_hero(hero* current_hero, unsigned char is_last_hero,
                     bool& explore_mode)
{
    int rv;
    HeroDestination destination;
    long raw_value;
    // Dead in retail (never read; SoD 3.1 /Od 0x5e6e40, unconfirmed in
    // Complete): a flag cleared here and again ahead of IncrementHourGlass,
    // the old target's distance copied beside old_target, and the town GetTown
    // returns below; nothing reads any of the three (names ours). Retail keeps
    // the GetTown call, and old_target, which is as dead, is Dreamcast's.
    bool hero_moved = false;
    type_point old_target = current_hero->get_target();
    int old_distance = current_hero->target_distance;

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
        hero_moved = false;
        IncrementHourGlass();
    }

    if (destination.x < 0) {
        current_hero->targetX = -1;
        current_hero->targetY = -1;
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
    if (townId != -1) {
        town* current_town = gpGame->GetTown(townId);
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

// DC records this helper as file-static with explore_mode by reference.
// Mac (0x14057c) and Dreamcast (line 1056) define it between move_hero and
// the selector; retail emits it behind DoAI, then move_hero, then the
// selector (0x5261f0, 0x5267b0, 0x526a90), the order the three file-static
// bodies are needed in when this one is defined ahead of the selector.
VA(0x005261f0, 0x5ba)
DC_ADDRESS(0x10ec58, 0x258)
MAC_ADDRESS(0x14057c, 0x374)  // anchor-callee
DC_LOC(1056, 92)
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

// The file-static selector precedes move_all_heroes in the DC TU. DC
// records current_hero and skill_sum at procedure scope; town ID row 1210
// precedes GetTown. The movable-hero scan indexes m_heroes directly; only
// the garrison scan goes through getHero.
DC_ADDRESS(0x10eeb0, 0x220)
DC_LOC(1156, 77)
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
            // DC assigns lowest_sum at 1190 before selected_hero at 1193;
            // Complete's retained selector and its DoAI expansion both
            // store selectedHero first.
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

// Each phase owns its own exploration/last-hero flags. Inlined twice in
// DoAI.
DC_ADDRESS(0x10f0d0, 0x9c)
MAC_ADDRESS(0x140b60, 0xcc)
DC_LOC(1239, 17)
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

// The what-if probe AI_set_hero_bonuses runs
// six times: bump the valuer's power/duration/mana, re-ask the best spell
// value, restore, and report the delta against the caller's baseline.
// Defined here as the DC build does; every site is inlined.
DC_ADDRESS(0x10fe64, 0x52)
MAC_ADDRESS(0x141900, 0x90)
DC_LOC(1699, 11)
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

// Inlined into ValueOfStables with the Cavalier/Champion pair; an existing
// destination stack scales the award by 1.2.
DC_ADDRESS(0x1102e4, 0xac)
MAC_ADDRESS(0x141e50, 0xc4)
DC_LOC(1833, 15)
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

// DC records the Arena, MapArtifact, BlackBox and Bank appraisals as static
// philai.cpp procedures. Mac retains their bodies in that order at code0+
// 0x141f14, 0x142010, 0x1422c4 and 0x14259c, called by its event dispatcher.
// E:\\gamedcs\\philai.cpp:1854. Dreamcast preserves this source-real helper
// boundary and its two calls; Complete keeps the same four-block body but
// expands it into AI_value_of_event's ARENA arm. The retail arm calls
// VisitedArena, returns zero on the visited edge, then doubles the level
// increment before applying turnExperienceToRVRatio. VC6 expands this ordinary
// helper with the same event bytes and call sequence as the inline probe.
DC_ADDRESS(0x110390, 0x34)
MAC_ADDRESS(0x141f14, 0x7c)
DC_LOC(1854, 6)
static int ValueOfArena(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->VisitedArena(cell))
        return 0;
    int experienceValue =
        2 * current_hero->GetExperienceIncrement();
    return static_cast<int>(
        experienceValue * current_hero->turnExperienceToRVRatio);
}

// E:\\gamedcs\\philai.cpp:1883. Dreamcast preserves the complete helper:
// backpack capacity, artifact appraisal and minimum-value clamp, customized
// and defended early returns, then the six MapArtifactInfo price cases.
// Complete expands this helper into AI_value_of_event's ARTIFACT arm and
// retains the same statement/branch shape, using its later artifact-player
// valuation entry point. With this TU, removing inline makes VC6 retain a
// call here, contrary to retail; CodeWarrior retains the call either way.
DC_ADDRESS(0x110408, 0x16a)
MAC_ADDRESS(0x142010, 0x1d8)
DC_LOC(1883, 56)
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

// E:\\gamedcs\\philai.cpp:1972. The Dreamcast line table recovers this
// entire appraisal in source order, and Complete's BLACK_BOX arm preserves
// the same field walks and control flow after inlining: guardians,
// experience/resources, primary and secondary skills, artifacts, spells,
// then joinable creatures.
// SecondarySkills loop: the two tests read the hero's level through
// separate getSecondarySkill calls, as retail's redundant second
// `test dl,dl` shows. VC6 merges the repeated loads after branch threading, so
// the skill-count failure falls into the else-if test and the first arm's
// `value +=` cross-jumps onto the second arm's `imul/add` tail (`jl` into
// it). A single current-level local lets VC6 thread that edge to the loop
// increment and duplicate the tail instead (`jge`, one block short, 98.89%).
// Dreamcast 2006 holds both vector reads; 2012..2017 keep the
// if / else / nested-if bodies. The spell loop passes the element directly
// (DC 2028 is one statement); a named SpellID local shifts the rotating
// scratch-register cursor for every later arm (99.43 -> 99.56%).
// With this TU, removing inline retains a VC6 call that retail expands;
// CodeWarrior retains the call with either declaration.
DC_ADDRESS(0x1105d8, 0x230)
MAC_ADDRESS(0x1422c4, 0x2d8)
DC_LOC(1972, 76)
static inline int ValueOfBlackBox(const hero* current_hero, NewmapCell* cell)
{
    // Both native builds initialize value before the retained data accessor.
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

    // Mac 0:0x142378 retains the player-id wrapper.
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

    // DC 2038..2039 skip an empty slot with its own if (dc 0x1107be) before
    // the braced CanJoin arm; the guardian arm above is braced (dc 0x1105fe).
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

// E:\\gamedcs\\philai.cpp:2115. Dreamcast gives one size statement and
// one value statement, with the size reused in the gold and special-resource
// terms. Complete expands the two cell accessors and this helper into
// AI_value_of_event's CAMPFIRE arm; retail proves the 100-gold unit and the
// same left-to-right double expression. The size keeps the accessor's
// short type; an int local costs the CAMPFIRE arm's scratch registers.
DC_ADDRESS(0x1108e0, 0xd6)
MAC_ADDRESS(0x1426c8, 0x6c)
DC_LOC(2115, 5)
static int ValueOfCampfire(playerData* player, NewmapCell* cell)
{
    short size = cell->GetCampfireSize();
    return static_cast<int>(
        size * 100 * player->ai.resource_value[GOLD]
        + size * player->ai.resource_value[cell->GetCampfireResource()]);
}

// E:\\gamedcs\\philai.cpp:2194. The recovered helper rejects a Defense
// Tower already visited by this hero, then prices one experience increment
// through the hero's turn ratio. Complete expands the helper and the no-arg
// experience accessor into the DEFENSE_TOWER arm.
DC_ADDRESS(0x110c58, 0x36)
MAC_ADDRESS(0x142b14, 0x84)
DC_LOC(2194, 7)
static int ValueOfDefenseTower(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->DefenseTowerFlags & (1UL << cell->extraInfo))
        return 0;
    return static_cast<int>(
        current_hero->GetExperienceIncrement()
        * current_hero->turnExperienceToRVRatio);
}

// E:\\gamedcs\\philai.cpp:2220. Dreamcast recovers the GetGarrison helper,
// the local creature swapper, the same-owner and same-team arms, and the
// combat fallback. Complete adds the removable-troops and early-campaign
// gates plus the Angelic Alliance input used by its widened swapper method.
DC_ADDRESS(0x110cf8, 0xbc)
MAC_ADDRESS(0x142c74, 0x164)
DC_LOC(2220, 23)
static long value_of_garrison(const hero* current_hero, NewmapCell* cell)
{
    garrison* currentGarrison = gpGame->GetGarrison(cell->extraInfo);
    if (currentGarrison->playerOwner == current_hero->playerOwner
        && currentGarrison->m_removableTroops) {
        if (gbInCampaign && gpGame->sCampaign.getCurrentCampaign() < CAMPAIGN_AB)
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

// Windows 0x528b3c/0x528b93 and Mac 0x142e38/0x142e94 select the
// non-Sunday benefit from the day low bit. The day tests sit in a braced
// `moveCost <= movePoints` block that the earlier guard makes always true:
// Dreamcast 2257..2267 (coincident scopes at dc 0x110df4, unbraced day
// returns) and Mac 0x142e28 both keep its else path, morale plus half the
// luck value (DC __divd by the literal 2.0 at dc 0x1110fc, Mac fmadd by
// 0.5 at 0x142f34). VC6 folds the dead test, but its second moveCost use
// is why retail loads moveCost once into EDI (0x528b13) for the guard at
// 0x528b2e; without it the IDOL arm reloads it there. The path's front-end
// cost is also part of what makes AI_value_of_event retain its school and
// spring calls.
DC_ADDRESS(0x110db4, 0x1d4)
MAC_ADDRESS(0x142dd8, 0x184)
DC_LOC(2250, 18)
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

// E:\\gamedcs\\philai.cpp:2274. Dreamcast recovers this as one expression
// with two resource-value products and one sum. Complete expands it into the
// FLOTSAM arm; retail's literal pool fixes the expected haul at 175 gold and
// five wood.
DC_ADDRESS(0x110f88, 0x7c)
MAC_ADDRESS(0x142f5c, 0x28)
DC_LOC(2274, 3)
static int ValueOfFlotsam(playerData* player)
{
    return static_cast<int>(
        player->ai.resource_value[GOLD] * 175.0
        + player->ai.resource_value[WOOD] * 5.0);
}

// E:\\gamedcs\\philai.cpp:2283. A visited Garden of Revelation is worth
// nothing; otherwise its one knowledge point is worth the hero's cached
// knowledge value. Complete expands both the helper and accessor.
DC_ADDRESS(0x111004, 0x24)
MAC_ADDRESS(0x142f84, 0x28)
DC_LOC(2283, 3)
static int ValueOfGarden(const hero* current_hero, NewmapCell* cell)
{
    if (current_hero->GardenOfRevelationFlags & (1UL << cell->extraInfo))
        return 0;
    return current_hero->get_value_of_knowledge();
}

// E:\\gamedcs\\philai.cpp:2294. The recovered helper tests the item's
// visit bit in the player's Lean-To flags and prices an unvisited cache as
// three average resource units. Complete expands the helper and GetItemId
// into the event arm without changing that shape.
DC_ADDRESS(0x111028, 0x32)
MAC_ADDRESS(0x142fac, 0x34)
DC_LOC(2294, 3)
static int ValueOfLeanTo(NewmapCell* cell, playerData* player)
{
    const ExtraInfoUnion* info = static_cast<const ExtraInfoUnion*>(
        static_cast<const void*>(cell));
    if (player->LeanToFlags & (1UL << info->GetItemId()))
        return 0;
    return 3 * player->ai.average_resource_value;
}

// E:\\gamedcs\\philai.cpp:2392. Dreamcast recovers the complete meeting
// helper, including its two locals and the split between enemy and friendly
// heroes. Complete expands it into AI_value_of_event and adds the Angelic
// Alliance input to both creature-swap appraisals. Retail also confirms the
// enemy hero's bounty term, the stranded-player combat floor, and the same
// movement-cost guard around the friendly-army increase check.
DC_ADDRESS(0x111328, 0x1cc)
MAC_ADDRESS(0x1432e8, 0x2e8)
DC_LOC(2392, 65)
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

// E:\\gamedcs\\philai.cpp:2465. Dreamcast proves the two seven-resource
// locals, the seven army-slot walk, upgrade lookup/cost calls, affordability
// test, provisional-funds debit, and final movement/army-strength gate.
// Complete expands the helper into AI_value_of_event and routes the upgrade
// lookup through game::UpgradedCreatureType, whose real inline body carries
// Complete's elemental-upgrade restriction.
DC_ADDRESS(0x1114f4, 0x13a)
MAC_ADDRESS(0x1435d0, 0x298)
DC_LOC(2465, 41)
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

// E:\\gamedcs\\philai.cpp:2550. Dreamcast recovers both early returns and
// the exact value ingredients. Complete expands the helper and its two hero
// value accessors into the event arm: a qualifying unvisited hero receives
// two power values, two knowledge values, and one tenth of the army value.
// The two cached values are named locals: retail adds power into knowledge's
// register (`add edi,esi`), which the accessors written inside the sum never
// give in any operand order or grouping.
DC_ADDRESS(0x11173c, 0x94)
MAC_ADDRESS(0x143aa4, 0xb0)
DC_LOC(2550, 11)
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

// E:\\gamedcs\\philai.cpp:2567. The source helper indexes the lighthouse's
// mine record, tests its owner through OnSameTeam, and returns 1,000 only
// for an enemy lighthouse. Complete expands the vector access but retains
// the same OnSameTeam boundary.
DC_ADDRESS(0x1117d0, 0x36)
MAC_ADDRESS(0x143b54, 0x80)
DC_LOC(2567, 4)
static int ValueOfLighthouse(NewmapCell* cell)
{
    if (gpGame->OnSameTeam(
            gpGame->GetMine(cell->extraInfo)->playerOwner,
            giCurPlayer))
        return 0;
    return 1000;
}

// E:\\gamedcs\\philai.cpp:2615. An already visited Mercenary Camp is
// worthless; otherwise it grants one level increment, converted through the
// hero's current experience-to-resource ratio. Complete expands the helper
// and retains the static experience accessor call.
DC_ADDRESS(0x1118f8, 0x78)
MAC_ADDRESS(0x143cb8, 0x84)
DC_LOC(2615, 5)
static int ValueOfMercenaryCamp(const hero* current_hero,
                                       NewmapCell* cell)
{
    if (current_hero->MercCampFlags & (1UL << cell->extraInfo))
        return 0;
    return static_cast<int>(
        current_hero->GetExperienceIncrement()
        * current_hero->turnExperienceToRVRatio);
}

// E:\\gamedcs\\philai.cpp:2775. Dreamcast preserves this one-statement
// helper and the tiny type_AI_player accessor beneath it. Complete expands
// both boundaries into AI_value_of_event's HUT_OF_MAGI arm.
DC_ADDRESS(0x111e18, 0x1c)
MAC_ADDRESS(0x1442e4, 0x14)
DC_LOC(2775, 2)
static long value_of_magus_hut(long player_id)
{
    return AI_player[player_id].get_magus_hut_value();
}

// E:\\gamedcs\\philai.cpp:2948. Dreamcast recovers the item-id visit bit,
// owner-player lookup, backpack-capacity branch, and the two value sources.
// Complete expands the helper into AI_value_of_event's DEAD_GUY arm; retail
// fixes the later constants as one fifth of an average artifact, or 200 gold
// when the backpack is full.
DC_ADDRESS(0x112488, 0x88)
MAC_ADDRESS(0x1449a0, 0xb4)
DC_LOC(2948, 12)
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

// E:\\gamedcs\\philai.cpp:2997. The helper reads the shrine spell through
// its named packed-cell accessor and prices learning it. Complete expands
// the helper/accessor but retains value_of_learning as a real call.
DC_ADDRESS(0x1125ec, 0x1e)
MAC_ADDRESS(0x144b3c, 0x2c)
DC_LOC(2997, 4)
static int ValueOfShrine(const hero* current_hero, NewmapCell* cell)
{
    const ExtraInfoUnion* info = static_cast<const ExtraInfoUnion*>(
        static_cast<const void*>(cell));
    return value_of_learning(current_hero, info->GetShrineSpell());
}

// The gold price is one reused local.
VA(0x00524550, 0xD2)
DC_ADDRESS(0x10d7b8, 0x164)
MAC_ADDRESS(0x13daa8, 0x140)
DC_LOC(263, 28)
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
        EGameResource resource = H3_ENUM_DECODE(EGameResource, i);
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

VA(0x00524630, 0x60)
MAC_ADDRESS(0x13ea7c, 0x9c)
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
DATA(0x00681860)
static double g_aiPathfindingMapFactor[eMasteryExpert] = {1.0, 1.0, 1.0};
DATA(0x00681878)
static double g_aiWaterMapFraction = 1.0;

// DC philai.cpp:3444 precedes get_skill_value at 3469; Mac retains the same
// get_school_value/get_skill_value order. Keep the ordinary helper body visible
// to its caller in that source order.
// VC6 retains all four get_skill_value calls to this canonical helper.
VA(0x00524d20, 0xa3)
DC_ADDRESS(0x11350c, 0xa0)
MAC_ADDRESS(0x13e09c, 0xbc)
DC_LOC(3444, 14)
static long get_school_value(const hero* our_hero, TSecondarySkill skill)
{
    type_spellvalue caster(our_hero);
    long baseValue = caster.get_best_spell_value(SPELL_FLAG_AI_CLASS_MASK);

    signed char level = our_hero->get_secondary_skill(skill);
    int oldLevel = level;
    if (oldLevel == 0)
        const_cast<hero*>(our_hero)->SSLevel[skill] = eMasteryExpert;
    else
        const_cast<hero*>(our_hero)->SSLevel[skill] = level + 1;

    long schoolValue =
        caster.get_best_spell_value(SPELL_FLAG_AI_CLASS_MASK) - baseValue;
    const_cast<hero*>(our_hero)->SSLevel[skill] = oldLevel;
    return schoolValue;
}

// Retail 0x524690 (1668 bytes; DC 1334)
// takes the hero in ECX, the skill in EDX and complex_choice on the stack,
// opens on the hero's skill level and walks the seven army slots, as DC
// get_skill_value does; AI_choose_secondary_skill (0x52bbd0) calls it at
// DC's two sites. Retail and Mac share the 28-entry jump table with its
// repeat pattern (indices 3/12/21 share one target, 6/9 another); Mac also
// has all six calls and the same linked size at -O3.
//
// The switch is Dreamcast's: one case per skill in id order, each with its
// own return (DC 3510 Archery, 3516 Scouting, 3539 Luck, 3552 Necromancy,
// 3609 Learning, 3615 Defense are separate rows), and the fall-out
// `return 0` after the switch (DC 3637), not a `default:` inside it.
// Retail proves every arm was compiled separately: each division's sign
// scratch takes the next register of VC6's ECX/EDX rotation, and the
// sequence only fits with a division at Archery, Scouting, Luck and
// Necromancy. C2 then cross-jumps the identical arms (Scouting, Necromancy
// and Learning; Leadership and Luck; the Archery and Defense `/ 100` tails),
// which is where the shared jump-table targets come from. Grouped case
// labels or a shared `scaled / 100` tail reproduce the layout but drop
// those divisions and leave the Logistics and Eagle Eye scratch one step
// off (99.94%). With `default: return 0;` inside the switch the same arms
// merge the other way round (86.50%).
//
// Source facts the body keeps:
// - The four getPrimarySkill * get_value_of_power/Knowledge products keep
//   Mac's mullw operand order (that order raised Windows 78.20 -> 86.50%
//   and Mac 97.59 -> 97.98%).
// - The DC 3491 creature-traits reference, Estates' double
//   get_resource_value result and the water factor first in Navigation fix
//   Mac register ownership and are Windows byte-flat.
// - The level and getPrimarySkill locals stay bytes: int promotions lowered
//   the function (76.22% and 74.42% from 78.20%).
// - DC philai.obj never calls get_secondary_skill: get_skill_value and
//   wants_skill index skillLevel directly (dc 0x1135c6,
//   0x11382c..0x1139ac, 0x113b0c). Direct reads are byte-flat here but
//   lowered AI_value_of_event 96.69 -> 95.25% through its inlined helpers.
VA(0x00524690, 0x684)
DC_ADDRESS(0x1135ac, 0x536)
MAC_ADDRESS(0x13e158, 0x7ac)  // anchor-callee
DC_LOC(3469, 169)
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
        DATA(0x00640380)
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
        DATA(0x0064038c)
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

VA(0x00524dd0, 0xF3)
DC_ADDRESS(0x113ae4, 0x138)
MAC_ADDRESS(0x13e904, 0x178)
DC_LOC(3645, 55)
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

VA(0x00524ed0, 0xED)
DC_ADDRESS(0x113cbc, 0xe4)
MAC_ADDRESS(0x13ec3c, 0x114)
DC_LOC(3744, 46)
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

VA(0x00524fc0, 0x156)
DC_ADDRESS(0x10e0f8, 0x20)
MAC_ADDRESS(0x13f36c, 0x48)
DC_LOC(583, 5)
void AI_visit_war_factory(hero* current_hero)
{
    visit_war_factory(current_hero, eArtifactBallista);
    visit_war_factory(current_hero, eArtifactFirstAidTent);
    visit_war_factory(current_hero, eArtifactAmmoCart);
}

// Retail keeps this helper out of all three expansions of visit_war_factory.
// The whole-TU control reproduces that decision without auto_inline(off).
// DC 521/522 refuses before the remaining body, 525/526 forms the creature
// cost row before the value accumulator at 530, and 541/542 refuses excess
// cost. Preserve those boundaries and the canonical type_artifact constructor.
// Indexed costs score 96.5185%; walking the cost row raises this to 99.4198%.
// Mac indexed loads do not prove indexed C++: the shared pointer walk
// supplies the same costs and resource values on both targets.
// An explicit sum or index declaration move is neutral; 78 traversal states
// (14 objects) leave the funds/value increment ordering unresolved. A further
// six distinct source states restore the early refusal and cost-row order;
// three reproduced objects retain 99.4198% with no sibling changes.
// Naming the dereferenced cost before the funds check is emitted-byte flat.
VA(0x00525120, 0xE0)
DC_ADDRESS(0x10dea8, 0x17e)
MAC_ADDRESS(0x13f074, 0x160)
DC_LOC(519, 24)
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

VA(0x00525200, 0x1d0)
DC_ADDRESS(0x10e334, 0xc2)
MAC_ADDRESS(0x13f784, 0x158)
DC_LOC(687, 39)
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

// DC philai.cpp:803 records game::GetHero followed by
// town::ApplySpecialBuildingEffect inside a nested scope; DC line 767 puts
// the spellbook resource check at function scope. The Conflux building
// check is nested. DC lines 240/241 and 250 keep upgrade_creatures'
// affordability and debit as separate loops; the /Od body gives them one
// index. The visiting hero is passed straight to
// ApplySpecialBuildingEffect, as the /Od body (od 0x5e5260) has it.
VA(0x005253d0, 0x60c)
DC_ADDRESS(0x10e3f8, 0x280)
MAC_ADDRESS(0x13f8dc, 0x368)  // MAC_ABSTRACTION_FROM(tokens1:46b741d4bc9b,95.5275): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
DC_LOC(732, 74)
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
        current_town->ApplySpecialBuildingEffect(
            gpGame->GetHero(current_town->occupyingHero));
    }
}

VA(0x005259e0, 0x205)
DC_ADDRESS(0x10db74, 0x150)
MAC_ADDRESS(0x13debc, 0x1e0)  // MAC_ABSTRACTION_FROM(tokens1:7356389b5c96,99.7917): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
DC_LOC(397, 43)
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

VA(0x00525bf0, 0xac)
MAC_ADDRESS(0x13eb18, 0xe4)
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

// Mac retains this event adapter immediately after valueOfUniversity at
// code0+0x13ebfc. It calls ExtraInfoUnion::get_university and then the
// three-argument appraisal with mustPay=1; VC6 expands it in the event arm.
DC_ADDRESS(0x113c1c, 0xa0)
MAC_ADDRESS(0x13ebfc, 0x40)
DC_LOC(3708, 30)
static long value_of_university(const hero* current_hero, NewmapCell* cell)
{
    ExtraInfoUnion* info = static_cast<ExtraInfoUnion*>(
        static_cast<void*>(cell));
    return valueOfUniversity(current_hero, info->get_university(), true);
}

VA(0x00525ca0, 0x11e)
DC_ADDRESS(0x10e118, 0x114)
MAC_ADDRESS(0x13f3b4, 0x274)
DC_LOC(594, 37)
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

VA(0x00525dc0, 0xB1)
DC_ADDRESS(0x10e678, 0x70)
MAC_ADDRESS(0x13fc44, 0x110)
DC_LOC(811, 17)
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

// Keep the two movement phases, nested player guards, and canonical helper
// chain. DC proves both move_hero helpers are file-static, take explore_mode
// by reference, and precede the selector.
VA(0x00525e80, 0x362)
DC_ADDRESS(0x10f16c, 0xc0)
MAC_ADDRESS(0x140c2c, 0x114)  // anchor-callee
DC_LOC(1261, 43)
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

VA(0x005267b0, 0x2da)
MAC_ADDRESS(0x1401d8, 0x3a4)
static void move_hero(hero* current_hero, unsigned char is_last_hero,
                     bool& explore_mode);

VA(0x00526a90, 0x1d4)
MAC_ADDRESS(0x1408f0, 0x270)
static hero* DetermineHeroToMove(int player_id, unsigned char* is_last_hero);

VA(0x00526c70, 0x48)
DC_ADDRESS(0x10f22c, 0xca)
MAC_ADDRESS(0x140d40, 0x78)  // paired native overload; claim owns the definition
DC_LOC(1319, 8)
int AI_resource_cost(const playerData* player, const int* resources)
{
    int value = 0;
    for (int resource = 0; resource < NUM_RESOURCES; resource++)
        value += resources[resource] * player->ai.resource_value[resource];
    return value;
}

VA(0x00526cc0, 0x55)
DC_ADDRESS(0x10f2f8, 0x84)
MAC_ADDRESS(0x140db8, 0x38)  // paired native overload; claim owns the definition
DC_LOC(1330, 2)
int AI_resource_cost(long player_id, const int* resources)
{
    return AI_resource_cost(&gpGame->player[player_id], resources);
}

// Complete's computer-owner purchase wrapper; its declaration belongs to
// philai.h with this definition. Retail buy_building calls it, then tests
// builtThisTurn; DC buy_building has no computer-owner trading path.
VA(0x00526d20, 0x1e)
MAC_ADDRESS(0x140df0, 0x2c)  // anchor-callee type_AI_player::trade_resources + sole caller town::buy_building 0x5bf3c0
void tradePlayerResources(int playerId, int* costs, int number)
{
    AI_player[playerId].trade_resources(costs, number);
}

// The curve is defined here, with the class that reads it: retail's .rdata
// holds it (0x640398) behind get_skill_value's two local tables (0x640380,
// 0x64038c) and ahead of legion_artifacts (0x640558), so its definition
// follows get_skill_value (0x524690) in the source.
// The AI's spell-appraisal curve, one 32-byte row per "times castable"
// step.  Retail reaches all four columns off the same 32-byte stride
// (`row << 5` plus 0x640398 / +8 / +0x10 / +0x18), so it is ONE array of
// four-double rows, not four arrays: get_damage_spell_value walks column
// `threshold` to pick a row and then evaluates `slope * ratio +
// intercept` out of that same row, while both it and the summoning arm
// of get_raw_spell_value index column `cast_curve` by the (clamped)
// cast count.  Rows 1..12 of the slope/intercept pair are continuous at
// their own thresholds, which is what makes this a piecewise-linear
// curve rather than four unrelated tables.
DATA(0x00640398)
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
// Inlined in get_raw_spell_value's summoning arm.
DC_ADDRESS(0x10f94c, 0x136)
MAC_ADDRESS(0x1413ac, 0xb0)
DC_LOC(1529, 26)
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

// E:\\gamedcs\\philai.cpp:1610. Dreamcast preserves this helper boundary,
// its one type_creature_value local, the seven-slot scan, push_back and the
// descending sort; inlined into the constructor.
DC_ADDRESS(0x10fc6c, 0x84)
MAC_ADDRESS(0x141658, 0xd0)
DC_LOC(1610, 17)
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

VA(0x00526d40, 0x393)
DC_ADDRESS(0x10f37c, 0x86)
MAC_ADDRESS(0x140e1c, 0x174)  // anchor-global
DC_LOC(1339, 18)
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

VA(0x005270e0, 0xDF)
DC_ADDRESS(0x10f404, 0x244)
MAC_ADDRESS(0x140f90, 0x180)
DC_LOC(1393, 37)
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

    double power_limit = damage_ratio * g_spellValueCurve[row].m_slope
        + g_spellValueCurve[row].m_intercept;
    double knowledge_limit = damage_ratio * g_spellValueCurve[times_castable].m_castCurve;
    if (power_limit > knowledge_limit)
        return static_cast<long>(static_cast<double>(combat_value) * knowledge_limit);
    return static_cast<long>(static_cast<double>(combat_value) * power_limit);
}

VA(0x005271c0, 0xC1)
DC_ADDRESS(0x10f648, 0x1c8)
MAC_ADDRESS(0x141110, 0x144)
DC_LOC(1439, 24)
long type_spellvalue::get_mass_damage_spell_value(SpellID spell, TSkillMastery mastery,
    long times_castable) const
{
    long immune_value = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType creature = our_hero->heroArmy.armies[i];
        if (creature != eCreatureNone) {
            double effect = get_spell_work_chance(SpellID(spell), creature, our_hero, NULL);
            immune_value = static_cast<long>(
                static_cast<double>(akCreatureTypeTraits[creature].AI_value)
                * static_cast<double>(our_hero->heroArmy.numTroops[i])
                * (1.0 - effect)
                + static_cast<double>(immune_value));
        }
    }
    if (immune_value == 0)
        return 0;

    long value = immune_value - stack_value;
    value += get_damage_spell_value(spell, mastery, times_castable, immune_value);
    return value < 0 ? 0 : value;
}

VA(0x00527290, 0x134)
DC_ADDRESS(0x10f810, 0x13c)
MAC_ADDRESS(0x141254, 0x158)
DC_LOC(1472, 51)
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

VA(0x005273d0, 0x1DD)
DC_ADDRESS(0x10fa84, 0x1e6)
MAC_ADDRESS(0x14145c, 0x1fc)
DC_LOC(1561, 43)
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

VA(0x005275b0, 0x8A)
DC_ADDRESS(0x10fcf0, 0x88)
MAC_ADDRESS(0x141728, 0xd8)
DC_LOC(1632, 29)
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
        if (capped && akSpellTraits[spell].m_level > 2)
            continue;
        value = get_raw_spell_value(SpellID(spell));
        if (value > best)
            best = value;
    }
    return best;
}

VA(0x00527640, 0xCB)
DC_ADDRESS(0x10fd78, 0xec)
MAC_ADDRESS(0x141800, 0x100)
DC_LOC(1667, 22)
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

VA(0x00527710, 0x4C)
DC_ADDRESS(0x10feb8, 0x3c)
MAC_ADDRESS(0x141990, 0xa0)
DC_LOC(1717, 5)
float value_of_experience(const hero* current_hero, const armyGroup& current_army)
{
    int increment = current_hero->GetExperienceIncrement();
    float armyValue = float(current_army.get_AI_value());
    return (float(gHeroGoldCost) + armyValue) / float(increment * 40);
}

VA(0x00527760, 0x1f2)
DC_ADDRESS(0x10fef4, 0x124)
MAC_ADDRESS(0x141a30, 0x1c8)
DC_LOC(1725, 37)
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

// E:\gamedcs\philai.cpp:1770. Retail retains the DC hero-bonus sweep and
// extends its artifact appraisal across Complete's full 144-entry table.
// The older build calls AI_get_value_of_artifact in the artifact loop;
// Complete's relocation instead names the exact retail-only
// AI_get_artifact_player_value helper. Keep this revision local: the
// independently exact value_of_obelisk still calls the older overload.

// Without the embedded assignment below the natural form scores 97.8723%:
// all 13 CFG blocks and the 94-instruction multiset agree. Retail reloads the staged double numerator before converting the
// divisor; VC6 schedules that reload immediately afterward. why-reg reports
// only a two-slot B16/C3/C4 transpose: its 16 guided mutations are flat or
// worse. Naming the numerator is byte-flat, while carrying it through a
// second average local falls to 95.57%, so the direct DC-shaped expression
// remains the strongest defensible spelling. Naming the numerator while
// implicitly promoting artifactCount is also Windows byte-flat; Mac falls
// from 88.70% to 85.82%, so that probe was restored. Implicit numerator or
// denominator conversions and C-style double casts are also byte-flat.
// Also flat: a type_artifact temporary argument, int totals, swapped total/
// count declarations, one shared C-style loop index. Worse: incrementing
// the count after the call (91.59) or after the constructor (95.74), and
// hoisting the totals above the hero loop (81.06). This is the open x87
// rounding-temporary order of docs/vc6/regalloc.md.
// A dividend the back end still has to fold when it orders the division is
// exact (100%): `total + 0.0`, `total - 0.0`, `total / 1.0`, a comma
// operand, a zero double local added to the total, and the embedded
// assignment. None is a developer spelling, so none is kept. Flat at 97.87:
// `1.0 * total`, unary plus, double negation, a double cast of the double
// cast, long double on either side, a bound const reference, and a double
// local assigned from the total. `float(total)` as the dividend interleaves
// but rounds through a dword (99.67).
// Natives at the dividend: Mac 0x141ce8..0x141d18 converts both operands
// plainly (no frsp, helper or constant); Dreamcast 1796 divides by a literal
// 120.0. 2026-12-05: quotient in a double local 95.57, a double divisor
// local 95.62, implicit float conversion of the quotient 97.87 (flat).
// 2026-12-06 extra-parameter helper: `(num + offset) / den` called with
// offset 0 is exact (100%) inline or ordinary, with an explicit or default
// argument, a double, int or templated parameter; so are `(num - base)`
// with 0 and `(num / scale)` with 1. A weight (`num * weight`, either
// order), a trailing `/ divisor`, and an offset added in long arithmetic
// before the conversion stay at 97.87. No native evidence: CodeWarrior keeps
// the fadd/fsub/fdiv against 0.0 or 1.0 (candidate 424 -> 432 bytes), while
// retail Mac here and at the six sister sites has only the conversions and
// one fdiv, and Dreamcast shows no inline residue at any of them. The
// offset form is the recovered helper (homm3_quotient.h): the developers
// called helpers and VC6 inlined them, so a helper that reproduces retail
// is the natural source here, whatever its original name.
VA(0x00527960, 0x140)
DC_ADDRESS(0x110018, 0x15a)
MAC_ADDRESS(0x141bf8, 0x1a0)  // anchor-callee
DC_LOC(1770, 40)
void philAI::GetTurnAIVars(int whichPlayer)
{
    iCurHourGlassPhase = 0;
    iSandAnim = 0;

    // Dead in retail (never read; SoD 3.1 /Od 0x5e86c0, unconfirmed in
    // Complete): a second local, zeroed with the two artifact sums and never
    // read (name not recovered).
    int heroIndex;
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
        // The loop walks ordinal storage; type_artifact consumes the
        // artifact enum at this revision boundary.
        type_artifact artifact(H3_ENUM_DECODE(TArtifact, artifactId));
        totalArtifactValue +=
            AI_get_value_of_artifact(artifact, whichPlayer);
    }
    gpCurPlayer->ai.turnValueOfAvgArtifact =
        static_cast<float>(quotient(static_cast<double>(totalArtifactValue),
                                    static_cast<double>(artifactCount)));

    if (gpGame->sSetup.difficulty == 0) {
        type_AI_player::set_attack_bonuses(1.0f, -0.4f);
    } else {
        type_AI_player::set_attack_bonuses(
            0.75f - gpGame->sSetup.difficulty * 0.25f,
            gpGame->sSetup.difficulty * 0.25f + 0.25f);
    }
}

// Mac retains this member wrapper's call to value_of_learning.
VA(0x00527aa0, 0x56)
MAC_ADDRESS(0x1422a4, 0x20)
int hero::valueOfSpell(SpellID spell) const
{
    return value_of_learning(this, spell);
}

VA(0x00527b00, 0xa4)
DC_ADDRESS(0x110c04, 0x52)
MAC_ADDRESS(0x142a4c, 0xc8)
DC_LOC(2183, 6)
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

VA(0x00527bb0, 0x11D)
DC_ADDRESS(0x111630, 0x10a)
MAC_ADDRESS(0x143868, 0x23c)
DC_LOC(2513, 31)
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

VA(0x00527cd0, 0x1b)
DC_ADDRESS(0x111808, 0x2a)
MAC_ADDRESS(0x143bd4, 0x20)
DC_LOC(2579, 7)
TPrimarySkill AI_ChooseMagicSkill(hero* current_hero)
{
    return current_hero->get_value_of_power() < current_hero->get_value_of_knowledge()
        ? ePriSkillKnowledge : ePriSkillPower;
}

// Original: MoraleIncreaseValue.
// DC MoraleIncreaseValue(const hero*, int), philai.cpp:2692, becomes this
// hero member.
VA(0x00527cf0, 0x89)
DC_ADDRESS(0x111b7c, 0xc6)
MAC_ADDRESS(0x143fc8, 0xd8)
DC_LOC(2692, 11)
int hero::MoraleIncreaseValue(int value)
{
    if (heroArmy.HasAllUndead())
        return 0;

    double value_added = AI_value_of_morale(GetMorale(NULL, false, true), value);
    value_added *= (get_primary_skill_total() + 40)
                   * heroArmy.get_AI_value() / 40;
    return static_cast<int>(value_added);
}

// Original: LuckIncreaseValue.
// DC LuckIncreaseValue(const hero*, int), philai.cpp:2728, becomes this hero
// member.
VA(0x00527d80, 0x90)
DC_ADDRESS(0x111c78, 0xf0)
MAC_ADDRESS(0x144104, 0xdc)
DC_LOC(2728, 18)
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

VA(0x00527e10, 0xab)
DC_ADDRESS(0x112208, 0x58)
MAC_ADDRESS(0x144744, 0xd4)
DC_LOC(2891, 6)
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

VA(0x00527ec0, 0x93)
DC_ADDRESS(0x11260c, 0xc4)
MAC_ADDRESS(0x144b68, 0xf0)
DC_LOC(3007, 31)
int AI_VisitSirens(const hero* current_hero, armyGroup& army)
{
    long total = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType creature = army.armies[i];
        if (creature != eCreatureNone) {
            int troops = army.numTroops[i];
            if (troops > 1) {
                short survivors = static_cast<short>(
                    static_cast<float>(troops) * 0.7);
                army.numTroops[i] = survivors;
                total += akCreatureTypeTraits[creature].hitPoints
                    * (troops - survivors);
            }
        }
    }
    return static_cast<int>(total
        * const_cast<hero*>(current_hero)->GetExperienceBonusFactor());
}

VA(0x00527f60, 0x73)
DC_ADDRESS(0x112dd4, 0x10c)
MAC_ADDRESS(0x145890, 0xe0)
DC_LOC(3277, 12)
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

VA(0x00527fe0, 0x51)
DC_ADDRESS(0x112ee0, 0x8a)
MAC_ADDRESS(0x145970, 0xac)
DC_LOC(3297, 4)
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

// Keep the address claim in retail order; the definition follows DC source order.
VA(0x00528040, 0x1648)
MAC_ADDRESS(0x146134, 0xa58)  // anchor-callee + DC statement shape
int AI_value_of_event(const hero* current_hero, type_point point,
                   long& move_cost);

VA(0x00529750, 0x78)
MAC_ADDRESS(0x13dbe8, 0xfc)
static long get_artifact_purchase_value(
    TArtifact artifact, long market_count, long* funds);

VA(0x005297d0, 0x36)
DC_ADDRESS(0x10e028, 0x3c)
MAC_ADDRESS(0x13f1d4, 0x80)
DC_LOC(551, 4)
static long value_of_war_factory(const hero* current_hero, long move_cost)
{
    return value_of_war_factory(current_hero, eArtifactFirstAidTent,
                                move_cost)
        + value_of_war_factory(current_hero, eArtifactAmmoCart, move_cost)
        + value_of_war_factory(current_hero, eArtifactBallista, move_cost);
}

VA(0x00529810, 0x7c)
DC_ADDRESS(0x110174, 0x170)
MAC_ADDRESS(0x141d98, 0xb8)
DC_LOC(1815, 12)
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

VA(0x00529890, 0x40)
DC_ADDRESS(0x1103c4, 0x42)
MAC_ADDRESS(0x141f90, 0x80)
DC_LOC(1867, 8)
static long value_of_custom_item(const hero* current_hero, NewmapCell* cell, long item_value)
{
    TreasureData* treasure = gpAdvManager->get_treasure_data(cell);
    if (treasure->HasCustomGuardians)
        return AI_value_of_combat(current_hero, NULL, treasure->Guardians, NULL, cell)
            + item_value;
    return item_value;
}

// DC ValueOfSpell is file-static at philai.cpp:1945; Complete inlines its
// only PHILAI call into the learning gate. The hero member above is a
// distinct Complete entry point with the wisdom check included.
DC_ADDRESS(0x110574, 0x36)
MAC_ADDRESS(0x1421e8, 0x6c)
DC_LOC(1945, 6)
static int ValueOfSpell(const hero* current_hero, SpellID spell)
{
    if (!current_hero->is_in_spellbook(spell)
        && current_hero->IsWieldingArtifact(eArtifactSpellbook))
        return AI_get_spell_value(current_hero, spell);
    return 0;
}

VA(0x005298d0, 0x4b)
DC_ADDRESS(0x1105ac, 0x2c)
MAC_ADDRESS(0x142254, 0x50)
DC_LOC(1959, 6)
static long value_of_learning(const hero* current_hero, SpellID spell)
{
    if (akSpellTraits[spell].m_level
        > current_hero->get_secondary_skill(eSecSkillWisdom) + 2)
        return 0;
    return ValueOfSpell(current_hero, spell);
}

// The ordinary static body is still VC6 byte-exact at 0x529920; Mac retains
// three calls to its body from the event dispatcher. Defined here, not at its
// Dreamcast line: the /Od SoD 3.1 game has it between NetValueOfArtifact and
// ValueOfGenerator (0x5ea7c0), and retail emits it in that place.
VA(0x00529920, 0x10d)
DC_ADDRESS(0x110808, 0xd8)
MAC_ADDRESS(0x14259c, 0x12c)
DC_LOC(2054, 18)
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

VA(0x00529a30, 0x27f)
DC_ADDRESS(0x1109b8, 0x24c)
MAC_ADDRESS(0x142734, 0x318)
DC_LOC(2128, 49)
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
    }

    if (value <= -500000000)
        return value;

    type_AI_creature_purchaser purchaser(current_hero->playerOwner,
                                          &current_generator);
    long purchaseValue;
    unsigned char hasAngelicAlliance =
        gpGame->player[current_hero->playerOwner].hasGivenArtifact(
            eArtifactAngelicAlliance);
    purchaseValue = purchaser.get_purchase_value(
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

VA(0x00529cb0, 0x2d9)
DC_ADDRESS(0x11105c, 0x2cc)
MAC_ADDRESS(0x142fe0, 0x308)
DC_LOC(2306, 78)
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

VA(0x00529f90, 0x72)
DC_ADDRESS(0x111834, 0xc4)
MAC_ADDRESS(0x143bf4, 0xc4)
DC_LOC(2593, 16)
static int ValueOfMagicSchool(const hero* current_hero, NewmapCell* cell)
{
    if ((1 << cell->extraInfo) & current_hero->MagicSchoolFlags)
        return 0;
    playerData* player = current_hero->get_player();
    if (player->resources[GOLD] < 1000)
        return 0;

    // DC 2602 acquires power, 2605 knowledge, then 2608 calls max.
    long powerValue = current_hero->get_value_of_power();
    long knowledgeValue = current_hero->get_value_of_knowledge();
    return static_cast<int>(max(powerValue, knowledgeValue)
        - player->ai.resource_value[GOLD] * 1000.0);
}

VA(0x0052a010, 0x12a)
DC_ADDRESS(0x111970, 0x12c)
MAC_ADDRESS(0x143d3c, 0x184)
DC_LOC(2626, 35)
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

VA(0x0052a140, 0x96)
DC_ADDRESS(0x111a9c, 0xe0)
MAC_ADDRESS(0x143ec0, 0x108)
DC_LOC(2668, 16)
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

// Mac retains this ordinary helper at 0:0x1440a0 at all three event sites;
// VC6 keeps the same Windows dispatcher bytes with its natural call decisions.
// Defined between value_of_monsters and value_of_obelisk, as the /Od SoD 3.1
// game (0x5ebec0) and retail (0x52a1e0) have it.
VA(0x0052a1e0, 0xc3)
DC_ADDRESS(0x111c44, 0x34)
MAC_ADDRESS(0x1440a0, 0x64)
DC_LOC(2711, 11)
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

VA(0x0052a2b0, 0xc5)
DC_ADDRESS(0x111d68, 0xae)
MAC_ADDRESS(0x1441e0, 0x104)
DC_LOC(2752, 17)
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

VA(0x0052a380, 0x1c)
DC_ADDRESS(0x111e34, 0x6e)
MAC_ADDRESS(0x1442f8, 0x28)
DC_LOC(2784, 3)
static int ValueOfPowerSchool(const hero* current_hero, NewmapCell* cell)
{
    if ((1 << cell->extraInfo) & current_hero->PowerSchoolFlags)
        return 0;
    return current_hero->get_value_of_power();
}

VA(0x0052a3a0, 0x61)
DC_ADDRESS(0x111ea4, 0xae)
MAC_ADDRESS(0x144320, 0xa0)
DC_LOC(2794, 11)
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

VA(0x0052a410, 0xF5)
DC_ADDRESS(0x111f54, 0x118)
MAC_ADDRESS(0x1443c0, 0x144)
DC_LOC(2811, 28)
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

VA(0x0052a510, 0xdf)
DC_ADDRESS(0x11206c, 0x7c)
MAC_ADDRESS(0x144504, 0x140)
DC_LOC(2845, 14)
static long get_value_of_well(const hero* current_hero, unsigned short move_cost)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_MAGIC_WELL)
        return 0;

    // DC records one target local; use the returned point directly.
    type_point target = current_hero->get_target();
    if (target.is_valid() && move_cost > 300) {
        NewmapCell* cell = gpGame->get_cell(target);
        if (cell->type != MAGIC_WELL && cell->type != MAGIC_SPRING)
            return 0;
    }
    return current_hero->get_value_of_well();
}

VA(0x0052a5f0, 0x108)
DC_ADDRESS(0x1120e8, 0xd0)
MAC_ADDRESS(0x144644, 0xd4)
DC_LOC(2865, 8)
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

VA(0x0052a700, 0x10)
DC_ADDRESS(0x1121b8, 0x50)
MAC_ADDRESS(0x144718, 0x2c)
DC_LOC(2879, 3)
static int ValueOfRefugeeCamp(const hero* current_hero, NewmapCell* cell)
{
    TCreatureType creature = H3_ENUM_DECODE(TCreatureType, cell->objectIndex);
    return value_of_recruiting(current_hero, creature,
        static_cast<short>(cell->extraInfo));
}

VA(0x0052a710, 0xad)
DC_ADDRESS(0x110c90, 0x66)
MAC_ADDRESS(0x142b98, 0xdc)
DC_LOC(2208, 6)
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

VA(0x0052a7c0, 0xa8)
DC_ADDRESS(0x112260, 0x14c)
MAC_ADDRESS(0x144818, 0xfc)
DC_LOC(2903, 22)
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

VA(0x0052a870, 0x4F)
DC_ADDRESS(0x1123ac, 0xdc)
MAC_ADDRESS(0x144914, 0x8c)
DC_LOC(2931, 8)
static int ValueOfSeaChest(const hero* current_hero, NewmapCell* cell)
{
    playerData* player = current_hero->get_player();
    if (current_hero->get_number_in_backpack(true)
            < HERO_BACKPACK_CAPACITY)
        return static_cast<int>(player->ai.turnValueOfAvgArtifact / 10.0f
            + player->ai.resource_value[GOLD] * 1200.0);
    return static_cast<int>(player->ai.resource_value[GOLD] * 1200.0);
}

VA(0x0052a8c0, 0x9a)
DC_ADDRESS(0x112510, 0xdc)
MAC_ADDRESS(0x144a54, 0xe8)
DC_LOC(2964, 27)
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

VA(0x0052a960, 0x158)
DC_ADDRESS(0x1126d0, 0x9c)
MAC_ADDRESS(0x144c58, 0x170)
DC_LOC(3044, 19)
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

VA(0x0052aac0, 0xB9)
DC_ADDRESS(0x11276c, 0xc4)
MAC_ADDRESS(0x144dc8, 0x98)
DC_LOC(3069, 20)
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

VA(0x0052ab80, 0x505)
DC_ADDRESS(0x112914, 0x4be)
MAC_ADDRESS(0x145390, 0x500)
DC_LOC(3131, 138)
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
        // Dead in retail (never read; SoD 3.1 /Od 0x5ecbe0, unconfirmed in
        // Complete): the garrison fight's value kept in a local that nothing
        // reads (name ours). Retail keeps the AI_value_of_combat call.
        long combat_value = 0;
        if (OnMySide(currentTown->playerOwner))
            return valueOfTownVisitBonuses(current_hero, currentTown);

        if (currentTown->occupyingHero >= 0) {
            hero* visitingHero =
                gpGame->GetHero(currentTown->occupyingHero);
            combat_value = AI_value_of_combat(current_hero, visitingHero,
                                              visitingHero->heroArmy, NULL,
                                              cell);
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
            value += AI_get_value_of_artifact(eArtifactHolyGrail,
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
        // DC 0x112b9a..0x112bda owns the five Legion artifact IDs.
        DATA(0x00640558) static const TArtifact legion_artifacts[5] = {
            eArtifactLegsOfLegion, eArtifactHipsOfLegion,
            eArtifactTorsoOfLegion, eArtifactArmsOfLegion,
            eArtifactHeadOfLegion
        };
        for (int i = 0; i < 5; ++i) {
            if (current_hero->HasArtifact(
                    legion_artifacts[i])) {
                value += AI_get_equip_value(
                    type_artifact(legion_artifacts[i]), garrisonHero, true);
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
    value = min(value, 5000000);
    return value;
}

VA(0x0052b090, 0x14e)
DC_ADDRESS(0x112830, 0xe4)
MAC_ADDRESS(0x144e60, 0x1a0)
DC_LOC(3096, 27)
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

// Complete keeps this separate building appraisal; value_of_town calls it
// for allied and owned towns (DC's value_of_town owns the special-building
// arms itself at source 3235..3263).
// The new helper also prices the Conflux university and unlearned guild
// spells, then checks the per-hero town bonus mask before the stat arms.
// Its role name is provisional; keep the retained body in this module.
// File-static: retail emits it lazily behind value_of_reinforcing, as it
// emits the other static event helpers (0x52b1e0); an external definition
// came out at its place ahead of AI_value_of_event.
VA(0x0052b1e0, 0x2f4)
MAC_ADDRESS(0x145000, 0x390)  // anchor-callee {type_university ctor, value_of_university, AI_get_spell_value, bitset _Xran}, 2 sites in value_of_town, retail-only
static long valueOfTownVisitBonuses(const hero* currentHero, town* currentTown)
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

VA(0x0052b4e0, 0xbf)
DC_ADDRESS(0x112f6c, 0x160)
MAC_ADDRESS(0x145a1c, 0x124)
DC_LOC(3307, 26)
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

// A Tree of Knowledge: one level's worth of
// experience, once per hero per tree, less the tree's price - free, 2,000
// gold or 10 gems when this player has already learned which, or the
// three-way expected price (capped at two thirds of the level's worth)
// when he has not. DC marks ValueOfTree static; DC philai.cpp:3341
// explicitly calls GetItemId.
VA(0x0052b5a0, 0x161)
DC_ADDRESS(0x1130cc, 0x258)
MAC_ADDRESS(0x145b40, 0x20c)
DC_LOC(3339, 38)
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

VA(0x0052b710, 0x7e)
DC_ADDRESS(0x113324, 0x5c)
MAC_ADDRESS(0x145d4c, 0xc0)
DC_LOC(3383, 13)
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

VA(0x0052b790, 0x71)
DC_ADDRESS(0x113380, 0x10a)
MAC_ADDRESS(0x145e0c, 0xb8)
DC_LOC(3402, 14)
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

VA(0x0052b810, 0xe1)
DC_ADDRESS(0x11348c, 0x7e)
MAC_ADDRESS(0x145ec4, 0x140)
DC_LOC(3424, 14)
static long get_value_of_spring(const hero* current_hero, const NewmapCell* cell,
                         unsigned short move_cost)
{
    const ExtraInfoUnion* info = static_cast<const ExtraInfoUnion*>(
        static_cast<const void*>(cell));
    if (!info->MagicSpringIsFull())
        return 0;

    // DC records one value-type target local, not a path-to-target copy;
    // separate declaration/assignment keeps the retained call in
    // AI_value_of_event.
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

VA(0x0052b900, 0xb6)
DC_ADDRESS(0x113da0, 0x84)
MAC_ADDRESS(0x146004, 0x130)
DC_LOC(3796, 23)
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

// The per-map-object event valuator: a giant
// object-type dispatch. Dreamcast fixes the player/cell setup, one leading
// absent source line, the arm order below and every named helper boundary.
// Complete adds object variants and widens a few packed fields, but keeps the
// same dispatch at this independently located retail address.
// Keep the DC source position: after value_of_witch_hut, before AI_examine_map.
// The four-state order/removal family reproduces all four objects: moving
// this definition preserves 97.4610; removing all 24 pins gives 95.9975 in
// either position. Source order alone does not recover the inline decisions.
// A current-TU site census compiles all 24 individual removals plus baseline
// and joint removal: 26 distinct objects, eight reproduced elites. No pin is
// byte-inert here. Singles range 94.6723% (bank) to 97.3351% (refugee camp),
// below 97.4610%; joint removal repeats 95.9975%. Preserve the named helpers
// while recovering their retained-call decisions; moving the dispatcher is
// not the missing source model.
// DC's free MoraleIncreaseValue/LuckIncreaseValue calls became hero members
// in Complete: retail passes their receiver in ECX at the retained sites.
// A tomb guard falling through to the survivor appraisal recovers retail's
// shared backpack check (94.8578 -> 95.23%). School and spring retained
// bodies stay exact.
// Dreamcast's switch body has no case-level scopes: every arm's `if` opens
// its own statement/body pair directly at depth 5/6 (dc 0x114348 garden,
// 0x114510 shipyard, 0x1145ba training grounds, 0x114678 tomb, 0x1146a8
// wheel, 0x114756 windmill). The arms therefore use the cell's
// ExtraInfoUnion base and its shipyard_info arm directly rather than braced
// locals, the fountain and wheel returns are unbraced, and the windmill
// joins its two tests on one line (4111, br=2). These forms, with
// value_of_idol's dead else path and BlackBox's DC creature-slot `continue`,
// take the gated trace from caller cb 1911 to 1851: the magic-school site
// now sees budget 86 (< 115), so retail's school, spring and well calls stay
// out of line and the Mercenary Camp (cb 52) expands as retail does.
// `predict-inline --cb-window` had placed retail at 1808..1823 for the old
// helper costs. All call decisions, blocks and branches now agree. One
// residual remains: the SEER arm folds the vector base into the 19-byte
// index chain where retail scales the index first and loads gpGame after it
// (the same access through advManager's map pointer in DispatchEvent
// compiles retail's way). Byte-flat here: a hut reference or pointer, a
// begin() spelling, int/short/unsigned long index locals and casts, a map
// pointer local, and inline hut, map, vector and index getters taking the
// game, the map or nothing. An inline getter taking the cell and a static
// ValueOfSeer(hero, cell) helper move the inline budget (98.3%).
// Preserve all canonical helper paths.
// 2026-12-10: the /Od build (od 0x5e90e0) gives the source shape: cell
// declared ahead of player, the switch under `if (cell->is_trigger)`, the
// garden and survivor arms testing positively, constants on the left of
// the garden, training-grounds and wheel products, and a named seer hut
// (its frame slot follows player, ahead of the switch temporary). The hut
// reference gives retail's seer arm exactly, index scaled before the
// vector base; every arm after it then takes its scratch registers one
// rotation step behind retail (99.69 -> 99.02): `vc6 states --knob rotate` reaches
// 100.00 with one more rotating request before request 136. SoD's own
// tomb and survivor arms (a separate survivor arm after the shipwreck,
// `knows || full` in the tomb) measure 98.44 without the hut and 98.27
// with it; Complete's shared appraisal stays.
// FLAGGED FOR CLEANUP (accepted for 100%), 2026-12-10: the `int` return type
// is fitted. Dreamcast's CodeView types this overload `long` (RoE era); the
// SoD /Od build and retail cannot tell int from long, and the decorated name
// is ours. With `int`, the ~25 int-valued arms need no int->long conversion
// tuple, which puts the root cost at 1858, inside the 1850..1870 window the
// inline oracle gives for retail's call set (Holista). Keeping `long` needs
// the same ~25 tuples found elsewhere (casts to long, long-returning
// getValue/MoraleIncreaseValue/LuckIncreaseValue), measured to the edge only.
// 2026-12-10 (Holista): SoD 3.1 has its own `case SHIPWRECK_SURVIVOR:` in
// alphabetical order, and retail's survivor jump slot (47) lands inside the
// tomb arm right after its PlayerKnowsCell test: VC6 tail-merges the two,
// but the survivor arm's gpCurPlayer load is the missing rotating request
// before the shipyard owner load. With it and SoD's `knows || full` tomb the
// body is byte-equal to the /Od build (od 0x5e90e0) and every arm from the
// shipyard on takes retail's registers; the root cost is 1883 where
// `vc6 states --knob inline` puts retail's call set at 1850..1870 (exact
// there), so retail's body is 13..33 IL tuples lighter than SoD's
// statement-identical one. Return statements without the explicit
// float-to-long casts cost 6 less (1877, 98.48%), not enough.
// 2026-12-10: no handle/heap/phase state reaches retail (`vc6 states --knob
// handles,phase --offsets 64`, `--knob heap`). Request 136 is the shipyard
// arm's owner load; moving the tomb/survivor block to the SoD survivor slot
// before SHIPYARD (97.50) or after it (97.38) does not supply the request.
DC_ADDRESS(0x113e24, 0x986)
DC_LOC(3834, 286)
int AI_value_of_event(const hero* current_hero, type_point point,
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
            if (cell->GardenIsFull())
                return static_cast<long>(
                    (500.0 * player->ai.resource_value[GOLD]
                     + 5.0 * player->ai.resource_value[GEMS])
                    / 2.0);
            return 0;

        case OASIS:
            return value_of_move_source(
                current_hero, 0x80, 400, move_cost);
        case OBELISK:
            return value_of_obelisk(cell, current_hero->playerOwner);
        // Windows maps objects 58 and 60 to one arm at 0x529134. Mac's
        // data1+0x4b7dc table also shares their AI_value_of_observatory call.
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
        case SEER: {
            TSeerHut& hut = gpGame->worldMap.SeerHutList[cell->extraInfo];
            return hut.getValue(const_cast<hero*>(current_hero));
        }
        case SEPULCHER:
        case SHIPWRECK:
            return value_of_bank(current_hero, cell);
        case SHIPWRECK_SURVIVOR:
            if (current_hero
                    ->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY)
                return static_cast<int>(gpCurPlayer->ai.turnValueOfAvgArtifact);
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
            return static_cast<int>(gpCurPlayer->ai.turnValueOfAvgArtifact);
        case WATER_WHEEL:
            if (cell->PlayerKnowsCell(giCurPlayer))
                return static_cast<long>(
                    cell->get_wheel_gold() * player->ai.resource_value[GOLD]);
            return static_cast<long>(
                1000.0 * player->ai.resource_value[GOLD]);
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
    }
    return 0;
}

VA(0x0052b9c0, 0x20c)
DC_ADDRESS(0x1147ac, 0x2ae)
MAC_ADDRESS(0x146b8c, 0x2f4)
DC_LOC(4126, 45)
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

VA(0x0052bbd0, 0x87)
DC_ADDRESS(0x114a5c, 0x7e)
MAC_ADDRESS(0x146e80, 0xf4)
DC_LOC(4180, 17)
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

VA(0x0052bc60, 0xAB)
DC_ADDRESS(0x114adc, 0x68)
MAC_ADDRESS(0x146f74, 0xd4)
DC_LOC(4204, 8)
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

VA(0x0052bd10, 0x1D)
DC_ADDRESS(0x114b44, 0x44)
MAC_ADDRESS(0x147048, 0x34)
DC_LOC(4217, 3)
long AI_value_of_event(const hero* current_hero, type_point point)
{
    long move_cost = 0;
    return AI_value_of_event(current_hero, point, move_cost);
}

// COMDAT pairing: std::_Unguarded_insert<type_creature_value, greater>.
VA_COMPGEN(0x0052bd50, 0x42, STD_UNGUARDED_INSERT, type_creature_value_greater)
