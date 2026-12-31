#include "era.h"
#include "era_battle_keys.h"
#include "era_attack_choice.h"
#include "era_gifts.h"
#include "era_battle_hooks.h"
#include "era_creatures.h"
#include "era_skills.h"
#include "era_machines.h"
#include "includes.h"

#include <algorithm>
#include <limits.h>

#include "herospec.h"
#include "ai_spellvalue.h"
#include "army.h"
#include "ai_player.h"
#include "ai_tactical.h"
#include "csprite.h"
#include "findpath.h"
#include "difficulty.h"
#include "game.h"
#include "advmgr.h"
#include "hdoptions.h"
#include "hero.h"
#include "misc.h"
#include "original_sort.h"
#include "prefs.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"

// Try a kill first when requested. If no target scores above zero,
// include partial damage too. The last stack wins a tie in either pass.
//
// Never read. The caller supplies
// attack_skill. Both passes estimate hits from average_damage.
i32 combatManager::ChooseBallistaTarget(ECombatSide target_group, i32 attack_skill, i32 average_damage)
{
    i32 i;
    army* currentArmy;
    i32 hits;
    i32 value;
    i32 best_value = 0;
    i32 result = NO_COMBAT_STACK;
    type_AI_combat_parameters estimate(this, opposite_combat_side(target_group));
    double damage;

    find_AI_targets(target_group, NULL, false, estimate, NULL);

    for (i = 0; i < numArmies[target_group]; i++) {
        currentArmy = &Armies[target_group][i];
        if (currentArmy->Is(creatureDead))
            continue;
        damage = average_damage;
        hits = static_cast<i32>(
            damage * currentArmy->ComputeDefenderDamageReduction(true));
        value = currentArmy->get_loss_combat_value(
            estimate.lowest_attack, estimate.lowest_defense, true, hits,
            estimate.kills_only);
        if (currentArmy->cannot_attack() || !currentArmy->get_AI_target()
                || currentArmy->get_AI_target_time() > AI_TARGET_TURN_LIMIT)
            value /= AI_TARGET_TURN_LIMIT;
        else
            value /= currentArmy->get_AI_target_time();
        if (value < best_value)
            continue;
        result = i;
        best_value = value;
    }

    if (!estimate.kills_only || (result >= 0 && best_value > 0))
        return result;

    for (i = 0; i < numArmies[target_group]; i++) {
        currentArmy = &Armies[target_group][i];
        if (currentArmy->Is(creatureDead))
            continue;
        damage = average_damage;
        hits = static_cast<i32>(
            damage * currentArmy->ComputeDefenderDamageReduction(true));
        value = currentArmy->get_loss_combat_value(
            estimate.lowest_attack, estimate.lowest_defense, true, hits, false);
        if (currentArmy->cannot_attack() || !currentArmy->get_AI_target()
                || currentArmy->get_AI_target_time() > AI_TARGET_TURN_LIMIT)
            value /= AI_TARGET_TURN_LIMIT;
        else
            value /= currentArmy->get_AI_target_time();
        if (value < best_value)
            continue;
        result = i;
        best_value = value;
    }
    return result;
}

bool combatManager::failed_siege()
{
    static const TWallTargetId walls[] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };
    const i32 wallCount = sizeof(walls) / sizeof(walls[0]);

    i32 i;
    army* currentArmy = Armies[currControl];
    if (fortificationLevel == eFortificationNone)
        return false;
    if (iDoorStatus != DOOR_UP)
        return false;
    if (currControl == COMBAT_DEFENDER)
        return false;

    for (i = 0; i < numArmies[currControl]; i++, currentArmy++) {
        if (currentArmy->Is(creatureDead))
            continue;
        if (currentArmy->Is(creatureFlyingArmy | creatureCatapult))
            return false;
        if (currentArmy->can_shoot(NULL))
            return false;
    }

    for (i = 0; i < wallCount; i++) {
        if (!get_wall_strength(walls[i]))
            return false;
    }

    currentArmy = Armies[COMBAT_DEFENDER];
    for (i = 0; i < numArmies[COMBAT_DEFENDER]; i++, currentArmy++) {
        if (currentArmy->Is(creatureDead)
                || currentArmy->armyType == eCreatureArrowTower)
            continue;
        if (!combatManager::InCastle(currentArmy->gridIndex))
            return false;
    }
    return true;
}

// A rule can value a single stack. Its number replaces that of the
// creature before the siege bonus.
i32 combatManager::retreatValue(ECombatSide side) const
{
    i32 total = 0;
    for (i32 i = 0; i < MAX_COMBAT_ARMIES; ++i) {
        const army& stack = Armies[side][i];
        if (!stack.IsActive())
            continue;
        i32 value = stack.numTroops * stack.sMonInfo.baseFightValue;
        const i32 other = Era::stackNumber(stack, Era::NumberWorth, value);
        if (other != value) {
            total = total > INT_MAX-other ? INT_MAX : total+other;
            continue;
        }
        if (!(stack.sMonInfo.attributes & creatureDone))
            value = static_cast<i32>(value * 1.2);
        total += value;
    }
    if (combatTown && side == COMBAT_DEFENDER)
        return Era::plugins() && total*1.1 > INT_MAX ? INT_MAX : static_cast<i32>(total*1.1);
    return total;
}

// A retreating hero needs another tavern to return to. A town defender
// also needs the Stronghold's Escape Tunnel. If the attackers can no
// longer get through the walls, they leave without weighing the odds.
//
// Equipment and experience raise the share of the total fight value
// below which the AI will save its hero. A wipeout in the simulation
// skips the check for enough gold to surrender and rehire the hero.
bool combatManager::AICheckRetreat()
{
    // A hero who leads a band serves nobody and has no town to flee to.
    if (!Heroes[currControl] || Heroes[currControl]->playerOwner < 0)
        return false;
    if (!IsHuman[currControl]) {
        if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY)
            return false;
        if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_NORMAL && Random(1, 100) <= 50)
            return false;
    }
    if (shacklesHold())
        return false;
    if (gpGame->sMapHeader.m_victoryCondition.Type == eVCDefeatHero
        && gpGame->sMapHeader.m_victoryCondition.HeroID
           == Heroes[currControl]->id)
        return false;
    i32 owner = Heroes[currControl]->playerOwner;
    playerData* player = &gpGame->player[owner];
    i32 count = 0;
    i32 i;
    bool besiegedTownHasTavern = false;
    for (i = 0; i < player->numTowns; i++) {
        town* currentTown = gpGame->GetTown(player->towns[i]);
        if (currentTown->HasBuilding(TAVERN_ID, true)) {
            count++;
            if (combatTown == currentTown)
                besiegedTownHasTavern = true;
        }
    }
    if (!count)
        return false;
    if (count == 1 && currControl == COMBAT_DEFENDER && besiegedTownHasTavern)
        return false;
    if (combatTown && currControl == COMBAT_DEFENDER
        && (combatTown->townType != eTownStronghold
            || !combatTown->HasBuilding(const_escape_tunnel, true)))
        return false;
    // Retail bug: the hero's magic is not considered. With the catapult
    // lost and the walls whole the computer gives up its army, even if
    // Earthquake or damage spells could still win the siege.
    if (failed_siege())
        return true;

    i32 artifactsValue = 0;
    i32 slot;
    type_artifact artifact;
    i32 value;
    for (slot = 0; slot < kNumArtifactSlots; slot++) {
        artifact = Heroes[currControl]->get_artifact(TArtifactSlot(slot));
        if (artifact.type != eArtifactNone) {
            value = AI_get_value_of_artifact(artifact, iPlayer[currControl]);
            value = max(value,
                        static_cast<i32>(
                            akArtifactTraits[artifact.type].m_cost / 2));
            artifactsValue += value;
        }
    }
    for (i = 0; i < HERO_BACKPACK_CAPACITY; i++) {
        artifact = Heroes[currControl]->get_backpack(i);
        if (artifact.type != eArtifactNone) {
            value = AI_get_value_of_artifact(artifact, iPlayer[currControl]);
            value = max(value,
                        static_cast<i32>(
                            akArtifactTraits[artifact.type].m_cost / 2));
            artifactsValue += value;
        }
    }
    if (artifactsValue < 1000
        && Heroes[currControl]->experience < 2000)
        return false;
    i32 surrender_cost = get_surrender_cost();
    simulate_combat(currControl, true);

    army* currentArmy;
    for (currentArmy = Armies[currControl], i = numArmies[currControl];
         i-- > 0; currentArmy++) {
        if (!currentArmy->Is(creatureDead)
            && !currentArmy->Is(creatureSiegeWeapon)
            && currentArmy->get_total_hit_points(true) > 0)
            break;
    }
    if (i < 0)
        return true;
    if (player->resources[GOLD] < surrender_cost + DEFAULT_HERO_GOLD_COST)
        return false;
    i32 iSideFV[NUM_SIDES];
    float threshold;
    float ratio;
    iSideFV[COMBAT_ATTACKER] = retreatValue(COMBAT_ATTACKER);
    iSideFV[COMBAT_DEFENDER] = retreatValue(COMBAT_DEFENDER);
    const i32 foe = opposite_combat_side(currControl);
    const double opposition = iSideFV[foe] * 1.1;
    iSideFV[foe] = Era::plugins() && opposition > INT_MAX ? INT_MAX : i32(opposition);

    threshold = 0.16f;
    if (artifactsValue > 10000)
        threshold += 0.06f;
    else if (artifactsValue > 5000)
        threshold += 0.05f;
    else if (artifactsValue > 0)
        threshold += 0.04f;
    threshold -= (GAME_DIFFICULTY_IMPOSSIBLE - gpGame->sSetup.difficulty) * 0.015;
    // Retail bug: integer division gives no bonus below 200,000 experience.
    // From there on the cap gives every hero the full three percentage points.
    float experienceBonus = Heroes[currControl]->experience / 200000;
    if (experienceBonus > 0.03)
        experienceBonus = 0.03f;
    threshold += experienceBonus;
    if (!currControl)
        threshold -= 0.06f;
    // The adjustments can lower the retreat threshold below 16%, never raise it.
    if (threshold > 0.16)
        threshold = 0.16f;
    const i64 combined = i64(iSideFV[COMBAT_ATTACKER]) + iSideFV[COMBAT_DEFENDER];
    ratio = static_cast<float>(iSideFV[currControl]) /
            (Era::plugins() ? float(combined) : float(i32(combined)));
    if (ratio < threshold)
        return true;
    return false;
}

