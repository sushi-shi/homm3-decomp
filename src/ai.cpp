#include "va.h"
#include "includes.h"

#include <algorithm>

#include "ai.h"

#include "ai_player.h"
#include "ai_spellvalue.h"
#include "ai_tactical.h"
#include "csprite.h"
#include "findpath.h"
#include "game.h"
#include "hero.h"
#include "misc.h"
#include "prefs.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"

// E:\gamedcs\ai.cpp:43
// The arrow tower's / ballista's target picker. `attack_skill` is a DEAD
// parameter in retail - nothing reads [ebp+0xc] - and the DC prototype
// names it, so it is transcribed rather than dropped. The scan runs
// TWICE with the identical body: the first pass prices each stack with
// the estimate's own kills_only, and when that pass leaves no candidate
// (or none worth a positive score) the whole walk repeats with kills_only
// forced to 0. Both passes keep the running best - the retry does not
// reset best_value or result - and both re-read numArmies[target_group]
// through the back edge.
// One value local and one scan index are shared by the two scans.
// Platform difference: Mac divides by the defender factor in both scans,
// where Windows multiplies (DC ai.cpp:61/89 calls __muld).
VA(0x0041e190, 0x2A8)
DC_ADDRESS(0x023450, 0x2fe)
MAC_ADDRESS(0x01f2b4, 0x3b0)  // order-map(DC ai.obj head) + anchor-callee find_AI_targets // MAC_ABSTRACTION_FROM(tokens1:faad412b5038,97.9873): IsIncapacitated now reads durations through get_spell_time; native Mac 0x1f38c expands spell slots 62/70/74.
int combatManager::ChooseBallistaTarget(int target_group, int attack_skill, int average_damage)
{
    long bestValue = 0;
    long result = -1;
    type_AI_combat_parameters estimate(this, 1 - target_group);
    double damage;
    long value;

    find_AI_targets(target_group, NULL, 0, &estimate, NULL);

    long i;
    { for (i = 0; i < numArmies[target_group]; i++) {
            army* currentArmy = &Armies[target_group][i];
            if (currentArmy->Is(creatureImmobilized))
                continue;
#ifdef HOMM3_TARGET_MAC
            value = static_cast<long>(
                average_damage / currentArmy->ComputeDefenderDamageReduction(1));
#else
            damage = average_damage;
            value = static_cast<long>(
                damage * currentArmy->ComputeDefenderDamageReduction(true));
#endif
            value = currentArmy->get_loss_combat_value(
                estimate.lowest_attack, estimate.lowest_defense, true, value,
                estimate.kills_only);
            if (currentArmy->cannot_attack() || !currentArmy->get_AI_target()
                    || currentArmy->get_AI_target_time() > 5)
                value /= 5;
            else
                value /= currentArmy->get_AI_target_time();
            if (value >= bestValue) {
                result = i;
                bestValue = value;
            }
        }
    }

    if (!estimate.kills_only || (result >= 0 && bestValue > 0))
        return result;

    { for (i = 0; i < numArmies[target_group]; i++) {
            army* currentArmy = &Armies[target_group][i];
            if (currentArmy->Is(creatureImmobilized))
                continue;
#ifdef HOMM3_TARGET_MAC
            value = static_cast<long>(
                average_damage / currentArmy->ComputeDefenderDamageReduction(1));
#else
            damage = average_damage;
            value = static_cast<long>(
                damage * currentArmy->ComputeDefenderDamageReduction(true));
#endif
            value = currentArmy->get_loss_combat_value(
                estimate.lowest_attack, estimate.lowest_defense, true, value, false);
            if (currentArmy->cannot_attack() || !currentArmy->get_AI_target()
                    || currentArmy->get_AI_target_time() > 5)
                value /= 5;
            else
                value /= currentArmy->get_AI_target_time();
            if (value >= bestValue) {
                result = i;
                bestValue = value;
            }
        }
    }
    return result;
}

VA(0x0041e440, 0x129)
DC_ADDRESS(0x023750, 0x14c)
MAC_ADDRESS(0x01f664, 0x210)
bool combatManager::failed_siege()
{
    DATA(0x0063abc0) static const TWallTargetId walls[4] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };

    army* currentArmy = Armies[currControl];
    if (fortificationLevel == eFortificationNone)
        return false;
    if (iDoorStatus != DOOR_UP)
        return false;
    if (currControl == 1)
        return false;

    { for (long i = 0; i < numArmies[currControl]; i++, currentArmy++) {
            if (currentArmy->Is(creatureImmobilized))
                continue;
            if (currentArmy->Is(creatureFlyingArmy | creatureCatapult))
                return false;
            if (currentArmy->can_shoot(NULL))
                return false;
        }
    }

    { for (long i = 0; i < 4; i++) {
            if (!get_wall_strength(walls[i]))
                return false;
        }
    }

    army* enemyArmy = Armies[1 - currControl];
    { for (long i = 0; i < numArmies[1 - currControl]; i++, enemyArmy++) {
            if (enemyArmy->Is(creatureImmobilized))
                continue;
            if (enemyArmy->armyType == eCreatureArrowTower)
                continue;
            if (!combatManager::InCastle(enemyArmy->gridIndex))
                return false;
        }
    }
    return true;
}

// E:\gamedcs\ai.cpp:162
// The whole retreat decision, and the DC local roster names four of its
// variables verbatim (surrender_cost, combat_value, iSideFV, artifact).
// Five gates, then a value model:
//   - a non-AI side is gated on the scenario difficulty, and difficulty 1
//     only retreats on a coin flip;
//   - either hero wielding artifact 0x7d (Shackles of War) forbids it, and
//     so does being the target of a defeat-hero victory condition;
//   - a retreating hero needs a Tavern to arrive in, so the owner's town
//     roster is censused for one; if the only such town IS the town under
//     siege and we are the defender, there is nowhere to go;
//   - a defender in a siege additionally needs a Stronghold's Escape
//     Tunnel (town type 6, SPECIAL_BUILDING_ID);
//   - failed_siege answers yes outright.
// The value model prices the hero's equipped and backpack artifacts at
// max(AI value, half the traits cost), refuses to retreat a poor and
// inexperienced hero, retreats unconditionally when no stack of ours is
// still standing, refuses when the treasury cannot cover the surrender
// price plus 2500, and finally compares our side's share of the total
// fight value against a difficulty- and experience-adjusted threshold.

// The whole body is DC's chain of early returns, every one sharing
// retail's single return-0 epilogue: the guards (ai.cpp:164..186), the
// RoE town tests (192..203, here the tavern census), failed_siege (208),
// the poor-hero test (239/240), the stack walk (256/259) and the gold
// test (264). Retail agrees (54/54 branches, 4/4 rets). Mac's census loop
// has no numTowns guard either: its entry test falls into the count
// test. Flattening the census tests gave retail's shared EBX zero for
// count/besiegedTownOnly/i (95.85 -> 97.04), dropping the numTowns > 0
// wrapper its loop guard `cmp eax, ebx; jle` (-> 98.49); flattening the
// value tests is byte-flat. An older thirteen-early-return body with
// seventeen epilogues scored 60.44.
// DC's combat_value (sp+0x18, shared with surrender_cost) is the per-side
// fight-value accumulator zeroed at line 275 and stored to iSideFV at 290;
// the artifact sum is an unnamed register local (r10), named here
// artifactsValue. The rename is byte-flat.

// DC calls IsActive (line 280) and Is (253) out of line here, but its Done
// test (line 285) reads the attribute word directly, with no Is call; that
// direct test gives retail's `test ecx, 0x4000000` (94.45 -> 95.24).
// Keep the artifact-value result ahead of the by-value max so its argument
// copy dies in that arm (folding the call into max, or DC's
// `value = max(call, cost / 2)`, measures 88.44).
// DC records iSideFV as int[2], not long[2]. Restoring that array is
// byte-flat. Native DC publics prove Is/IsActive return bool; the debug
// type records lower that bool to an unsigned-char primitive.
// DC line 248 is the whole stack walk header: it computes the army
// pointer before the count and has no row for the pointer increment, so
// the walk is a for loop whose initializers start with currentArmy. That
// order gives retail's lea before the numArmies load (95.24 -> 95.77);
// with remaining first the for loop is byte-flat with the old while.
// Residual (98.49%): the fight-value multiply keeps numTroops in ECX
// (`imul eax, ecx`) where retail reuses EAX from the inlined isActive
// test (`imul eax,[edi+0x64]`); and the final quotient homes its
// numerator float in a separate slot, reloading it after the denominator,
// where retail reloads it at once and shares one slot. DC line 324 is one
// statement, so the split `ratio = ...; ratio /= ...` (98.92) is not
// adopted. Byte-flat: swapped multiply or sum operands, an int value, an
// implicit numerator or denominator conversion, `*= 1.1`, positive
// isActive/artifact arms instead of continue, `m_armies[side] + i`;
// `threshold > ratio` 98.33. Earlier measurements: HasBuilding nesting
// get_building_mask() (not in DC) or a named __int64 per arm matched the
// multiply (96.01; DC lines 326/327 are single statements), a bool
// besiegedTownOnly, block-local surrenderCost/combatValue/fightValues,
// raw isActive fields, a named attribute word, `== 0` spelling and a
// braceless HasBuilding were byte-flat.
// 2026-11-28 ratio spellings (compile-m: one assembly over all 64 handle
// offsets, so TU state does not reach either residual): the quotient tested
// inline 97.99, `return ratio < threshold` 79.02, a double ratio 98.74, a
// long or float denominator local 98.49/98.25, a named float numerator
// 98.93 (two statements, unlike DC 324).
// Original ?AICheckRetreat@combatManager@@QAA_NXZ proves bool. Its sole
// value forwarding into AI spellcaster::cast_spell also has an original bool
// parameter; byte return instructions and lowered debug primitives do not
// establish an unsigned-char source interface.
// Focused ai/ai_tactical builds accept the coherent interface; refreshed
// target bindings are required for the renamed bodies before a new verdict.
VA(0x0041e570, 0x546)
DC_ADDRESS(0x02389c, 0x690)
MAC_ADDRESS(0x01f874, 0x7e4)  // order-map(DC ai.obj head) + anchor-callee failed_siege
bool combatManager::AICheckRetreat()
{
    // Native NB11 records these scalar/array declarations outside S_BLOCK32.
    // Keep their acquisitions at their original statements below.
    long surrenderCost;
    long combatValue;
    int fightValues[2];
    if (!Heroes[currControl])
        return false;
    if (!IsHuman[currControl]) {
        if (!gpGame->sSetup.difficulty)
            return false;
        if (gpGame->sSetup.difficulty == 1 && Random(1, 100) <= 50)
            return false;
    }
    if ((Heroes[0] && Heroes[0]->IsWieldingArtifact(eArtifactShacklesOfWar))
        || (Heroes[1] && Heroes[1]->IsWieldingArtifact(eArtifactShacklesOfWar)))
        return false;
    if (gpGame->sMapHeader.m_victoryCondition.Type == eVCDefeatHero
        && gpGame->sMapHeader.m_victoryCondition.HeroID
           == Heroes[currControl]->id)
        return false;
    long sideFV = currControl;
    long count = 0;
    unsigned char besiegedTownOnly = 0;
    playerData* player = &gpGame->player[Heroes[currControl]->playerOwner];
    long numTowns = player->numTowns;
    for (long i = 0; i < numTowns; i++) {
        town* currentTown = gpGame->getTown(player->towns[i]);
        if (currentTown->HasBuilding(TAVERN_ID, true)) {
            count++;
            if (combatTown == currentTown)
                besiegedTownOnly = 1;
        }
    }
    if (!count)
        return false;
    if (count == 1 && sideFV == 1 && besiegedTownOnly)
        return false;
    if (combatTown && sideFV == 1
        && (combatTown->townType != TOWN_STRONGHOLD
            || !combatTown->HasBuilding(SPECIAL_BUILDING_ID, true)))
        return false;
    if (failed_siege())
        return true;

    long artifactsValue = 0;
    type_artifact artifact;
    { for (long i = 0; i < kNumArtifactSlots + 1; i++) {
            artifact = Heroes[currControl]->get_artifact(TArtifactSlot(i));
            if (artifact.type == eArtifactNone)
                continue;
            long artifactValue = AI_get_value_of_artifact(
                artifact, iPlayer[currControl]);
            artifactsValue += max(
                artifactValue,
                static_cast<long>(
                    akArtifactTraits[artifact.type].m_cost / 2));
        }
    }
    { for (long i = 0; i < 64; i++) {
            artifact = Heroes[currControl]->get_backpack(i);
            if (artifact.type == eArtifactNone)
                continue;
            long artifactValue = AI_get_value_of_artifact(
                artifact, iPlayer[currControl]);
            artifactsValue += max(
                artifactValue,
                static_cast<long>(
                    akArtifactTraits[artifact.type].m_cost / 2));
        }
    }
    if (artifactsValue < 1000
        && Heroes[currControl]->experience < 2000)
        return false;
    surrenderCost = get_surrender_cost();
    simulate_combat(currControl, 1);

    army* currentArmy;
    long remaining;
    for (currentArmy = Armies[currControl],
         remaining = numArmies[currControl];
         remaining-- > 0; currentArmy++) {
        if (!currentArmy->Is(creatureImmobilized)
            && !currentArmy->Is(creatureSiegeWeapon)
            && currentArmy->get_total_hit_points(true) > 0)
            break;
    }
    if (remaining < 0)
        return true;
    if (player->resources[GOLD] < surrenderCost + 2500)
        return false;
    { for (long side = 0; side < 2; side++) {
            combatValue = 0;
            { for (long i = 0; i < 20; i++) {
                    army* sideArmy = &Armies[side][i];
                    if (!sideArmy->IsActive())
                        continue;
                    long value =
                        sideArmy->numTroops
                        * sideArmy->sMonInfo.baseFightValue;
                    if (!(sideArmy->sMonInfo.attributes & creatureDone))
                        value = static_cast<long>(value * 1.2);
                    combatValue += value;
                }
            }
            fightValues[side] = combatValue;
            if (combatTown && side == 1)
                fightValues[1] =
                    static_cast<long>(combatValue * 1.1);
        }
    }
    fightValues[1 - currControl] = static_cast<long>(
        fightValues[1 - currControl] * 1.1);

    // Mac 0+0x1fef4..0x1ff2c loads 0.16f and adds
    // 0.06f, 0.05f, or 0.04f in the selected arm.
    // VC6 also needs the third increment: 0.16f +
    // 0.04f rounds to retail 0x3e4ccccc in single
    // precision; the decimal 0.2f is 0x3e4ccccd.
    float threshold = 0.16f;
    if (artifactsValue > 10000)
        threshold += 0.06f;
    else if (artifactsValue > 5000)
        threshold += 0.05f;
    else if (artifactsValue > 0)
        threshold += 0.04f;
    threshold -= (4 - gpGame->sSetup.difficulty) * 0.015;
    float experienceBonus =
        Heroes[currControl]->experience / 200000;
    if (experienceBonus > 0.03)
        experienceBonus = 0.03f;
    threshold += experienceBonus;
    if (!currControl)
        threshold -= 0.06f;
    if (threshold > 0.16)
        threshold = 0.16f;
    float ratio =
        static_cast<float>(fightValues[currControl])
        / static_cast<float>(fightValues[0]
                             + fightValues[1]);
    if (ratio < threshold)
        return true;
    return false;
}

