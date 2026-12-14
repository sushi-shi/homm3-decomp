#include "va.h"
#include "includes.h"

#include <algorithm>

#include "ai.h"

#include "herospec.h"
#include "ai_spellvalue.h"
#include "army.h"
#include "ai_player.h"
#include "ai_tactical.h"
#include "csprite.h"
#include "findpath.h"
#include "game.h"
#include "advmgr.h"
#include "homm3_quotient.h"
#include "hero.h"
#include "misc.h"
#include "prefs.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"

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
//
// SoD 3.1 (replaced in Complete): both scans divide the ballista's damage
// by the target's reduction factor, as the arrow towers' KeepAttack does
//     hits = static_cast<long>(
//         damage / currentArmy->ComputeDefenderDamageReduction(true));
// so a protected stack looks more profitable to shoot; Complete multiplies.
//
// Evidence: Chinese SoD 3.1 /Od 0x447ca9 and its second scan use fdivr, as
// English SoD 3.0 (0x41e4b3, 0x41e5ef), 3.1 (0x41e203, 0x41e33f) and 3.2
// (0x41e3a3, 0x41e4df) do; Complete uses fmul (0x41e223, 0x41e35f).
VA(0x0041e190, 0x2A8)
DC_ADDRESS(0x023450, 0x2fe)
MAC_ADDRESS(0x01f2b4, 0x3b0)  // order-map(DC ai.obj head) + anchor-callee find_AI_targets // MAC_ABSTRACTION_FROM(tokens1:faad412b5038,97.9873): IsIncapacitated now reads durations through get_spell_time; native Mac 0x1f38c expands spell slots 62/70/74.
DC_LOC(43, 64)
int combatManager::ChooseBallistaTarget(int target_group, int attack_skill, int average_damage)
{
    long i;
    army* currentArmy;
    long hits;
    long value;
    long best_value = 0;
    long result = -1;
    type_AI_combat_parameters estimate(this, 1 - target_group);
    double damage;

    find_AI_targets(target_group, NULL, false, estimate, NULL);

    for (i = 0; i < numArmies[target_group]; i++) {
        currentArmy = &Armies[target_group][i];
        if (currentArmy->Is(creatureDead))
            continue;
#ifdef HOMM3_TARGET_MAC
        hits = static_cast<long>(
            average_damage / currentArmy->ComputeDefenderDamageReduction(1));
#else
        damage = average_damage;
        hits = static_cast<long>(
            damage * currentArmy->ComputeDefenderDamageReduction(true));
#endif
        value = currentArmy->get_loss_combat_value(
            estimate.lowest_attack, estimate.lowest_defense, true, hits,
            estimate.kills_only);
        if (currentArmy->cannot_attack() || !currentArmy->get_AI_target()
                || currentArmy->get_AI_target_time() > 5)
            value /= 5;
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
#ifdef HOMM3_TARGET_MAC
        hits = static_cast<long>(
            average_damage / currentArmy->ComputeDefenderDamageReduction(1));
#else
        damage = average_damage;
        hits = static_cast<long>(
            damage * currentArmy->ComputeDefenderDamageReduction(true));
#endif
        value = currentArmy->get_loss_combat_value(
            estimate.lowest_attack, estimate.lowest_defense, true, hits, false);
        if (currentArmy->cannot_attack() || !currentArmy->get_AI_target()
                || currentArmy->get_AI_target_time() > 5)
            value /= 5;
        else
            value /= currentArmy->get_AI_target_time();
        if (value < best_value)
            continue;
        result = i;
        best_value = value;
    }
    return result;
}

VA(0x0041e440, 0x129)
DC_ADDRESS(0x023750, 0x14c)
MAC_ADDRESS(0x01f664, 0x210)
DC_LOC(113, 45)
bool combatManager::failed_siege()
{
    DATA(0x0063abc0) static const TWallTargetId walls[4] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };

    long i;
    army* currentArmy = Armies[currControl];
    if (fortificationLevel == eFortificationNone)
        return false;
    if (iDoorStatus != DOOR_UP)
        return false;
    if (currControl == 1)
        return false;

    for (i = 0; i < numArmies[currControl]; i++, currentArmy++) {
        if (currentArmy->Is(creatureDead))
            continue;
        if (currentArmy->Is(creatureFlyingArmy | creatureCatapult))
            return false;
        if (currentArmy->can_shoot(NULL))
            return false;
    }

    for (i = 0; i < 4; i++) {
        if (!get_wall_strength(walls[i]))
            return false;
    }

    currentArmy = Armies[1 - currControl];
    for (i = 0; i < numArmies[1 - currControl]; i++, currentArmy++) {
        if (currentArmy->Is(creatureDead)
                || currentArmy->armyType == eCreatureArrowTower)
            continue;
        if (!combatManager::InCastle(currentArmy->gridIndex))
            return false;
    }
    return true;
}

// E:\gamedcs\ai.cpp:162
// The whole retreat decision, and the DC local roster names four of its
// variables verbatim (surrender_cost, combat_value, iSideFV, artifact).
// Five gates, then a value model:
//   - a computer (non-human) side is gated on the scenario difficulty,
//     and difficulty 1 only retreats on a coin flip;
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
// byte-flat.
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
// isActive/artifact arms instead of continue, `armies[side] + i`;
// `threshold > ratio` 98.33. Earlier measurements: HasBuilding nesting
// get_building_mask() (not in DC) or a named __int64 per arm matched the
// multiply (96.01; DC lines 326/327 are single statements), a bool
// besiegedTownOnly, block-local surrender_cost/combat_value/fightValues,
// raw isActive fields, a named attribute word, `== 0` spelling and a
// braceless HasBuilding were byte-flat.
// 2026-11-28 ratio spellings (compile-m: one assembly over all 64 handle
// offsets, so TU state does not reach either residual): the quotient tested
// inline 97.99, `return ratio < threshold` 79.02, a double ratio 98.74, a
// long or float denominator local 98.49/98.25, a named float numerator
// 98.93 (two statements, unlike DC 324).
// 2026-12-06 (lane OA): an inline float fraction(num, den) helper for the
// ratio is byte-flat (98.99); the two-statement ratio with implicit
// conversions is 98.98.
// 2026-12-10: the body follows the /Od build (od 0x448300), whose frame
// declares owner, player, count, i, besiegedTownOnly, currentTown,
// artifactsValue, slot, artifact, value, surrender_cost, currentArmy,
// side, iSideFV, threshold, ratio, combat_value (in the side loop) and
// experienceBonus in that order: one `i` serves the town census, the
// backpack, the stack walk's count and the army loop; one `value` and one
// `currentArmy` serve every loop; the town tests read currControl itself.
// The town bonus scales iSideFV[side] itself, as the /Od body does
// (0x448300); Complete compiles that to its accumulator multiply, so the
// spelling is shared.
// Byte-flat in retail (98.99).
// 2026-12-11: the ratio goes through the quotient helper the other x87
// division sites use (docs/vc6/regalloc.md, "x87 rounding temporaries"):
// the dividend is loaded before the divisor is rounded into the shared
// slot, 98.99 -> 100%.
// 2026-12-14: the /Od body divides through checked operands (no quotient
// call or body: `fild; fild; fdivp`), and checked_quotient here makes the
// whole SoD body exact (with the iSideFV spelling above), but Complete then
// falls to 99.56%: the fight-value multiply keeps numTroops in ECX
// (`imul eax, ecx`) where the game reuses EAX (`imul eax, [edi+0x64]`).
// The state oracle (rotate, color, priority, handles, bins) finds one state
// that restores it: phase 0 (docs/vc6/phase-flag.md), which a function
// compiled after ChooseBallistaTarget and failed_siege does not receive.
// The quotient helper stays until the natural source for that is found.
VA(0x0041e570, 0x546)
DC_ADDRESS(0x02389c, 0x690)
MAC_ADDRESS(0x01f874, 0x7e4)  // order-map(DC ai.obj head) + anchor-callee failed_siege
DC_LOC(162, 167)
bool combatManager::AICheckRetreat()
{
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
    long owner = Heroes[currControl]->playerOwner;
    playerData* player = &gpGame->player[owner];
    long count = 0;
    long i;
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
    if (count == 1 && currControl == 1 && besiegedTownHasTavern)
        return false;
    if (combatTown && currControl == 1
        && (combatTown->townType != eTownStronghold
            || !combatTown->HasBuilding(SPECIAL_BUILDING_ID, true)))
        return false;
    if (failed_siege())
        return true;

    long artifactsValue = 0;
    long slot;
    type_artifact artifact;
    long value;
    for (slot = 0; slot < kNumArtifactSlots + 1; slot++) {
        artifact = Heroes[currControl]->get_artifact(TArtifactSlot(slot));
        if (artifact.type != eArtifactNone) {
            value = AI_get_value_of_artifact(artifact, iPlayer[currControl]);
            value = max(value,
                        static_cast<long>(
                            akArtifactTraits[artifact.type].m_cost / 2));
            artifactsValue += value;
        }
    }
    for (i = 0; i < HERO_BACKPACK_CAPACITY; i++) {
        artifact = Heroes[currControl]->get_backpack(i);
        if (artifact.type != eArtifactNone) {
            value = AI_get_value_of_artifact(artifact, iPlayer[currControl]);
            value = max(value,
                        static_cast<long>(
                            akArtifactTraits[artifact.type].m_cost / 2));
            artifactsValue += value;
        }
    }
    if (artifactsValue < 1000
        && Heroes[currControl]->experience < 2000)
        return false;
    long surrender_cost = get_surrender_cost();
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
    if (player->resources[GOLD] < surrender_cost + 2500)
        return false;
    long side;
    int iSideFV[NUM_SIDES];
    float threshold;
    float ratio;
    for (side = 0; side < NUM_SIDES; side++) {
        long combat_value = 0;
        for (i = 0; i < combatManager::MAX_COMBAT_ARMIES; i++) {
            currentArmy = &Armies[side][i];
            if (currentArmy->IsActive()) {
                value = currentArmy->numTroops
                        * currentArmy->sMonInfo.baseFightValue;
                if (!(currentArmy->sMonInfo.attributes & creatureDone))
                    value = static_cast<long>(value * 1.2);
                combat_value += value;
            }
        }
        iSideFV[side] = combat_value;
        if (combatTown && side == 1)
            iSideFV[side] =
                static_cast<long>(iSideFV[side] * 1.1);
    }
    iSideFV[1 - currControl] *= 1.1;

    // Mac 0+0x1fef4..0x1ff2c loads 0.16f and adds
    // 0.06f, 0.05f, or 0.04f in the selected arm.
    // VC6 also needs the third increment: 0.16f +
    // 0.04f rounds to retail 0x3e4ccccc in single
    // precision; the decimal 0.2f is 0x3e4ccccd.
    threshold = 0.16f;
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
    ratio = quotient(static_cast<float>(iSideFV[currControl]),
                     static_cast<float>(iSideFV[0] + iSideFV[1]));
    if (ratio < threshold)
        return true;
    return false;
}