i32 combatManager::get_total_combat_value(ECombatSide side, i32 lowest_attack, i32 lowest_defense, bool include_cripples) const
{
    i32 i;
    i32 total = 0;
    const army* currentArmy = Armies[side];
    for (i = 0; i < numArmies[side]; i++, currentArmy++) {
        if (currentArmy->Is(creatureDead))
            continue;
        if (currentArmy->armyType == eCreatureArrowTower)
            continue;
        if (!include_cripples && currentArmy->cannot_attack())
            continue;
        total += currentArmy->get_total_combat_value(lowest_attack, lowest_defense);
    }
    return total;
}

// A lich's death cloud spares the surrounding undead. Check both
// hexes of a wide stack before excluding it from the direct hit.
static i32 get_area_attack_value(const army& current_army, i32 hex, ECombatSide our_group, type_AI_combat_parameters& data)
{
    army_array targets;
    u32 i;
    army* target;
    i32 total = 0;
    gpCombatManager->mark_area_effect(hex, 1, true, targets);
    for (i = targets.size(); i-- != 0; ) {
        target = targets[i];
        // Retail bug: the cloud harms no neighbor that is not alive, but
        // only the undead are left out here. The computer still counts
        // golems, elementals and war machines as hit.
        // In ERA the cloud also spares what does not live (0x41EFA8).
        if (current_army.Is(creatureUndead)
                && (Era::plugins() ? !target->Is(creatureAlive) : target->Is(creatureUndead))
                && target->gridIndex != hex
                && target->get_second_grid_index() != hex)
            continue;
        if (target->group == our_group)
            total -= data.get_simple_attack_effect(current_army, *target, true, 0);
        else
            total += data.get_ranged_attack_value(current_army, *target);
    }
    return total;
}

// For splash damage, compare the cost to friends and enemies at each
// end of a wide target. Prefer a stack that can still act.
//
// Unused.
// The local targets vector stays empty. get_area_attack_value builds
// a separate list for each aim point.
i32 combatManager::choose_shooter_target(const army* current_army, type_AI_combat_parameters& data, i32& best_value) const
{
    i32 i;
    i32 value;
    i32 hex;
    i32 secondValue;
    i32 best_target = INVALID_HEX_INDEX;
    const ECombatSide our_group = data.get_group();
    const ECombatSide enemy_group = data.get_enemy_group();
    bool is_area_effect = false;
    const army* bestArmy = NULL;
    army_array targets;
    const army* target;

    if (Era::Catalog::creatureBurstingShot(current_army->armyType))
        is_area_effect = true;

    for (i = 0; i < numArmies[enemy_group]; i++) {
        target = &Armies[enemy_group][i];
        if (target->Is(creatureDead))
            continue;
        if (target->armyType == eCreatureArrowTower)
            continue;
        if (data.simulated && target->get_total_hit_points(true) == 0)
            continue;

        hex = target->gridIndex;
        if (is_area_effect) {
            value = get_area_attack_value(*current_army, hex, our_group, data);
            if (target->Is(creatureDoubleWide)) {
                secondValue = get_area_attack_value(
                    *current_army, target->get_second_grid_index(), our_group,
                    data);
                if (secondValue > value) {
                    hex = target->get_second_grid_index();
                    value = secondValue;
                }
            }
            if (value < 0)
                continue;
        } else {
            value = data.get_ranged_attack_value(*current_army, *target);
        }

        if (bestArmy) {
            if (target->IsIncapacitated()
                    && !bestArmy->IsIncapacitated())
                continue;
            if (target->IsIncapacitated() || !bestArmy->IsIncapacitated()) {
                if (value < best_value)
                    continue;
            }
        }
        bestArmy = target;
        best_value = value;
        best_target = hex;
    }
    return best_target;
}

bool combatManager::choose_cyclops_action(i32 best_value, ECombatSide side, type_AI_combat_parameters& estimate)
{
    static const TWallTargetId walls[] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };
    const i32 wallCount = sizeof(walls) / sizeof(walls[0]);

    if (side == COMBAT_DEFENDER)
        return false;
    if (fortificationLevel == eFortificationNone)
        return false;

    i32 count = 0;
    i32 i;
    i32 value;
    i32 weakest;
    i32 strength;
    for (i = 0; i < wallCount; i++) {
        if (get_wall_strength(walls[i]) > 0)
            count++;
    }
    if (!count)
        return false;

    find_AI_targets(side, NULL, false, estimate, NULL);
    value = 0;
    for (i = 0; i < numArmies[side]; i++) {
        if (Armies[side][i].get_AI_target())
            continue;
        value += Armies[side][i].get_total_combat_value(
            estimate.lowest_attack, estimate.lowest_defense);
    }

    // Compare the share of our force without a target to three times
    // the share of the enemy force we could destroy by shooting.
    if (static_cast<double>(value) / estimate.friendly_combat_value
            <= static_cast<double>(best_value) * 3.0 / estimate.enemy_combat_value)
        return false;

    weakest = 100;
    count = 0;
    for (i = 0; i < wallCount; i++) {
        strength = get_wall_strength(walls[i]);
        if (strength > 0 && strength <= weakest) {
            if (strength < weakest)
                count = 0;
            count++;
            weakest = strength;
        }
    }

    count = SRandom(1, count);
    for (i = 0; i < wallCount; i++) {
        strength = get_wall_strength(walls[i]);
        if (strength == weakest) {
            --count;
            if (count == 0)
                break;
        }
    }
    giNextAction = COMBAT_ACTION_CATAPULT_SHOOT;
    giNextActionGridIndex = wallTargets[walls[i]].target_hex;
    giNextActionExtra = -1;
    return true;
}

void combatManager::choose_shooter_action(const army* current_army, bool simulated, ECombatSide side)
{
    const ECombatSide enemySide = opposite_combat_side(side);
    i32 targetHex;
    i32 best_value = 0;
    type_AI_combat_parameters data(this, side);
    data.simulated = simulated;
    find_AI_targets(enemySide, NULL, false, data, NULL);
    targetHex = choose_shooter_target(current_army, data, best_value);
    if (!simulated && current_army->Is(creatureCatapult)
            && choose_cyclops_action(best_value, side, data))
        return;
    if (targetHex < 0) {
        giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
        return;
    }
    if (data.kills_only && !best_value) {
        data.kills_only = false;
        targetHex = choose_shooter_target(current_army, data, best_value);
    }
    giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    giNextActionGridIndex = targetHex;
    DEBUG_TRACE(("%s shooting at hex %d", current_army->GetName(), targetHex));
}

class func_moves_before {
public:
    bool operator()(const army* first, const army* second)
    {
        if (first->expected_move_order > second->expected_move_order)
            return true;
        if (first->expected_move_order < second->expected_move_order)
            return false;
        return first->index < second->index;
    }
};

// Faster stacks move first until the waiting phase reverses the order.
// Blind or petrified stacks get lower priority if they will miss the
// next round as well.
//
// The first matching test sets the key, so a done stack in the second
// phase counts as done. Higher keys move first:
//
//   -100000    -10000     speed - 1000   -speed        speed
//   ---+----------+-------------+-----------+------------+--> first
//   tent and   blind or   done or        waiting, or   ready
//   ammo cart  petrified  incapacitated  second phase
//              2+ rounds
//
// For speeds of 1 to 499 the five bands do not overlap.
static i32 get_move_order(const army* current_army)
{
    if (current_army->armyType == eCreatureFirstAidTent
            || current_army->armyType == eCreatureAmmoCart)
        return -100000;
    if (current_army->get_spell_time(eSpellBlind) > 1
            || current_army->get_spell_time(eSpellStoneGaze) > 1)
        return -10000;
    if (current_army->Is(creatureDone)
            || current_army->IsIncapacitated())
        return current_army->GetSpeed() - 1000;
    if (current_army->Is(creatureWaiting) || gpCombatManager->is_in_second_phase())
        return -current_army->GetSpeed();
    return current_army->GetSpeed();
}

// Sort the living stacks other than arrow towers by key, highest first,
// then by slot. Within a run of equal keys, swap stacks so that the
// sides alternate, starting with the acting stack's side. The rank
// written back counts down to 1.
//
//   A acts, entries are side key/slot
//   sorted       A 7/0   A 7/1   B 7/2   B 5/0
//   alternated   A 7/0   B 7/2   A 7/1   B 5/0
//   rank           4       3       2       1
void combatManager::find_move_order(army_array* result)
{
    army_array list;
    i32 side;
    i32 i;
    army* current_army;
    i32 wantSide;
    i32 key;
    i32 j;

    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < numArmies[side]; i++) {
            current_army = &Armies[side][i];
            if (current_army->armyType == eCreatureArrowTower)
                continue;
            if (!current_army->Is(creatureDead)) {
                current_army->expected_move_order = get_move_order(current_army);
                list.push_back(current_army);
            }
        }
    }
    originalSort(list.begin(), list.end(), func_moves_before());
    wantSide = currArmyGroup;
    for (i = 0; i < list.size(); i++) {
        if (list[i]->group != wantSide) {
            key = list[i]->expected_move_order;
            j = i + 1;
            while (j < list.size() && list[j]->expected_move_order == key) {
                if (list[j]->group == wantSide) {
                    std::swap(list[i], list[j]);
                    break;
                }
                j++;
            }
        }
        wantSide = 1 - list[i]->group;
    }
    for (i = 0; i < list.size(); i++) {
        list[i]->expected_move_order = list.size() - i;
        if (result)
            result->push_back(list[i]);
    }
}

// Retail bug: In kills-only mode the AI adds the top creature's remaining
// health instead of the damage it has already taken. For a 10 HP creature
// with 2 HP left, 2 more damage scores no kill.
static i32 get_attack_value(const army* current_army, const army* enemy,
                           i32 enemy_hit_points, type_AI_combat_parameters& data)
{
    i32 damage;
    i32 currentHits;
    double combat_value;
    if (enemy_hit_points <= 0)
        return 0;
    currentHits = current_army->get_total_hit_points(data.simulated);
    damage = AI_get_attack_damage(*current_army, currentHits, *enemy, false, 0);
    if (damage > enemy_hit_points)
        damage = enemy_hit_points;
    combat_value = enemy->get_unit_combat_value(data.lowest_attack,
                                                   data.lowest_defense, false, NULL);
    if (data.kills_only) {
        damage += enemy_hit_points % enemy->sMonInfo.hitPoints;
        return (damage / enemy->sMonInfo.hitPoints) * combat_value;
    }
    return damage * combat_value / enemy->sMonInfo.hitPoints;
}