VA(0x0041eac0, 0xB8)
DC_ADDRESS(0x023f2c, 0xe0)
MAC_ADDRESS(0x020058, 0x128)
// Original DC public ?get_total_combat_value@combatManager@@QBAJJJJ_N@Z
// proves bool includeCripples; the three numeric parameters remain long.
long combatManager::get_total_combat_value(long side, long lowest_attack, long lowest_defense, bool include_cripples) const
{
    long total = 0;
    const army* currentArmy = Armies[side];
    for (long i = 0; i < numArmies[side]; i++, currentArmy++) {
        if (currentArmy->Is(creatureImmobilized) || currentArmy->armyType == eCreatureArrowTower)
            continue;
        if (!include_cripples && currentArmy->cannot_attack())
            continue;
        total += currentArmy->get_total_combat_value(lowest_attack, lowest_defense);
    }
    return total;
}

// DC ai.cpp:365 identifies this as a TU-local helper before the shooter
// chooser.
// THE TWO-HEX SKIP is a four-term conjunction and its polarity is the
// whole shape: an area effect is only DOUBLE-counted against a wide
// stack when the centre hex is neither of the stack's two hexes, so
// the body drops such a target and prices every other one.
VA(0x0041eda0, 0xFD)
DC_ADDRESS(0x02400c, 0xd8)
MAC_ADDRESS(0x020180, 0x114)
static long get_area_attack_value(const army& current_army, long hex, long our_group, type_AI_combat_parameters& data)
{
    std::vector<army*> targets;
    long total = 0;
    gpCombatManager->mark_area_effect(hex, 1, 1, targets);
    for (unsigned i = targets.size(); i-- != 0; ) {
        army* target = targets[i];
        if (current_army.Is(creatureUndead) && target->Is(creatureUndead)
                && target->gridIndex != hex
                && target->get_second_grid_index() != hex)
            continue;
        if (target->group == our_group)
            total -= data.get_simple_attack_effect(current_army, *(target), true, 0);
        else
            total += data.get_ranged_attack_value(current_army, *(target));
    }
    return total;
}

// The AI choice/effect helpers use their recorded reference interfaces.
VA(0x0041eb80, 0x220)
DC_ADDRESS(0x0240e4, 0x1b8)
MAC_ADDRESS(0x020318, 0x2ac)
long combatManager::choose_shooter_target(const army* current_army, type_AI_combat_parameters& data, long& best_value) const
{
    long bestTarget = -1;
    long hex;
    long ourGroup = data.get_group();
    long enemyGroup = data.get_enemy_group();
    unsigned char isAreaEffect = 0;
    const army* bestArmy = NULL;
    std::vector<army*> targets;

    if (current_army->armyType == eCreatureMagog
            || current_army->armyType == eCreatureLich
            || current_army->armyType == eCreaturePowerLich)
        isAreaEffect = 1;

    for (long i = 0; i < numArmies[enemyGroup]; i++) {
        const army* target = &Armies[enemyGroup][i];
        if (target->Is(creatureImmobilized) || target->armyType == eCreatureArrowTower)
            continue;
        if (data.simulated && target->get_total_hit_points(true) == 0)
            continue;

        hex = target->gridIndex;
        long value;
        if (isAreaEffect) {
            value = get_area_attack_value(*current_army, hex, ourGroup, data);
            if (target->Is(creatureDoubleWide)) {
                long secondValue = get_area_attack_value(
                    *current_army, target->get_second_grid_index(), ourGroup,
                    data);
                if (secondValue > value) {
                    hex = target->get_second_grid_index();
                    value = secondValue;
                }
            }
            if (value < 0)
                continue;
        } else {
            value = data.get_ranged_attack_value(*(current_army), *(target));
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
        bestTarget = hex;
    }
    return bestTarget;
}

VA(0x0041eea0, 0x1B9)
DC_ADDRESS(0x02429c, 0x28e)
MAC_ADDRESS(0x0205c4, 0x3cc)
bool combatManager::choose_cyclops_action(long best_value, long side, type_AI_combat_parameters& estimate)
{
    DATA(0x0063abd0) static const TWallTargetId walls[4] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };

    if (side == 1)
        return false;
    if (fortificationLevel == eFortificationNone)
        return false;

    long count = 0;
    { for (long i = 0; i < 4; i++) {
            if (get_wall_strength(walls[i]) > 0)
                count++;
        }
    }
    if (!count)
        return false;

    find_AI_targets(side, NULL, 0, &estimate, NULL);
    count = 0;
    { for (long i = 0; i < numArmies[side]; i++) {
            army* currentArmy = &Armies[side][i];
            if (!currentArmy->get_AI_target())
                count += currentArmy->get_total_combat_value(
                    estimate.lowest_attack, estimate.lowest_defense);
        }
    }

    // Retail +0xee multiplies by the double 3.0 at 0x63ac28, not 1.2.
    if (static_cast<double>(count) / estimate.friendly_combat_value
            <= static_cast<double>(best_value) * 3.0 / estimate.enemy_combat_value)
        return false;

    long weakest = 100;
    count = 0;
    { for (long i = 0; i < 4; i++) {
            long strength = get_wall_strength(walls[i]);
            if (strength <= 0 || strength > weakest)
                continue;
            if (strength < weakest)
                count = 0;
            count++;
            weakest = strength;
        }
    }

    long choice = SRandom(1, count);
    long target = 0;
    for (; target < 4; target++) {
        long strength = get_wall_strength(walls[target]);
        if (strength == weakest) {
            --choice;
            if (choice == 0)
                break;
        }
    }
    giNextAction = 9;
    giNextActionGridIndex = wallTargets[walls[target]].m_targetHex;
    giNextActionExtra = -1;
    return true;
}

VA(0x0041f060, 0xD1)
DC_ADDRESS(0x02452c, 0xd8)
MAC_ADDRESS(0x020990, 0x124)
// Original DC public ?choose_shooter_action@combatManager@@AAAXPBVarmy@@_NJ@Z.
void combatManager::choose_shooter_action(const army* current_army, bool simulated, long side)
{
    long bestValue = 0;
    type_AI_combat_parameters data(this, side);
    data.simulated = simulated;
    find_AI_targets(1 - side, NULL, 0, &data, NULL);
    long actionValue = choose_shooter_target(current_army, data, bestValue);
    if (!simulated && current_army->Is(creatureCatapult)
            && choose_cyclops_action(bestValue, side, data))
        return;
    if (actionValue < 0) {
        giNextAction = 3;
        return;
    }
    if (data.kills_only && !bestValue) {
        data.kills_only = false;
        actionValue = choose_shooter_target(current_army, data, bestValue);
    }
    giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    giNextActionGridIndex = actionValue;
}

// E:\gamedcs\ai.cpp:597 - combatManager::find_move_order's std::sort
// predicate. A DC roster row (func_moves_before::operator(), 0x28024,
// three parameters = this + two) proves it is an empty FUNCTOR class,
// not a free function: the retail sort call pushes a garbage 4-byte
// slot for the by-value temp - the same uninitialised-empty-class
// coalescing std::vector's allocator subobject shows - where a function
// pointer would have taken a reloc. Retail expands it in the sort helpers
// and also retains the ordinary body at 0x4235c0, defined in RVA order
// below. The expansion in _Insertion_sort at 0x4233c9 reads it as
//   x->expected_move_order > y->expected_move_order
//     || (x->expected_move_order == y->expected_move_order
//         && x->index < y->index)
// - descending on the move key, ascending on the stack index so equal
// keys stay in slot order.
struct func_moves_before {
    unsigned char operator()(const army* first, const army* second);
};

// E:\gamedcs\ai.cpp:610
// STATIC with a single call site, inlined (DC's row has no retail slot); a
// separate function so the five arms converge on one return. The `> 1` on
// the two disabled counters is the retail test.
DC_ADDRESS(0x024604, 0x90)
MAC_ADDRESS(0x020ab4, 0xe0)
static long get_move_order(const army* current_army)
{
    if (current_army->armyType == eCreatureFirstAidTent
            || current_army->armyType == eCreatureAmmoCart)
        return -100000;
    if (current_army->get_spell_time(eSpellBlind) > 1
            || current_army->get_spell_time(eSpellStone) > 1)
        return -10000;
    if (current_army->Is(creatureDone)
            || const_cast<army*>(current_army)->IsIncapacitated())
        return current_army->GetSpeed() - 1000;
    if (current_army->Is(creatureWaiting) || gpCombatManager->is_in_second_phase())
        return -current_army->GetSpeed();
    return current_army->GetSpeed();
}