VA(0x0041eac0, 0xB8)
DC_ADDRESS(0x023f2c, 0xe0)
MAC_ADDRESS(0x020058, 0x128)
DC_LOC(339, 18)
long combatManager::get_total_combat_value(long side, long lowest_attack, long lowest_defense, bool include_cripples) const
{
    long i;
    long total = 0;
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

// DC ai.cpp:365 identifies this as a TU-local helper before the shooter
// chooser.
// THE UNDEAD SKIP is a four-term conjunction and its polarity is the
// whole shape: when the attacker is undead (the Lich's cloud), an undead
// target is dropped unless the centre hex is one of its two hexes, so
// only the stack aimed at directly is priced among the undead.
VA(0x0041eda0, 0xFD)
DC_ADDRESS(0x02400c, 0xd8)
MAC_ADDRESS(0x020180, 0x114)
OD_ADDRESS(0x449060, 0x137)
DC_LOC(365, 24)
static long get_area_attack_value(const army& current_army, long hex, long our_group, type_AI_combat_parameters& data)
{
    army_array targets;
    unsigned i;
    army* target;
    long total = 0;
    gpCombatManager->mark_area_effect(hex, 1, true, targets);
    for (i = targets.size(); i-- != 0; ) {
        target = targets[i];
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
DC_LOC(397, 71)
long combatManager::choose_shooter_target(const army* current_army, type_AI_combat_parameters& data, long& best_value) const
{
    long i;
    long value;
    long hex;
    long secondValue;
    long best_target = -1;
    long our_group = data.get_group();
    long enemy_group = data.get_enemy_group();
    bool is_area_effect = false;
    const army* bestArmy = NULL;
    army_array targets;
    const army* target;

    if (current_army->armyType == eCreatureMagog
            || current_army->armyType == eCreatureLich
            || current_army->armyType == eCreaturePowerLich)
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
        best_target = hex;
    }
    return best_target;
}

VA(0x0041eea0, 0x1B9)
DC_ADDRESS(0x02429c, 0x28e)
MAC_ADDRESS(0x0205c4, 0x3cc)
DC_LOC(475, 72)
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
    long i;
    long value;
    long weakest;
    long strength;
    for (i = 0; i < 4; i++) {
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

    // Retail +0xee multiplies by the double 3.0 at 0x63ac28, not 1.2.
    if (static_cast<double>(value) / estimate.friendly_combat_value
            <= static_cast<double>(best_value) * 3.0 / estimate.enemy_combat_value)
        return false;

    weakest = 100;
    count = 0;
    for (i = 0; i < 4; i++) {
        strength = get_wall_strength(walls[i]);
        if (strength > 0 && strength <= weakest) {
            if (strength < weakest)
                count = 0;
            count++;
            weakest = strength;
        }
    }

    count = SRandom(1, count);
    for (i = 0; i < 4; i++) {
        strength = get_wall_strength(walls[i]);
        if (strength == weakest) {
            --count;
            if (count == 0)
                break;
        }
    }
    giNextAction = 9;
    giNextActionGridIndex = wallTargets[walls[i]].target_hex;
    giNextActionExtra = -1;
    return true;
}

VA(0x0041f060, 0xD1)
DC_ADDRESS(0x02452c, 0xd8)
MAC_ADDRESS(0x020990, 0x124)
DC_LOC(558, 31)
void combatManager::choose_shooter_action(const army* current_army, bool simulated, long side)
{
    long enemy_side = 1 - side;
    long targetHex;
    long best_value = 0;
    type_AI_combat_parameters data(this, side);
    data.simulated = simulated;
    find_AI_targets(enemy_side, NULL, false, data, NULL);
    targetHex = choose_shooter_target(current_army, data, best_value);
    if (!simulated && current_army->Is(creatureCatapult)
            && choose_cyclops_action(best_value, side, data))
        return;
    if (targetHex < 0) {
        giNextAction = 3;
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

// The four-byte slot passed to sort has no relocation. Dreamcast gives
// operator() a this pointer and two arguments. Its source precedes
// get_move_order, but its body follows DoSpellAI in the object. SoD 3.1
// also emits it among the sort helpers (0x450f00). An in-class definition
// gives the same order here, between _Sort_0 and _Sort.
class func_moves_before {
public:
    VA(0x004235c0, 0x44)  // retained comparator + CodeView identity
    DC_ADDRESS(0x028024, 0x2a)
    OD_ADDRESS(0x450f00, 0x5c)
    DC_LOC(597, 5)
    bool operator()(const army* first, const army* second)
    {
        if (first->expected_move_order > second->expected_move_order)
            return true;
        if (first->expected_move_order < second->expected_move_order)
            return false;
        return first->index < second->index;
    }
};

// STATIC with a single call site, inlined (DC's row has no retail slot); a
// separate function so the five arms converge on one return. The `> 1` on
// the two disabled counters is the retail test.
DC_ADDRESS(0x024604, 0x90)
MAC_ADDRESS(0x020ab4, 0xe0)
DC_LOC(610, 15)
static long get_move_order(const army* current_army)
{
    if (current_army->armyType == eCreatureFirstAidTent
            || current_army->armyType == eCreatureAmmoCart)
        return -100000;
    if (current_army->get_spell_time(eSpellBlind) > 1
            || current_army->get_spell_time(eSpellStone) > 1)
        return -10000;
    if (current_army->Is(creatureDone)
            || current_army->IsIncapacitated())
        return current_army->GetSpeed() - 1000;
    if (current_army->Is(creatureWaiting) || gpCombatManager->is_in_second_phase())
        return -current_army->GetSpeed();
    return current_army->GetSpeed();
}

VA(0x0041f140, 0x23F)
DC_ADDRESS(0x024694, 0x21e)
MAC_ADDRESS(0x020b94, 0x2b4)
DC_LOC(633, 55)
void combatManager::find_move_order(army_array* result)
{
    army_array order;
    long side;
    long i;
    army* current_army;
    long wantSide;
    long key;
    long j;

    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < numArmies[side]; i++) {
            current_army = &Armies[side][i];
            if (current_army->armyType == eCreatureArrowTower)
                continue;
            if (!current_army->Is(creatureDead)) {
                current_army->expected_move_order = get_move_order(current_army);
                order.push_back(current_army);
            }
        }
    }
    std::sort(order.begin(), order.end(), func_moves_before());
    wantSide = currArmyGroup;
    for (i = 0; i < order.size(); i++) {
        if (order[i]->group != wantSide) {
            key = order[i]->expected_move_order;
            j = i + 1;
            while (j < order.size() && order[j]->expected_move_order == key) {
                if (order[j]->group == wantSide) {
                    std::swap(order[i], order[j]);
                    break;
                }
                j++;
            }
        }
        wantSide = 1 - order[i]->group;
    }
    for (i = 0; i < order.size(); i++) {
        order[i]->expected_move_order = order.size() - i;
        if (result)
            result->push_back(order[i]);
    }
}

// original get_attack_value.
// DC proves this ordinary file-static helper, its data reference,
// named double combat_value, and separate integer-return branches; inlined
// in get_attack_change below.
DC_ADDRESS(0x0248b4, 0x180)
MAC_ADDRESS(0x020e48, 0x14c)
DC_LOC(696, 24)
static long get_attack_value(const army* current_army, const army* enemy,
                           long enemy_hit_points, type_AI_combat_parameters& data)
{
    long damage;
    long currentHits;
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

VA(0x0041f3b0, 0x1C2)
DC_ADDRESS(0x024a34, 0x12e)
MAC_ADDRESS(0x020f94, 0x15c)
DC_LOC(731, 41)
long combatManager::get_attack_change(const army* current_army, const army* enemy, type_AI_combat_parameters& data)
{
    if (enemy->get_spell_time(eSpellStone) || enemy->retaliationCount == 0)
        return 0;
    if (enemy->retaliationCount > 1)
        return 0;
    long enemy_hit_points = enemy->get_total_hit_points(data.simulated);
    long ourHits = current_army->get_total_hit_points(data.simulated);
    long committed = 0;
    long bestOther = 0;
    long change;
    long i;
    const army* friendly;
    enemy_hit_points -= AI_get_attack_damage(*current_army, ourHits, *enemy, false, 0);
    if (enemy_hit_points <= 0)
        return 0;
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

// ECombatAction's move rung (cmbtmgr.h), which only move_toward's debug
// trace reads here. Like command.cpp's rungs it stays a file-local constant:
// as an enumerator of the header enum it moves game::TransmitSaveGame
// (game) off its exact form by one declaration.
static const int COMBAT_ACTION_ARMY_MOVE = 2;

// DC calls get_spell_time but reads the side without a call.
// Its move_toward public ends in PBJ_N, proving the waiting flag is bool.
VA(0x0041f580, 0x304)
DC_ADDRESS(0x024b64, 0x2f8)
MAC_ADDRESS(0x0210f0, 0x3cc)
DC_LOC(779, 112)
bool combatManager::move_toward(const army* current_army, long target_hex, const long* enemy_attacks, bool consider_waiting)
{
    long limit;
    long moveLeft;
    long pathIndex;
    long hex;
    long second_hex;
    long bestDanger;
    long start_danger;
    const pathCell* pathHex;
    bool committed;

    if (current_army->get_spell_time(eSpellBind) || !current_army->GetSpeed())
        return false;
    gpSearchArray->FindCombatPath(current_army, currControl, target_hex,
                                  InPlacementPhase, 0x7f, -1);
    if (static_cast<long>(gpSearchArray->get_path_steps()) <= 0)
        return false;
    giNextAction = 2;
    moveLeft = current_army->GetSpeed();
    pathIndex = gpSearchArray->get_path_steps() - 1;
    hex = current_army->gridIndex;
    bestDanger = 0;
    start_danger = 0;
    giNextActionGridIndex = hex;
    if (InPlacementPhase)
        moveLeft = pathIndex + 1;
    if (InPlacementPhase || in_second_phase)
        consider_waiting = false;
    if (gpGame->sSetup.difficulty < 2 && !IsHuman[current_army->group])
        consider_waiting = false;
    if (enemy_attacks == NULL) {
        consider_waiting = false;
    } else {
        bestDanger = enemy_attacks[hex];
        if (current_army->Is(creatureDoubleWide)) {
            second_hex = hex + current_army->OffsetToFront(-1);
            bestDanger = min(bestDanger, enemy_attacks[second_hex]);
        }
        start_danger = bestDanger;
    }

    committed = false;
    limit = (pathIndex / moveLeft) * moveLeft;
    while (pathIndex >= 0 && moveLeft > 0) {
        hex = current_army->GetAdjacentCellIndex(
                hex, gpSearchArray->get_step(pathIndex));
        if (!ValidHex(hex))
            break;
        pathHex = gpSearchArray->get_hex(hex);
        if (pathHex->flight_cost == 0) {
            if (current_army->Is(creatureDoubleWide))
                second_hex = hex + current_army->OffsetToFront(-1);
            else
                second_hex = hex;
            if (!((((pathIndex + 1) <= limit && committed) || consider_waiting)
                        && enemy_attacks != NULL)
                    || (enemy_attacks[hex] >= bestDanger
                        && enemy_attacks[second_hex] >= bestDanger)) {
                if (!InPlacementPhase
                        || !is_outside_placement_boundry(
                                current_army->group, hex)) {
                    giNextActionGridIndex = hex;
                    committed = true;
                    if (enemy_attacks != NULL) {
                        bestDanger = enemy_attacks[hex];
                        if (current_army->Is(creatureDoubleWide))
                            bestDanger = min(bestDanger,
                                    enemy_attacks[second_hex]);
                    }
                }
            }
            if (!current_army->Is(creatureFlyingArmy)) {
                if (gpSearchArray->is_moat(static_cast<short>(hex))
                        || gpSearchArray->is_moat(
                                static_cast<short>(second_hex)))
                    moveLeft = 0;
            }
        }
        pathIndex--;
        moveLeft--;
    }

    if (consider_waiting && giNextActionGridIndex != hex
            && bestDanger >= start_danger)
        giNextAction = 8;
    if (giNextActionGridIndex == current_army->gridIndex) {
        if (consider_waiting)
            giNextAction = 8;
        else
            giNextAction = 3;
    }
    if (giNextAction == COMBAT_ACTION_ARMY_MOVE) {
        DEBUG_TRACE(("%s moving to hex %d", current_army->GetName(),
                     giNextActionGridIndex));
    }
    return true;
}

VA(0x0041f890, 0x8F)
DC_ADDRESS(0x024e5c, 0x98)
MAC_ADDRESS(0x0214bc, 0xd8)
OD_ADDRESS(0x44a430, 0xdc)
DC_LOC(897, 18)
bool combatManager::can_cast_spells(long side, bool hero_spell) const
{
    if (!hero_spell && m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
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
DC_LOC(926, 67)
long combatManager::get_area_effect(long side, const army* our_army, long marked_enemies, const type_AI_combat_parameters& estimate) const
{
    const army* enemy;
    long i;
    long result = 0;
    SpellID spell;
    hero* castingHero;
    long damage;
    long worst_damage;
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
        castingHero = Heroes[side];
        worst_damage = 0;
        for (spell = eSpellFirstCombatSpell; spell < kNumSpells;
             spell = SpellID(spell + 1)) {
            if (!castingHero->SpellIsAvailable(spell))
                continue;
            if (spell != eSpellFrostRing && spell != eSpellFireball
                    && spell != eSpellInferno
                    && spell != eSpellMeteorShower)
                continue;
            mastery = castingHero->get_spell_level(spell, m_magicTerrain);
            if (castingHero->GetManaCost(spell, ArmyGroups[1 - side],
                                          m_magicTerrain)
                    <= castingHero->mana) {
                damage = ComputeSpellDamage(spell, iSideSpellPower[side],
                                            mastery, castingHero,
                                            Heroes[1 - side], our_army,
                                            false);
                damage = static_cast<long>(damage
                    * SpellCastWorkChance(spell, side, our_army, false, true, 0));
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

DC_ADDRESS(0x0250e0, 0x42)
MAC_ADDRESS(0x0217e8, 0x78)
DC_LOC(1000, 7)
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
DC_LOC(1014, 73)
void combatManager::mark_friendly_armies(const army* our_army, long* enemy_attacks, long marked_enemies, const type_AI_combat_parameters& estimate) const
{
    const army* friendly;
    long i;
    long direction;
    long hex;
    long meleeValue;
    long area_effect = get_area_effect(estimate.get_enemy_group(), our_army,
                                       marked_enemies, estimate);
    long limit_value;
    unsigned char overlap_hex[COMBAT_GRID_CELLS];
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
        if (friendly->Is(creatureDoubleWide))
            direction = 8;
        else
            direction = 6;
        while (direction-- > 0) {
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

static void find_attack_hexes(const army* our_army, long target_hex, long start,
                              long stop, long limit_cost,
                              const searchArray* currentSearchArray,
                              std::vector<long>& result);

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
DC_LOC(1121, 22)
static void find_attack_hexes(const army* our_army, const army* enemy, const searchArray* search_array, std::vector<long>& result)
{
    result.clear();
    long sides;
    if (our_army->Is(creatureDoubleWide))
        sides = 8;
    else
        sides = 6;
    find_attack_hexes(our_army, our_army->gridIndex, 0, sides,
                      enemy->GetSpeed(), search_array, result);
    if (enemy->Is(creatureDoubleWide)) {
        long secondHex = our_army->gridIndex - enemy->OffsetToFront(-1);
        if (enemy->facing == 0)
            find_attack_hexes(our_army, secondHex, 0, 3, enemy->GetSpeed(),
                              search_array, result);
        else
            find_attack_hexes(our_army, secondHex, 3, 6, enemy->GetSpeed(),
                              search_array, result);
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
VA(0x0041fd60, 0x2F6)
DC_ADDRESS(0x02544c, 0x254)
MAC_ADDRESS(0x021cc0, 0x27c)  // anchor-callee
DC_LOC(1152, 82)
void combatManager::mark_multiheaded_enemy(const army* our_army, const army* enemy, long* enemy_attacks, long limit_value, searchArray* search_array, const type_AI_combat_parameters& estimate) const
{
    const army* allied_army = Armies[estimate.get_group()];
    long value = -estimate.get_simple_attack_effect(*(enemy), *(our_army), false, 0);
    unsigned char priced[COMBAT_GRID_CELLS];
    unsigned char counted[COMBAT_GRID_CELLS];
    std::vector<long> hexes;
    long i;
    long j;
    long hex;
    long target;
    long direction;
    long directions;
    memset(priced, 0, COMBAT_GRID_CELLS);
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
        memset(counted, 0, COMBAT_GRID_CELLS);
        find_attack_hexes(allied_army, enemy, search_array, hexes);
        for (j = hexes.size(); j-- > 0; ) {
            hex = hexes[j];
            directions = enemy->get_multi_head_directions(
                    hex, allied_army, allied_army->gridIndex);
            if (enemy->Is(creatureDoubleWide))
                direction = 8;
            else
                direction = 6;
            while (direction-- > 0) {
                if ((directions & (1 << direction)) == 0)
                    continue;
                target = enemy->get_adjacent_hex(hex, direction);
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
                counted[target] = 1;
                priced[target] = 1;
            }
        }
    }
}

VA(0x00420060, 0x1FB)
DC_ADDRESS(0x025308, 0x9e)
MAC_ADDRESS(0x021a9c, 0x124)
DC_LOC(1097, 16)
static void find_attack_hexes(const army* our_army, long target_hex, long start, long stop, long limit_cost, const searchArray* currentSearchArray, std::vector<long>& result)
{
    const pathCell* cell;
    long direction;
    long hex;
    for (direction = start; direction < stop; direction++) {
        hex = our_army->get_adjacent_hex(target_hex, direction);
        if (combatManager::ValidHex(hex)) {
            cell = currentSearchArray->get_hex(hex);
            if (cell->visited && cell->cost <= limit_cost)
                result.push_back(hex);
        }
    }
}

VA(0x00420260, 0x368)
DC_ADDRESS(0x0256a0, 0x2f8)
MAC_ADDRESS(0x021fc0, 0x424)
DC_LOC(1241, 104)
void combatManager::mark_enemy_attacks(const army* our_army, long* enemy_attacks, long& dangerous_enemies, const type_AI_combat_parameters& estimate) const
{
    long our_group = estimate.get_group();
    long enemy_group = estimate.get_enemy_group();
    const army* enemy;
    const army* friendly;
    const pathCell* pathHex;
    long value;
    long i;
    long j;
    long limit_value = get_enemy_attack_limit(our_army, estimate);
    long direction;
    long adjacent;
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
            if (enemy->Is(creatureMultiHeaded) && gpGame->sSetup.difficulty >= 2
                    && !IsHuman[our_group])
                mark_multiheaded_enemy(our_army, enemy, enemy_attacks,
                                       limit_value, gpSearchArray, estimate);
            continue;
        }
        value = -estimate.get_simple_attack_effect(*(enemy), *(our_army), false, 0);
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
            if (enemy->facing == 0)
                direction = 4;
            else
                direction = 1;
            for (j = 0; j < COMBAT_GRID_CELLS; j++) {
                pathHex = gpSearchArray->get_hex(j);
                if (!pathHex->visited
                        || gpSearchArray->is_moat(static_cast<short>(j)))
                    continue;
                adjacent = gAdjacentIndex[j].adjacent[direction];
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

VA(0x004205d0, 0x185)
DC_ADDRESS(0x025998, 0x172)
MAC_ADDRESS(0x0223e4, 0x1ec)  // linkorder
DC_LOC(1357, 80)
bool combatManager::choose_defense_hex(const army* current_army, const army* client, long& best_hex, long& open_hexes, const searchArray* currentSearchArray)
{
    const pathCell* path;
    long hex;
    long travelTime;
    long hexesCovered;
    long best_travel_time;
    long best_hexes_covered;
    long direction;
    army* occupant;

    open_hexes = 0;
    best_hex = -1;
    for (direction = 0; direction < COMBAT_DIRECTION_WIDE_LOWER + 1; direction++) {
        if (direction >= COMBAT_DIRECTION_COUNT && !client->Is(creatureDoubleWide))
            continue;
        hex = client->get_adjacent_hex(direction);
        if (!combatManager::ValidHex(hex))
            continue;
        occupant = cell[hex].get_army();
        if (occupant != NULL && occupant != current_army)
            continue;
        open_hexes++;
        path = currentSearchArray->get_hex(hex);
        if (!path->visited)
            continue;
        if (InPlacementPhase)
            travelTime = 1;
        else
            travelTime = currentSearchArray->get_travel_time(current_army, hex);
        if (current_army->Is(creatureDoubleWide)
                && client->is_adjacent(
                    hex + current_army->OffsetToFront(-1)))
            hexesCovered = 2;
        else
            hexesCovered = 1;
        if (best_hex >= 0) {
            if (travelTime > best_travel_time)
                continue;
            if (travelTime == best_travel_time) {
                if (hexesCovered < best_hexes_covered)
                    continue;
                if (hexesCovered == best_hexes_covered) {
                    if (client->facing == FACING_RIGHT) {
                        if (cell[hex].refX < cell[best_hex].refX)
                            continue;
                    } else if (cell[hex].refX > cell[best_hex].refX) {
                        continue;
                    }
                }
            }
        }
        best_hex = hex;
        best_travel_time = travelTime;
        best_hexes_covered = hexesCovered;
    }
    return best_hex >= 0;
}

VA(0x00420760, 0x187)
DC_ADDRESS(0x025b0c, 0x174)
MAC_ADDRESS(0x0225d0, 0x1ac)
DC_LOC(1445, 61)
bool combatManager::attempt_shooter_defense(const army* current_army, const searchArray* currentSearchArray, const type_AI_combat_parameters& estimate)
{
    const army* our_army = Armies[currControl];
    const army* bestClient = NULL;
    long open_hexes = 0;
    long value = 0;
    long i;
    long hex;
    long time;
    long bestTime = 0;
    long best_hex = -1;
    long best_value = 0;
    for (i = 0; i < numArmies[currControl]; i++, our_army++) {
        if (our_army->Is(creatureDead))
            continue;
        if (our_army->armyType == eCreatureArrowTower)
            continue;
        if (our_army->armyType == eCreatureCatapult)
            continue;
        if (!our_army->can_shoot(NULL)
            || our_army->Is(creatureNoMeleePenalty))
            continue;
        if (!choose_defense_hex(current_army, our_army, hex, open_hexes,
                                currentSearchArray))
            continue;
        if (InPlacementPhase)
            time = 1;
        else
            time = currentSearchArray->get_travel_time(current_army, hex);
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
        giNextAction = 3;
        return true;
    }
    move_toward(current_army, best_hex, NULL, false);
    return true;
}

VA(0x004208f0, 0x184)
DC_ADDRESS(0x025c80, 0x178)
MAC_ADDRESS(0x02277c, 0x248)
DC_LOC(1513, 51)
bool combatManager::choose_to_run(const army* our_army, const long* enemy_attacks, const searchArray* search_array)
{
    if (gpGame->sSetup.difficulty < 2
        && !IsHuman[our_army->group])
        return false;

    long worst_danger;
    long hex;
    const pathCell* pathHex;
    long best_distance;
    long danger;
    long bestHex;
    worst_danger = enemy_attacks[our_army->gridIndex];
    if (our_army->Is(creatureDoubleWide))
        worst_danger = min(worst_danger,
                           enemy_attacks[our_army->get_second_grid_index()]);

    if (worst_danger >= 0)
        return false;
    if (our_army->IsIncapacitated() || our_army->get_spell_time(eSpellBind))
        return false;

    best_distance = 0;
    bestHex = -1;
    for (hex = 0; hex < COMBAT_GRID_CELLS; ++hex) {
        pathHex = search_array->get_hex(hex);
        if (!pathHex->visited || pathHex->flight_cost > 0
            || pathHex->cost > our_army->GetSpeed())
            continue;

        danger = enemy_attacks[hex];
        if (our_army->Is(creatureDoubleWide))
            danger = min(danger,
                         enemy_attacks[hex + our_army->OffsetToFront(-1)]);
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

// Per side it sums get_total_combat_value over every stack that can
// still act - not dead (creatureDead), none of the three
// disable counters set, and not the immovable Arrow Tower - and keeps a
// second running total over just the shooters. A side whose hero can
// still cast then adds the best spell that hero has, priced by
// type_spellvalue with the side's WHOLE combat value as the stack
// value: a hero's spell reaches the enemy from the back row exactly as
// a shot does, so it belongs in the shooting column.
VA(0x00420a80, 0x264)
DC_ADDRESS(0x025df8, 0x214)
MAC_ADDRESS(0x0229c4, 0x28c)
DC_LOC(1572, 55)
bool combatManager::has_ranged_advantage(type_AI_combat_parameters& data)
{
    const army* stack;
    long side;
    long i;
    long combat_value = 0;
    long shooterValue[NUM_SIDES];
    long totalValue[NUM_SIDES];

    for (side = 0; side < NUM_SIDES; side++) {
        shooterValue[side] = 0;
        totalValue[side] = 0;
        stack = Armies[side];
        for (i = 0; i < numArmies[side]; i++, stack++) {
            if (stack->Is(creatureDead)
                    || stack->IsIncapacitated()
                    || stack->armyType == eCreatureArrowTower)
                continue;
            combat_value = stack->get_total_combat_value(
                data.lowest_attack, data.lowest_defense);
            totalValue[side] += combat_value;
            if (!stack->can_shoot(NULL))
                continue;
            shooterValue[side] += combat_value;
        }
        if (Heroes[side] != NULL && can_cast_spells(side, true)) {
            type_spellvalue spell_value(Heroes[side]);
            spell_value.set_stack_value(totalValue[side]);
            shooterValue[side] += spell_value.get_best_spell_value(SPELL_FLAG_AI_DAMAGE);
        }
    }

    if (fortificationLevel >= eFortificationCitadel) {
        int archers;
        int skill;
        combatTown->CalcNumLevelArchers(&archers, &skill);
        if (wallLevel[eWallSectionMainBuilding] > 0)
            shooterValue[1] += akCreatureTypeTraits[eCreatureArcher].AI_value
                                * archers;
        if (fortificationLevel == eFortificationCastle) {
            if (wallLevel[eWallSectionLowerTower] > 0)
                shooterValue[1] +=
                    akCreatureTypeTraits[eCreatureArcher].AI_value
                    * (archers + 1) / 2;
            if (wallLevel[eWallSectionUpperTower] > 0)
                shooterValue[1] +=
                    akCreatureTypeTraits[eCreatureArcher].AI_value
                    * (archers + 1) / 2;
        }
    }

    return shooterValue[data.get_group()] > shooterValue[data.get_enemy_group()];
}

// CodeView's type_spellvalue destructor is compiler-generated (dc 0x28050).
VA_COMPGEN(0x00420cf0, 0x26, IMPLICIT_DTOR, type_spellvalue)

// E:\gamedcs\ai.cpp:1635
// The Master Genie / Ogre Mage chooser: it walks OUR OWN side from the
// last slot down, skips anything the caster cannot legally target, and
// takes the best-scoring friend. Two gates are worth naming - once the
// caller's best_value (the melee or spell action already priced) is
// non-zero the whole call is abandoned three times in ten, and once
// best_value is positive a friend is only considered when it is worth at
// least as much as the caster itself.

// `value` IS UNINITIALISED on the fall-through arm (it reads the dead
// `estimate` parameter slot back). Only choose_spell_action reaches this
// body, and it only sends the two ids the test names, so the arm is
// unreachable - but it is transcribed as written.

// One `i` is initialized before the caster.

VA(0x00420d20, 0x1D5)
DC_ADDRESS(0x02600c, 0x132)
MAC_ADDRESS(0x022cb8, 0x1ac)  // anchor-callee
DC_LOC(1635, 51)
bool combatManager::choose_creature_spell(const army* current_army, long& best_value, type_AI_combat_parameters& estimate)
{
    // Dreamcast calls get_group again in the loop; Complete caches the side
    // before construction.
    long side = estimate.get_group();
    long i = numArmies[side];
    const army* target;
    long bestHex = -1;
    long value;
    long our_value = current_army->get_total_combat_value(
            estimate.lowest_attack, estimate.lowest_defense);
    long target_value;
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
            target_value = target->get_total_combat_value(
                estimate.lowest_attack, estimate.lowest_defense);
            if (our_value > target_value)
                continue;
        }
        switch (current_army->armyType) {
        case eCreatureMasterGenie:
            value = caster.get_caliph_value(target);
            break;
        case eCreatureOgreMage:
            value = caster.get_ogre_mage_value(target);
            break;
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

// RETAIL-ONLY SoD chooser. choose_spell_action's jump table routes only
// eCreatureFaerieDragon here. It scans the visible 15 columns of every
// combat row and asks the creature-specific spell valuer for the best hex;
// positive ties do not replace an earlier choice.

// bestValue is stored before bestHex on acceptance.
// SoD 3.1 /Od 0x44c520 form: value and hex declared ahead of the caster,
// the spell read through army's getter as the call's argument.
VA(0x00420f00, 0xFB)
MAC_ADDRESS(0x022e64, 0x130)
OD_ADDRESS(0x44c520, 0x135)
bool combatManager::chooseFaerieDragonSpellTarget(
        const army* currentArmy, long& bestValue,
        type_AI_combat_parameters& estimate)
{
    long bestHex = -1;
    long value;
    long hex;
    type_AI_spellcaster caster(this, estimate.get_group(), true);
    for (hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        if (InInvisibleColumn(hex))
            continue;
        value = caster.getFaerieDragonSpellValue(
                hex, currentArmy->numTroops * 5,
                currentArmy->getFaerieDragonSpell());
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
VA(0x00421000, 0x275)
DC_ADDRESS(0x026140, 0x324)
MAC_ADDRESS(0x022f94, 0x2e4)  // anchor-callee
DC_LOC(1694, 93)
bool combatManager::choose_resurrect_action(const army* current_army, long& best_value, type_AI_combat_parameters& estimate)
{
    long i;
    const army* target;
    long hex;
    long best_target_hex = -1;
    long value;
    if (!current_army->can_cast_resurrect())
        return false;
    army demon_army;
    if (current_army->armyType == eCreaturePitLord)
        demon_army.initialize(eCreatureDemon, 1,
                             Heroes[estimate.get_group()],
                             estimate.get_group(), 0, 0);
    for (i = numArmies[estimate.get_group()]; i--; ) {
        target = &Armies[estimate.get_group()][i];
        if (target == current_army || target->armyType == eCreatureArrowTower)
            continue;
        hex = target->gridIndex;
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
            if (!target->Is(creatureDead))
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
        value = current_army->get_resurrection_size(target);
        if (value == 0)
            continue;
        if (current_army->armyType == eCreaturePitLord)
            value = static_cast<long>(value
                * demon_army.get_unit_combat_value(estimate.lowest_attack,
                                                   estimate.lowest_defense,
                                                   false, NULL));
        else
            value = static_cast<long>(value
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

VA(0x00421280, 0x166)
DC_ADDRESS(0x026464, 0x96)
MAC_ADDRESS(0x023278, 0x148)
OD_ADDRESS(0x44cbd0, 0x17e)
DC_LOC(1794, 22)
bool combatManager::choose_spell_action(const army* current_army, long& best_value, type_AI_combat_parameters& estimate)
{
    if (InPlacementPhase)
        return false;
    if (!can_cast_spells(estimate.get_group(), false))
        return false;
    if (current_army->sMonInfo.m_numSpells == 0)
        return false;
    switch (current_army->armyType) {
    case eCreatureArchangel:
    case eCreaturePitLord:
        if (choose_resurrect_action(current_army, best_value, estimate))
            return true;
        break;
    case eCreatureMasterGenie:
    case eCreatureOgreMage:
        if (choose_creature_spell(current_army, best_value, estimate))
            return true;
        break;
    case eCreatureFaerieDragon:
        if (chooseFaerieDragonSpellTarget(current_army, best_value, estimate))
            return true;
        break;
    }
    return false;
}

// Only the DEFENDER (side 1) of a walled combat can stay in: every breached
// wall segment whose hex is walkable is a way in, and one of those loses
// the argument outright. If the
// walls still hold, the AI needs a shooting advantage AND every one of
// its own live stacks - bar the arrow tower - has to be inside the
// castle already.
VA(0x004213f0, 0xF5)
DC_ADDRESS(0x0264fc, 0x102)
MAC_ADDRESS(0x0233c0, 0x160)
DC_LOC(1822, 36)
bool combatManager::should_stay_in_castle(type_AI_combat_parameters* estimate)
{
    DATA(0x0063abe0) static const TWallSection walls[5] = {
        eWallSectionUpperWall, eWallSectionMidUpperWall, eWallSectionGate,
        eWallSectionMidLowerWall, eWallSectionLowerWall
    };

    long i;
    TWallSection target;
    const army* ourArmy;
    if (!fortificationLevel)
        return false;
    if (estimate->get_group() != 1)
        return false;
    for (i = 0; i < sizeof(walls) / sizeof(walls[0]); i++) {
        target = walls[i];
        if (!wallLevel[target]
                && !HexIsBlocked(wallTargets[target].get_blocked_hex()))
            return false;
    }
    if (!has_ranged_advantage(*estimate))
        return false;
    ourArmy = &Armies[estimate->get_group()][0];
    for (i = 0; i < numArmies[estimate->get_group()]; i++, ourArmy++) {
        if (ourArmy->Is(creatureDead)
                || ourArmy->armyType == eCreatureArrowTower)
            continue;
        if (!combatManager::InCastle(ourArmy->gridIndex))
            return false;
    }
    return true;
}

// Retail bug (here and in markMoat): lowest_attack is passed as both the
// attack and the defence floor of get_loss_combat_value.
VA(0x004214f0, 0x94)
DC_ADDRESS(0x026600, 0xd4)
MAC_ADDRESS(0x023520, 0xdc)
DC_LOC(1866, 22)
void combatManager::mark_firewalls(const army* current_army, long* enemy_attacks, type_AI_combat_parameters& estimate)
{
    long hex;
    TObstacle* obstacle;
    long damage;
    for (hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        if ((cell[hex].attributes & hexcell::IS_FIREWALL) == 0)
            continue;
        obstacle = &GetObstacle(hex);
        damage = obstacle->damage;
        damage = ModifySpellDamage(damage, eSpellFireWall,
                                   Heroes[obstacle->owner],
                                   Heroes[estimate.get_group()],
                                   current_army, false);
        damage = current_army->get_loss_combat_value(
                estimate.lowest_attack, estimate.lowest_attack, false, damage,
                estimate.kills_only);
        enemy_attacks[hex] -= damage;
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
        long hex = moatCell[row];
        if (iDoorStatus != DOOR_UP && hex == COMBAT_HEX_GATE_MOAT)
            continue;
        long damage = g_moatDamage[combatTown->townType];
        damage = currentArmy->get_loss_combat_value(
                estimate->lowest_attack, estimate->lowest_attack, false,
                damage, estimate->kills_only);
        enemyAttacks[hex] -= damage;
    }

    if (moatIsWide) {
        for (row = 0; row < 11; row++) {
            long hex = moat2Cell[row];
            if (iDoorStatus != DOOR_UP && hex == COMBAT_HEX_OUTER_MOAT)
                continue;
            long damage = g_moatDamage[combatTown->townType];
            damage = currentArmy->get_loss_combat_value(
                    estimate->lowest_attack, estimate->lowest_attack, false,
                    damage, estimate->kills_only);
            enemyAttacks[hex] -= damage;
        }
    }
}

// E:\gamedcs\ai.cpp:1896
// The melee chooser: score every enemy stack the mover could reach,
// keep the best, and turn that into an order - or, when nothing is
// worth attacking, into a defensive one. Four danger-map passes run
// first (fire walls always, the moat from game version 2 on, the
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
// (1925/1926). chooser.get_attack_time() stays at its query and acceptance
// sites (1976, 2027/2028, 2052), with the by-value max at 2059.
VA(0x00421680, 0x8F9)
DC_ADDRESS(0x0266d4, 0x80c)
MAC_ADDRESS(0x023724, 0xbb0)  // linkorder
DC_LOC(1896, 256)
bool combatManager::choose_melee_target(const army* current_army, bool teleport, long& action_value, type_AI_combat_parameters& estimate)
{
    long i;
    long our_group = estimate.get_group();
    long enemy_group = estimate.get_enemy_group();
    army* best_target = NULL;
    long best_value = 0;
    long best_time = 0;
    long bestHex = -1;
    long best_hex_value = 0;
    long change;
    bool is_blocking_action;
    bool best_is_blocking_action = false;
    long budget = 127;
    army* enemy;
    long enemy_attacks[COMBAT_GRID_CELLS];
    long marked_enemies = 0;
    bool staying_in_castle;
    long random_factor;
    memset(enemy_attacks, 0, sizeof(enemy_attacks));

    mark_firewalls(current_army, enemy_attacks, estimate);
    if (gpGame->iGameType >= 2)
        markMoat(current_army, enemy_attacks, &estimate);
    if (gpGame->sSetup.difficulty > 0 || IsHuman[our_group])
        mark_enemy_attacks(current_army, enemy_attacks, marked_enemies,
                           estimate);
    if (gpGame->sSetup.difficulty >= 2 || IsHuman[our_group])
        mark_friendly_armies(current_army, enemy_attacks, marked_enemies,
                             estimate);

    if (current_army->IsIncapacitated())
        budget = 0;
    if (teleport)
        gpSearchArray->mark_teleport(current_army, our_group);
    else
        gpSearchArray->SeedCombatPosition(current_army, our_group, budget,
                                          InPlacementPhase, -1);
    staying_in_castle = should_stay_in_castle(&estimate);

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
        if (staying_in_castle && !combatManager::InCastle(enemy->gridIndex)
                && (!enemy->Is(creatureDoubleWide)
                    || !combatManager::InCastle(enemy->get_second_grid_index())))
            continue;

        change = 0;
        is_blocking_action = false;
        if (cell[enemy->gridIndex].bValidMove
                && (gpGame->sSetup.difficulty >= 2 || IsHuman[our_group])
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
            long distance = 0;
            if (chooser.get_attack_time() == 1)
                distance = gpSearchArray->get_hex(chooser.get_best_hex())->cost;
            change += estimate.get_simple_attack_effect(*(current_army), *(enemy), false, distance);
        }

        if (chooser.get_hex_value() <= 0 || current_army->Is(creatureSummoned)
                || (gpGame->sSetup.difficulty == 0 && !IsHuman[our_group])) {
            change += chooser.get_hex_value();
        } else if (current_army->armyType == eCreatureHarpy
                   || current_army->armyType == eCreatureHarpyHag) {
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
        if (change < 0
                && (gpGame->sSetup.difficulty > 0 || IsHuman[our_group])
                && chooser.get_hex_value() < enemy_attacks[chooser.get_best_hex()])
            continue;

        random_factor = ::Random(75, 100);
        change = change * random_factor / 100;
        if (best_target != NULL) {
            if (enemy->IsIncapacitated() && !best_target->IsIncapacitated())
                continue;
            if (!(best_target->IsIncapacitated() && !enemy->IsIncapacitated())) {
                if (best_time < chooser.get_attack_time())
                    continue;
                if (best_time == chooser.get_attack_time()) {
                    if (best_value > change)
                        continue;
                    if (best_value == change) {
                        if (best_target->residualDamage
                                > enemy->residualDamage)
                            continue;
                        if (best_target->residualDamage
                                == enemy->residualDamage) {
                            if (gpSearchArray->get_hex(bestHex)->cost
                                    < gpSearchArray->get_hex(chooser.get_best_hex())->cost)
                                continue;
                        }
                    }
                }
            }
        }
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
            giNextAction = 3;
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
                    !estimate.simulated && best_time > 1);
        return true;
    }

    if (best_target == NULL && fortificationLevel > 0 && currControl == 0) {
        long row = combatManager::GridY(current_army->gridIndex);
        bestHex = combatManager::wallCell[row];
        while (bestHex > current_army->gridIndex) {
            if (gpSearchArray->get_hex(bestHex)->visited
                && !IsInMoat(bestHex, NULL)
                && (!current_army->Is(creatureDoubleWide)
                    || !IsInMoat(bestHex + current_army->OffsetToFront(-1), NULL)))
                break;
            bestHex--;
        }
        if (bestHex > current_army->gridIndex) {
            move_toward(current_army, bestHex, enemy_attacks, false);
            return true;
        }
        giNextAction = 3;
        return true;
    }
    if (best_target == NULL
            || (best_value < 0 && best_value < best_hex_value
                && !current_army->Is(creatureSummoned)
                && (gpGame->sSetup.difficulty > 0 || IsHuman[our_group])
                && has_ranged_advantage(estimate))) {
        action_value = 0;
        if (!estimate.simulated
                && get_area_effect(enemy_group, current_army,
                                   marked_enemies,
                                   estimate) == 0
                && attempt_shooter_defense(current_army, gpSearchArray, estimate))
            return true;
        if (best_target == NULL) {
            if (!estimate.simulated
                    && choose_to_run(current_army, enemy_attacks, gpSearchArray))
                return true;
            return false;
        }
    }

    action_value = best_value;
    if (best_time > 1 || InPlacementPhase) {
        if (bestHex == current_army->gridIndex)
            return false;
        move_toward(current_army, bestHex, enemy_attacks,
                    !estimate.simulated && best_time > 1);
        return true;
    }
    giNextActionExtra = bestHex;
    giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    giNextActionGridIndex = best_target->gridIndex;
    return true;
}

VA(0x00421f80, 0xD5)
DC_ADDRESS(0x026ee0, 0xc6)
MAC_ADDRESS(0x0242d4, 0x124)
OD_ADDRESS(0x44e070, 0xf4)
DC_LOC(2159, 22)
long combatManager::choose_melee_action(const army* current_army, bool teleport, bool simulated, long side)
{
    type_AI_combat_parameters estimate(this, side);
    estimate.simulated = simulated;
    find_move_order(NULL);
    find_AI_targets(side, current_army, true, estimate, NULL);
    long action_value = 0;
    if (choose_melee_target(current_army, teleport, action_value, estimate))
        return action_value;
    if (!simulated && choose_spell_action(current_army, action_value, estimate))
        return action_value;
    if (in_second_phase || (gpGame->sSetup.difficulty < 2 && !IsHuman[side]))
        giNextAction = 3;
    else
        giNextAction = 8;
    return 0;
}

VA(0x00422060, 0x18E)
DC_ADDRESS(0x026fa8, 0x18e)
MAC_ADDRESS(0x0243f8, 0x1ec)
DC_LOC(2187, 79)
void combatManager::place_shooter(const army* current_army)
{
    long new_hex;
    long adjacent;
    long dir;
    long value;
    long best_hex;
    long best_open_hexes;
    army* other;
    const pathCell* pathHex;
    if (!current_army->GetSpeed() ||
        (!gpGame->sSetup.difficulty && !IsHuman[currControl])) {
        giNextAction = 8;
        return;
    }
    best_hex = current_army->gridIndex;
    best_open_hexes = 100;
    gpSearchArray->SeedCombatPosition(current_army, currControl, 127,
                                      InPlacementPhase, -1);
    for (new_hex = 0; new_hex < COMBAT_GRID_CELLS; new_hex++) {
        if (!ValidHex(new_hex) || is_outside_placement_boundry(currControl, new_hex))
            continue;
        pathHex = gpSearchArray->get_hex(new_hex);
        if (!pathHex->visited)
            continue;
        value = 0;
        for (dir = 0; dir < COMBAT_DIRECTION_WIDE_LOWER + 1; dir++) {
            if (dir >= COMBAT_DIRECTION_COUNT && !current_army->Is(creatureDoubleWide))
                continue;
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
        giNextAction = 8;
        return;
    }
    giNextAction = 2;
    giNextActionGridIndex = best_hex;
    DEBUG_TRACE(("%s moving to hex %d", current_army->GetName(), best_hex));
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
// Dead in retail (never read; SoD 3.1 /Od 0x44e480, unconfirmed in Complete):
// action's zero before its real assignment.
VA(0x004221f0, 0xD0)
DC_ADDRESS(0x027138, 0xc8)
MAC_ADDRESS(0x0245e4, 0x110)  // anchor-callee
OD_ADDRESS(0x44e480, 0xfe)
DC_LOC(2272, 37)
void combatManager::DoCompAI(int whichGroup)
{
    m_selectorArmy = NULL;
    TurnOffHighlighter(true);
    army* currentArmy = get_current_army();
    long action = 0;
    currentArmy->groupToAttack = -1;
    currentArmy->indexToAttack = -1;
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
DC_LOC(2313, 51)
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
    long stepHex = gpSearchArray->get_step_cell(1)->x;
    if (gpSearchArray->get_hex(target->gridIndex)->cost
        > current_army->GetSpeed()) {
        current_army->groupToAttack = -1;
        current_army->indexToAttack = -1;
        move_toward(current_army, stepHex, NULL, false);
        return;
    }
    giNextActionExtra = stepHex;
    giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    giNextActionGridIndex = target->gridIndex;
    if (target->group == current_army->group)
        PlayDoh[target->group] = 1;
}

// DC ai.cpp:2378 calls includes.h's value-returning min wrapper before
// GetFireShieldStrength at 2382; the capped damage is its own statement.
VA(0x00422440, 0x99)
DC_ADDRESS(0x027318, 0xc0)
MAC_ADDRESS(0x0248e4, 0x120)
DC_LOC(2372, 18)
long combatManager::compute_fire_shield_damage(long damage, const army* attacker, const army* target, long target_hits) const
{
    if (!target->get_spell_time(eSpellFireShield)
            && target->armyType != eCreatureEfreetSultan)
        return 0;
    if (attacker->Is(creatureImmuneToFireSpells))
        return 0;
    damage = min(damage, target_hits);
    long result = static_cast<long>(damage * target->get_fire_shield_strength());
    hero* targetHero = attacker->get_controller();
    hero* castingHero = target->get_controller();
    result = ModifySpellDamage(result, eSpellFireShield, castingHero,
                               targetHero, attacker, false);
    return result;
}

// Canonical static single-exchange scorer, inlined
// at all three melee call sites. DC line 2409 tests ranged first, then
// breath_attack, before computing fire-shield retaliation.
DC_ADDRESS(0x0273d8, 0x92)
MAC_ADDRESS(0x024a04, 0xc4)
DC_LOC(2397, 29)
static void simulate_simple_attack(army* current_army, army* target,
                                   long distance, bool ranged,
                                   bool breath_attack)
{
    long damage;
    long hits;
    long burn;
    long targetHits;
    hits = current_army->get_total_hit_points(true);
    if (hits <= 0)
        return;
    damage = AI_get_attack_damage(*(current_army), hits, *(target), ranged, distance);
    if (!ranged && !breath_attack) {
        targetHits = target->get_total_hit_points(true);
        burn = gpCombatManager->compute_fire_shield_damage(
            damage, current_army, target, targetHits);
        if (burn > 0) {
            burn += current_army->get_AI_expected_damage();
            current_army->set_AI_expected_damage(burn);
        }
    }
    damage += target->get_AI_expected_damage();
    target->set_AI_expected_damage(damage);
}

VA(0x004224e0, 0x2B4)
DC_ADDRESS(0x02746c, 0x17c)
MAC_ADDRESS(0x024ac8, 0x1f0)
DC_LOC(2433, 51)
void combatManager::simulate_melee_attack(army* current_army, long hex,
                                          army* target, long enemy_hex,
                                          long our_group)
{
    if (current_army->Is(creatureMultiHeaded)) {
        long directions = current_army->get_multi_head_directions(hex, target,
                                                                  enemy_hex);
        long direction = 8;
        long hit = 0;
        long adjacent;
        while (direction-- > 0) {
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
        long direction = current_army->get_attack_direction(hex, target,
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

VA(0x004227a0, 0xDB)
DC_ADDRESS(0x0275e8, 0xb0)
MAC_ADDRESS(0x024cb8, 0x140)
OD_ADDRESS(0x44ed10, 0x102)
DC_LOC(2490, 21)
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
DC_LOC(2516, 62)
long combatManager::simulate_actions(army_array& list, long i,
                                     long our_group)
{
    army* currentArmy;
    long side;
    bool shooting;
    type_AI_combat_parameters estimate(this, our_group);
    army* target;

    for (; i < list.size(); i++) {
        currentArmy = list[i];
        if (currentArmy->cannot_attack() || currentArmy->get_spell_time(eSpellBerserk))
            continue;
        if (currentArmy->armyType == eCreatureCatapult)
            continue;
        if (currentArmy->get_total_hit_points(true) == 0)
            continue;
        side = currentArmy->get_controlling_side();
        if (side != our_group)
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

VA(0x00422a40, 0xD8)
DC_ADDRESS(0x0277f4, 0x92)
MAC_ADDRESS(0x025024, 0xdc)
DC_LOC(2584, 15)
void combatManager::simulate_combat(long our_group, bool checking_surrender)
{
    long i;
    army_array order;
    long savedAction = giNextAction;
    long savedExtra = giNextActionExtra;
    long savedGridIndex = giNextActionGridIndex;
    long savedGridIndex2 = giNextActionGridIndex2;

    find_move_order(&order);
    for (i = 0; i < order.size(); i++)
        order[i]->set_AI_expected_damage(0);
    i = simulate_actions(order, 0, our_group);
    if (checking_surrender)
        simulate_actions(order, i, 1 - our_group);

    giNextAction = savedAction;
    giNextActionExtra = savedExtra;
    giNextActionGridIndex = savedGridIndex;
    giNextActionGridIndex2 = savedGridIndex2;
}

// separate outer/inner pointer inductions, a
// split shooter guard, and source calls to get_spell_time and clear_AI_values.
// Complete clears four AI target fields without clearing expectedDamage,
// unlike the older DC helper.
VA(0x00422b20, 0x278)
DC_ADDRESS(0x027888, 0x28e)
MAC_ADDRESS(0x025100, 0x2d4)  // anchor-caller(choose_shooter_action/choose_melee_action) + anchor-callee(SeedCombatPosition)
DC_LOC(2608, 86)
void combatManager::find_AI_targets(long our_group, const army* current_army,
                                    bool melee_only,
                                    const type_AI_combat_parameters& data,
                                    searchArray* currentSearchArray)
{
    long i;
    long j;
    army* ours;
    long enemy_group = 1 - our_group;
    army* theirs;
    long effect;
    bool shooter;
    long time;
    if (currentSearchArray == NULL)
        currentSearchArray = gpSearchArray;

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
        if (ours->get_spell_time(eSpellStone) > 1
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
                    currentSearchArray->SeedCombatPosition(
                        ours, our_group, ours->GetSpeed(), InPlacementPhase, -1);
                else
                    currentSearchArray->SeedCombatPosition(
                        ours, our_group, 0x7f, InPlacementPhase, -1);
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
                    time = currentSearchArray->get_hex(theirs->gridIndex)->cost;
                    if (ours->GetSpeed() == 0 && time > 0)
                        continue;
                }
                if (time > ours->GetSpeed())
                    effect = data.get_simple_attack_effect(*(ours), *(theirs), shooter, 0);
                else
                    effect = data.get_simple_attack_effect(*(ours), *(theirs), shooter, time);
                ours->consider_attack(theirs, effect, time);
            }
        }
    }
}

VA(0x00422da0, 0x1AD)
DC_ADDRESS(0x027b18, 0x15c)
MAC_ADDRESS(0x0253d4, 0x170)
DC_LOC(2699, 21)
bool combatManager::DoSpellAI()
{
    giNextAction = 0;
    if (bSpellsCast[currControl] || InPlacementPhase
        || get_current_army()->Is(creatureSiegeWeapon))
        return false;
    if (iPlayer[currControl] >= 0
        && gpGame->IsHuman(iPlayer[currControl])
        && !((autoCombatOn || gbGoSolo)
             && gConfig.AutoSpells)
        && !IsQuickCombat())
        return false;
    if (!can_cast_spells(currControl, true))
        return false;

    type_AI_spellcaster spellcaster(this, currControl, false);
    if (spellcaster.cast_spell(AICheckRetreat()))
        return true;
    giNextAction = 0;
    return false;
}

// COMDAT pairing: vector<army*>::size - ai.obj's own copy.
VA_COMPGEN(0x00423110, 0x13, VECTOR_SIZE, army)

VA_COMPGEN(0x00423130, 0x209, VECTOR_INSERT, army)

// COMDAT pairing: std::_Sort<army*, func_moves_before>. The label key
// omits the predicate: retail_labels' algorithm key reads only a `struct`
// (U) functor as the predicate, and func_moves_before is a class (as
// CampaignHeaderPointerLess, keyed campaignheaderstruct_ptr).
VA_COMPGEN(0x00423630, 0x186, STD_SORT, army_ptr)

// COMDAT pairing: std::_Sort_0<army*, func_moves_before>.
VA_COMPGEN(0x00423340, 0x27F, STD_SORT_0, army_ptr)

// COMDAT pairing: std::_Unguarded_partition<army*, func_moves_before>.
VA_COMPGEN(0x00423820, 0x87, STD_UNGUARDED_PARTITION, army_ptr)

// COMDAT pairing: std::_Unguarded_insert<army*, func_moves_before>.
VA_COMPGEN(0x004237c0, 0x5E, STD_UNGUARDED_INSERT, army_ptr)