// Drawing the last retaliation can improve our allies' attacks.
// If two stacks already aiming here gain 6 and 3, and two others
// could switch targets for gains of 5 and 2, count 6 + 3 + 5 = 14.
i32 combatManager::get_attack_change(const army* current_army, const army* enemy, type_AI_combat_parameters& data)
{
    if (enemy->get_spell_time(eSpellStoneGaze) || enemy->retaliationCount == 0)
        return 0;
    if (enemy->retaliationCount > 1)
        return 0;
    i32 enemy_hit_points = enemy->get_total_hit_points(data.simulated);
    i32 ourHits = current_army->get_total_hit_points(data.simulated);
    i32 committed = 0;
    i32 bestOther = 0;
    i32 change;
    i32 i;
    const army* friendly;
    enemy_hit_points -= AI_get_attack_damage(*current_army, ourHits, *enemy, false, 0);
    if (enemy_hit_points <= 0)
        return 0;
    // Retail bug: this always takes the side whose turn it is. When the
    // computer thinks through the enemy's answer, it looks for helpers
    // among its own stacks.
    friendly = Armies[currControl];
    for (i = 0; i < numArmies[currControl]; i++, friendly++) {
        if (friendly->armyType == eCreatureArrowTower)
            continue;
        if (friendly->get_AI_possible_targets() & (1 << enemy->index)) {
            change = get_attack_value(friendly, enemy, enemy_hit_points, data);
            change -= friendly->get_AI_target_value();
            if (friendly->get_AI_target() == enemy && change > 0)
                committed += change;
            else if (change > bestOther)
                bestOther = change;
        }
    }
    return committed + bestOther;
}

bool combatManager::move_toward(const army* current_army, i32 target_hex, const i32* enemy_attacks, bool consider_waiting)
{
    i32 minimum_move;
    i32 limit;
    i32 step;
    i32 hex;
    i32 second_hex;
    i32 bestDanger;
    i32 start_danger;
    const pathCell* pathHex;
    bool committed;

    if (current_army->get_spell_time(eSpellBind) || !current_army->GetSpeed())
        return false;
    gpSearchArray->FindCombatPath(current_army, currControl, target_hex,
                                  InPlacementPhase, COMBAT_PATH_SEARCH_LIMIT);
    if (static_cast<i32>(gpSearchArray->get_path_steps()) <= 0)
        return false;
    giNextAction = COMBAT_ACTION_ARMY_MOVE;
    limit = current_army->GetSpeed();
    step = gpSearchArray->get_path_steps() - 1;
    hex = current_army->gridIndex;
    bestDanger = 0;
    start_danger = 0;
    giNextActionGridIndex = hex;
    if (InPlacementPhase)
        limit = step + 1;
    if (InPlacementPhase || in_second_phase)
        consider_waiting = false;
    if (gpGame->sSetup.difficulty < GAME_DIFFICULTY_HARD && !IsHuman[current_army->group])
        consider_waiting = false;
    if (enemy_attacks == NULL) {
        consider_waiting = false;
    } else {
        bestDanger = enemy_attacks[hex];
        if (current_army->Is(creatureDoubleWide)) {
            second_hex = hex + current_army->OffsetToFront();
            bestDanger = min(bestDanger, enemy_attacks[second_hex]);
        }
        start_danger = bestDanger;
    }

    committed = false;
    // result[] starts at the destination. With 8 steps to go and speed 3,
    // the first 2 moves leave exactly 2 more full turns of travel.
    //
    //    path index     7  6  5   4  3  2   1  0
    //    distance    @--1--2--3---4--5--6---7--8
    //                      ^  ^                goal
    //            keep pace |  | full move
    //
    // When committed to moving, compare danger on the optional steps.
    // If we can wait, compare from the first step and wait if the
    // best stop falls short of the last hex tried.
    //
    // Higher is safer. A wide stack uses the worse of its two hexes.
    // At bestDanger = -8, [-3][-8] wins the tie by going farther,
    // but [-3][-9] loses.
    minimum_move = (step / limit) * limit;
    for (; step >= 0 && limit > 0; --step, --limit) {
        hex = current_army->GetAdjacentCellIndex(
                hex, gpSearchArray->get_combat_step(step));
        if (!ValidHex(hex))
            break;
        pathHex = gpSearchArray->get_hex(hex);
        if (pathHex->flight_cost != 0)
            continue;

        second_hex = current_army->Is(creatureDoubleWide)
            ? hex + current_army->OffsetToFront() : hex;
        const bool compareDanger = (step + 1 <= minimum_move && committed) || consider_waiting;
        const bool safeEnough = !compareDanger || enemy_attacks == NULL
            || (enemy_attacks[hex] >= bestDanger && enemy_attacks[second_hex] >= bestDanger);
            // Retail bug: only the rear hex is tested. In the tactics phase the
            // front of a wide stack can end one hex beyond the line.
        if (safeEnough
            && (!InPlacementPhase || !is_outside_placement_boundry(current_army->group, hex))) {
            giNextActionGridIndex = hex;
            committed = true;
            if (enemy_attacks != NULL) {
                bestDanger = enemy_attacks[hex];
                if (current_army->Is(creatureDoubleWide))
                    bestDanger = min(bestDanger, enemy_attacks[second_hex]);
            }
        }

        // A moat ends the walk even if we preferred an earlier stop.
        if (!current_army->Is(creatureFlyingArmy)
            && (gpSearchArray->is_moat(static_cast<i16>(hex))
                || gpSearchArray->is_moat(static_cast<i16>(second_hex))))
            break;
    }

    if (consider_waiting && giNextActionGridIndex != hex
            && bestDanger >= start_danger)
        giNextAction = COMBAT_ACTION_ARMY_WAIT;
    if (giNextActionGridIndex == current_army->gridIndex) {
        if (consider_waiting)
            giNextAction = COMBAT_ACTION_ARMY_WAIT;
        else
            giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
    }
    if (giNextAction == COMBAT_ACTION_ARMY_MOVE) {
        DEBUG_TRACE(("%s moving to hex %d", current_army->GetName(),
                     giNextActionGridIndex));
    }
    return true;
}