VA(0x0041f140, 0x23F)
DC_ADDRESS(0x024694, 0x21e)
MAC_ADDRESS(0x020b94, 0x2b4)
void combatManager::find_move_order(std::vector<army*>* result)
{
    std::vector<army*> order;
    for (long side = 0; side < 2; side++) {
        for (long i = 0; i < numArmies[side]; i++) {
            army* currentArmy = &Armies[side][i];
            if (currentArmy->armyType == eCreatureArrowTower)
                continue;
            if (currentArmy->Is(creatureImmobilized))
                continue;
            currentArmy->expected_move_order = get_move_order(currentArmy);
            order.push_back(currentArmy);
        }
    }
    std::sort(order.begin(), order.end(), func_moves_before());
    long wantSide = currArmyGroup;
    for (unsigned i = 0; i < order.size(); i++) {
        if (order[i]->group != wantSide) {
            long key = order[i]->expected_move_order;
            for (unsigned j = i + 1; j < order.size(); j++) {
                if (order[j]->expected_move_order != key)
                    break;
                if (order[j]->group == wantSide) {
                    std::swap(order[i], order[j]);
                    break;
                }
            }
        }
        wantSide = 1 - order[i]->group;
    }
    for (unsigned k = 0; k < order.size(); k++) {
        order[k]->expected_move_order = order.size() - k;
        if (result)
            result->push_back(order[k]);
    }
}

// E:\gamedcs\ai.cpp:696, original get_attack_value.
// DC proves this ordinary file-static helper, its data reference,
// named double combat_value, and separate integer-return branches; inlined
// in get_attack_change below.
DC_ADDRESS(0x0248b4, 0x180)
MAC_ADDRESS(0x020e48, 0x14c)
static long get_attack_value(const army* current_army, const army* enemy,
                           long enemy_hit_points, type_AI_combat_parameters& data)
{
    if (enemy_hit_points <= 0)
        return 0;
    long currentHits = current_army->get_total_hit_points(data.simulated);
    long damage = AI_get_attack_damage(*current_army, currentHits, *enemy, false, 0);
    if (damage > enemy_hit_points)
        damage = enemy_hit_points;
    double combatValue = enemy->get_unit_combat_value(data.lowest_attack,
                                                   data.lowest_defense, false, NULL);
    if (data.kills_only) {
        return ((enemy_hit_points % enemy->sMonInfo.hitPoints + damage)
                / enemy->sMonInfo.hitPoints) * combatValue;
    }
    return damage * combatValue / enemy->sMonInfo.hitPoints;
}

VA(0x0041f3b0, 0x1C2)
DC_ADDRESS(0x024a34, 0x12e)
MAC_ADDRESS(0x020f94, 0x15c)
long combatManager::get_attack_change(const army* current_army, const army* enemy, type_AI_combat_parameters& data)
{
    if (enemy->get_spell_time(eSpellStone) || enemy->retaliationCount == 0)
        return 0;
    if (enemy->retaliationCount > 1)
        return 0;
    long enemyHits = enemy->get_total_hit_points(data.simulated);
    long ourHits = current_army->get_total_hit_points(data.simulated);
    long committed = 0;
    long bestOther = 0;
    enemyHits -= AI_get_attack_damage(*current_army, ourHits, *enemy, false, 0);
    if (enemyHits <= 0)
        return 0;
    const army* friendly = Armies[currControl];
    for (long i = 0; i < numArmies[currControl]; i++, friendly++) {
        if (friendly->armyType == eCreatureArrowTower)
            continue;
        if ((friendly->get_AI_possible_targets() & (1 << enemy->index)) == 0)
            continue;
        long change = get_attack_value(friendly, enemy, enemyHits, data);
        change -= friendly->get_AI_target_value();
        if (friendly->get_AI_target() == enemy && change > 0)
            committed += change;
        else if (change > bestOther)
            bestOther = change;
    }
    return committed + bestOther;
}

// DC calls get_spell_time but reads the side without a call.
VA(0x0041f580, 0x304)
DC_ADDRESS(0x024b64, 0x2f8)
MAC_ADDRESS(0x0210f0, 0x3cc)
bool combatManager::move_toward(const army* current_army, long target_hex, const long* enemy_attacks, unsigned char consider_waiting)
{
    if (!current_army->get_spell_time(eSpellBind) && current_army->GetSpeed()) {
        gpSearchArray->FindCombatPath(current_army, currControl, target_hex,
                                      InPlacementPhase, 0x7f, -1);
        if (static_cast<long>(gpSearchArray->get_path_steps()) > 0) {
            giNextAction = 2;
            long moveLeft = current_army->GetSpeed();
            long pathIndex = gpSearchArray->get_path_steps() - 1;
            long step;
            long startDanger;
            long limit;
            long bestDanger;
            long hex = current_army->gridIndex;
            unsigned char committed;

            bestDanger = 0;
            startDanger = 0;
            giNextActionGridIndex = hex;
            if (InPlacementPhase)
                moveLeft = pathIndex + 1;
            if (InPlacementPhase || in_second_phase)
                consider_waiting = 0;
            if (gpGame->sSetup.difficulty < 2 && !IsHuman[current_army->group])
                consider_waiting = 0;
            if (enemy_attacks == NULL) {
                consider_waiting = 0;
            } else {
                bestDanger = enemy_attacks[hex];
                if (current_army->Is(creatureDoubleWide))
                    bestDanger = min(bestDanger,
                            enemy_attacks[hex
                                    + current_army->OffsetToFront(-1)]);
                startDanger = bestDanger;
            }

            committed = 0;
            limit = (pathIndex / moveLeft) * moveLeft;
            if (pathIndex >= 0) {
                for (step = pathIndex + 1; pathIndex >= 0;
                        pathIndex--, step--, moveLeft--) {
                    if (moveLeft <= 0)
                        break;
                    hex = const_cast<army*>(current_army)->GetAdjacentCellIndex(
                            hex, gpSearchArray->get_step(pathIndex));
                    if (!ValidHex(hex))
                        break;
                    const pathCell* pathHex = gpSearchArray->get_hex(hex);
                    if (pathHex->flight_cost == 0) {
                        long secondHex = (current_army->Is(creatureDoubleWide))
                                ? hex + current_army->OffsetToFront(-1) : hex;
                        if (!(((step <= limit && committed) || consider_waiting)
                                    && enemy_attacks != NULL)
                                || (enemy_attacks[hex] >= bestDanger
                                    && enemy_attacks[secondHex] >= bestDanger)) {
                            if (!InPlacementPhase
                                    || !is_outside_placement_boundry(
                                            current_army->group, hex)) {
                                giNextActionGridIndex = hex;
                                committed = 1;
                                if (enemy_attacks != NULL) {
                                    bestDanger = enemy_attacks[hex];
                                    if (current_army->Is(creatureDoubleWide))
                                        bestDanger = min(bestDanger,
                                                enemy_attacks[secondHex]);
                                }
                            }
                        }
                        if (!current_army->Is(creatureFlyingArmy)) {
                            if (gpSearchArray->is_moat(
                                        static_cast<short>(hex))
                                    || gpSearchArray->is_moat(
                                            static_cast<short>(secondHex)))
                                moveLeft = 0;
                        }
                    }
                }
            }

            if (consider_waiting && giNextActionGridIndex != hex
                    && bestDanger >= startDanger)
                giNextAction = 8;
            if (giNextActionGridIndex == current_army->gridIndex)
                giNextAction = consider_waiting ? 8 : 3;
            return 1;
        }
    }
    return 0;
}

// Original DC ?can_cast_spells@combatManager@@QBA_NJ_N@Z proves bool
// result and heroSpell flag; long side and the const receiver are preserved.
VA(0x0041f890, 0x8F)
DC_ADDRESS(0x024e5c, 0x98)
MAC_ADDRESS(0x0214bc, 0xd8)
bool combatManager::can_cast_spells(long side, bool hero_spell) const
{
    if (!hero_spell && m_magicTerrain == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS)
        return false;
    if (OnAntiMagicGarrison)
        return false;
    if (hero_spell) {
        if (Heroes[side] == NULL
                || !Heroes[side]->IsWieldingArtifact(eArtifactSpellbook))
            return false;
    }
    if (Heroes[0] != NULL && Heroes[0]->IsWieldingArtifact(eArtifactOrbOfInhibition))
        return false;
    if (Heroes[1] != NULL && Heroes[1]->IsWieldingArtifact(eArtifactOrbOfInhibition))
        return false;
    return true;
}

VA(0x0041f920, 0x234)
DC_ADDRESS(0x024ef4, 0x1ec)
MAC_ADDRESS(0x021594, 0x254)
long combatManager::get_area_effect(long side, const army* our_army, long marked_enemies, const type_AI_combat_parameters& estimate) const
{
    long total = 0;
    const army* enemy = Armies[side];
    for (long i = 0; i < numArmies[side]; i++, enemy++) {
        if ((marked_enemies & (1 << enemy->index)) == 0)
            continue;
        if (enemy->Is(creatureFireballAttack) && enemy->can_shoot(NULL))
            total += enemy->get_average_damage(*our_army, true, enemy->numTroops,
                                               true, 0);
        if (enemy->Is(creatureHasExtendedAttack))
            total += enemy->get_average_damage(*our_army, false, enemy->numTroops,
                                               true, 0);
    }
    if (can_cast_spells(side, true)) {
        hero* castingHero = Heroes[side];
        long best = 0;
        for (SpellID spell = 10; spell < kNumSpells; spell++) {
            if (!castingHero->SpellIsAvailable(spell))
                continue;
            if (spell == eSpellFrostRing || spell == eSpellFireball
                    || spell == eSpellInferno
                    || spell == eSpellMeteorShower) {
                TSkillMastery mastery =
                    castingHero->get_spell_level(spell, m_magicTerrain);
                if (castingHero->GetManaCost(spell, ArmyGroups[1 - side],
                                              m_magicTerrain)
                        > castingHero->mana)
                    continue;
                long damage = ComputeSpellDamage(spell, iSideSpellPower[side],
                                                 mastery, castingHero,
                                                 Heroes[1 - side], our_army,
                                                 0);
                long value = static_cast<long>(
                        SpellCastWorkChance(spell, side, our_army, false, true, 0)
                        * damage);
                if (value > best)
                    best = value;
            }
        }
        total += best;
    }
    if (total <= 0)
        return total;
    return our_army->get_loss_combat_value(estimate.lowest_attack,
                                           estimate.lowest_defense,
                                           our_army->can_shoot(NULL), total, false);
}

// Original: get_enemy_attack_limit; ai.cpp:1000
DC_ADDRESS(0x0250e0, 0x42)
MAC_ADDRESS(0x0217e8, 0x78)
static long get_enemy_attack_limit(const army* our_army,
                                const type_AI_combat_parameters& estimate)
{
    long hitPoints = our_army->get_total_hit_points(estimate.simulated);
    return -our_army->get_loss_combat_value(
        estimate.lowest_attack, estimate.lowest_defense,
        our_army->can_shoot(NULL), hitPoints, false);
}