bool combatManager::can_cast_spells(ECombatSide side, bool hero_spell) const
{
    if (!hero_spell && !Era::creatureMayCast(*this))
        return false;
    if (!hero_spell && m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return false;
    if (OnAntiMagicGarrison)
        return false;
    if (hero_spell) {
        if (Heroes[side] == NULL
                || !Heroes[side]->IsWieldingArtifact(eArtifactSpellbook))
            return false;
    }
    if (Heroes[COMBAT_ATTACKER] != NULL
        && Heroes[COMBAT_ATTACKER]->IsWieldingArtifact(eArtifactOrbOfInhibition))
        return false;
    if (Heroes[COMBAT_DEFENDER] != NULL
        && Heroes[COMBAT_DEFENDER]->IsWieldingArtifact(eArtifactOrbOfInhibition))
        return false;
    return true;
}

i32 combatManager::get_area_effect(ECombatSide side, const army* our_army, i32 marked_enemies, const type_AI_combat_parameters& estimate) const
{
    const army* enemy;
    i32 i;
    i32 result = 0;
    SpellID spell;
    hero* castingHero;
    i32 damage;
    i32 worst_damage;
    TSkillMastery mastery;
    enemy = Armies[side];
    for (i = 0; i < numArmies[side]; i++, enemy++) {
        if ((marked_enemies & (1 << enemy->index)) == 0)
            continue;
        if (enemy->Is(creatureFireballAttack) && enemy->can_shoot(NULL))
            result += enemy->get_average_damage(*our_army, true, enemy->numTroops,
                                               true, 0);
        if (enemy->Is(creatureHasExtendedAttack))
            result += enemy->get_average_damage(*our_army, false, enemy->numTroops,
                                               true, 0);
    }
    if (can_cast_spells(side, true)) {
        const ECombatSide other = opposite_combat_side(side);
        castingHero = Heroes[side];
        worst_damage = 0;
        for (spell = eSpellFirstCombatSpell; spell < kNumSpells;
             spell = SpellID(spell + 1)) {
            if (!castingHero->SpellIsAvailable(spell))
                continue;
            if (spell != eSpellFrostRing && spell != eSpellSpontaneousCombustion
                    && spell != eSpellFireblast
                    && spell != eSpellMeteorShower)
                continue;
            mastery = castingHero->get_spell_level(spell, m_magicTerrain);
            if (castingHero->GetManaCost(spell, ArmyGroups[other],
                                          m_magicTerrain)
                    <= castingHero->mana) {
                damage = ComputeSpellDamage(spell, iSideSpellPower[side],
                                            mastery, castingHero,
                                            Heroes[other], our_army,
                                            EstimateDamage);
                damage = static_cast<i32>(static_cast<float>(damage)
                    * SpellCastWorkChance(spell, side, our_army, false, true, eCasterHero));
                if (damage > worst_damage)
                    worst_damage = damage;
            }
        }
        result += worst_damage;
    }
    if (result > 0)
        result = our_army->get_loss_combat_value(estimate.lowest_attack,
                                                 estimate.lowest_defense,
                                                 our_army->can_shoot(NULL), result, false);
    return result;
}

static i32 get_enemy_attack_limit(const army* our_army,
                                const type_AI_combat_parameters& estimate)
{
    i32 hitPoints = our_army->get_total_hit_points(estimate.simulated);
    return -our_army->get_loss_combat_value(
        estimate.lowest_attack, estimate.lowest_defense,
        our_army->can_shoot(NULL), hitPoints, false);
}

void combatManager::mark_friendly_armies(const army* our_army, i32* enemy_attacks, i32 marked_enemies, const type_AI_combat_parameters& estimate) const
{
    const army* friendly;
    i32 i;
    i32 hex;
    i32 meleeValue;
    i32 area_effect = get_area_effect(estimate.get_enemy_group(), our_army,
                                      marked_enemies, estimate);
    i32 limit_value;
    u8 overlap_hex[COMBAT_GRID_CELLS];
    memset(overlap_hex, 0, COMBAT_GRID_CELLS);
    limit_value = get_enemy_attack_limit(our_army, estimate);
    friendly = Armies[estimate.get_group()];
    for (i = 0; i < numArmies[estimate.get_group()]; i++, friendly++) {
        if (friendly->Is(creatureDead))
            continue;
        if (friendly->armyType == eCreatureArrowTower)
            continue;
        if (friendly == our_army)
            continue;
        if (friendly->Is(creatureHasExtendedAttack)) {
            meleeValue = friendly->get_average_damage(*our_army, false,
                                                      friendly->numTroops,
                                                      true, 0);
            meleeValue = our_army->get_loss_combat_value(
                    estimate.lowest_attack, estimate.lowest_defense,
                    our_army->can_shoot(NULL), meleeValue, false);
        } else {
            meleeValue = 0;
        }
        if (area_effect == 0 && meleeValue == 0)
            continue;
        for (i32 index = friendly->attack_direction_count(); index-- > 0; ) {
            const ECombatDirection direction = ECombatDirection(index);
            hex = friendly->get_adjacent_hex(direction);
            if (!combatManager::ValidHex(hex))
                continue;
            if (area_effect != 0) {
                if (overlap_hex[hex]) {
                    enemy_attacks[hex]--;
                } else {
                    overlap_hex[hex] = 1;
                    enemy_attacks[hex] -= area_effect;
                }
                if (enemy_attacks[hex] < limit_value)
                    enemy_attacks[hex] = limit_value;
            }
            if (!friendly->Is(creatureHasExtendedAttack))
                continue;
            hex = friendly->GetAdjacentCellIndex(hex, direction);
            if (!combatManager::ValidHex(hex))
                continue;
            enemy_attacks[hex] -= meleeValue;
            if (enemy_attacks[hex] < limit_value)
                enemy_attacks[hex] = limit_value;
        }
    }
}

static void find_attack_hexes(const army* our_army, i32 target_hex,
                              ECombatDirection start, i32 stop, i32 limit_cost,
                              const searchArray* search_array, std::vector<i32>& result)
{
    const pathCell* cell;
    i32 hex;
    for (ECombatDirection direction = start; direction < stop;
         direction = ECombatDirection(direction + 1)) {
        hex = our_army->get_adjacent_hex(target_hex, direction);
        if (combatManager::ValidHex(hex)) {
            cell = search_array->get_hex(hex);
            if (cell->visited && cell->cost <= limit_cost)
                result.push_back(hex);
        }
    }
}

// Search around our stack. A wide attacker can also reach us with its
// front hex, so check the extra half-ring on the side it attacks from.
static void find_attack_hexes(const army* our_army, const army* enemy, const searchArray* search_array, std::vector<i32>& result)
{
    result.clear();
    find_attack_hexes(our_army, our_army->gridIndex, COMBAT_DIRECTION_NORTHEAST,
                      our_army->attack_direction_count(), enemy->GetSpeed(), search_array, result);
    if (enemy->Is(creatureDoubleWide)) {
        i32 secondHex = our_army->gridIndex - enemy->OffsetToFront();
        if (enemy->facing == FACING_LEFT)
            find_attack_hexes(our_army, secondHex, COMBAT_DIRECTION_NORTHEAST,
                              COMBAT_DIRECTION_SOUTHWEST, enemy->GetSpeed(), search_array, result);
        else
            find_attack_hexes(our_army, secondHex, COMBAT_DIRECTION_SOUTHWEST,
                              COMBAT_DIRECTION_COUNT, enemy->GetSpeed(), search_array, result);
    }
}

// Count each threatened hex once per ally that could be attacked.
// The first ally costs the full attack value, each extra ally one point.
// Reset marked for each ally and keep overlap_hex across the whole scan.
void combatManager::mark_multiheaded_enemy(const army* our_army, const army* enemy, i32* enemy_attacks, i32 limit_value, searchArray* search_array, const type_AI_combat_parameters& estimate) const
{
    const army* allied_army = Armies[estimate.get_group()];
    i32 value = -estimate.get_simple_attack_effect(*enemy, *our_army, false, 0);
    u8 overlap_hex[COMBAT_GRID_CELLS];
    u8 marked[COMBAT_GRID_CELLS];
    std::vector<i32> attack_hexes;
    i32 i;
    i32 j;
    i32 hex;
    i32 target;
    i32 directions;
    memset(overlap_hex, 0, COMBAT_GRID_CELLS);
    for (i = numArmies[estimate.get_group()]; i-- > 0; allied_army++) {
        if (allied_army->Is(creatureDead) || allied_army == our_army
                || allied_army->armyType == eCreatureArrowTower)
            continue;
        if (estimate.simulated && allied_army->get_total_hit_points(true) == 0)
            continue;
        if (!cell[allied_army->gridIndex].bValidMove
                || search_array->get_hex(allied_army->gridIndex)->cost
                       > enemy->GetSpeed())
            continue;
        memset(marked, 0, COMBAT_GRID_CELLS);
        find_attack_hexes(allied_army, enemy, search_array, attack_hexes);
        for (j = attack_hexes.size(); j-- > 0; ) {
            hex = attack_hexes[j];
            directions = enemy->get_multi_head_directions(
                    hex, allied_army, allied_army->gridIndex);
            for (i32 index = enemy->attack_direction_count(); index-- > 0; ) {
                const ECombatDirection direction = ECombatDirection(index);
                if ((directions & (1 << direction)) == 0)
                    continue;
                target = enemy->get_adjacent_hex(hex, direction);
                if (!ValidHex(target))
                    continue;
                if (marked[target])
                    continue;
                if (overlap_hex[target])
                    enemy_attacks[target]--;
                else
                    enemy_attacks[target] += value;
                if (enemy_attacks[target] < limit_value)
                    enemy_attacks[target] = limit_value;
                marked[target] = 1;
                overlap_hex[target] = 1;
            }
        }
    }
}

void combatManager::mark_enemy_attacks(const army* our_army, i32* enemy_attacks, i32& dangerous_enemies, const type_AI_combat_parameters& estimate) const
{
    const ECombatSide our_group = estimate.get_group();
    const ECombatSide enemy_group = estimate.get_enemy_group();
    const army* enemy;
    const army* friendly;
    const pathCell* pathHex;
    i32 value;
    i32 i;
    i32 j;
    i32 limit_value = get_enemy_attack_limit(our_army, estimate);
    ECombatDirection direction;
    i32 adjacent;
    enemy = Armies[enemy_group];
    dangerous_enemies = 0;
    for (i = 0; i < numArmies[enemy_group]; i++, enemy++) {
        if (enemy->cannot_attack())
            continue;
        if (enemy->armyType == eCreatureArrowTower)
            continue;
        if (enemy->can_shoot(NULL)) {
            dangerous_enemies |= 1 << enemy->index;
            continue;
        }
        // A speed-3 enemy can hit X from 3. If X is empty, the search
        // must take one more step to mark it as threatened.
        //
        //    enemy -- 1 -- 2 -- 3 -- X
        gpSearchArray->SeedCombatPosition(enemy, enemy_group,
                                          enemy->GetSpeed() + 1, false,
                                          enemy->GetSpeed() + 1);
        friendly = Armies[our_group];
        for (j = 0; j < numArmies[our_group]; j++, friendly++) {
            if (friendly->Is(creatureDead))
                continue;
            if (friendly->armyType == eCreatureArrowTower)
                continue;
            pathHex = gpSearchArray->get_hex(friendly->gridIndex);
            if (cell[friendly->gridIndex].bValidMove
                    && pathHex->cost <= enemy->GetSpeed())
                break;
        }
        if (j < numArmies[our_group]) {
            dangerous_enemies |= 1 << enemy->index;
            // Retail bug: when the computer fights for a human player, it
            // never sees the danger of standing next to a stack that
            // strikes all around.
            if (enemy->Is(creatureMultiHeaded)
                    && gpGame->sSetup.difficulty >= GAME_DIFFICULTY_HARD
                    && !IsHuman[our_group])
                mark_multiheaded_enemy(our_army, enemy, enemy_attacks,
                                       limit_value, gpSearchArray, estimate);
            continue;
        }
        value = -estimate.get_simple_attack_effect(*enemy, *our_army, false, 0);
        if (value >= 0)
            continue;
        for (j = 0; j < COMBAT_GRID_CELLS; j++) {
            pathHex = gpSearchArray->get_hex(j);
            if (pathHex->visited) {
                enemy_attacks[j] += value;
                if (enemy_attacks[j] < limit_value)
                    enemy_attacks[j] = limit_value;
            }
        }
        if (enemy->Is(creatureDoubleWide)) {
            if (enemy->facing == FACING_LEFT)
                direction = COMBAT_DIRECTION_WEST;
            else
                direction = COMBAT_DIRECTION_EAST;
            for (j = 0; j < COMBAT_GRID_CELLS; j++) {
                pathHex = gpSearchArray->get_hex(j);
                if (!pathHex->visited
                        || gpSearchArray->is_moat(static_cast<i16>(j)))
                    continue;
                adjacent = gAdjacentIndex[j][direction];
                if (!ValidHex(adjacent))
                    continue;
                pathHex = gpSearchArray->get_hex(adjacent);
                if (pathHex->visited)
                    continue;
                enemy_attacks[adjacent] += value;
                if (enemy_attacks[adjacent] < limit_value)
                    enemy_attacks[adjacent] = limit_value;
            }
        }
    }
}

// Count every exposed side of the shooter, even if we cannot reach it.
// Prefer a short trip, then cover as many sides as possible. On a tie
// stand farther forward in the direction the shooter faces.

bool combatManager::choose_defense_hex(const army* current_army, const army* client, i32& best_hex, i32& open_hexes, const searchArray* search_array)
{
    const pathCell* path;
    i32 hex;
    i32 travelTime;
    i32 hexesCovered;
    i32 best_travel_time;
    i32 best_hexes_covered;
    army* occupant;

    open_hexes = 0;
    best_hex = INVALID_HEX_INDEX;
    const i32 count = client->attack_direction_count();
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST; direction < count;
         direction = ECombatDirection(direction + 1)) {
        hex = client->get_adjacent_hex(direction);
        if (!combatManager::ValidHex(hex))
            continue;
        occupant = cell[hex].get_army();
        if (occupant != NULL && occupant != current_army)
            continue;
        open_hexes++;
        path = search_array->get_hex(hex);
        if (!path->visited)
            continue;
        travelTime = InPlacementPhase ? 1 : search_array->get_travel_time(current_army, hex);
        const bool coversSecondHex = current_army->Is(creatureDoubleWide)
            && client->is_adjacent(hex + current_army->OffsetToFront());
        hexesCovered = coversSecondHex ? 2 : 1;
        if (best_hex >= 0) {
            if (travelTime > best_travel_time)
                continue;
            if (travelTime == best_travel_time && hexesCovered < best_hexes_covered)
                continue;
            if (travelTime == best_travel_time && hexesCovered == best_hexes_covered) {
                const bool fartherBack = client->facing == FACING_RIGHT
                    ? cell[hex].refX < cell[best_hex].refX
                    : cell[hex].refX > cell[best_hex].refX;
                if (fartherBack)
                    continue;
            }
        }
        best_hex = hex;
        best_travel_time = travelTime;
        best_hexes_covered = hexesCovered;
    }
    return best_hex >= 0;
}