VA(0x0041fb60, 0x1F6)
DC_ADDRESS(0x025124, 0x1e4)
MAC_ADDRESS(0x021860, 0x23c)
void combatManager::mark_friendly_armies(const army* our_army, long* enemy_attacks, long marked_enemies, const type_AI_combat_parameters& estimate) const
{
    long enemySide = estimate.get_enemy_group();
    long areaEffect = get_area_effect(enemySide, our_army, marked_enemies,
                                       estimate);
    unsigned char checked[COMBAT_GRID_CELLS];
    memset(checked, 0, COMBAT_GRID_CELLS);
    long floorValue = get_enemy_attack_limit(our_army, estimate);
    const army* friendly = Armies[estimate.get_group()];
    for (long i = 0; i < numArmies[estimate.get_group()]; i++, friendly++) {
        if (friendly->Is(creatureImmobilized))
            continue;
        if (friendly->armyType == eCreatureArrowTower)
            continue;
        if (friendly == our_army)
            continue;
        long meleeValue;
        if (friendly->Is(creatureHasExtendedAttack)) {
            long damage = friendly->get_average_damage(*our_army, false,
                                                       friendly->numTroops,
                                                       true, 0);
            meleeValue = our_army->get_loss_combat_value(
                    estimate.lowest_attack, estimate.lowest_defense,
                    our_army->can_shoot(NULL), damage, false);
        } else {
            meleeValue = 0;
        }
        if (areaEffect == 0 && meleeValue == 0)
            continue;
        long count = (friendly->Is(creatureDoubleWide)) ? 8 : 6;
        for (long direction = count; direction-- > 0; ) {
            long hex = friendly->get_adjacent_hex(direction);
            if (!combatManager::ValidHex(hex))
                continue;
            if (areaEffect != 0) {
                if (checked[hex]) {
                    enemy_attacks[hex]--;
                } else {
                    checked[hex] = 1;
                    enemy_attacks[hex] -= areaEffect;
                }
                if (enemy_attacks[hex] < floorValue)
                    enemy_attacks[hex] = floorValue;
            }
            if (friendly->Is(creatureHasExtendedAttack)) {
                long farHex = friendly->GetAdjacentCellIndex(hex, direction);
                if (!combatManager::ValidHex(farHex))
                    continue;
                enemy_attacks[farHex] -= meleeValue;
                if (enemy_attacks[farHex] < floorValue)
                    enemy_attacks[farHex] = floorValue;
            }
        }
    }
}

static void find_attack_hexes(const army* ourArmy, long targetHex, long start,
                              long stop, long limitCost,
                              const searchArray* currentSearchArray,
                              std::vector<long>* result);

// E:\gamedcs\ai.cpp:1121
// No retail slot: a static with a single call site, inlined.

// The body is READ OFF mark_multiheaded_enemy's retail expansion: the
// side count comes from OUR stack's two-hex bit, the extra sweep from
// the ENEMY's, and the enemy's facing picks both the tail hex and which
// half of the direction ring is searched.

// DC ai.cpp:1124 calls vector::clear at this helper's entry; the result is
// a reference in DC CodeView.
DC_ADDRESS(0x0253a8, 0xa4)
MAC_ADDRESS(0x021bc0, 0x100)
static void find_attack_hexes(const army* our_army, const army* enemy, const searchArray* search_array, std::vector<long>& result)
{
    result.clear();
    long sides = (our_army->Is(creatureDoubleWide)) ? 8 : 6;
    find_attack_hexes(our_army, our_army->gridIndex, 0, sides,
                      enemy->GetSpeed(), search_array, &result);
    if (enemy->Is(creatureDoubleWide)) {
        long secondHex = our_army->gridIndex - enemy->OffsetToFront(-1);
        if (enemy->facing == 0)
            find_attack_hexes(our_army, secondHex, 0, 3, enemy->GetSpeed(),
                              search_array, &result);
        else
            find_attack_hexes(our_army, secondHex, 3, 6, enemy->GetSpeed(),
                              search_array, &result);
    }
}

// E:\gamedcs\ai.cpp:1152
// Six stack arguments, the DC count; the body calls
// army::get_multi_head_directions.

// TWO parallel 187-byte marks: `priced` spans the whole call and decides
// whether a hex is charged the full breath value or just one more point,
// and `counted` is re-zeroed per defending stack so one stack cannot pay
// for the same hex twice.

// DC locals place the vector below the two 187-byte marks: priced, counted,
// then hexes.
// E:\gamedcs\ai.cpp:1152
VA(0x0041fd60, 0x2F6)
DC_ADDRESS(0x02544c, 0x254)
MAC_ADDRESS(0x021cc0, 0x27c)  // anchor-callee
void combatManager::mark_multiheaded_enemy(const army* our_army, const army* enemy, long* enemy_attacks, long limit_value, searchArray* search_array, const type_AI_combat_parameters& estimate) const
{
    const army* other = Armies[estimate.get_group()];
    long value = -estimate.get_simple_attack_effect(*(enemy), *(our_army), false, 0);
    unsigned char priced[COMBAT_GRID_CELLS];
    unsigned char counted[COMBAT_GRID_CELLS];
    std::vector<long> hexes;
    memset(priced, 0, COMBAT_GRID_CELLS);
    for (long i = numArmies[estimate.get_group()]; i-- > 0; other++) {
        if (other->Is(creatureImmobilized))
            continue;
        if (other == our_army)
            continue;
        if (other->armyType == eCreatureArrowTower)
            continue;
        if (estimate.simulated && other->get_total_hit_points(true) == 0)
            continue;
        if (!cell[other->gridIndex].bValidMove)
            continue;
        const pathCell* pathHex = search_array->get_hex(other->gridIndex);
        if (pathHex->cost > enemy->GetSpeed())
            continue;
        memset(counted, 0, COMBAT_GRID_CELLS);
        find_attack_hexes(other, enemy, search_array, hexes);
        for (long j = hexes.size(); j-- > 0; ) {
            long hex = hexes[j];
            long directions = enemy->get_multi_head_directions(
                    hex, other, other->gridIndex);
            long count = (enemy->Is(creatureDoubleWide)) ? 8 : 6;
            for (long direction = count; direction-- > 0; ) {
                if ((directions & (1 << direction)) == 0)
                    continue;
                long target = enemy->get_adjacent_hex(hex, direction);
                if (!ValidHex(target))
                    continue;
                if (counted[target])
                    continue;
                if (priced[target])
                    enemy_attacks[target]--;
                else
                    enemy_attacks[target] += value;
                if (enemy_attacks[target] < limit_value)
                    enemy_attacks[target] = limit_value;
                priced[target] = 1;
                counted[target] = 1;
            }
        }
    }
}

VA(0x00420060, 0x1FB)
DC_ADDRESS(0x025308, 0x9e)
MAC_ADDRESS(0x021a9c, 0x124)
static void find_attack_hexes(const army* ourArmy, long targetHex, long start, long stop, long limitCost, const searchArray* currentSearchArray, std::vector<long>* result)
{
    for (long direction = start; direction < stop; direction++) {
        long hex = ourArmy->get_adjacent_hex(targetHex, direction);
        if (!combatManager::ValidHex(hex))
            continue;
        const pathCell* cell = currentSearchArray->get_hex(hex);
        if (!cell->visited)
            continue;
        if (cell->cost > limitCost)
            continue;
        result->push_back(hex);
    }
}

VA(0x00420260, 0x368)
DC_ADDRESS(0x0256a0, 0x2f8)
MAC_ADDRESS(0x021fc0, 0x424)
void combatManager::mark_enemy_attacks(const army* our_army, long* enemy_attacks, long& dangerous_enemies, const type_AI_combat_parameters& estimate) const
{
    long side = estimate.get_group();
    long enemySide = estimate.get_enemy_group();
    long floorValue = get_enemy_attack_limit(our_army, estimate);
    const army* enemy = Armies[enemySide];
    dangerous_enemies = 0;
    for (long i = 0; i < numArmies[enemySide]; i++, enemy++) {
        if (enemy->cannot_attack()
                || enemy->armyType == eCreatureArrowTower)
            continue;
        if (enemy->can_shoot(NULL)) {
            dangerous_enemies |= 1 << enemy->index;
            continue;
        }
        gpSearchArray->SeedCombatPosition(enemy, enemySide,
                                          enemy->GetSpeed() + 1, false,
                                          enemy->GetSpeed() + 1);
        long j;
        const army* friendly = Armies[side];
        for (j = 0; j < numArmies[side]; j++, friendly++) {
            if (friendly->Is(creatureImmobilized))
                continue;
            if (friendly->armyType == eCreatureArrowTower)
                continue;
            const pathCell* pathHex = gpSearchArray->get_hex(friendly->gridIndex);
            if (cell[friendly->gridIndex].bValidMove
                    && pathHex->cost <= enemy->GetSpeed())
                break;
        }
        if (j < numArmies[side]) {
            dangerous_enemies |= 1 << enemy->index;
            if (enemy->Is(creatureMultiHeaded) && gpGame->sSetup.difficulty >= 2
                    && !IsHuman[side])
                mark_multiheaded_enemy(our_army, enemy, enemy_attacks,
                                       floorValue, gpSearchArray, estimate);
            continue;
        }
        long value = -estimate.get_simple_attack_effect(*(enemy), *(our_army), false, 0);
        if (value >= 0)
            continue;
        for (long hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
            const pathCell* pathHex = gpSearchArray->get_hex(hex);
            if (!pathHex->visited)
                continue;
            enemy_attacks[hex] += value;
            if (enemy_attacks[hex] < floorValue)
                enemy_attacks[hex] = floorValue;
        }
        if (enemy->Is(creatureDoubleWide)) {
            long direction = enemy->facing ? 1 : 4;
            for (long hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
                const pathCell* pathHex = gpSearchArray->get_hex(hex);
                if (!pathHex->visited)
                    continue;
                if (gpSearchArray->is_moat(static_cast<short>(hex)))
                    continue;
                long adjacent = gAdjacentIndex[hex][direction];
                if (!ValidHex(adjacent))
                    continue;
                const pathCell* other = gpSearchArray->get_hex(adjacent);
                if (other->visited)
                    continue;
                enemy_attacks[adjacent] += value;
                if (enemy_attacks[adjacent] < floorValue)
                    enemy_attacks[adjacent] = floorValue;
            }
        }
    }
}

// E:\gamedcs\ai.cpp:1357
// Where a stack should stand to shield `client`: the walk visits the
// client's six neighbours - eight when the client is two hexes wide -
// keeps the hexes that are empty or already the mover's own, and counts
// every one of them into *open_hexes even when it is unreachable. Among
// the reachable ones the cheapest to walk to wins; a tie goes to the hex
// that also puts the mover's SECOND cell next to the client, and a tie
// on that goes by screen x, toward the side the client faces.

// DC's best_travel_time / best_hexes_covered are deliberately uninitialised:
// retail writes neither before the loop and both are only read once *best_hex
// is no longer -1.

// E:\gamedcs\ai.cpp:1357
VA(0x004205d0, 0x185)
DC_ADDRESS(0x025998, 0x172)
MAC_ADDRESS(0x0223e4, 0x1ec)  // linkorder
bool combatManager::choose_defense_hex(const army* currentArmy, const army* client, long* bestHex, long* openHexes, searchArray* currentSearchArray)
{
    long bestTravelTime;
    long bestHexesCovered;

    *openHexes = 0;
    *bestHex = -1;
    for (long direction = 0; direction < COMBAT_DIRECTION_WIDE_LOWER + 1; direction++) {
        if (direction >= COMBAT_DIRECTION_COUNT && !client->Is(creatureDoubleWide))
            continue;
        long hex = client->get_adjacent_hex(direction);
        if (!combatManager::ValidHex(hex))
            continue;
        hexcell* tcell = &cell[hex];
        army* occupant = tcell->get_army();
        if (occupant != NULL && occupant != currentArmy)
            continue;
        (*openHexes)++;
        const pathCell* path = currentSearchArray->get_hex(hex);
        if (!path->visited)
            continue;
        long travelTime = InPlacementPhase
                ? 1
                : currentSearchArray->get_travel_time(currentArmy, hex);
        long hexesCovered;
        if (currentArmy->Is(creatureDoubleWide)
                && client->is_adjacent(
                    hex + currentArmy->OffsetToFront(-1)))
            hexesCovered = 2;
        else
            hexesCovered = 1;
        if (*bestHex >= 0) {
            if (travelTime > bestTravelTime)
                continue;
            if (travelTime == bestTravelTime) {
                if (hexesCovered < bestHexesCovered)
                    continue;
                if (hexesCovered == bestHexesCovered) {
                    if (client->facing == 1) {
                        if (tcell->refX < cell[*bestHex].refX)
                            continue;
                    } else if (tcell->refX > cell[*bestHex].refX) {
                        continue;
                    }
                }
            }
        }
        *bestHex = hex;
        bestTravelTime = travelTime;
        bestHexesCovered = hexesCovered;
    }
    return static_cast<unsigned char>(*bestHex >= 0);
}