// Retail bug: The decision to stay put uses the last hex tested, even
// if an earlier shooter won. Movement uses the winning hex.
bool combatManager::attempt_shooter_defense(const army* current_army, const searchArray* search_array, const type_AI_combat_parameters& estimate)
{
    const army* our_army = Armies[currControl];
    const army* bestClient = NULL;
    i32 open_hexes = 0;
    i32 value = 0;
    i32 i;
    i32 hex;
    i32 time;
    i32 bestTime = 0;
    i32 best_hex = INVALID_HEX_INDEX;
    i32 best_value = 0;
    for (i = 0; i < numArmies[currControl]; i++, our_army++) {
        if (our_army->Is(creatureDead))
            continue;
        if (our_army->armyType == eCreatureArrowTower)
            continue;
        if (our_army->armyType == eCreatureCatapult && !Era::fieldCatapult(our_army))
            continue;
        if (!our_army->can_shoot(NULL)
            || our_army->Is(creatureNoMeleePenalty))
            continue;
        if (!choose_defense_hex(current_army, our_army, hex, open_hexes,
                                search_array))
            continue;
        if (InPlacementPhase)
            time = 1;
        else
            time = search_array->get_travel_time(current_army, hex);
        value = our_army->get_total_combat_value(estimate.lowest_attack,
                                                 estimate.lowest_defense);
        if (open_hexes > 1)
            value /= open_hexes;
        if (bestClient != NULL) {
            if (time > bestTime)
                continue;
            if (time == bestTime && best_value > value)
                continue;
        }
        bestClient = our_army;
        bestTime = time;
        best_value = value;
        best_hex = hex;
    }
    if (bestClient == NULL)
        return false;
    if (hex == current_army->gridIndex) {
        giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
        return true;
    }
    move_toward(current_army, best_hex, NULL, false);
    return true;
}

bool combatManager::choose_to_run(const army* our_army, const i32* enemy_attacks, const searchArray* search_array)
{
    if (gpGame->sSetup.difficulty < GAME_DIFFICULTY_HARD
        && !IsHuman[our_army->group])
        return false;

    i32 worst_danger;
    i32 hex;
    const pathCell* pathHex;
    i32 best_distance;
    i32 danger;
    i32 bestHex;
    worst_danger = enemy_attacks[our_army->gridIndex];
    if (our_army->Is(creatureDoubleWide))
        worst_danger = min(worst_danger,
                           enemy_attacks[our_army->get_second_grid_index()]);

    if (worst_danger >= 0)
        return false;
    if (our_army->IsIncapacitated() || our_army->get_spell_time(eSpellBind))
        return false;

    best_distance = 0;
    bestHex = INVALID_HEX_INDEX;
    for (hex = 0; hex < COMBAT_GRID_CELLS; ++hex) {
        pathHex = search_array->get_hex(hex);
        if (!pathHex->visited || pathHex->flight_cost > 0
            || pathHex->cost > our_army->GetSpeed())
            continue;

        danger = enemy_attacks[hex];
        if (our_army->Is(creatureDoubleWide))
            danger = min(danger,
                         enemy_attacks[hex + our_army->OffsetToFront()]);
        if (danger < worst_danger)
            continue;
        if (danger == worst_danger && best_distance < pathHex->cost)
            continue;
        worst_danger = danger;
        best_distance = pathHex->cost;
        bestHex = hex;
    }

    if (bestHex < 0 || bestHex == our_army->gridIndex)
        return false;
    return move_toward(our_army, bestHex, enemy_attacks, false);
}

// Count shooters, the hero's best damage spell and any intact towers.
// The hero's spell is valued against the strength of the whole active army.
bool combatManager::has_ranged_advantage(type_AI_combat_parameters& data)
{
    const army* stack;
    i32 i;
    i32 combat_value = 0;
    i32 values[NUM_SIDES];
    i32 stack_value[NUM_SIDES];

    for (i32 sideIndex = 0; sideIndex < NUM_SIDES; ++sideIndex) {
        const ECombatSide side = ECombatSide(sideIndex);
        values[side] = 0;
        stack_value[side] = 0;
        stack = Armies[side];
        for (i = 0; i < numArmies[side]; i++, stack++) {
            if (stack->Is(creatureDead)
                    || stack->IsIncapacitated()
                    || stack->armyType == eCreatureArrowTower)
                continue;
            combat_value = stack->get_total_combat_value(
                data.lowest_attack, data.lowest_defense);
            stack_value[side] += combat_value;
            if (!stack->can_shoot(NULL))
                continue;
            values[side] += combat_value;
        }
        if (Heroes[side] != NULL && can_cast_spells(side, true)) {
            type_spellvalue spell_value(Heroes[side]);
            spell_value.set_stack_value(stack_value[side]);
            values[side] += spell_value.get_best_spell_value(SPELL_FLAG_AI_DAMAGE);
        }
    }

    if (fortificationLevel >= eFortificationCitadel) {
        i32 archers;
        i32 skill;
        combatTown->CalcNumLevelArchers(&archers, &skill);
        if (wallLevel[eWallSectionMainBuilding] > 0)
            values[COMBAT_DEFENDER] += akCreatureTypeTraits[eCreatureLightCrossbowman].AI_value
                                * archers;
        if (fortificationLevel == eFortificationCastle) {
            if (wallLevel[eWallSectionLowerTower] > 0)
                values[COMBAT_DEFENDER] +=
                    akCreatureTypeTraits[eCreatureLightCrossbowman].AI_value
                    * (archers + 1) / 2;
            if (wallLevel[eWallSectionUpperTower] > 0)
                values[COMBAT_DEFENDER] +=
                    akCreatureTypeTraits[eCreatureLightCrossbowman].AI_value
                    * (archers + 1) / 2;
        }
    }

    return values[data.get_group()] > values[data.get_enemy_group()];
}

// Only Master Genies and Ogre Magi reach this switch. If an alternative
// scores above zero, only help allies worth at least as much as the caster.
// With any nonzero alternative, there is a 30% chance to skip the search.

bool combatManager::choose_creature_spell(const army* current_army, i32& best_value, type_AI_combat_parameters& estimate)
{
    const ECombatSide side = estimate.get_group();
    i32 i = numArmies[side];
    const army* target;
    i32 bestHex = INVALID_HEX_INDEX;
    i32 value;
    i32 our_value = current_army->get_total_combat_value(
            estimate.lowest_attack, estimate.lowest_defense);
    i32 targetValue;
    type_AI_spellcaster caster(this, estimate.get_group(), true);
    if (best_value != 0 && Random(1, 100) <= 30)
        return false;
    for (; i-- > 0; ) {
        target = &Armies[side][i];
        if (target == current_army || target->armyType == eCreatureArrowTower)
            continue;
        if (!current_army->can_cast_spell(target->gridIndex))
            continue;
        if (best_value > 0) {
            targetValue = target->get_total_combat_value(
                estimate.lowest_attack, estimate.lowest_defense);
            if (our_value > targetValue)
                continue;
        }
        switch (current_army->armyType) {
        case eCreatureCaliph:
            value = caster.get_caliph_value(target);
            break;
        case eCreatureOgreMage:
            value = caster.get_ogre_mage_value(target);
            break;
        default:
            return false;
        }
        if (value > 0 && value > best_value) {
            best_value = value;
            bestHex = target->gridIndex;
        }
    }
    if (bestHex < 0)
        return false;
    giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
    giNextActionGridIndex = bestHex;
    return true;
}

// Aim the Faerie Dragon's spell at the first visible hex with the
// highest positive score.
bool combatManager::choose_dragon_spell(
        const army* currentArmy, i32& bestValue,
        type_AI_combat_parameters& estimate)
{
    i32 bestHex = INVALID_HEX_INDEX;
    i32 value;
    i32 hex;
    type_AI_spellcaster caster(this, estimate.get_group(), true);
    for (hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        if (InInvisibleColumn(hex))
            continue;
        value = caster.get_dragon_value(
                hex, currentArmy->numTroops * FAERIE_DRAGON_SPELL_POWER,
                currentArmy->get_dragon_spell());
        if (value > 0 && (bestHex < 0 || value > bestValue)) {
            bestValue = value;
            bestHex = hex;
        }
    }
    if (bestHex < 0)
        return false;
    giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
    giNextActionGridIndex = bestHex;
    return true;
}

// A Pit Lord turns a fallen stack into Demons. Price the Demons that
// will appear. An Archangel restores the original creatures instead.
// Double the value if we are ahead and expect at most one round left.
bool combatManager::choose_resurrect_action(const army* current_army, i32& best_value, type_AI_combat_parameters& estimate)
{
    i32 i;
    const army* target;
    i32 hex;
    i32 best_target_hex = INVALID_HEX_INDEX;
    i32 value;
    if (!current_army->can_cast_resurrect())
        return false;
    army demon_army;
    if (current_army->armyType == eCreaturePitFoe)
        demon_army.initialize(eCreatureSingleHornedDemon, 1,
                             Heroes[estimate.get_group()],
                             estimate.get_group(), 0, 0);
    for (i = numArmies[estimate.get_group()]; i--; ) {
        target = &Armies[estimate.get_group()][i];
        if (target == current_army || target->armyType == eCreatureArrowTower)
            continue;
        hex = target->gridIndex;
        if (current_army->armyType == eCreaturePitFoe) {
            if (find_demonic_resurrection_target(
                    estimate.get_group(), hex) != target) {
                if (!target->Is(creatureDoubleWide))
                    continue;
                hex = target->get_second_grid_index();
                if (find_demonic_resurrection_target(
                        estimate.get_group(), hex) != target)
                    continue;
            }
            if (!target->Is(creatureDead))
                continue;
        } else {
            if (find_resurrection_target(
                    estimate.get_group(), hex, eCasterCreature) != target) {
                if (!target->Is(creatureDoubleWide))
                    continue;
                hex = target->get_second_grid_index();
                if (find_resurrection_target(
                        estimate.get_group(), hex, eCasterCreature) != target)
                    continue;
            }
        }
        value = current_army->get_resurrection_size(target);
        if (value == 0)
            continue;
        if (current_army->armyType == eCreaturePitFoe)
            value = static_cast<i32>(value
                * demon_army.get_unit_combat_value(estimate.lowest_attack,
                                                   estimate.lowest_defense,
                                                   false, NULL));
        else
            value = static_cast<i32>(value
                * target->get_unit_combat_value(estimate.lowest_attack,
                                                estimate.lowest_defense,
                                                target->can_shoot(NULL), NULL));
        if (estimate.awake_friendly_value > estimate.awake_enemy_value
                && estimate.rounds_left <= 1)
            value *= 2;
        if (value <= best_value)
            continue;
        best_value = value;
        best_target_hex = hex;
    }
    if (best_target_hex < 0)
        return false;
    giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
    giNextActionGridIndex = best_target_hex;
    return true;
}

bool combatManager::choose_spell_action(const army* current_army, i32& best_value, type_AI_combat_parameters& estimate)
{
    if (InPlacementPhase)
        return false;
    if (!can_cast_spells(estimate.get_group(), false))
        return false;
    if (current_army->sMonInfo.m_numSpells == 0)
        return false;
    switch (current_army->armyType) {
    case eCreatureArchangel:
    case eCreatureSupremeArchangel:
    case eCreaturePitFoe:
        return choose_resurrect_action(current_army, best_value, estimate);
    case eCreatureCaliph:
    case eCreatureOgreMage:
        return choose_creature_spell(current_army, best_value, estimate);
    case eCreatureSantaGremlin:
        if (!Era::plugins())
            return false;
        // They cast like a Faerie Dragon.
    case eCreatureFaerieDragon:
        return choose_dragon_spell(current_army, best_value, estimate);
    default:
        if (Era::givenSpell(*current_army) < 0)
            return false;
        type_AI_spellcaster caster(this, estimate.get_group(), true);
        const i32 hex = caster.chooseGivenTarget(*current_army, best_value);
        if (hex < 0)
            return false;
        giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
        giNextActionGridIndex = hex;
        return true;
    }
}

// Keep the defenders inside while they have the ranged advantage.
// A breach only matters if the attackers can walk through it.
bool combatManager::should_stay_in_castle(type_AI_combat_parameters& estimate)
{
    static const TWallSection walls[5] = {
        eWallSectionUpperWall, eWallSectionMidUpperWall, eWallSectionGate,
        eWallSectionMidLowerWall, eWallSectionLowerWall
    };

    i32 i;
    TWallSection target;
    const army* ourArmy;
    if (!fortificationLevel)
        return false;
    if (estimate.get_group() != COMBAT_DEFENDER)
        return false;
    for (i = 0; i < sizeof(walls) / sizeof(walls[0]); i++) {
        target = walls[i];
        // Retail bug: A section number also indexes the eight targets.
        // Section 6 selects the lower tower with no blocked row. The
        // remaining four section numbers run past the target table. The
        // data behind it in the original program gives hex 12 for two of
        // them and hex 0 for the other two.
        i32 blockedHex;
        if (target == eWallSectionUpperWall)
            blockedHex = wallTargets[target].get_blocked_hex();
        else if (target == eWallSectionMidUpperWall || target == eWallSectionLowerWall)
            blockedHex = 12;
        else
            blockedHex = 0;
        if (!wallLevel[target] && !HexIsBlocked(blockedHex))
            return false;
    }
    if (!has_ranged_advantage(estimate))
        return false;
    ourArmy = &Armies[estimate.get_group()][0];
    for (i = 0; i < numArmies[estimate.get_group()]; i++, ourArmy++) {
        if (ourArmy->Is(creatureDead)
                || ourArmy->armyType == eCreatureArrowTower)
            continue;
        if (!combatManager::InCastle(ourArmy->gridIndex))
            return false;
    }
    return true;
}

// Retail bug: Fire Wall losses use the attack floor for defense too.
void combatManager::mark_firewalls(const army* current_army, i32* enemy_attacks, type_AI_combat_parameters& estimate)
{
    i32 hex;
    TObstacle* obstacle;
    i32 damage;
    for (hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        if ((cell[hex].attributes & hexcell::IS_FIREWALL) == 0)
            continue;
        obstacle = &GetObstacle(hex);
        damage = obstacle->damage;
        damage = ModifySpellDamage(damage, eSpellFireWall,
                                   Heroes[obstacle->owner],
                                   Heroes[estimate.get_group()],
                                   current_army, EstimateDamage);
        damage = current_army->get_loss_combat_value(
                estimate.lowest_attack, estimate.lowest_attack, false, damage,
                estimate.kills_only);
        enemy_attacks[hex] -= damage;
    }
}

// Retail bug: Moat losses use the attack floor for defense too.
void combatManager::mark_moats(const army* currentArmy, i32* enemyAttacks,
                           type_AI_combat_parameters& estimate)
{
    if (!bMoatOn)
        return;

    i32 row;
    for (row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
        i32 hex = moatCell[row];
        if (iDoorStatus != DOOR_UP && hex == COMBAT_HEX_GATE_MOAT)
            continue;
        i32 damage = g_moatDamage[combatTown->townType];
        damage = currentArmy->get_loss_combat_value(
                estimate.lowest_attack, estimate.lowest_attack, false,
                damage, estimate.kills_only);
        enemyAttacks[hex] -= damage;
    }

    if (moatIsWide) {
        for (row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
            i32 hex = moat2Cell[row];
            if (iDoorStatus != DOOR_UP && hex == COMBAT_HEX_OUTER_MOAT)
                continue;
            i32 damage = g_moatDamage[combatTown->townType];
            damage = currentArmy->get_loss_combat_value(
                    estimate.lowest_attack, estimate.lowest_attack, false,
                    damage, estimate.kills_only);
            enemyAttacks[hex] -= damage;
        }
    }
}

// Prefer active targets, then earlier strikes. Compare the candidate's
// full gain with the previous attack's gain per turn. Two turns out,
// a 70-point attack beats one worth 100 because we stored 100 / 2.
static bool preferMeleeTarget(const army& enemy, const type_AI_attack_hex_chooser& approach,
                              i32 gain, const army& best, i32 bestTime,
                              i32 bestGainPerTurn, i32 bestHex)
{
    const bool disabled = enemy.IsIncapacitated();
    if (disabled != best.IsIncapacitated())
        return !disabled;
    const i32 attackTime = approach.get_attack_time();
    if (bestTime != attackTime)
        return attackTime < bestTime;
    if (bestGainPerTurn != gain)
        return gain > bestGainPerTurn;
    if (best.residualDamage != enemy.residualDamage)
        return enemy.residualDamage > best.residualDamage;

    // On an exact tie the later target wins.
    return gpSearchArray->get_hex(bestHex)->cost
        >= gpSearchArray->get_hex(approach.get_best_hex())->cost;
}

// Map hazards and nearby attacks before choosing a target. If the
// attackers cannot find one, scan left from the wall on the mover's
// row for a reachable spot that keeps both hexes clear of the moat.
bool combatManager::choose_melee_target(const army* current_army, bool teleport, i32& action_value, type_AI_combat_parameters& estimate)
{
    i32 i;
    const ECombatSide our_group = estimate.get_group();
    const ECombatSide enemy_group = estimate.get_enemy_group();
    army* best_target = NULL;
    i32 best_value = 0;
    i32 best_time = 0;
    i32 bestHex = INVALID_HEX_INDEX;
    i32 best_hex_value = 0;
    i32 change;
    bool is_blocking_action;
    bool best_is_blocking_action = false;
    i32 budget = COMBAT_PATH_SEARCH_LIMIT;
    army* enemy;
    i32 enemy_attacks[COMBAT_GRID_CELLS];
    i32 marked_enemies = 0;
    bool staying_in_castle;
    i32 random_factor;
    memset(enemy_attacks, 0, sizeof(enemy_attacks));

    mark_firewalls(current_army, enemy_attacks, estimate);
    if (gpGame->iGameType >= GAME_TYPE_SOD)
        mark_moats(current_army, enemy_attacks, estimate);
    // From Normal on, the AI marks the hexes that melee enemies
    // still out of reach could attack; shooters and enemies already in
    // reach are only noted as dangerous.
    // Hard adds the risk of standing near allies and the benefit
    // of drawing a retaliation. A human side gets all three checks.
    if (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY || IsHuman[our_group])
        mark_enemy_attacks(current_army, enemy_attacks, marked_enemies,
                           estimate);
    if (gpGame->sSetup.difficulty >= GAME_DIFFICULTY_HARD || IsHuman[our_group])
        mark_friendly_armies(current_army, enemy_attacks, marked_enemies,
                             estimate);

    if (current_army->IsIncapacitated())
        budget = 0;
    if (teleport)
        gpSearchArray->mark_teleport(current_army, our_group);
    else
        gpSearchArray->SeedCombatPosition(current_army, our_group, budget,
                                          InPlacementPhase);
    staying_in_castle = should_stay_in_castle(estimate);

    for (i = 0; i < numArmies[enemy_group]; i++) {
        enemy = &Armies[enemy_group][i];
        if (enemy->Is(creatureDead) || enemy->armyType == eCreatureArrowTower)
            continue;
        if (estimate.simulated && enemy->get_total_hit_points(true) == 0)
            continue;
        if ((current_army->GetSpeed() == 0
             || current_army->spellInfluence[eSpellBind])
            && gpSearchArray->get_hex(enemy->gridIndex)->cost > 0)
            continue;
        // Retail bug: this asks where the enemy stands, not where the
        // attacker would stand. An enemy on the lowered bridge can be hit
        // from the gate without leaving the castle, but the defenders
        // ignore it.
        if (staying_in_castle && !combatManager::InCastle(enemy->gridIndex)
                && (!enemy->Is(creatureDoubleWide)
                    || !combatManager::InCastle(enemy->get_second_grid_index())))
            continue;

        change = 0;
        is_blocking_action = false;
        if (cell[enemy->gridIndex].bValidMove
                && (gpGame->sSetup.difficulty >= GAME_DIFFICULTY_HARD || IsHuman[our_group])
                && !current_army->cannot_attack()
                && !enemy->Is(creatureMultiHeaded)
                && gpSearchArray->get_hex(enemy->gridIndex)->cost
                       <= current_army->GetSpeed())
            change = get_attack_change(current_army, enemy, estimate);

        type_AI_attack_hex_chooser chooser(current_army, enemy, enemy_attacks,
                                           gpSearchArray, estimate);
        if (!chooser.find_attack_hex())
            continue;
        if (!current_army->cannot_attack()) {
            i32 distance = 0;
            // Only a charge made this turn earns the jousting bonus.
            if (chooser.get_attack_time() == AI_ATTACK_THIS_TURN)
                distance = gpSearchArray->get_hex(chooser.get_best_hex())->cost;
            change += estimate.get_simple_attack_effect(*(current_army), *(enemy), false, distance);
        }

        // The AI still tests only the two Harpies (0x421C0D). WoG adds
        // Darkness Dragons and rank abilities when the attack actually lands.
        if (chooser.get_hex_value() <= 0 || current_army->Is(creatureSummoned)
                || (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY && !IsHuman[our_group])) {
            change += chooser.get_hex_value();
        } else if (current_army->armyType == eCreatureHarpy || current_army->armyType == eCreatureHarpyHag) {
            if (change < chooser.get_hex_value()) {
                is_blocking_action = true;
                change = chooser.get_hex_value();
            }
        } else if (change < 0 && has_ranged_advantage(estimate)) {
            change = chooser.get_hex_value();
            is_blocking_action = true;
        } else {
            change += chooser.get_hex_value();
        }
        // Retail bug: a wide stack's danger is the worse of its two hexes,
        // but it is compared with the rear hex alone. If only the front hex
        // is dangerous, as in a Fire Wall, the target is dropped whenever
        // the attack as a whole scores below zero.
        if (change < 0
                && (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY || IsHuman[our_group])
                && chooser.get_hex_value() < enemy_attacks[chooser.get_best_hex()])
            continue;

        random_factor = CombatChoiceRandom(AI_MIN_ACTION_PERCENT, 100);
        change = change * random_factor / 100;
        if (best_target && !preferMeleeTarget(*enemy, chooser, change, *best_target,
                                              best_time, best_value, bestHex))
            continue;
        best_target = enemy;
        best_is_blocking_action = is_blocking_action;
        best_time = chooser.get_attack_time();
        bestHex = chooser.get_best_hex();
        best_hex_value = chooser.get_hex_value() * random_factor / (best_time * 100);
        best_value = change / best_time;
    }

    action_value = max(best_value, best_hex_value);
    if (teleport) {
        if (best_target == NULL || action_value < 0) {
            giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
        } else {
            giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
            giNextActionExtra = bestHex;
            giNextActionGridIndex = best_target->gridIndex;
        }
        return true;
    }
    if (!estimate.simulated && !InPlacementPhase
            && choose_spell_action(current_army, action_value, estimate))
        return true;
    if (best_is_blocking_action) {
        action_value = best_hex_value;
        if (bestHex == current_army->gridIndex)
            return false;
        move_toward(current_army, bestHex, enemy_attacks,
                    !estimate.simulated && best_time > AI_ATTACK_THIS_TURN);
        return true;
    }

    if (best_target == NULL && fortificationLevel > eFortificationNone
        && currControl == COMBAT_ATTACKER) {
        i32 row = combatManager::GridY(current_army->gridIndex);
        bestHex = combatManager::wallCell[row];
        while (bestHex > current_army->gridIndex) {
            if (gpSearchArray->get_hex(bestHex)->visited
                && !IsInMoat(bestHex, NULL)
                && (!current_army->Is(creatureDoubleWide)
                    || !IsInMoat(bestHex + current_army->OffsetToFront(), NULL)))
                break;
            bestHex--;
        }
        if (bestHex > current_army->gridIndex) {
            move_toward(current_army, bestHex, enemy_attacks, false);
            return true;
        }
        giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
        return true;
    }
    if (best_target == NULL
            || (best_value < 0 && best_value < best_hex_value
                && !current_army->Is(creatureSummoned)
                && (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY || IsHuman[our_group])
                && has_ranged_advantage(estimate))) {
        action_value = 0;
        if (!estimate.simulated
                && get_area_effect(enemy_group, current_army,
                                   marked_enemies,
                                   estimate) == 0
                && attempt_shooter_defense(current_army, gpSearchArray, estimate))
            return true;
        if (best_target == NULL)
            return !estimate.simulated && choose_to_run(current_army, enemy_attacks, gpSearchArray);
    }

    action_value = best_value;
    if (best_time > AI_ATTACK_THIS_TURN || InPlacementPhase) {
        if (bestHex == current_army->gridIndex)
            return false;
        move_toward(current_army, bestHex, enemy_attacks,
                    !estimate.simulated && best_time > AI_ATTACK_THIS_TURN);
        return true;
    }
    giNextActionExtra = bestHex;
    giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    giNextActionGridIndex = best_target->gridIndex;
    return true;
}