VA(0x00420760, 0x187)
DC_ADDRESS(0x025b0c, 0x174)
MAC_ADDRESS(0x0225d0, 0x1ac)
bool combatManager::attempt_shooter_defense(const army* currentArmy, searchArray* currentSearchArray, const type_AI_combat_parameters* estimate)
{
    long hex;

    long bestHex = -1;
    const army* client = Armies[currControl];
    long openHexes = 0;
    const army* bestClient = NULL;
    long bestTime = 0;
    long bestValue = 0;
    for (long i = 0; i < numArmies[currControl]; i++, client++) {
        if (client->Is(creatureImmobilized))
            continue;
        if (client->armyType == eCreatureArrowTower
                || client->armyType == eCreatureCatapult)
            continue;
        if (!client->can_shoot(NULL))
            continue;
        if (client->Is(creatureNoMeleePenalty))
            continue;
        if (!choose_defense_hex(currentArmy, client, &hex, &openHexes,
                                currentSearchArray))
            continue;
        long time = InPlacementPhase
                ? 1
                : currentSearchArray->get_travel_time(currentArmy, hex);
        long value = client->get_total_combat_value(estimate->lowest_attack,
                                                    estimate->lowest_defense);
        if (openHexes > 1)
            value /= openHexes;
        if (bestClient != NULL) {
            if (time > bestTime)
                continue;
            if (time == bestTime && bestValue > value)
                continue;
        }
        bestValue = value;
        bestClient = client;
        bestTime = time;
        bestHex = hex;
    }
    if (bestClient == NULL)
        return false;
    if (hex == currentArmy->gridIndex) {
        giNextAction = 3;
        return true;
    }
    move_toward(currentArmy, bestHex, NULL, 0);
    return true;
}

VA(0x004208f0, 0x184)
DC_ADDRESS(0x025c80, 0x178)
MAC_ADDRESS(0x02277c, 0x248)
bool combatManager::choose_to_run(const army* our_army, const long* enemy_attacks, const searchArray* search_array)
{
    if (gpGame->sSetup.difficulty < 2
        && !IsHuman[our_army->group])
        return false;

    long worstDanger = enemy_attacks[our_army->gridIndex];
    if (our_army->Is(creatureDoubleWide)) {
        long secondHex = our_army->get_second_grid_index();
        worstDanger = min(worstDanger, enemy_attacks[secondHex]);
    }

    if (worstDanger >= 0 || our_army->IsIncapacitated()
        || our_army->get_spell_time(eSpellBind))
        return false;

    long bestDistance = 0;
    long bestHex = -1;
    for (long hex = 0; hex < COMBAT_GRID_CELLS; ++hex) {
        const pathCell* pathHex = search_array->get_hex(hex);
        if (!pathHex->visited || pathHex->flight_cost > 0)
            continue;

        long distance = pathHex->cost;
        if (distance > our_army->GetSpeed())
            continue;

        long danger = enemy_attacks[hex];
        if (our_army->Is(creatureDoubleWide)) {
            long secondHex = hex + our_army->OffsetToFront(-1);
            danger = min(danger, enemy_attacks[secondHex]);
        }
        if (danger < worstDanger)
            continue;
        if (danger == worstDanger && bestDistance < distance)
            continue;
        worstDanger = danger;
        bestDistance = distance;
        bestHex = hex;
    }

    if (bestHex < 0 || bestHex == our_army->gridIndex)
        return false;
    return move_toward(our_army, bestHex, enemy_attacks, 0);
}

// Per side it sums get_total_combat_value over every stack that can
// still act - not immobilized (creatureImmobilized), none of the three
// disable counters set, and not the immovable Arrow Tower - and keeps a
// second running total over just the shooters. A side whose hero can
// still cast then adds the best spell that hero has, priced by
// type_spellvalue with the side's WHOLE combat value as the stack
// value: a hero's spell reaches the enemy from the back row exactly as
// a shot does, so it belongs in the shooting column.
VA(0x00420a80, 0x264)
DC_ADDRESS(0x025df8, 0x214)
MAC_ADDRESS(0x0229c4, 0x28c)
bool combatManager::has_ranged_advantage(type_AI_combat_parameters& data)
{
    long totalValue[2];
    long shooterValue[2];

    for (long side = 0; side < 2; side++) {
        shooterValue[side] = 0;
        totalValue[side] = 0;
        const army* stack = Armies[side];
        for (long i = 0; i < numArmies[side]; i++, stack++) {
            if (!stack->Is(creatureImmobilized)
                    && !stack->IsIncapacitated()
                    && stack->armyType != eCreatureArrowTower) {
                long value = stack->get_total_combat_value(
                    data.lowest_attack, data.lowest_defense);
                totalValue[side] += value;
                if (stack->can_shoot(NULL))
                    shooterValue[side] += value;
            }
        }
        if (Heroes[side] != NULL && can_cast_spells(side, true)) {
            type_spellvalue valuer(Heroes[side]);
            valuer.set_stack_value(totalValue[side]);
            shooterValue[side] += valuer.get_best_spell_value(SPELL_FLAG_AI_DAMAGE);
        }
    }

    if (fortificationLevel >= eFortificationCitadel) {
        int numArchers;
        int archerLevel;
        combatTown->CalcNumLevelArchers(&numArchers, &archerLevel);
        if (wallLevel[14] > 0)
            shooterValue[1] += akCreatureTypeTraits[eCreatureArcher].AI_value
                                * numArchers;
        if (fortificationLevel == eFortificationCastle) {
            if (wallLevel[13] > 0)
                shooterValue[1] +=
                    akCreatureTypeTraits[eCreatureArcher].AI_value
                    * (numArchers + 1) / 2;
            if (wallLevel[5] > 0)
                shooterValue[1] +=
                    akCreatureTypeTraits[eCreatureArcher].AI_value
                    * (numArchers + 1) / 2;
        }
    }

    return shooterValue[data.get_group()] > shooterValue[data.get_enemy_group()];
}

// CodeView's type_spellvalue destructor is compiler-generated (dc 0x28050).
VA_COMPGEN(0x00420cf0, 0x26, IMPLICIT_DTOR, type_spellvalue)

// E:\gamedcs\ai.cpp:1635
// The Master Genie / Dragon Fly chooser: it walks OUR OWN side from the
// last slot down, skips anything the caster cannot legally target, and
// takes the best-scoring friend. Two gates are worth naming - once a
// spell has already been chosen this round the whole call is abandoned
// three times in ten, and once *best_value is positive a friend is only
// considered when it is worth at least as much as the caster itself.

// `value` IS UNINITIALISED on the fall-through arm (it reads the dead
// `estimate` parameter slot back). Only choose_spell_action reaches this
// body, and it only sends the two ids the test names, so the arm is
// unreachable - but it is transcribed as written.

// One `i` is initialized before the caster.

// E:\gamedcs\ai.cpp:1635
VA(0x00420d20, 0x1D5)
DC_ADDRESS(0x02600c, 0x132)
MAC_ADDRESS(0x022cb8, 0x1ac)  // anchor-callee
bool combatManager::choose_creature_spell(const army* current_army, long& best_value, type_AI_combat_parameters& estimate)
{
    // Dreamcast calls get_group again in the loop; Complete caches the side
    // before construction.
    long side = estimate.get_group();
    long i = numArmies[side];
    long bestHex = -1;
    long ourValue = current_army->get_total_combat_value(
            estimate.lowest_attack, estimate.lowest_defense);
    type_AI_spellcaster caster(this, estimate.get_group(), 1);
    if (best_value != 0 && Random(1, 100) <= 30)
        return false;
    for (; i-- > 0; ) {
        const army* target = &Armies[side][i];
        if (target == current_army)
            continue;
        if (target->armyType == eCreatureArrowTower)
            continue;
        if (!current_army->can_cast_spell(target->gridIndex))
            continue;
        if (best_value > 0
                && ourValue > target->get_total_combat_value(
                        estimate.lowest_attack, estimate.lowest_defense))
            continue;
        long value;
        switch (current_army->armyType) {
        case eCreatureMasterGenie:
            value = caster.get_caliph_value(target);
            break;
        case eCreatureOgreMage:
            value = caster.get_ogre_mage_value(target);
            break;
        }
        if (value <= 0)
            continue;
        if (value <= best_value)
            continue;
        best_value = value;
        bestHex = target->gridIndex;
    }
    if (bestHex < 0)
        return false;
    giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
    giNextActionGridIndex = bestHex;
    return true;
}

// RETAIL-ONLY SoD chooser. choose_spell_action's jump table routes only
// eCreatureFaerieDragon here. It scans the visible 15 columns of every
// combat row and asks the creature-specific spell valuer for the best hex;
// positive ties do not replace an earlier choice.

// bestValue is stored before bestHex on acceptance, and the SpellID input is
// named before the valuation call.
VA(0x00420f00, 0xFB)
MAC_ADDRESS(0x022e64, 0x130)
bool combatManager::chooseFaerieDragonSpellTarget(
        const army* currentArmy, long& bestValue,
        type_AI_combat_parameters& estimate)
{
    long bestHex = -1;
    type_AI_spellcaster caster(this, estimate.get_group(), 1);
    for (long hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        if (InInvisibleColumn(hex))
            continue;
        SpellID spell = currentArmy->m_faerieDragonSpell;
        long value = caster.getFaerieDragonSpellValue(
                hex, currentArmy->numTroops * 5,
                spell);
        if (value <= 0)
            continue;
        if (bestHex >= 0 && value <= bestValue)
            continue;
        bestValue = value;
        bestHex = hex;
    }
    if (bestHex < 0)
        return false;
    giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
    giNextActionGridIndex = bestHex;
    return true;
}

// E:\gamedcs\ai.cpp:1694
// The only caller of army::get_resurrection_size in this TU.

// The Archangel and the Pit Lord share one chooser and differ in three
// places: the Pit Lord looks for ANIMATE-DEAD targets (and only DEAD
// ones), and it prices the raise as DEMONS - which is what the scratch
// `army demon_army` is for, built once outside the walk and valued instead of
// the corpse. The Archangel prices the stack it is actually restoring.
// Either way the value doubles while our side is already ahead on live
// value and the odds have not turned.