i32 combatManager::choose_melee_action(const army* current_army, bool teleport, bool simulated, ECombatSide side)
{
    type_AI_combat_parameters estimate(this, side);
    estimate.simulated = simulated;
    find_move_order(NULL);
    find_AI_targets(side, current_army, true, estimate, NULL);
    i32 action_value = 0;
    if (choose_melee_target(current_army, teleport, action_value, estimate))
        return action_value;
    if (!simulated && choose_spell_action(current_army, action_value, estimate))
        return action_value;
    if (in_second_phase
        || (gpGame->sSetup.difficulty < GAME_DIFFICULTY_HARD && !IsHuman[side]))
        giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
    else
        giNextAction = COMBAT_ACTION_ARMY_WAIT;
    return 0;
}

void combatManager::place_shooter(const army* current_army)
{
    i32 new_hex;
    i32 adjacent;
    i32 value;
    i32 best_hex;
    i32 best_open_hexes;
    army* other;
    const pathCell* pathHex;
    if (!current_army->GetSpeed() ||
        (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY && !IsHuman[currControl])) {
        giNextAction = COMBAT_ACTION_ARMY_WAIT;
        return;
    }
    best_hex = current_army->gridIndex;
    best_open_hexes = 100;
    gpSearchArray->SeedCombatPosition(current_army, currControl,
                                      COMBAT_PATH_SEARCH_LIMIT,
                                      InPlacementPhase);
    for (new_hex = 0; new_hex < COMBAT_GRID_CELLS; new_hex++) {
        if (!ValidHex(new_hex) || is_outside_placement_boundry(currControl, new_hex))
            continue;
        pathHex = gpSearchArray->get_hex(new_hex);
        if (!pathHex->visited)
            continue;
        value = 0;
        const i32 count = current_army->attack_direction_count();
        for (ECombatDirection dir = COMBAT_DIRECTION_NORTHEAST; dir < count;
             dir = ECombatDirection(dir + 1)) {
            adjacent = current_army->get_adjacent_hex(new_hex, dir);
            if (!ValidHex(adjacent))
                continue;
            other = cell[adjacent].get_army();
            if (other != NULL && other != current_army) {
                if (other->Is(creatureShootingArmy))
                    value = 1000;
                continue;
            }
            value++;
        }
        if (value > best_open_hexes)
            continue;
        if (value == best_open_hexes && new_hex != current_army->gridIndex)
            continue;
        best_hex = new_hex;
        best_open_hexes = value;
    }
    if (best_hex == current_army->gridIndex) {
        giNextAction = COMBAT_ACTION_ARMY_WAIT;
        return;
    }
    giNextAction = COMBAT_ACTION_ARMY_MOVE;
    giNextActionGridIndex = best_hex;
    DEBUG_TRACE(("%s moving to hex %d", current_army->GetName(), best_hex));
    return;
}

// Shooters and ballistas get a ranged turn. Flyers and walkers take
// the same melee path even though they have different action numbers.
//
// Never read. The combat manager
// supplies the active stack and side directly, so whichGroup is ignored.
//
// Never read.
// Each path assigns an action before using it.
void combatManager::DoCompAI(ECombatSide whichGroup)
{
    m_selectorArmy = NULL;
    TurnOffHighlighter(true);
    army* currentArmy = get_current_army();
    i32 action = 0;
    currentArmy->groupToAttack = NO_COMBAT_STACK;
    currentArmy->indexToAttack = NO_COMBAT_STACK;
    if (currentArmy->can_shoot(NULL)
            || currentArmy->armyType == eCreatureBallista)
        action = 1;
    else if (currentArmy->Is(creatureFlyingArmy))
        action = 2;
    else
        action = 3;
    giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
    if (action == 1) {
        if (InPlacementPhase)
            place_shooter(currentArmy);
        else
            choose_shooter_action(currentArmy, false, currControl);
    } else {
        choose_melee_action(currentArmy, false, false, currControl);
    }
}

// Look for a way to one hex of a berserk stack's target: where the stack
// would stand to strike it, and what the walk there costs.
static bool find_berserk_approach(const army* current_army, i32 hex,
                                  bool in_placement_phase, i32& stand_hex,
                                  i32& cost)
{
    if (!combatManager::ValidHex(hex) || combatManager::InInvisibleColumn(hex))
        return false;
    gpSearchArray->FindCombatPath(current_army, COMBAT_PATH_ANY_SIDE, hex, in_placement_phase,
                                  COMBAT_PATH_SEARCH_LIMIT);
    if (gpSearchArray->get_path_steps() == 0)
        return false;
    if (gpSearchArray->get_path_steps() == 1) {
        stand_hex = current_army->gridIndex;
        cost = 0;
    } else {
        // The path is listed from the target back: the step before it.
        stand_hex = gpSearchArray->get_step_cell(1)->x;
        cost = gpSearchArray->get_hex(stand_hex)->cost;
    }
    return true;
}

// HD+: strike the hex of the target that takes the shorter walk, so a
// two-hex stack that can be reached only at its other hex is attacked too.
// Equal walks cost a random draw. The turn is skipped when neither hex can
// be reached. The walk to the striking place alone decides whether the
// stack strikes this turn. The original walks to a place in the moat and
// strikes from it the next turn.
void combatManager::berserk_attack_nearer_hex(army* current_army, const army* target)
{
    current_army->groupToAttack = target->group;
    current_army->indexToAttack = target->index;
    i32 targetHex = INVALID_HEX_INDEX;
    i32 standHex = INVALID_HEX_INDEX;
    i32 cost = 0;
    i32 newStandHex = INVALID_HEX_INDEX;
    i32 newCost = 0;
    if (target->Is(creatureDoubleWide)) {
        const i32 secondHex = target->get_second_grid_index();
        if (find_berserk_approach(current_army, secondHex, InPlacementPhase, standHex, cost))
            targetHex = secondHex;
    }
    if (find_berserk_approach(current_army, target->gridIndex, InPlacementPhase,
                              newStandHex, newCost)
        && (targetHex == INVALID_HEX_INDEX || newCost < cost
            || (newCost == cost && Random(0, 1) == 1))) {
        targetHex = target->gridIndex;
        standHex = newStandHex;
        cost = newCost;
    }
    if (targetHex == INVALID_HEX_INDEX) {
        giNextAction = COMBAT_ACTION_SKIP_TURN;
        return;
    }
    if (standHex != current_army->gridIndex && cost > current_army->GetSpeed()) {
        current_army->groupToAttack = NO_COMBAT_STACK;
        current_army->indexToAttack = NO_COMBAT_STACK;
        move_toward(current_army, standHex, NULL, false);
        return;
    }
    giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    giNextActionExtra = standHex;
    giNextActionGridIndex = targetHex;
    if (target->group == current_army->group)
        PlayDoh[target->group] = true;
}

// Remember the exact stack for ValidAttack. A berserk army can strike
// an ally. If it can only approach this turn, forget the target.
void combatManager::berserk_attack(army* current_army, const army* target)
{
    if (gHDOptions.active && gHDOptions.hdPlus) {
        berserk_attack_nearer_hex(current_army, target);
        return;
    }
    current_army->groupToAttack = target->group;
    current_army->indexToAttack = target->index;
    i32 hex = target->gridIndex;
    if (InInvisibleColumn(hex) && target->Is(creatureDoubleWide))
        hex = target->get_second_grid_index();
    gpSearchArray->FindCombatPath(current_army, COMBAT_PATH_ANY_SIDE, hex, InPlacementPhase,
                                  COMBAT_PATH_SEARCH_LIMIT);
    // Retail bug: The path leads to the main hex only. If a wide target can
    // be reached only at its other hex, the berserk stack skips its turn.
    if (gpSearchArray->get_path_steps() == 0) {
        giNextAction = COMBAT_ACTION_SKIP_TURN;
        return;
    }
    if (gpSearchArray->get_path_steps() == 1) {
        giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
        giNextActionExtra = current_army->gridIndex;
        giNextActionGridIndex = target->gridIndex;
        if (target->group == current_army->group)
            PlayDoh[target->group] = 1;
        return;
    }
    i32 stepHex = gpSearchArray->get_step_cell(1)->x;
    if (gpSearchArray->get_hex(target->gridIndex)->cost
        > current_army->GetSpeed()) {
        current_army->groupToAttack = NO_COMBAT_STACK;
        current_army->indexToAttack = NO_COMBAT_STACK;
        move_toward(current_army, stepHex, NULL, false);
        return;
    }
    giNextActionExtra = stepHex;
    giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    giNextActionGridIndex = target->gridIndex;
    if (target->group == current_army->group)
        PlayDoh[target->group] = 1;
}

// Fire Shield reflects only the hit points the target could lose.
i32 combatManager::compute_fire_shield_damage(i32 damage, const army* attacker,
                                                const army* target, i32 target_hits,
                                                DamagePurpose purpose) const
{
    if (!target->get_spell_time(eSpellFireShield)
            && target->armyType != eCreatureEfreetSultan)
        return 0;
    if (attacker->Is(creatureImmuneToFireSpells))
        return 0;
    damage = min(damage, target_hits);
    i32 result = static_cast<i32>(damage * target->get_fire_shield_strength());
    hero* targetHero = attacker->get_controller();
    hero* castingHero = target->get_controller();
    result = ModifySpellDamage(result, eSpellFireShield, castingHero,
                               targetHero, attacker, purpose);
    return result;
}

// A shot or the second hit of a breath attack bypasses Fire Shield.
static void simulate_simple_attack(army* current_army, army* target,
                                   i32 distance, bool ranged,
                                   bool breath_attack)
{
    i32 damage;
    i32 hits;
    i32 burn;
    i32 targetHits;
    hits = current_army->get_total_hit_points(true);
    if (hits <= 0)
        return;
    damage = AI_get_attack_damage(*(current_army), hits, *(target), ranged, distance);
    if (!ranged && !breath_attack) {
        targetHits = target->get_total_hit_points(true);
        burn = gpCombatManager->compute_fire_shield_damage(
            damage, current_army, target, targetHits, combatManager::EstimateDamage);
        if (burn > 0) {
            burn += current_army->get_AI_expected_damage();
            current_army->set_AI_expected_damage(burn);
        }
    }
    damage += target->get_AI_expected_damage();
    target->set_AI_expected_damage(damage);
}

void combatManager::simulate_melee_attack(army* current_army, i32 hex,
                                          army* target, i32 enemy_hex,
                                          ECombatSide our_group)
{
    if (current_army->Is(creatureMultiHeaded)) {
        i32 directions = current_army->get_multi_head_directions(hex, target,
                                                                 enemy_hex);
        i32 hit = 0;
        i32 adjacent;
        for (i32 index = COMBAT_DIRECTION_WIDE_COUNT; index-- > 0; ) {
            const ECombatDirection direction = ECombatDirection(index);
            if (!(directions & (1 << direction)))
                continue;
            adjacent = current_army->get_adjacent_hex(hex, direction);
            if (!ValidHex(adjacent))
                continue;
            target = cell[adjacent].get_army();
            if (!target || (hit & (1 << target->index))
                    || target->group == our_group)
                continue;
            hit |= 1 << target->index;
            simulate_simple_attack(current_army, target, 0, false, false);
        }
        return;
    }

    simulate_simple_attack(current_army, target,
                           gpSearchArray->get_hex(hex)->cost, false, false);

    if (current_army->Is(creatureHasExtendedAttack)) {
        // Breath continues one hex in the same direction.
        //
        //    [attacker] -> [target] -> [behind]
        //
        // The extra hit can hurt a friend. A wide target covering both
        // hexes takes just one hit.
        const ECombatDirection direction = current_army->get_attack_direction(hex, target,
                                                                              enemy_hex);
        hex = current_army->get_adjacent_hex(hex, direction);
        hex = current_army->GetAdjacentCellIndex(hex, direction);
        if (!ValidHex(hex))
            return;
        army* behind = cell[hex].get_army();
        if (!behind || behind == target)
            return;
        simulate_simple_attack(current_army, behind, 0, false, true);
    }
}

void combatManager::simulate_melee_attack(army* current_army, army* target,
                                          ECombatSide our_group)
{
    i32 hex = giNextActionExtra;
    if (!ValidHex(hex))
        return;

    i32 hitPoints = target->get_total_hit_points(false);
    simulate_melee_attack(current_army, hex, target, target->gridIndex,
                          our_group);

    if (target->can_retaliate(*current_army)
        && (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY || IsHuman[our_group]))
        simulate_melee_attack(target, target->gridIndex, current_army, hex,
                              opposite_combat_side(our_group));

    if (current_army->Is(creatureTwoAttacks) && target->get_AI_expected_damage() < hitPoints)
        simulate_melee_attack(current_army, hex, target, target->gridIndex,
                              our_group);
}

i32 combatManager::simulate_actions(army_array& list, i32 i,
                                    ECombatSide our_group)
{
    army* currentArmy;
    bool shooting;
    type_AI_combat_parameters estimate(this, our_group);
    army* target;

    for (; i < list.size(); i++) {
        currentArmy = list[i];
        if (currentArmy->cannot_attack() || currentArmy->get_spell_time(eSpellBerserk))
            continue;
        if (currentArmy->armyType == eCreatureCatapult && !Era::fieldCatapult(currentArmy))
            continue;
        if (currentArmy->get_total_hit_points(true) == 0)
            continue;
        if (currentArmy->get_controlling_side() != our_group)
            return i;

        shooting = currentArmy->can_shoot(NULL);
        if (shooting) {
            choose_shooter_action(currentArmy, true, our_group);
            if (giNextAction != COMBAT_ACTION_ARMY_SHOOT_ATTACK)
                continue;
        } else {
            choose_melee_action(currentArmy, false, true, our_group);
            if (giNextAction != COMBAT_ACTION_ARMY_MELEE_ATTACK)
                continue;
        }

        if (!ValidHex(giNextActionGridIndex))
            continue;
        target = cell[giNextActionGridIndex].get_army();
        if (!target)
            continue;
        if (shooting) {
            simulate_simple_attack(currentArmy, target, 0, true, false);
        } else {
            simulate_melee_attack(currentArmy, target, our_group);
        }
    }
    return i;
}

void combatManager::simulate_combat(ECombatSide our_group, bool checking_surrender)
{
    i32 i;
    army_array list;
    i32 savedAction = giNextAction;
    i32 savedExtra = giNextActionExtra;
    i32 savedGridIndex = giNextActionGridIndex;
    i32 savedGridIndex2 = giNextActionGridIndex2;

    find_move_order(&list);
    for (i = 0; i < list.size(); i++)
        list[i]->set_AI_expected_damage(0);
    i = simulate_actions(list, 0, our_group);
    if (checking_surrender)
        simulate_actions(list, i, opposite_combat_side(our_group));

    giNextAction = savedAction;
    giNextActionExtra = savedExtra;
    giNextActionGridIndex = savedGridIndex;
    giNextActionGridIndex2 = savedGridIndex2;
}

// Clear each stack's target choices but keep damage already forecast
// for this simulation.
void combatManager::find_AI_targets(ECombatSide our_group, const army* current_army,
                                    bool melee_only,
                                    const type_AI_combat_parameters& data,
                                    searchArray* search_array)
{
    i32 i;
    i32 j;
    army* ours;
    const ECombatSide enemy_group = opposite_combat_side(our_group);
    army* theirs;
    i32 effect;
    bool shooter;
    i32 time;
    if (search_array == NULL)
        search_array = gpSearchArray;

    ours = Armies[our_group];
    for (i = 0; i < numArmies[our_group]; i++, ours++) {
        ours->clear_AI_values();
        if (ours->Is(creatureDead))
            continue;
        if (ours->Is(creatureSiegeWeapon)
            && ours->armyType != eCreatureBallista)
            continue;
        if (data.simulated && ours->get_total_hit_points(true) == 0)
            continue;
        if (ours->get_spell_time(eSpellStoneGaze) > 1
            || ours->get_spell_time(eSpellBlind) > 1
            || ours->get_spell_time(eSpellHypnotize)
            || ours->get_spell_time(eSpellBerserk))
            continue;
        if (ours != current_army) {
            shooter = ours->can_shoot(NULL);
            if (shooter && melee_only)
                continue;
            if (!shooter) {
                if (melee_only)
                    search_array->SeedCombatPosition(
                        ours, our_group, ours->GetSpeed(), InPlacementPhase);
                else
                    search_array->SeedCombatPosition(
                        ours, our_group, COMBAT_PATH_SEARCH_LIMIT,
                        InPlacementPhase);
            }

            theirs = Armies[enemy_group];
            for (j = 0; j < numArmies[enemy_group]; j++, theirs++) {
                if (theirs->armyType == eCreatureArrowTower)
                    continue;
                if (melee_only && theirs->expected_move_order >= ours->expected_move_order)
                    continue;
                if (!shooter && !cell[theirs->gridIndex].bValidMove)
                    continue;
                if (data.simulated && theirs->get_total_hit_points(true) == 0)
                    continue;

                if (shooter) {
                    time = 1;
                } else {
                    time = search_array->get_hex(theirs->gridIndex)->cost;
                    if (ours->GetSpeed() == 0 && time > 0)
                        continue;
                }
                if (time > ours->GetSpeed())
                    effect = data.get_simple_attack_effect(*ours, *theirs, shooter, 0);
                else
                    effect = data.get_simple_attack_effect(*ours, *theirs, shooter, time);
                ours->consider_attack(theirs, effect, time);
            }
        }
    }
}

bool combatManager::DoSpellAI()
{
    giNextAction = COMBAT_ACTION_NONE;
    if (bSpellsCast[currControl] || InPlacementPhase
        || get_current_army()->Is(creatureSiegeWeapon))
        return false;
    if (iPlayer[currControl] >= 0 && gpGame->IsHuman(iPlayer[currControl])) {
        // After Q a human player's hero casts nothing, nor in a quick
        // battle that the player can still fight again by hand (HD+). While
        // the rules run, their kinds of quick combat decide the latter.
        if (m_quickFinish || (m_replayOffered && IsQuickCombat() && !Era::plugins()))
            return false;
        const bool autoCast = (autoCombatOn || gbGoSolo) && gConfig.AutoSpells;
        if ((!autoCast && !IsQuickCombat()) || Era::castsNothing())
            return false;
    }
    if (!can_cast_spells(currControl, true))
        return false;

    type_AI_spellcaster spellcaster(this, currControl, false);
    if (spellcaster.cast_spell(AICheckRetreat()))
        return true;
    giNextAction = COMBAT_ACTION_NONE;
    return false;
}