// DC's can_cast_resurrect/get_group helpers stay, and Complete calls
// find_demonic_resurrection_target for both Pit Lord probes; separate per-arm
// assignments follow DC's branch shape.
// E:\gamedcs\ai.cpp:1694
VA(0x00421000, 0x275)
DC_ADDRESS(0x026140, 0x324)
MAC_ADDRESS(0x022f94, 0x2e4)  // anchor-callee
// Original DC public ?choose_resurrect_action@combatManager@@AAA_NPBVarmy@@AAJAAVtype_AI_combat_parameters@@@Z
// proves a private bool result; the existing output references are native.
bool combatManager::choose_resurrect_action(const army* current_army, long& best_value, type_AI_combat_parameters& estimate)
{
    long bestTargetHex = -1;  // Original: best_target_hex.
    if (!current_army->can_cast_resurrect())
        return false;
    army demonArmy;  // Original: demon_army.
    if (current_army->armyType == eCreaturePitLord)
        demonArmy.initialize(eCreatureDemon, 1,
                             Heroes[estimate.get_group()],
                             estimate.get_group(), 0, 0);
    for (long i = numArmies[estimate.get_group()]; i--; ) {
        const army* target = &Armies[estimate.get_group()][i];
        if (target == current_army)
            continue;
        if (target->armyType == eCreatureArrowTower)
            continue;
        long hex = target->gridIndex;
        if (current_army->armyType == eCreaturePitLord) {
            if (find_demonic_resurrection_target(
                    estimate.get_group(), hex) != target) {
                if (!target->Is(creatureDoubleWide))
                    continue;
                hex = target->get_second_grid_index();
                if (find_demonic_resurrection_target(
                        estimate.get_group(), hex) != target)
                    continue;
            }
            if (!target->Is(creatureImmobilized))
                continue;
        } else {
            if (find_resurrection_target(
                    estimate.get_group(), hex, 1) != target) {
                if (!target->Is(creatureDoubleWide))
                    continue;
                hex = target->get_second_grid_index();
                if (find_resurrection_target(
                        estimate.get_group(), hex, 1) != target)
                    continue;
            }
        }
        long size = current_army->get_resurrection_size(target);
        if (size == 0)
            continue;
        long value;
        if (current_army->armyType == eCreaturePitLord)
            value = static_cast<long>(demonArmy.get_unit_combat_value(
                                          estimate.lowest_attack,
                                          estimate.lowest_defense, false, NULL)
                                      * size);
        else
            value = static_cast<long>(target->get_unit_combat_value(
                                           estimate.lowest_attack,
                                           estimate.lowest_defense,
                                           target->can_shoot(NULL), NULL)
                                       * size);
        if (estimate.awake_friendly_value > estimate.awake_enemy_value
                && estimate.rounds_left <= 1)
            value += value;
        if (value > best_value) {
            best_value = value;
            bestTargetHex = hex;
        }
    }
    if (bestTargetHex < 0)
        return false;
    giNextActionGridIndex = bestTargetHex;
    giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
    return true;
}

VA(0x00421280, 0x166)
DC_ADDRESS(0x026464, 0x96)
MAC_ADDRESS(0x023278, 0x148)
bool combatManager::choose_spell_action(const army* currentArmy, long* bestValue, type_AI_combat_parameters* estimate)
{
    if (InPlacementPhase)
        return false;
    if (!can_cast_spells(estimate->get_group(), false))
        return false;
    if (currentArmy->sMonInfo.m_hasSpell == 0)
        return false;
    switch (currentArmy->armyType) {
    case eCreatureArchangel:
    case eCreaturePitLord:
        if (choose_resurrect_action(currentArmy, *bestValue, *estimate))
            return true;
        break;
    case eCreatureMasterGenie:
    case eCreatureOgreMage:
        if (choose_creature_spell(currentArmy, *bestValue, *estimate))
            return true;
        break;
    case eCreatureFaerieDragon:
        if (chooseFaerieDragonSpellTarget(currentArmy, *bestValue, *estimate))
            return true;
        break;
    }
    return false;
}

// The five bombardable wall sections should_stay_in_castle walks (cmbtmgr.h);
// ai.obj's .rdata holds the table right behind its two function-local wall
// tables (0x63abc0, 0x63abd0).
DATA(0x0063abe0) const long g_castleWallGateTargets[5] = { 6, 8, 9, 10, 12 };

// Only the DEFENDER (side 1) of a walled combat can stay in: every breached
// wall segment whose hex is walkable is a way in, and one of those loses
// the argument outright. If the
// walls still hold, the AI needs a shooting advantage AND every one of
// its own live stacks - bar the arrow tower - has to be inside the
// castle already.
VA(0x004213f0, 0xF5)
DC_ADDRESS(0x0264fc, 0x102)
MAC_ADDRESS(0x0233c0, 0x160)
bool combatManager::should_stay_in_castle(type_AI_combat_parameters* estimate)
{
    if (!fortificationLevel)
        return false;
    if (estimate->get_group() != 1)
        return false;
    { for (const long* target = g_castleWallGateTargets;
           target < (g_castleWallGateTargets + 5); target++) {
        if (wallLevel[*target])
            continue;
        if (!HexIsBlocked(wallTargets[*target].get_blocked_hex()))
            return false;
    } }
    if (!has_ranged_advantage(*estimate))
        return false;
    const army* ourArmy = &Armies[estimate->get_group()][0];
    for (long i = 0; i < numArmies[estimate->get_group()]; i++, ourArmy++) {
        if (!ourArmy->Is(creatureImmobilized)
                && ourArmy->armyType != eCreatureArrowTower
                && !combatManager::InCastle(ourArmy->gridIndex))
            return false;
    }
    return true;
}

VA(0x004214f0, 0x94)
DC_ADDRESS(0x026600, 0xd4)
MAC_ADDRESS(0x023520, 0xdc)
// Original bug (here and in markMoat): lowest_attack is passed as both the
// attack and the defence floor of get_loss_combat_value.
void combatManager::mark_firewalls(const army* currentArmy, long* enemyAttacks, type_AI_combat_parameters* estimate)
{
    for (long i = 0; i < COMBAT_GRID_CELLS; i++) {
        if ((cell[i].attributes & hexcell::IS_FIREWALL) == 0)
            continue;
        TObstacle* obstacle = &GetObstacle(cell[i].obstacleIndex);
        long base = obstacle->m_damage;
        long damage = ModifySpellDamage(base, eSpellFireWall,
                                        Heroes[obstacle->m_owner],
                                        Heroes[estimate->get_group()],
                                        currentArmy, 0);
        enemyAttacks[i] -= currentArmy->get_loss_combat_value(
                estimate->lowest_attack, estimate->lowest_attack, false, damage,
                estimate->kills_only);
    }
}

VA(0x00421590, 0xE1)
MAC_ADDRESS(0x0235fc, 0x128)
void combatManager::markMoat(const army* currentArmy, long* enemyAttacks,
                         type_AI_combat_parameters* estimate)
{
    if (!bMoatOn)
        return;

    long row;
    for (row = 0; row < 11; row++) {
        long hex = g_moatHexes[row];
        if (iDoorStatus == DOOR_UP
                || hex != COMBAT_HEX_GATE_MOAT) {
            long damage = g_moatDamage[combatTown->townType];
            enemyAttacks[hex] -= currentArmy->get_loss_combat_value(
                    estimate->lowest_attack, estimate->lowest_attack, false,
                    damage, estimate->kills_only);
        }
    }

    if (!moatIsWide)
        return;
    for (row = 0; row < 11; row++) {
        long hex = g_innerMoatHexes[row];
        if (iDoorStatus == DOOR_UP
                || hex != COMBAT_HEX_OUTER_MOAT) {
            long damage = g_moatDamage[combatTown->townType];
            enemyAttacks[hex] -= currentArmy->get_loss_combat_value(
                    estimate->lowest_attack, estimate->lowest_attack, false,
                    damage, estimate->kills_only);
        }
    }
}

// E:\gamedcs\ai.cpp:1896
// The melee chooser: score every enemy stack the mover could reach,
// keep the best, and turn that into an order - or, when nothing is
// worth attacking, into a defensive one. Four danger-map passes run
// first (fire walls always, the moat above fortification level 2, the
// enemy and friendly maps under the difficulty/AI gates), then the
// mover's reachability is seeded, then the enemy walk, then a tail
// with SEVEN exits.

// Things worth knowing about the transcription:
//   * the two COMBAT_ACTION_ARMY_MELEE_ATTACK exits store in DIFFERENT orders -
//     the teleport one writes giNextAction, giNextActionExtra,
//     giNextActionGridIndex, the commit one giNextActionExtra first.
//   * DC 2119..2138 puts the defensive action in its own positive scope
//     after the fortification arm.
//   * the moat-row walk is the fortification arm's last resort: index
//     gCastleWallColumns by the mover's row (gridIndex / 17), then scan DOWN
//     from that hex for the first one that is both reachable and out of the
//     moat, pricing BOTH cells of a two-hex stack.
// DC ai.cpp:1899/1900 names value locals our_group and enemy_group and calls
// get_group/get_enemy_group; the incapacity assignment is conditional
// (1925/1926). chooser.getAttackTime() stays at its query and acceptance
// sites (1976, 2027/2028, 2052), with the by-value max at 2059.
// E:\gamedcs\ai.cpp:1896
VA(0x00421680, 0x8F9)
DC_ADDRESS(0x0266d4, 0x80c)
MAC_ADDRESS(0x023724, 0xbb0)  // linkorder
// Original DC public encodes private bool, bool teleport, and two references:
// ?choose_melee_target@combatManager@@AAA_NPBVarmy@@_NAAJAAVtype_AI_combat_parameters@@@Z
bool combatManager::choose_melee_target(const army* current_army, bool teleport, long& action_value, type_AI_combat_parameters& estimate)
{
    long enemyAttacks[COMBAT_GRID_CELLS];

    long ourGroup = estimate.get_group();
    long enemyGroup = estimate.get_enemy_group();
    army* bestTarget = NULL;
    long bestValue = 0;
    long bestTime = 0;
    long bestHexValue = 0;
    unsigned char bestIsBlockingAction = 0;
    long markedEnemies = 0;
    long bestHex = -1;
    long budget = 127;
    memset(enemyAttacks, 0, sizeof(enemyAttacks));

    mark_firewalls(current_army, enemyAttacks, &estimate);
    if (gpGame->m_gameVersion >= 2)
        markMoat(current_army, enemyAttacks, &estimate);
    if (gpGame->sSetup.difficulty > 0 || IsHuman[ourGroup])
        mark_enemy_attacks(current_army, enemyAttacks, markedEnemies,
                           estimate);
    if (gpGame->sSetup.difficulty >= 2 || IsHuman[ourGroup])
        mark_friendly_armies(current_army, enemyAttacks, markedEnemies,
                             estimate);

    if (current_army->IsIncapacitated())
        budget = 0;
    if (teleport)
        gpSearchArray->mark_teleport(current_army, ourGroup);
    else
        gpSearchArray->SeedCombatPosition(current_army, ourGroup, budget,
                                          InPlacementPhase, -1);
    unsigned char stayingInCastle = should_stay_in_castle(&estimate);

    for (long i = 0; i < numArmies[enemyGroup]; i++) {
        army* enemy = &Armies[enemyGroup][i];
        if (enemy->Is(creatureImmobilized))
            continue;
        if (enemy->armyType == eCreatureArrowTower)
            continue;
        if (estimate.simulated && enemy->get_total_hit_points(true) == 0)
            continue;
        if (current_army->GetSpeed() == 0 || current_army->get_spell_time(eSpellBind)) {
            const pathCell* stand = gpSearchArray->get_hex(enemy->gridIndex);
            if (stand->cost > 0)
                continue;
        }
        if (stayingInCastle && !combatManager::InCastle(enemy->gridIndex)
                && (!enemy->Is(creatureDoubleWide)
                    || !combatManager::InCastle(enemy->get_second_grid_index())))
            continue;

        long change = 0;
        unsigned char isBlockingAction = 0;
        if (cell[enemy->gridIndex].bValidMove
                && (gpGame->sSetup.difficulty >= 2 || IsHuman[ourGroup])
                && !current_army->cannot_attack()
                && !enemy->Is(creatureMultiHeaded)) {
            const pathCell* reach = gpSearchArray->get_hex(enemy->gridIndex);
            if (reach->cost <= current_army->GetSpeed())
                change = get_attack_change(current_army, enemy, estimate);
        }

        type_AI_attack_hex_chooser chooser(current_army, enemy, enemyAttacks,
                                           gpSearchArray, estimate);
        if (!chooser.find_attack_hex())
            continue;
        if (!current_army->cannot_attack()) {
            long distance = 0;
            if (chooser.get_attack_time() == 1) {
                const pathCell* attackCell = gpSearchArray->get_hex(chooser.get_best_hex());
                distance = attackCell->cost;
            }
            change += estimate.get_simple_attack_effect(*(current_army), *(enemy), false, distance);
        }

        if (chooser.get_hex_value() <= 0 || current_army->Is(creatureSummoned)
                || (gpGame->sSetup.difficulty == 0 && !IsHuman[ourGroup])) {
            change += chooser.get_hex_value();
        } else if (current_army->armyType == eCreatureHarpy
                   || current_army->armyType == eCreatureHarpyHag) {
            if (change < chooser.get_hex_value()) {
                isBlockingAction = 1;
                change = chooser.get_hex_value();
            }
        } else if (change < 0 && has_ranged_advantage(estimate)) {
            change = chooser.get_hex_value();
            isBlockingAction = 1;
        } else {
            change += chooser.get_hex_value();
        }
        if (change < 0
                && (gpGame->sSetup.difficulty > 0 || IsHuman[ourGroup])
                && chooser.get_hex_value() < enemyAttacks[chooser.get_best_hex()])
            continue;

        long randomFactor = ::Random(75, 100);
        long score = randomFactor * change / 100;
        if (bestTarget != NULL) {
            if (enemy->IsIncapacitated() && !bestTarget->IsIncapacitated())
                continue;
            if (!(bestTarget->IsIncapacitated() && !enemy->IsIncapacitated())) {
                if (bestTime < chooser.get_attack_time())
                    continue;
                if (bestTime == chooser.get_attack_time()) {
                    if (bestValue > score)
                        continue;
                    if (bestValue == score) {
                        if (bestTarget->residualDamage
                                > enemy->residualDamage)
                            continue;
                        if (bestTarget->residualDamage
                                == enemy->residualDamage) {
                            const pathCell* held = gpSearchArray->get_hex(bestHex);
                            const pathCell* offered
                                    = gpSearchArray->get_hex(chooser.get_best_hex());
                            if (held->cost < offered->cost)
                                continue;
                        }
                    }
                }
            }
        }
        bestTarget = enemy;
        bestIsBlockingAction = isBlockingAction;
        bestHex = chooser.get_best_hex();
        bestTime = chooser.get_attack_time();
        bestHexValue = chooser.get_hex_value() * randomFactor / (bestTime * 100);
        bestValue = score / bestTime;
    }

    action_value = max(bestValue, bestHexValue);
    if (teleport) {
        if (bestTarget != NULL && action_value >= 0) {
            giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
            giNextActionExtra = bestHex;
            giNextActionGridIndex = bestTarget->gridIndex;
            return true;
        }
        giNextAction = 3;
        return true;
    }
    if (!estimate.simulated && !InPlacementPhase
            && choose_spell_action(current_army, &action_value, &estimate))
        return true;
    if (bestIsBlockingAction) {
        action_value = bestHexValue;
        if (bestHex == current_army->gridIndex)
            return false;
        move_toward(current_army, bestHex, enemyAttacks,
                    static_cast<unsigned char>(!estimate.simulated
                                               && bestTime > 1));
        return true;
    }

    if (bestTarget == NULL) {
        if (fortificationLevel > 0 && currControl == 0) {
            long hex = g_castleWallColumns[combatManager::GridY(current_army->gridIndex)];
            while (hex > current_army->gridIndex) {
                const pathCell* pathHex = gpSearchArray->get_hex(hex);
                if (pathHex->visited) {
                    if (!IsInMoat(hex, NULL)) {
                        if (!current_army->Is(creatureDoubleWide))
                            break;
                        if (!IsInMoat(hex + current_army->OffsetToFront(-1), NULL))
                            break;
                    }
                }
                hex--;
            }
            if (hex > current_army->gridIndex) {
                move_toward(current_army, hex, enemyAttacks, 0);
                return true;
            }
            giNextAction = 3;
            return true;
        }
    }
    if (bestTarget == NULL
            || (bestValue < 0 && bestValue < bestHexValue
                && !current_army->Is(creatureSummoned)
                && (gpGame->sSetup.difficulty > 0 || IsHuman[ourGroup])
                && has_ranged_advantage(estimate))) {
        action_value = 0;
        if (!estimate.simulated
                && get_area_effect(enemyGroup, current_army,
                                   markedEnemies,
                                   estimate) == 0
                && attempt_shooter_defense(current_army, gpSearchArray, &estimate))
            return true;
        if (bestTarget == NULL) {
            if (!estimate.simulated
                    && choose_to_run(current_army, enemyAttacks, gpSearchArray))
                return true;
            return false;
        }
    }

    action_value = bestValue;
    if (bestTime <= 1 && !InPlacementPhase) {
        giNextActionExtra = bestHex;
        giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
        giNextActionGridIndex = bestTarget->gridIndex;
        return true;
    }
    if (bestHex == current_army->gridIndex)
        return false;
    // An ordinary int 0/1 argument.
    int shouldMoveToward = !estimate.simulated && bestTime > 1;
    move_toward(current_army, bestHex, enemyAttacks,
               shouldMoveToward);
    return true;
}

VA(0x00421f80, 0xD5)
DC_ADDRESS(0x026ee0, 0xc6)
MAC_ADDRESS(0x0242d4, 0x124)
// Original DC public ?choose_melee_action@combatManager@@QAAJPBVarmy@@_N1J@Z.
long combatManager::choose_melee_action(const army* current_army, bool teleport, bool simulated, long side)
{
    type_AI_combat_parameters data(this, side);
    data.simulated = simulated;
    find_move_order(NULL);
    find_AI_targets(side, current_army, 1, &data, NULL);
    long actionValue = 0;
    if (choose_melee_target(current_army, teleport, actionValue, data))
        return actionValue;
    if (!simulated && choose_spell_action(current_army, &actionValue, &data))
        return actionValue;
    if (!in_second_phase && (gpGame->sSetup.difficulty >= 2 || IsHuman[side])) {
        giNextAction = 8;
        return 0;
    }
    giNextAction = 3;
    return 0;
}

VA(0x00422060, 0x18E)
DC_ADDRESS(0x026fa8, 0x18e)
MAC_ADDRESS(0x0243f8, 0x1ec)
void combatManager::place_shooter(const army* current_army)
{
    long bestHex;
    long bestOpenHexes;
    long newHex;
    if (!current_army->GetSpeed() ||
        (!gpGame->sSetup.difficulty && !IsHuman[currControl])) {
        giNextAction = 8;
        return;
    }
    bestHex = current_army->gridIndex;
    bestOpenHexes = 100;
    gpSearchArray->SeedCombatPosition(current_army, currControl, 127,
                                      InPlacementPhase, -1);
    for (newHex = 0; newHex < COMBAT_GRID_CELLS; newHex++) {
        if (!ValidHex(newHex) || is_outside_placement_boundry(currControl, newHex))
            continue;
        if (!gpSearchArray->get_hex(newHex)->visited)
            continue;
        long value = 0;
        for (long dir = 0; dir < COMBAT_DIRECTION_WIDE_LOWER + 1; dir++) {
            if (dir >= COMBAT_DIRECTION_COUNT && !current_army->Is(creatureDoubleWide))
                continue;
            long adjacent = current_army->get_adjacent_hex(newHex, dir);
            if (!ValidHex(adjacent))
                continue;
            army* other = cell[adjacent].get_army();
            if (other != NULL && other != current_army) {
                if (other->Is(creatureShootingArmy))
                    value = 1000;
            } else {
                value++;
            }
        }
        if (value > bestOpenHexes)
            continue;
        if (value == bestOpenHexes && newHex != current_army->gridIndex)
            continue;
        bestHex = newHex;
        bestOpenHexes = value;
    }
    if (bestHex == current_army->gridIndex) {
        giNextAction = 8;
        return;
    }
    giNextAction = 2;
    giNextActionGridIndex = bestHex;
    return;
}

// E:\gamedcs\ai.cpp:2272
// The TU's entry point; its callees are the choose_shooter_action and
// choose_melee_action slots - the two arms a per-stack AI turn dispatches
// to.

// whichGroup IS DEAD: the side comes from currentSide and the stack from
// get_current_army(). Transcribed faithfully.

// The 2-vs-3 arm is dead too: `action` can only be 1, 2 or 3 and only
// `== 1` is tested. Retail still computes the flier bit, which is why
// it is written out - a stack that is neither a shooter nor a ballista
// dispatches to choose_melee_action either way.

// DC lines 2289-2292 put army::Is in a nested branch, then assign 2 and 3 in
// separate scoped arms.
VA(0x004221f0, 0xD0)
DC_ADDRESS(0x027138, 0xc8)
MAC_ADDRESS(0x0245e4, 0x110)  // anchor-callee
void combatManager::DoCompAI(int whichGroup)
{
    m_lastMovedArmy = NULL;
    TurnOffHighlighter(true);
    army* currentArmy = get_current_army();
    currentArmy->groupToAttack = -1;
    currentArmy->indexToAttack = -1;
    long action;
    if (currentArmy->can_shoot(NULL)
            || currentArmy->armyType == eCreatureBallista)
        action = 1;
    else if (currentArmy->Is(creatureFlyingArmy))
        action = 2;
    else
        action = 3;
    giNextAction = 3;
    if (action == 1) {
        if (InPlacementPhase)
            place_shooter(currentArmy);
        else
            choose_shooter_action(currentArmy, false, currControl);
    } else {
        choose_melee_action(currentArmy, false, false, currControl);
    }
}

// This function shows that groupToAttack/indexToAttack (army+0x10/+0x14)
// are the chosen target, not the stack's own identity: its first two
// statements copy the target's group and index into them, and it clears
// both back to -1 the moment it decides to walk instead of strike.
// ValidAttack sees the same fact from the other end: it checks that the
// hex still holds the chosen target.

// Three outcomes, keyed off the path length: no path at all is
// COMBAT_ACTION_SKIP_TURN, a one-cell path (already adjacent) is
// COMBAT_ACTION_ARMY_MELEE_ATTACK aimed from where the stack stands, and anything
// longer is that order aimed at the first step - unless the target is further away than one turn's movement,
// in which case the order is dropped and move_toward walks instead.
VA(0x004222c0, 0x175)
DC_ADDRESS(0x027200, 0x116)
MAC_ADDRESS(0x0246f4, 0x1f0)
void combatManager::berserk_attack(army* current_army, const army* target)
{
    current_army->groupToAttack = target->group;
    current_army->indexToAttack = target->index;
    long hex = target->gridIndex;
    if (InInvisibleColumn(hex) && target->Is(creatureDoubleWide))
        hex = target->get_second_grid_index();
    gpSearchArray->FindCombatPath(current_army, -1, hex, InPlacementPhase,
                                  127, -1);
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
    long step = gpSearchArray->get_step_cell(1)->x;
    const pathCell* pathHex = gpSearchArray->get_hex(target->gridIndex);
    if (pathHex->cost > current_army->GetSpeed()) {
        current_army->groupToAttack = -1;
        current_army->indexToAttack = -1;
        move_toward(current_army, step, NULL, 0);
        return;
    }
    giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    giNextActionExtra = step;
    giNextActionGridIndex = target->gridIndex;
    if (target->group == current_army->group)
        PlayDoh[target->group] = 1;
}

// DC ai.cpp:2378 calls includes.h's value-returning min wrapper before
// GetFireShieldStrength at 2382; the capped damage is its own statement.
VA(0x00422440, 0x99)
DC_ADDRESS(0x027318, 0xc0)
MAC_ADDRESS(0x0248e4, 0x120)
long combatManager::compute_fire_shield_damage(long damage, const army* attacker, const army* target, long target_hits) const
{
    if (!target->get_spell_time(eSpellFireShield)
            && target->armyType != eCreatureEfreetSultan)
        return 0;
    if (attacker->Is(creatureImmuneToFireSpells))
        return 0;
    damage = min(damage, target_hits);
    damage = static_cast<long>(target->get_fire_shield_strength() * damage);
    hero* targetHero = attacker->get_controller();
    hero* castingHero = target->get_controller();
    return ModifySpellDamage(damage, eSpellFireShield, castingHero,
                             targetHero, attacker, 0);
}

// E:\gamedcs\ai.cpp:2397. Canonical static single-exchange scorer, inlined
// at all three melee call sites. DC line 2409 tests ranged first, then
// breath_attack, before computing fire-shield retaliation.
DC_ADDRESS(0x0273d8, 0x92)
MAC_ADDRESS(0x024a04, 0xc4)
static void simulate_simple_attack(army* current_army, army* target,
                                   long distance, unsigned char ranged,
                                   unsigned char breath_attack)
{
    long hits = current_army->get_total_hit_points(true);
    if (hits <= 0)
        return;
    long damage = AI_get_attack_damage(*(current_army), hits, *(target), ranged, distance);
    if (!ranged && !breath_attack) {
        long targetHits = target->get_total_hit_points(true);
        long burn = gpCombatManager->compute_fire_shield_damage(
            damage, current_army, target, targetHits);
        if (burn > 0)
            current_army->set_AI_expected_damage(
                current_army->get_AI_expected_damage() + burn);
    }
    target->set_AI_expected_damage(target->get_AI_expected_damage() + damage);
}

VA(0x004224e0, 0x2B4)
DC_ADDRESS(0x02746c, 0x17c)
MAC_ADDRESS(0x024ac8, 0x1f0)
void combatManager::simulate_melee_attack(army* current_army, long hex,
                                          army* target, long enemy_hex,
                                          long our_group)
{
    if (current_army->Is(creatureMultiHeaded)) {
        long directions = current_army->get_multi_head_directions(hex, target,
                                                                  enemy_hex);
        long hit = 0;
        long direction = 8;
        while (direction-- > 0) {
            if (!(directions & (1 << direction)))
                continue;
            long adjacent = current_army->get_adjacent_hex(hex, direction);
            if (!ValidHex(adjacent))
                continue;
            army* victim = cell[adjacent].get_army();
            if (!victim)
                continue;
            long bit = 1 << victim->index;
            if (hit & bit)
                continue;
            if (victim->group == our_group)
                continue;
            hit |= bit;
            simulate_simple_attack(current_army, victim, 0, 0, 0);
        }
        return;
    }

    simulate_simple_attack(current_army, target,
                           gpSearchArray->get_hex(hex)->cost, 0, 0);

    if (current_army->Is(creatureHasExtendedAttack)) {
        long direction = current_army->get_attack_direction(hex, target,
                                                            enemy_hex);
        long behindHex = current_army->get_adjacent_hex(hex, direction);
        behindHex = current_army->GetAdjacentCellIndex(behindHex, direction);
        if (!ValidHex(behindHex))
            return;
        army* behind = cell[behindHex].get_army();
        if (!behind || behind == target)
            return;
        simulate_simple_attack(current_army, behind, 0, 0, 1);
    }
}

VA(0x004227a0, 0xDB)
DC_ADDRESS(0x0275e8, 0xb0)
MAC_ADDRESS(0x024cb8, 0x140)
void combatManager::simulate_melee_attack(army* current_army, army* target,
                                          long our_group)
{
    long hex = giNextActionExtra;
    if (!ValidHex(hex))
        return;

    long hitPoints = target->get_total_hit_points(false);
    simulate_melee_attack(current_army, hex, target, target->gridIndex,
                          our_group);

    if (target->can_retaliate(*current_army)
        && (gpGame->sSetup.difficulty > 0 || IsHuman[our_group]))
        simulate_melee_attack(target, target->gridIndex, current_army, hex,
                              1 - our_group);

    if (current_army->Is(creatureTwoAttacks) && target->get_AI_expected_damage() < hitPoints)
        simulate_melee_attack(current_army, hex, target, target->gridIndex,
                              our_group);
}

VA(0x00422880, 0x1B5)
DC_ADDRESS(0x027698, 0x15c)
MAC_ADDRESS(0x024df8, 0x22c) // MAC_ABSTRACTION_FROM(tokens1:bd8843fe9317,99.6403): IsIncapacitated now reads durations through get_spell_time; native Mac 0x24e4c expands spell slots 62/70/74.
long combatManager::simulate_actions(std::vector<army*>& list, long i,
                                     long our_group)
{
    type_AI_combat_parameters data(this, our_group);

    for (; i < list.size(); i++) {
        army* currentArmy = list[i];
        if (currentArmy->cannot_attack() || currentArmy->get_spell_time(eSpellBerserk))
            continue;
        if (currentArmy->armyType == eCreatureCatapult)
            continue;
        if (currentArmy->get_total_hit_points(true) == 0)
            continue;
        if (currentArmy->get_controlling_side() != our_group)
            return i;

        unsigned char shooting = currentArmy->can_shoot(NULL);
        if (shooting) {
            choose_shooter_action(currentArmy, true, our_group);
            if (giNextAction != COMBAT_ACTION_ARMY_SHOOT_ATTACK)
                continue;
        } else {
            choose_melee_action(currentArmy, false, true, our_group);
            if (giNextAction != COMBAT_ACTION_ARMY_MELEE_ATTACK)
                continue;
        }

        long hex = giNextActionGridIndex;
        if (!ValidHex(hex))
            continue;
        army* target = cell[hex].get_army();
        if (!target)
            continue;
        if (shooting) {
            simulate_simple_attack(currentArmy, target, 0, 1, 0);
        } else {
            simulate_melee_attack(currentArmy, target, our_group);
        }
    }
    return i;
}

VA(0x00422a40, 0xD8)
DC_ADDRESS(0x0277f4, 0x92)
MAC_ADDRESS(0x025024, 0xdc)
void combatManager::simulate_combat(long our_group, unsigned char checking_surrender)
{
    std::vector<army*> order;
    long savedAction = giNextAction;
    long savedExtra = giNextActionExtra;
    long savedGridIndex = giNextActionGridIndex;
    long savedGridIndex2 = giNextActionGridIndex2;

    find_move_order(&order);
    for (unsigned i = 0; i < order.size(); i++)
        order[i]->set_AI_expected_damage(0);
    long stoppedAt = simulate_actions(order, 0, our_group);
    if (checking_surrender)
        simulate_actions(order, stoppedAt, 1 - our_group);

    giNextAction = savedAction;
    giNextActionExtra = savedExtra;
    giNextActionGridIndex = savedGridIndex;
    giNextActionGridIndex2 = savedGridIndex2;
}

// E:\gamedcs\ai.cpp:2608..2693: separate outer/inner pointer inductions, a
// split shooter guard, and source calls to get_spell_time and clear_AI_values.
// Complete clears four AI target fields without clearing expectedDamage,
// unlike the older DC helper.
VA(0x00422b20, 0x278)
DC_ADDRESS(0x027888, 0x28e)
MAC_ADDRESS(0x025100, 0x2d4)  // anchor-caller(choose_shooter_action/choose_melee_action) + anchor-callee(SeedCombatPosition)
void combatManager::find_AI_targets(long ourGroup, const army* currentArmy,
                                    unsigned char meleeOnly,
                                    const type_AI_combat_parameters* data,
                                    searchArray* currentSearchArray)
{
    long enemyGroup = 1 - ourGroup;
    if (currentSearchArray == NULL)
        currentSearchArray = gpSearchArray;

    long i;
    long j;
    army* ours = Armies[ourGroup];
    army* theirs;
    bool shooter;
    for (i = 0; i < numArmies[ourGroup]; i++, ours++) {
        ours->clear_AI_values();
        if (ours->Is(creatureImmobilized))
            continue;
        if (ours->Is(creatureSiegeWeapon)
            && ours->armyType != eCreatureBallista)
            continue;
        if (data->simulated && ours->get_total_hit_points(true) == 0)
            continue;
        if (ours->get_spell_time(eSpellStone) > 1)
            continue;
        if (ours->get_spell_time(eSpellBlind) > 1)
            continue;
        if (ours->get_spell_time(eSpellHypnotize))
            continue;
        if (ours->get_spell_time(eSpellBerserk))
            continue;
        if (ours == currentArmy)
            continue;

        shooter = ours->can_shoot(NULL);
        if (shooter && meleeOnly)
            continue;
        if (!shooter) {
            if (meleeOnly)
                currentSearchArray->SeedCombatPosition(
                    ours, ourGroup, ours->GetSpeed(), InPlacementPhase, -1);
            else
                currentSearchArray->SeedCombatPosition(
                    ours, ourGroup, 0x7f, InPlacementPhase, -1);
        }

        theirs = Armies[enemyGroup];
        for (j = 0; j < numArmies[enemyGroup]; j++, theirs++) {
            if (theirs->armyType == eCreatureArrowTower)
                continue;
            if (meleeOnly && theirs->expected_move_order >= ours->expected_move_order)
                continue;
            if (!shooter && !cell[theirs->gridIndex].bValidMove)
                continue;
            if (data->simulated && theirs->get_total_hit_points(true) == 0)
                continue;

            long time;
            if (shooter) {
                time = 1;
            } else {
                time = currentSearchArray->get_hex(theirs->gridIndex)->cost;
                if (ours->GetSpeed() == 0 && time > 0)
                    continue;
            }
            long effect;
            if (time > ours->GetSpeed())
                effect = data->get_simple_attack_effect(*(ours), *(theirs), shooter, 0);
            else
                effect = data->get_simple_attack_effect(*(ours), *(theirs), shooter, time);
            ours->consider_attack(theirs, effect, time);
        }
    }
}

VA(0x00422da0, 0x1AD)
DC_ADDRESS(0x027b18, 0x15c)
MAC_ADDRESS(0x0253d4, 0x170)
bool combatManager::DoSpellAI()
{
    giNextAction = 0;
    if (bSpellsCast[currControl])
        return false;
    if (InPlacementPhase)
        return false;
    if (get_current_army()->Is(creatureSiegeWeapon))
        return false;
    if (iPlayer[currControl] >= 0
        && gpGame->isHuman(iPlayer[currControl])
        && !((autoCombatOn || g_goSolo)
             && gConfig.AutoSpells)
        && !IsQuickCombat())
        return false;
    long side = currControl;
    if (!can_cast_spells(side, true))
        return false;

    type_AI_spellcaster caster(this, currControl, 0);
    if (caster.cast_spell(AICheckRetreat()))
        return true;
    giNextAction = 0;
    return false;
}

// COMDAT pairing: vector<army*>::size - ai.obj's own copy.
VA_COMPGEN(0x00423110, 0x13, VECTOR_SIZE, army)

VA_COMPGEN(0x00423130, 0x209, VECTOR_INSERT, army)

// COMDAT pairing: std::_Sort<army*, func_moves_before>.
VA_COMPGEN(0x00423630, 0x186, STD_SORT, army_ptr_func_moves_before)

// COMDAT pairing: std::_Sort_0<army*, func_moves_before>.
VA_COMPGEN(0x00423340, 0x27F, STD_SORT_0, army_ptr_func_moves_before)

// COMDAT pairing: std::_Unguarded_partition<army*, func_moves_before>.
VA_COMPGEN(0x00423820, 0x87, STD_UNGUARDED_PARTITION, army_ptr_func_moves_before)

// COMDAT pairing: std::_Unguarded_insert<army*, func_moves_before>.
VA_COMPGEN(0x004237c0, 0x5E, STD_UNGUARDED_INSERT, army_ptr_func_moves_before)

// E:\gamedcs\ai.cpp:597
VA(0x004235c0, 0x44)  // retained comparator + CodeView identity
DC_ADDRESS(0x028024, 0x2a)
unsigned char func_moves_before::operator()(const army* first, const army* second)
{
    if (first->expected_move_order > second->expected_move_order)
        return true;
    if (first->expected_move_order < second->expected_move_order)
        return false;
    return first->index < second->index;
}
