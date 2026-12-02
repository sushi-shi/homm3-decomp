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
MAC_ADDRESS(0x01f2b4, 0x3b0)  // order-map(DC ai.obj head) + anchor-callee find_AI_targets // MAC_ABSTRACTION_FROM(tokens1:faad412b5038,97.9873): isIncapacitated now reads durations through getSpellTime; native Mac 0x1f38c expands spell slots 62/70/74.
int combatManager::chooseBallistaTarget(int targetGroup, int attackSkill, int averageDamage)
{
    long bestValue = 0;
    long result = -1;
    type_AI_combat_parameters estimate(this, 1 - targetGroup);
    double damage;
    long value;

    findAITargets(targetGroup, NULL, 0, &estimate, NULL);

    long i;
    { for (i = 0; i < m_numArmies[targetGroup]; i++) {
            army* currentArmy = &m_armies[targetGroup][i];
            if (currentArmy->is(creatureImmobilized))
                continue;
#ifdef HOMM3_TARGET_MAC
            value = static_cast<long>(
                averageDamage / currentArmy->computeDefenderDamageReduction(1));
#else
            damage = averageDamage;
            value = static_cast<long>(
                damage * currentArmy->computeDefenderDamageReduction(true));
#endif
            value = currentArmy->getLossCombatValue(
                estimate.m_lowestAttack, estimate.m_lowestDefense, true, value,
                estimate.m_killsOnly);
            if (currentArmy->cannotAttack() || !currentArmy->getAITarget()
                    || currentArmy->getAITargetTime() > 5)
                value /= 5;
            else
                value /= currentArmy->getAITargetTime();
            if (value >= bestValue) {
                result = i;
                bestValue = value;
            }
        }
    }

    if (!estimate.m_killsOnly || (result >= 0 && bestValue > 0))
        return result;

    { for (i = 0; i < m_numArmies[targetGroup]; i++) {
            army* currentArmy = &m_armies[targetGroup][i];
            if (currentArmy->is(creatureImmobilized))
                continue;
#ifdef HOMM3_TARGET_MAC
            value = static_cast<long>(
                averageDamage / currentArmy->computeDefenderDamageReduction(1));
#else
            damage = averageDamage;
            value = static_cast<long>(
                damage * currentArmy->computeDefenderDamageReduction(true));
#endif
            value = currentArmy->getLossCombatValue(
                estimate.m_lowestAttack, estimate.m_lowestDefense, true, value, false);
            if (currentArmy->cannotAttack() || !currentArmy->getAITarget()
                    || currentArmy->getAITargetTime() > 5)
                value /= 5;
            else
                value /= currentArmy->getAITargetTime();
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
bool combatManager::failedSiege()
{
    DATA(0x0063abc0) static const TWallTargetId walls[4] = {
        WALL_TARGET_1, WALL_TARGET_2, WALL_TARGET_4, WALL_TARGET_5
    };

    army* currentArmy = m_armies[m_currentSide];
    if (m_fortificationLevel == eFortificationNone)
        return false;
    if (m_drawbridgeState != DRAWBRIDGE_UP)
        return false;
    if (m_currentSide == 1)
        return false;

    { for (long i = 0; i < m_numArmies[m_currentSide]; i++, currentArmy++) {
            if (currentArmy->is(creatureImmobilized))
                continue;
            if (currentArmy->is(creatureFlyingArmy | creatureCatapult))
                return false;
            if (currentArmy->canShoot(NULL))
                return false;
        }
    }

    { for (long i = 0; i < 4; i++) {
            if (!getWallStrength(walls[i]))
                return false;
        }
    }

    army* enemyArmy = m_armies[1 - m_currentSide];
    { for (long i = 0; i < m_numArmies[1 - m_currentSide]; i++, enemyArmy++) {
            if (enemyArmy->is(creatureImmobilized))
                continue;
            if (enemyArmy->m_creatureType == CREATURE_ARROW_TOWER)
                continue;
            if (!combatManager::inCastle(enemyArmy->m_gridIndex))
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
// order gives retail's lea before the m_numArmies load (95.24 -> 95.77);
// with remaining first the for loop is byte-flat with the old while.
// Residual (98.49%): the fight-value multiply keeps m_numTroops in ECX
// (`imul eax, ecx`) where retail reuses EAX from the inlined isActive
// test (`imul eax,[edi+0x64]`); and the final quotient homes its
// numerator float in a separate slot, reloading it after the denominator,
// where retail reloads it at once and shares one slot. DC line 324 is one
// statement, so the split `ratio = ...; ratio /= ...` (98.92) is not
// adopted. Byte-flat: swapped multiply or sum operands, an int value, an
// implicit numerator or denominator conversion, `*= 1.1`, positive
// isActive/artifact arms instead of continue, `m_armies[side] + i`;
// `threshold > ratio` 98.33. Earlier measurements: hasBuilding nesting
// getBuildingMask() (not in DC) or a named __int64 per arm matched the
// multiply (96.01; DC lines 326/327 are single statements), a bool
// besiegedTownOnly, block-local surrenderCost/combatValue/fightValues,
// raw isActive fields, a named attribute word, `== 0` spelling and a
// braceless hasBuilding were byte-flat.
// 2026-11-28 ratio spellings (compile-m: one assembly over all 64 handle
// offsets, so TU state does not reach either residual): the quotient tested
// inline 97.99, `return ratio < threshold` 79.02, a double ratio 98.74, a
// long or float denominator local 98.49/98.25, a named float numerator
// 98.93 (two statements, unlike DC 324).
// Original ?AICheckRetreat@combatManager@@QAA_NXZ proves bool. Its sole
// value forwarding into AI spellcaster::castSpell also has an original bool
// parameter; byte return instructions and lowered debug primitives do not
// establish an unsigned-char source interface.
// Focused ai/ai_tactical builds accept the coherent interface; refreshed
// target bindings are required for the renamed bodies before a new verdict.
VA(0x0041e570, 0x546)
DC_ADDRESS(0x02389c, 0x690)
MAC_ADDRESS(0x01f874, 0x7e4)  // order-map(DC ai.obj head) + anchor-callee failed_siege
bool combatManager::aiCheckRetreat()
{
    // Native NB11 records these scalar/array declarations outside S_BLOCK32.
    // Keep their acquisitions at their original statements below.
    long surrenderCost;
    long combatValue;
    int fightValues[2];
    if (!m_heroes[m_currentSide])
        return false;
    if (!IsHuman[m_currentSide]) {
        if (!g_game->m_setup.m_difficulty)
            return false;
        if (g_game->m_setup.m_difficulty == 1 && random(1, 100) <= 50)
            return false;
    }
    if ((m_heroes[0] && m_heroes[0]->isWieldingArtifact(ARTIFACT_SHACKLES_OF_WAR))
        || (m_heroes[1] && m_heroes[1]->isWieldingArtifact(ARTIFACT_SHACKLES_OF_WAR)))
        return false;
    if (g_game->m_mapHeader.m_victoryCondition.m_type == VICTORY_CONDITION_DEFEAT_HERO
        && g_game->m_mapHeader.m_victoryCondition.m_heroId
           == m_heroes[m_currentSide]->m_id)
        return false;
    long sideFV = m_currentSide;
    long count = 0;
    unsigned char besiegedTownOnly = 0;
    playerData* player = &g_game->m_players[m_heroes[m_currentSide]->m_owner];
    long numTowns = player->m_numTowns;
    for (long i = 0; i < numTowns; i++) {
        town* currentTown = g_game->getTown(player->m_townIds[i]);
        if (currentTown->hasBuilding(TAVERN_ID, true)) {
            count++;
            if (m_defendingTown == currentTown)
                besiegedTownOnly = 1;
        }
    }
    if (!count)
        return false;
    if (count == 1 && sideFV == 1 && besiegedTownOnly)
        return false;
    if (m_defendingTown && sideFV == 1
        && (m_defendingTown->m_type != TOWN_STRONGHOLD
            || !m_defendingTown->hasBuilding(SPECIAL_BUILDING_ID, true)))
        return false;
    if (failedSiege())
        return true;

    long artifactsValue = 0;
    type_artifact artifact;
    { for (long i = 0; i < kNumArtifactSlots + 1; i++) {
            artifact = m_heroes[m_currentSide]->getArtifact(TArtifactSlot(i));
            if (artifact.m_artifactId == ARTIFACT_NONE)
                continue;
            long artifactValue = aiGetValueOfArtifact(
                artifact, m_playerIds[m_currentSide]);
            artifactsValue += max(
                artifactValue,
                static_cast<long>(
                    akArtifactTraits[artifact.m_artifactId].m_cost / 2));
        }
    }
    { for (long i = 0; i < 64; i++) {
            artifact = m_heroes[m_currentSide]->getBackpack(i);
            if (artifact.m_artifactId == ARTIFACT_NONE)
                continue;
            long artifactValue = aiGetValueOfArtifact(
                artifact, m_playerIds[m_currentSide]);
            artifactsValue += max(
                artifactValue,
                static_cast<long>(
                    akArtifactTraits[artifact.m_artifactId].m_cost / 2));
        }
    }
    if (artifactsValue < 1000
        && m_heroes[m_currentSide]->m_experience < 2000)
        return false;
    surrenderCost = getSurrenderCost();
    simulateCombat(m_currentSide, 1);

    army* currentArmy;
    long remaining;
    for (currentArmy = m_armies[m_currentSide],
         remaining = m_numArmies[m_currentSide];
         remaining-- > 0; currentArmy++) {
        if (!currentArmy->is(creatureImmobilized)
            && !currentArmy->is(creatureSiegeWeapon)
            && currentArmy->getTotalHitPoints(true) > 0)
            break;
    }
    if (remaining < 0)
        return true;
    if (player->m_resources[GOLD] < surrenderCost + 2500)
        return false;
    { for (long side = 0; side < 2; side++) {
            combatValue = 0;
            { for (long i = 0; i < 20; i++) {
                    army* sideArmy = &m_armies[side][i];
                    if (!sideArmy->isActive())
                        continue;
                    long value =
                        sideArmy->m_numTroops
                        * sideArmy->m_monInfo.baseFightValue;
                    if (!(sideArmy->m_monInfo.attributes & creatureDone))
                        value = static_cast<long>(value * 1.2);
                    combatValue += value;
                }
            }
            fightValues[side] = combatValue;
            if (m_defendingTown && side == 1)
                fightValues[1] =
                    static_cast<long>(combatValue * 1.1);
        }
    }
    fightValues[1 - m_currentSide] = static_cast<long>(
        fightValues[1 - m_currentSide] * 1.1);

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
    threshold -= (4 - g_game->m_setup.m_difficulty) * 0.015;
    float experienceBonus =
        m_heroes[m_currentSide]->m_experience / 200000;
    if (experienceBonus > 0.03)
        experienceBonus = 0.03f;
    threshold += experienceBonus;
    if (!m_currentSide)
        threshold -= 0.06f;
    if (threshold > 0.16)
        threshold = 0.16f;
    float ratio =
        static_cast<float>(fightValues[m_currentSide])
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
long combatManager::getTotalCombatValue(long side, long lowestAttack, long lowestDefense, bool includeCripples) const
{
    long total = 0;
    const army* currentArmy = m_armies[side];
    for (long i = 0; i < m_numArmies[side]; i++, currentArmy++) {
        if (currentArmy->is(creatureImmobilized) || currentArmy->m_creatureType == CREATURE_ARROW_TOWER)
            continue;
        if (!includeCripples && currentArmy->cannotAttack())
            continue;
        total += currentArmy->getTotalCombatValue(lowestAttack, lowestDefense);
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
static long getAreaAttackValue(const army& currentArmy, long hex, long ourGroup, type_AI_combat_parameters& data)
{
    std::vector<army*> targets;
    long total = 0;
    g_combatManager->markAreaEffect(hex, 1, 1, targets);
    for (unsigned i = targets.size(); i-- != 0; ) {
        army* target = targets[i];
        if (currentArmy.is(creatureUndead) && target->is(creatureUndead)
                && target->m_gridIndex != hex
                && target->getSecondGridIndex() != hex)
            continue;
        if (target->group == ourGroup)
            total -= data.getSimpleAttackEffect(currentArmy, *(target), true, 0);
        else
            total += data.getRangedAttackValue(currentArmy, *(target));
    }
    return total;
}

// The AI choice/effect helpers use their recorded reference interfaces.
VA(0x0041eb80, 0x220)
DC_ADDRESS(0x0240e4, 0x1b8)
MAC_ADDRESS(0x020318, 0x2ac)
long combatManager::chooseShooterTarget(const army* currentArmy, type_AI_combat_parameters& data, long& bestValue) const
{
    long bestTarget = -1;
    long hex;
    long ourGroup = data.getGroup();
    long enemyGroup = data.getEnemyGroup();
    unsigned char isAreaEffect = 0;
    const army* bestArmy = NULL;
    std::vector<army*> targets;

    if (currentArmy->m_creatureType == CREATURE_MAGOG
            || currentArmy->m_creatureType == CREATURE_LICH
            || currentArmy->m_creatureType == CREATURE_POWER_LICH)
        isAreaEffect = 1;

    for (long i = 0; i < m_numArmies[enemyGroup]; i++) {
        const army* target = &m_armies[enemyGroup][i];
        if (target->is(creatureImmobilized) || target->m_creatureType == CREATURE_ARROW_TOWER)
            continue;
        if (data.m_simulated && target->getTotalHitPoints(true) == 0)
            continue;

        hex = target->m_gridIndex;
        long value;
        if (isAreaEffect) {
            value = getAreaAttackValue(*currentArmy, hex, ourGroup, data);
            if (target->is(creatureDoubleWide)) {
                long secondValue = getAreaAttackValue(
                    *currentArmy, target->getSecondGridIndex(), ourGroup,
                    data);
                if (secondValue > value) {
                    hex = target->getSecondGridIndex();
                    value = secondValue;
                }
            }
            if (value < 0)
                continue;
        } else {
            value = data.getRangedAttackValue(*(currentArmy), *(target));
        }

        if (bestArmy) {
            if (target->isIncapacitated()
                    && !bestArmy->isIncapacitated())
                continue;
            if (target->isIncapacitated() || !bestArmy->isIncapacitated()) {
                if (value < bestValue)
                    continue;
            }
        }
        bestArmy = target;
        bestValue = value;
        bestTarget = hex;
    }
    return bestTarget;
}

VA(0x0041eea0, 0x1B9)
DC_ADDRESS(0x02429c, 0x28e)
MAC_ADDRESS(0x0205c4, 0x3cc)
bool combatManager::chooseCyclopsAction(long bestValue, long side, type_AI_combat_parameters& estimate)
{
    DATA(0x0063abd0) static const TWallTargetId walls[4] = {
        WALL_TARGET_1, WALL_TARGET_2, WALL_TARGET_4, WALL_TARGET_5
    };

    if (side == 1)
        return false;
    if (m_fortificationLevel == eFortificationNone)
        return false;

    long count = 0;
    { for (long i = 0; i < 4; i++) {
            if (getWallStrength(walls[i]) > 0)
                count++;
        }
    }
    if (!count)
        return false;

    findAITargets(side, NULL, 0, &estimate, NULL);
    count = 0;
    { for (long i = 0; i < m_numArmies[side]; i++) {
            army* currentArmy = &m_armies[side][i];
            if (!currentArmy->getAITarget())
                count += currentArmy->getTotalCombatValue(
                    estimate.m_lowestAttack, estimate.m_lowestDefense);
        }
    }

    // Retail +0xee multiplies by the double 3.0 at 0x63ac28, not 1.2.
    if (static_cast<double>(count) / estimate.m_friendlyCombatValue
            <= static_cast<double>(bestValue) * 3.0 / estimate.m_enemyCombatValue)
        return false;

    long weakest = 100;
    count = 0;
    { for (long i = 0; i < 4; i++) {
            long strength = getWallStrength(walls[i]);
            if (strength <= 0 || strength > weakest)
                continue;
            if (strength < weakest)
                count = 0;
            count++;
            weakest = strength;
        }
    }

    long choice = sRandom(1, count);
    long target = 0;
    for (; target < 4; target++) {
        long strength = getWallStrength(walls[target]);
        if (strength == weakest) {
            --choice;
            if (choice == 0)
                break;
        }
    }
    m_nextAction = 9;
    m_nextActionGridIndex = s_wallTargets[walls[target]].m_targetHex;
    m_nextActionExtra = -1;
    return true;
}

VA(0x0041f060, 0xD1)
DC_ADDRESS(0x02452c, 0xd8)
MAC_ADDRESS(0x020990, 0x124)
// Original DC public ?choose_shooter_action@combatManager@@AAAXPBVarmy@@_NJ@Z.
void combatManager::chooseShooterAction(const army* currentArmy, bool simulated, long side)
{
    long bestValue = 0;
    type_AI_combat_parameters data(this, side);
    data.m_simulated = simulated;
    findAITargets(1 - side, NULL, 0, &data, NULL);
    long actionValue = chooseShooterTarget(currentArmy, data, bestValue);
    if (!simulated && currentArmy->is(creatureCatapult)
            && chooseCyclopsAction(bestValue, side, data))
        return;
    if (actionValue < 0) {
        m_nextAction = 3;
        return;
    }
    if (data.m_killsOnly && !bestValue) {
        data.m_killsOnly = false;
        actionValue = chooseShooterTarget(currentArmy, data, bestValue);
    }
    m_nextAction = AI_ORDER_SHOOT;
    m_nextActionGridIndex = actionValue;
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
//   x->m_expectedMoveOrder > y->m_expectedMoveOrder
//     || (x->m_expectedMoveOrder == y->m_expectedMoveOrder
//         && x->index < y->index)
// - descending on the move key, ascending on the stack index so equal
// keys stay in slot order.
struct func_moves_before {
    unsigned char operator()(const army* a, const army* b);
};

// E:\gamedcs\ai.cpp:610
// STATIC with a single call site, inlined (DC's row has no retail slot); a
// separate function so the five arms converge on one return. The `> 1` on
// the two disabled counters is the retail test.
DC_ADDRESS(0x024604, 0x90)
MAC_ADDRESS(0x020ab4, 0xe0)
static long getMoveOrder(const army* currentArmy)
{
    if (currentArmy->m_creatureType == CREATURE_FIRST_AID_TENT
            || currentArmy->m_creatureType == CREATURE_AMMO_CART)
        return -100000;
    if (currentArmy->getSpellTime(SPELL_BLIND) > 1
            || currentArmy->getSpellTime(SPELL_STONE) > 1)
        return -10000;
    if (currentArmy->is(creatureDone)
            || const_cast<army*>(currentArmy)->isIncapacitated())
        return currentArmy->getSpeed() - 1000;
    if (currentArmy->is(creatureWaiting) || g_combatManager->isInSecondPhase())
        return -currentArmy->getSpeed();
    return currentArmy->getSpeed();
}

VA(0x0041f140, 0x23F)
DC_ADDRESS(0x024694, 0x21e)
MAC_ADDRESS(0x020b94, 0x2b4)
void combatManager::findMoveOrder(std::vector<army*>* result)
{
    std::vector<army*> order;
    for (long side = 0; side < 2; side++) {
        for (long i = 0; i < m_numArmies[side]; i++) {
            army* currentArmy = &m_armies[side][i];
            if (currentArmy->m_creatureType == CREATURE_ARROW_TOWER)
                continue;
            if (currentArmy->is(creatureImmobilized))
                continue;
            currentArmy->m_expectedMoveOrder = getMoveOrder(currentArmy);
            order.push_back(currentArmy);
        }
    }
    std::sort(order.begin(), order.end(), func_moves_before());
    long wantSide = m_actingSide;
    for (unsigned i = 0; i < order.size(); i++) {
        if (order[i]->group != wantSide) {
            long key = order[i]->m_expectedMoveOrder;
            for (unsigned j = i + 1; j < order.size(); j++) {
                if (order[j]->m_expectedMoveOrder != key)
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
        order[k]->m_expectedMoveOrder = order.size() - k;
        if (result)
            result->push_back(order[k]);
    }
}

// E:\gamedcs\ai.cpp:696, original get_attack_value.
// DC proves this ordinary file-static helper, its data reference,
// named double combat_value, and separate integer-return branches; inlined
// in getAttackChange below.
DC_ADDRESS(0x0248b4, 0x180)
MAC_ADDRESS(0x020e48, 0x14c)
static long getAttackValue(const army* currentArmy, const army* enemy,
                           long enemyHitPoints, type_AI_combat_parameters& data)
{
    if (enemyHitPoints <= 0)
        return 0;
    long currentHits = currentArmy->getTotalHitPoints(data.m_simulated);
    long damage = aiGetAttackDamage(*currentArmy, currentHits, *enemy, false, 0);
    if (damage > enemyHitPoints)
        damage = enemyHitPoints;
    double combatValue = enemy->getUnitCombatValue(data.m_lowestAttack,
                                                   data.m_lowestDefense, false, NULL);
    if (data.m_killsOnly) {
        return ((enemyHitPoints % enemy->m_monInfo.hitPoints + damage)
                / enemy->m_monInfo.hitPoints) * combatValue;
    }
    return damage * combatValue / enemy->m_monInfo.hitPoints;
}

VA(0x0041f3b0, 0x1C2)
DC_ADDRESS(0x024a34, 0x12e)
MAC_ADDRESS(0x020f94, 0x15c)
long combatManager::getAttackChange(const army* currentArmy, const army* enemy, type_AI_combat_parameters& data)
{
    if (enemy->getSpellTime(SPELL_STONE) || enemy->m_retaliationCount == 0)
        return 0;
    if (enemy->m_retaliationCount > 1)
        return 0;
    long enemyHits = enemy->getTotalHitPoints(data.m_simulated);
    long ourHits = currentArmy->getTotalHitPoints(data.m_simulated);
    long committed = 0;
    long bestOther = 0;
    enemyHits -= aiGetAttackDamage(*currentArmy, ourHits, *enemy, false, 0);
    if (enemyHits <= 0)
        return 0;
    const army* friendly = m_armies[m_currentSide];
    for (long i = 0; i < m_numArmies[m_currentSide]; i++, friendly++) {
        if (friendly->m_creatureType == CREATURE_ARROW_TOWER)
            continue;
        if ((friendly->getAIPossibleTargets() & (1 << enemy->index)) == 0)
            continue;
        long change = getAttackValue(friendly, enemy, enemyHits, data);
        change -= friendly->getAITargetValue();
        if (friendly->getAITarget() == enemy && change > 0)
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
bool combatManager::moveToward(const army* currentArmy, long targetHex, const long* enemyAttacks, unsigned char considerWaiting)
{
    if (!currentArmy->getSpellTime(SPELL_BIND) && currentArmy->getSpeed()) {
        g_searchArray->findCombatPath(currentArmy, m_currentSide, targetHex,
                                      m_creaturePlacement, 0x7f, -1);
        if (static_cast<long>(g_searchArray->getPathSteps()) > 0) {
            m_nextAction = 2;
            long moveLeft = currentArmy->getSpeed();
            long pathIndex = g_searchArray->getPathSteps() - 1;
            long step;
            long startDanger;
            long limit;
            long bestDanger;
            long hex = currentArmy->m_gridIndex;
            unsigned char committed;

            bestDanger = 0;
            startDanger = 0;
            m_nextActionGridIndex = hex;
            if (m_creaturePlacement)
                moveLeft = pathIndex + 1;
            if (m_creaturePlacement || m_inSecondPhase)
                considerWaiting = 0;
            if (g_game->m_setup.m_difficulty < 2 && !IsHuman[currentArmy->group])
                considerWaiting = 0;
            if (enemyAttacks == NULL) {
                considerWaiting = 0;
            } else {
                bestDanger = enemyAttacks[hex];
                if (currentArmy->is(creatureDoubleWide))
                    bestDanger = min(bestDanger,
                            enemyAttacks[hex
                                    + currentArmy->offsetToFront(-1)]);
                startDanger = bestDanger;
            }

            committed = 0;
            limit = (pathIndex / moveLeft) * moveLeft;
            if (pathIndex >= 0) {
                for (step = pathIndex + 1; pathIndex >= 0;
                        pathIndex--, step--, moveLeft--) {
                    if (moveLeft <= 0)
                        break;
                    hex = const_cast<army*>(currentArmy)->getAdjacentCellIndex(
                            hex, g_searchArray->getStep(pathIndex));
                    if (!validHex(hex))
                        break;
                    const pathCell* cell = g_searchArray->getHex(hex);
                    if (cell->m_flightCost == 0) {
                        long secondHex = (currentArmy->is(creatureDoubleWide))
                                ? hex + currentArmy->offsetToFront(-1) : hex;
                        if (!(((step <= limit && committed) || considerWaiting)
                                    && enemyAttacks != NULL)
                                || (enemyAttacks[hex] >= bestDanger
                                    && enemyAttacks[secondHex] >= bestDanger)) {
                            if (!m_creaturePlacement
                                    || !isOutsidePlacementBoundry(
                                            currentArmy->group, hex)) {
                                m_nextActionGridIndex = hex;
                                committed = 1;
                                if (enemyAttacks != NULL) {
                                    bestDanger = enemyAttacks[hex];
                                    if (currentArmy->is(creatureDoubleWide))
                                        bestDanger = min(bestDanger,
                                                enemyAttacks[secondHex]);
                                }
                            }
                        }
                        if (!currentArmy->is(creatureFlyingArmy)) {
                            if (g_searchArray->isMoat(
                                        static_cast<short>(hex))
                                    || g_searchArray->isMoat(
                                            static_cast<short>(secondHex)))
                                moveLeft = 0;
                        }
                    }
                }
            }

            if (considerWaiting && m_nextActionGridIndex != hex
                    && bestDanger >= startDanger)
                m_nextAction = 8;
            if (m_nextActionGridIndex == currentArmy->m_gridIndex)
                m_nextAction = considerWaiting ? 8 : 3;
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
bool combatManager::canCastSpells(long side, bool heroSpell) const
{
    if (!heroSpell && m_magicTerrain == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS)
        return false;
    if (m_onAntiMagicGarrison)
        return false;
    if (heroSpell) {
        if (m_heroes[side] == NULL
                || !m_heroes[side]->isWieldingArtifact(ARTIFACT_SPELLBOOK))
            return false;
    }
    if (m_heroes[0] != NULL && m_heroes[0]->isWieldingArtifact(ARTIFACT_ORB_OF_INHIBITION))
        return false;
    if (m_heroes[1] != NULL && m_heroes[1]->isWieldingArtifact(ARTIFACT_ORB_OF_INHIBITION))
        return false;
    return true;
}

VA(0x0041f920, 0x234)
DC_ADDRESS(0x024ef4, 0x1ec)
MAC_ADDRESS(0x021594, 0x254)
long combatManager::getAreaEffect(long side, const army* ourArmy, long markedEnemies, const type_AI_combat_parameters& estimate) const
{
    long total = 0;
    const army* enemy = m_armies[side];
    for (long i = 0; i < m_numArmies[side]; i++, enemy++) {
        if ((markedEnemies & (1 << enemy->index)) == 0)
            continue;
        if (enemy->is(creatureFireballAttack) && enemy->canShoot(NULL))
            total += enemy->getAverageDamage(*ourArmy, true, enemy->m_numTroops,
                                               true, 0);
        if (enemy->is(creatureHasExtendedAttack))
            total += enemy->getAverageDamage(*ourArmy, false, enemy->m_numTroops,
                                               true, 0);
    }
    if (canCastSpells(side, true)) {
        hero* castingHero = m_heroes[side];
        long best = 0;
        for (SpellID spell = 10; spell < hero::NUM_SPELLS; spell++) {
            if (!castingHero->spellIsAvailable(spell))
                continue;
            if (spell == SPELL_FROST_RING || spell == SPELL_FIREBALL
                    || spell == SPELL_INFERNO
                    || spell == SPELL_METEOR_SHOWER) {
                TSkillMastery mastery =
                    castingHero->getSpellLevel(spell, m_magicTerrain);
                if (castingHero->getManaCost(spell, m_armyGroups[1 - side],
                                              m_magicTerrain)
                        > castingHero->m_mana)
                    continue;
                long damage = computeSpellDamage(spell, m_spellPower[side],
                                                 mastery, castingHero,
                                                 m_heroes[1 - side], ourArmy,
                                                 0);
                long value = static_cast<long>(
                        spellCastWorkChance(spell, side, ourArmy, false, true, 0)
                        * damage);
                if (value > best)
                    best = value;
            }
        }
        total += best;
    }
    if (total <= 0)
        return total;
    return ourArmy->getLossCombatValue(estimate.m_lowestAttack,
                                           estimate.m_lowestDefense,
                                           ourArmy->canShoot(NULL), total, false);
}

// Original: get_enemy_attack_limit; ai.cpp:1000
DC_ADDRESS(0x0250e0, 0x42)
MAC_ADDRESS(0x0217e8, 0x78)
static long getEnemyAttackLimit(const army* ourArmy,
                                const type_AI_combat_parameters& estimate)
{
    long hitPoints = ourArmy->getTotalHitPoints(estimate.m_simulated);
    return -ourArmy->getLossCombatValue(
        estimate.m_lowestAttack, estimate.m_lowestDefense,
        ourArmy->canShoot(NULL), hitPoints, false);
}

VA(0x0041fb60, 0x1F6)
DC_ADDRESS(0x025124, 0x1e4)
MAC_ADDRESS(0x021860, 0x23c)
void combatManager::markFriendlyArmies(const army* ourArmy, long* enemyAttacks, long markedEnemies, const type_AI_combat_parameters& estimate) const
{
    long enemySide = estimate.getEnemyGroup();
    long areaEffect = getAreaEffect(enemySide, ourArmy, markedEnemies,
                                       estimate);
    unsigned char checked[COMBAT_GRID_CELLS];
    memset(checked, 0, COMBAT_GRID_CELLS);
    long floorValue = getEnemyAttackLimit(ourArmy, estimate);
    const army* friendly = m_armies[estimate.getGroup()];
    for (long i = 0; i < m_numArmies[estimate.getGroup()]; i++, friendly++) {
        if (friendly->is(creatureImmobilized))
            continue;
        if (friendly->m_creatureType == CREATURE_ARROW_TOWER)
            continue;
        if (friendly == ourArmy)
            continue;
        long meleeValue;
        if (friendly->is(creatureHasExtendedAttack)) {
            long damage = friendly->getAverageDamage(*ourArmy, false,
                                                       friendly->m_numTroops,
                                                       true, 0);
            meleeValue = ourArmy->getLossCombatValue(
                    estimate.m_lowestAttack, estimate.m_lowestDefense,
                    ourArmy->canShoot(NULL), damage, false);
        } else {
            meleeValue = 0;
        }
        if (areaEffect == 0 && meleeValue == 0)
            continue;
        long count = (friendly->is(creatureDoubleWide)) ? 8 : 6;
        for (long direction = count; direction-- > 0; ) {
            long hex = friendly->getAdjacentHex(direction);
            if (!combatManager::validHex(hex))
                continue;
            if (areaEffect != 0) {
                if (checked[hex]) {
                    enemyAttacks[hex]--;
                } else {
                    checked[hex] = 1;
                    enemyAttacks[hex] -= areaEffect;
                }
                if (enemyAttacks[hex] < floorValue)
                    enemyAttacks[hex] = floorValue;
            }
            if (friendly->is(creatureHasExtendedAttack)) {
                long farHex = friendly->getAdjacentCellIndex(hex, direction);
                if (!combatManager::validHex(farHex))
                    continue;
                enemyAttacks[farHex] -= meleeValue;
                if (enemyAttacks[farHex] < floorValue)
                    enemyAttacks[farHex] = floorValue;
            }
        }
    }
}

static void findAttackHexes(const army* ourArmy, long targetHex, long start,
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
static void findAttackHexes(const army* ourArmy, const army* enemy, const searchArray* currentSearchArray, std::vector<long>& result)
{
    result.clear();
    long sides = (ourArmy->is(creatureDoubleWide)) ? 8 : 6;
    findAttackHexes(ourArmy, ourArmy->m_gridIndex, 0, sides,
                      enemy->getSpeed(), currentSearchArray, &result);
    if (enemy->is(creatureDoubleWide)) {
        long secondHex = ourArmy->m_gridIndex - enemy->offsetToFront(-1);
        if (enemy->m_facing == 0)
            findAttackHexes(ourArmy, secondHex, 0, 3, enemy->getSpeed(),
                              currentSearchArray, &result);
        else
            findAttackHexes(ourArmy, secondHex, 3, 6, enemy->getSpeed(),
                              currentSearchArray, &result);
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
void combatManager::markMultiheadedEnemy(const army* ourArmy, const army* enemy, long* enemyAttacks, long limitValue, searchArray* currentSearchArray, const type_AI_combat_parameters& estimate) const
{
    const army* other = m_armies[estimate.getGroup()];
    long value = -estimate.getSimpleAttackEffect(*(enemy), *(ourArmy), false, 0);
    unsigned char priced[COMBAT_GRID_CELLS];
    unsigned char counted[COMBAT_GRID_CELLS];
    std::vector<long> hexes;
    memset(priced, 0, COMBAT_GRID_CELLS);
    for (long i = m_numArmies[estimate.getGroup()]; i-- > 0; other++) {
        if (other->is(creatureImmobilized))
            continue;
        if (other == ourArmy)
            continue;
        if (other->m_creatureType == CREATURE_ARROW_TOWER)
            continue;
        if (estimate.m_simulated && other->getTotalHitPoints(true) == 0)
            continue;
        if (!m_cells[other->m_gridIndex].m_validMove)
            continue;
        const pathCell* cell = currentSearchArray->getHex(other->m_gridIndex);
        if (cell->m_cost > enemy->getSpeed())
            continue;
        memset(counted, 0, COMBAT_GRID_CELLS);
        findAttackHexes(other, enemy, currentSearchArray, hexes);
        for (long j = hexes.size(); j-- > 0; ) {
            long hex = hexes[j];
            long directions = enemy->getMultiHeadDirections(
                    hex, other, other->m_gridIndex);
            long count = (enemy->is(creatureDoubleWide)) ? 8 : 6;
            for (long direction = count; direction-- > 0; ) {
                if ((directions & (1 << direction)) == 0)
                    continue;
                long target = enemy->getAdjacentHex(hex, direction);
                if (!validHex(target))
                    continue;
                if (counted[target])
                    continue;
                if (priced[target])
                    enemyAttacks[target]--;
                else
                    enemyAttacks[target] += value;
                if (enemyAttacks[target] < limitValue)
                    enemyAttacks[target] = limitValue;
                priced[target] = 1;
                counted[target] = 1;
            }
        }
    }
}

VA(0x00420060, 0x1FB)
DC_ADDRESS(0x025308, 0x9e)
MAC_ADDRESS(0x021a9c, 0x124)
static void findAttackHexes(const army* ourArmy, long targetHex, long start, long stop, long limitCost, const searchArray* currentSearchArray, std::vector<long>* result)
{
    for (long direction = start; direction < stop; direction++) {
        long hex = ourArmy->getAdjacentHex(targetHex, direction);
        if (!combatManager::validHex(hex))
            continue;
        const pathCell* cell = currentSearchArray->getHex(hex);
        if (!cell->m_visited)
            continue;
        if (cell->m_cost > limitCost)
            continue;
        result->push_back(hex);
    }
}

VA(0x00420260, 0x368)
DC_ADDRESS(0x0256a0, 0x2f8)
MAC_ADDRESS(0x021fc0, 0x424)
void combatManager::markEnemyAttacks(const army* ourArmy, long* enemyAttacks, long& dangerousEnemies, const type_AI_combat_parameters& estimate) const
{
    long side = estimate.getGroup();
    long enemySide = estimate.getEnemyGroup();
    long floorValue = getEnemyAttackLimit(ourArmy, estimate);
    const army* enemy = m_armies[enemySide];
    dangerousEnemies = 0;
    for (long i = 0; i < m_numArmies[enemySide]; i++, enemy++) {
        if (enemy->cannotAttack()
                || enemy->m_creatureType == CREATURE_ARROW_TOWER)
            continue;
        if (enemy->canShoot(NULL)) {
            dangerousEnemies |= 1 << enemy->index;
            continue;
        }
        g_searchArray->seedCombatPosition(enemy, enemySide,
                                          enemy->getSpeed() + 1, false,
                                          enemy->getSpeed() + 1);
        long j;
        const army* friendly = m_armies[side];
        for (j = 0; j < m_numArmies[side]; j++, friendly++) {
            if (friendly->is(creatureImmobilized))
                continue;
            if (friendly->m_creatureType == CREATURE_ARROW_TOWER)
                continue;
            const pathCell* cell = g_searchArray->getHex(friendly->m_gridIndex);
            if (m_cells[friendly->m_gridIndex].m_validMove
                    && cell->m_cost <= enemy->getSpeed())
                break;
        }
        if (j < m_numArmies[side]) {
            dangerousEnemies |= 1 << enemy->index;
            if (enemy->is(creatureMultiHeaded) && g_game->m_setup.m_difficulty >= 2
                    && !IsHuman[side])
                markMultiheadedEnemy(ourArmy, enemy, enemyAttacks,
                                       floorValue, g_searchArray, estimate);
            continue;
        }
        long value = -estimate.getSimpleAttackEffect(*(enemy), *(ourArmy), false, 0);
        if (value >= 0)
            continue;
        for (long hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
            const pathCell* cell = g_searchArray->getHex(hex);
            if (!cell->m_visited)
                continue;
            enemyAttacks[hex] += value;
            if (enemyAttacks[hex] < floorValue)
                enemyAttacks[hex] = floorValue;
        }
        if (enemy->is(creatureDoubleWide)) {
            long direction = enemy->m_facing ? 1 : 4;
            for (long hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
                const pathCell* cell = g_searchArray->getHex(hex);
                if (!cell->m_visited)
                    continue;
                if (g_searchArray->isMoat(static_cast<short>(hex)))
                    continue;
                long adjacent = m_adjacentCells[hex][direction];
                if (!validHex(adjacent))
                    continue;
                const pathCell* other = g_searchArray->getHex(adjacent);
                if (other->m_visited)
                    continue;
                enemyAttacks[adjacent] += value;
                if (enemyAttacks[adjacent] < floorValue)
                    enemyAttacks[adjacent] = floorValue;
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
bool combatManager::chooseDefenseHex(const army* currentArmy, const army* client, long* bestHex, long* openHexes, searchArray* currentSearchArray)
{
    long bestTravelTime;
    long bestHexesCovered;

    *openHexes = 0;
    *bestHex = -1;
    for (long direction = 0; direction < COMBAT_DIRECTION_WIDE_LOWER + 1; direction++) {
        if (direction >= COMBAT_DIRECTION_COUNT && !client->is(creatureDoubleWide))
            continue;
        long hex = client->getAdjacentHex(direction);
        if (!combatManager::validHex(hex))
            continue;
        hexcell* cell = &m_cells[hex];
        army* occupant = cell->getArmy();
        if (occupant != NULL && occupant != currentArmy)
            continue;
        (*openHexes)++;
        const pathCell* path = currentSearchArray->getHex(hex);
        if (!path->m_visited)
            continue;
        long travelTime = m_creaturePlacement
                ? 1
                : currentSearchArray->getTravelTime(currentArmy, hex);
        long hexesCovered;
        if (currentArmy->is(creatureDoubleWide)
                && client->isAdjacent(
                    hex + currentArmy->offsetToFront(-1)))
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
                    if (client->m_facing == 1) {
                        if (cell->m_refX < m_cells[*bestHex].m_refX)
                            continue;
                    } else if (cell->m_refX > m_cells[*bestHex].m_refX) {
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
bool combatManager::attemptShooterDefense(const army* currentArmy, searchArray* currentSearchArray, const type_AI_combat_parameters* estimate)
{
    long hex;

    long bestHex = -1;
    const army* client = m_armies[m_currentSide];
    long openHexes = 0;
    const army* bestClient = NULL;
    long bestTime = 0;
    long bestValue = 0;
    for (long i = 0; i < m_numArmies[m_currentSide]; i++, client++) {
        if (client->is(creatureImmobilized))
            continue;
        if (client->m_creatureType == CREATURE_ARROW_TOWER
                || client->m_creatureType == CREATURE_CATAPULT)
            continue;
        if (!client->canShoot(NULL))
            continue;
        if (client->is(creatureNoMeleePenalty))
            continue;
        if (!chooseDefenseHex(currentArmy, client, &hex, &openHexes,
                                currentSearchArray))
            continue;
        long time = m_creaturePlacement
                ? 1
                : currentSearchArray->getTravelTime(currentArmy, hex);
        long value = client->getTotalCombatValue(estimate->m_lowestAttack,
                                                    estimate->m_lowestDefense);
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
    if (hex == currentArmy->m_gridIndex) {
        m_nextAction = 3;
        return true;
    }
    moveToward(currentArmy, bestHex, NULL, 0);
    return true;
}

VA(0x004208f0, 0x184)
DC_ADDRESS(0x025c80, 0x178)
MAC_ADDRESS(0x02277c, 0x248)
bool combatManager::chooseToRun(const army* ourArmy, const long* enemyAttacks, const searchArray* currentSearchArray)
{
    if (g_game->m_setup.m_difficulty < 2
        && !IsHuman[ourArmy->group])
        return false;

    long worstDanger = enemyAttacks[ourArmy->m_gridIndex];
    if (ourArmy->is(creatureDoubleWide)) {
        long secondHex = ourArmy->getSecondGridIndex();
        worstDanger = min(worstDanger, enemyAttacks[secondHex]);
    }

    if (worstDanger >= 0 || ourArmy->isIncapacitated()
        || ourArmy->getSpellTime(SPELL_BIND))
        return false;

    long bestDistance = 0;
    long bestHex = -1;
    for (long hex = 0; hex < COMBAT_GRID_CELLS; ++hex) {
        const pathCell* cell = currentSearchArray->getHex(hex);
        if (!cell->m_visited || cell->m_flightCost > 0)
            continue;

        long distance = cell->m_cost;
        if (distance > ourArmy->getSpeed())
            continue;

        long danger = enemyAttacks[hex];
        if (ourArmy->is(creatureDoubleWide)) {
            long secondHex = hex + ourArmy->offsetToFront(-1);
            danger = min(danger, enemyAttacks[secondHex]);
        }
        if (danger < worstDanger)
            continue;
        if (danger == worstDanger && bestDistance < distance)
            continue;
        worstDanger = danger;
        bestDistance = distance;
        bestHex = hex;
    }

    if (bestHex < 0 || bestHex == ourArmy->m_gridIndex)
        return false;
    return moveToward(ourArmy, bestHex, enemyAttacks, 0);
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
bool combatManager::hasRangedAdvantage(type_AI_combat_parameters& data)
{
    long totalValue[2];
    long shooterValue[2];

    for (long side = 0; side < 2; side++) {
        shooterValue[side] = 0;
        totalValue[side] = 0;
        const army* stack = m_armies[side];
        for (long i = 0; i < m_numArmies[side]; i++, stack++) {
            if (!stack->is(creatureImmobilized)
                    && !stack->isIncapacitated()
                    && stack->m_creatureType != CREATURE_ARROW_TOWER) {
                long value = stack->getTotalCombatValue(
                    data.m_lowestAttack, data.m_lowestDefense);
                totalValue[side] += value;
                if (stack->canShoot(NULL))
                    shooterValue[side] += value;
            }
        }
        if (m_heroes[side] != NULL && canCastSpells(side, true)) {
            type_spellvalue valuer(m_heroes[side]);
            valuer.setStackValue(totalValue[side]);
            shooterValue[side] += valuer.getBestSpellValue(SPELL_FLAG_AI_DAMAGE);
        }
    }

    if (m_fortificationLevel >= eFortificationCitadel) {
        int numArchers;
        int archerLevel;
        m_defendingTown->calcNumLevelArchers(&numArchers, &archerLevel);
        if (m_wallLevel[14] > 0)
            shooterValue[1] += akCreatureTypeTraits[CREATURE_ARCHER].AI_value
                                * numArchers;
        if (m_fortificationLevel == eFortificationCastle) {
            if (m_wallLevel[13] > 0)
                shooterValue[1] +=
                    akCreatureTypeTraits[CREATURE_ARCHER].AI_value
                    * (numArchers + 1) / 2;
            if (m_wallLevel[5] > 0)
                shooterValue[1] +=
                    akCreatureTypeTraits[CREATURE_ARCHER].AI_value
                    * (numArchers + 1) / 2;
        }
    }

    return shooterValue[data.getGroup()] > shooterValue[data.getEnemyGroup()];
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
bool combatManager::chooseCreatureSpell(const army* currentArmy, long& bestValue, type_AI_combat_parameters& estimate)
{
    // Dreamcast calls getGroup again in the loop; Complete caches the side
    // before construction.
    long side = estimate.getGroup();
    long i = m_numArmies[side];
    long bestHex = -1;
    long ourValue = currentArmy->getTotalCombatValue(
            estimate.m_lowestAttack, estimate.m_lowestDefense);
    type_AI_spellcaster caster(this, estimate.getGroup(), 1);
    if (bestValue != 0 && random(1, 100) <= 30)
        return false;
    for (; i-- > 0; ) {
        const army* target = &m_armies[side][i];
        if (target == currentArmy)
            continue;
        if (target->m_creatureType == CREATURE_ARROW_TOWER)
            continue;
        if (!currentArmy->canCastSpell(target->m_gridIndex))
            continue;
        if (bestValue > 0
                && ourValue > target->getTotalCombatValue(
                        estimate.m_lowestAttack, estimate.m_lowestDefense))
            continue;
        long value;
        switch (currentArmy->m_creatureType) {
        case CREATURE_MASTER_GENIE:
            value = caster.getCaliphValue(target);
            break;
        case CREATURE_OGRE_MAGE:
            value = caster.getOgreMageValue(target);
            break;
        }
        if (value <= 0)
            continue;
        if (value <= bestValue)
            continue;
        bestValue = value;
        bestHex = target->m_gridIndex;
    }
    if (bestHex < 0)
        return false;
    m_nextAction = AI_ORDER_CREATURE_SPELL;
    m_nextActionGridIndex = bestHex;
    return true;
}

// RETAIL-ONLY SoD chooser. choose_spell_action's jump table routes only
// CREATURE_FAERIE_DRAGON here. It scans the visible 15 columns of every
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
    type_AI_spellcaster caster(this, estimate.getGroup(), 1);
    for (long hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        if (inInvisibleColumn(hex))
            continue;
        SpellID spell = currentArmy->m_faerieDragonSpell;
        long value = caster.getFaerieDragonSpellValue(
                hex, currentArmy->m_numTroops * 5,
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
    m_nextAction = AI_ORDER_CREATURE_SPELL;
    m_nextActionGridIndex = bestHex;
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
// findDemonicResurrectionTarget for both Pit Lord probes; separate per-arm
// assignments follow DC's branch shape.
// E:\gamedcs\ai.cpp:1694
VA(0x00421000, 0x275)
DC_ADDRESS(0x026140, 0x324)
MAC_ADDRESS(0x022f94, 0x2e4)  // anchor-callee
// Original DC public ?choose_resurrect_action@combatManager@@AAA_NPBVarmy@@AAJAAVtype_AI_combat_parameters@@@Z
// proves a private bool result; the existing output references are native.
bool combatManager::chooseResurrectAction(const army* currentArmy, long& bestValue, type_AI_combat_parameters& estimate)
{
    long bestTargetHex = -1;  // Original: best_target_hex.
    if (!currentArmy->canCastResurrect())
        return false;
    army demonArmy;  // Original: demon_army.
    if (currentArmy->m_creatureType == CREATURE_PIT_LORD)
        demonArmy.initialize(CREATURE_DEMON, 1,
                             m_heroes[estimate.getGroup()],
                             estimate.getGroup(), 0, 0);
    for (long i = m_numArmies[estimate.getGroup()]; i--; ) {
        const army* target = &m_armies[estimate.getGroup()][i];
        if (target == currentArmy)
            continue;
        if (target->m_creatureType == CREATURE_ARROW_TOWER)
            continue;
        long hex = target->m_gridIndex;
        if (currentArmy->m_creatureType == CREATURE_PIT_LORD) {
            if (findDemonicResurrectionTarget(
                    estimate.getGroup(), hex) != target) {
                if (!target->is(creatureDoubleWide))
                    continue;
                hex = target->getSecondGridIndex();
                if (findDemonicResurrectionTarget(
                        estimate.getGroup(), hex) != target)
                    continue;
            }
            if (!target->is(creatureImmobilized))
                continue;
        } else {
            if (findResurrectionTarget(
                    estimate.getGroup(), hex, 1) != target) {
                if (!target->is(creatureDoubleWide))
                    continue;
                hex = target->getSecondGridIndex();
                if (findResurrectionTarget(
                        estimate.getGroup(), hex, 1) != target)
                    continue;
            }
        }
        long size = currentArmy->getResurrectionSize(target);
        if (size == 0)
            continue;
        long value;
        if (currentArmy->m_creatureType == CREATURE_PIT_LORD)
            value = static_cast<long>(demonArmy.getUnitCombatValue(
                                          estimate.m_lowestAttack,
                                          estimate.m_lowestDefense, false, NULL)
                                      * size);
        else
            value = static_cast<long>(target->getUnitCombatValue(
                                           estimate.m_lowestAttack,
                                           estimate.m_lowestDefense,
                                           target->canShoot(NULL), NULL)
                                       * size);
        if (estimate.m_awakeFriendlyValue > estimate.m_awakeEnemyValue
                && estimate.m_roundsLeft <= 1)
            value += value;
        if (value > bestValue) {
            bestValue = value;
            bestTargetHex = hex;
        }
    }
    if (bestTargetHex < 0)
        return false;
    m_nextActionGridIndex = bestTargetHex;
    m_nextAction = AI_ORDER_CREATURE_SPELL;
    return true;
}

VA(0x00421280, 0x166)
DC_ADDRESS(0x026464, 0x96)
MAC_ADDRESS(0x023278, 0x148)
bool combatManager::chooseSpellAction(const army* currentArmy, long* bestValue, type_AI_combat_parameters* estimate)
{
    if (m_creaturePlacement)
        return false;
    if (!canCastSpells(estimate->getGroup(), false))
        return false;
    if (currentArmy->m_monInfo.m_hasSpell == 0)
        return false;
    switch (currentArmy->m_creatureType) {
    case CREATURE_ARCHANGEL:
    case CREATURE_PIT_LORD:
        if (chooseResurrectAction(currentArmy, *bestValue, *estimate))
            return true;
        break;
    case CREATURE_MASTER_GENIE:
    case CREATURE_OGRE_MAGE:
        if (chooseCreatureSpell(currentArmy, *bestValue, *estimate))
            return true;
        break;
    case CREATURE_FAERIE_DRAGON:
        if (chooseFaerieDragonSpellTarget(currentArmy, *bestValue, *estimate))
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
bool combatManager::shouldStayInCastle(type_AI_combat_parameters* estimate)
{
    if (!m_fortificationLevel)
        return false;
    if (estimate->getGroup() != 1)
        return false;
    { for (const long* target = g_castleWallGateTargets;
           target < (g_castleWallGateTargets + 5); target++) {
        if (m_wallLevel[*target])
            continue;
        if (!hexIsBlocked(s_wallTargets[*target].getBlockedHex()))
            return false;
    } }
    if (!hasRangedAdvantage(*estimate))
        return false;
    const army* ourArmy = &m_armies[estimate->getGroup()][0];
    for (long i = 0; i < m_numArmies[estimate->getGroup()]; i++, ourArmy++) {
        if (!ourArmy->is(creatureImmobilized)
                && ourArmy->m_creatureType != CREATURE_ARROW_TOWER
                && !combatManager::inCastle(ourArmy->m_gridIndex))
            return false;
    }
    return true;
}

VA(0x004214f0, 0x94)
DC_ADDRESS(0x026600, 0xd4)
MAC_ADDRESS(0x023520, 0xdc)
// Original bug (here and in markMoat): m_lowestAttack is passed as both the
// attack and the defence floor of getLossCombatValue.
void combatManager::markFirewalls(const army* currentArmy, long* enemyAttacks, type_AI_combat_parameters* estimate)
{
    for (long i = 0; i < COMBAT_GRID_CELLS; i++) {
        if ((m_cells[i].m_attributes & hexcell::fireWall) == 0)
            continue;
        TObstacle* obstacle = &getObstacle(m_cells[i].m_obstacleIndex);
        long base = obstacle->m_damage;
        long damage = modifySpellDamage(base, SPELL_FIRE_WALL,
                                        m_heroes[obstacle->m_owner],
                                        m_heroes[estimate->getGroup()],
                                        currentArmy, 0);
        enemyAttacks[i] -= currentArmy->getLossCombatValue(
                estimate->m_lowestAttack, estimate->m_lowestAttack, false, damage,
                estimate->m_killsOnly);
    }
}

VA(0x00421590, 0xE1)
MAC_ADDRESS(0x0235fc, 0x128)
void combatManager::markMoat(const army* currentArmy, long* enemyAttacks,
                         type_AI_combat_parameters* estimate)
{
    if (!m_moatOn)
        return;

    long row;
    for (row = 0; row < 11; row++) {
        long hex = g_moatHexes[row];
        if (m_drawbridgeState == DRAWBRIDGE_UP
                || hex != COMBAT_HEX_GATE_MOAT) {
            long damage = g_moatDamage[m_defendingTown->m_type];
            enemyAttacks[hex] -= currentArmy->getLossCombatValue(
                    estimate->m_lowestAttack, estimate->m_lowestAttack, false,
                    damage, estimate->m_killsOnly);
        }
    }

    if (!m_moatIsWide)
        return;
    for (row = 0; row < 11; row++) {
        long hex = g_innerMoatHexes[row];
        if (m_drawbridgeState == DRAWBRIDGE_UP
                || hex != COMBAT_HEX_OUTER_MOAT) {
            long damage = g_moatDamage[m_defendingTown->m_type];
            enemyAttacks[hex] -= currentArmy->getLossCombatValue(
                    estimate->m_lowestAttack, estimate->m_lowestAttack, false,
                    damage, estimate->m_killsOnly);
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
//   * the two AI_ORDER_MOVE_AND_ATTACK exits store in DIFFERENT orders -
//     the teleport one writes m_nextAction, m_nextActionExtra,
//     m_nextActionGridIndex, the commit one m_nextActionExtra first.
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
bool combatManager::chooseMeleeTarget(const army* currentArmy, bool teleport, long& actionValue, type_AI_combat_parameters& estimate)
{
    long enemyAttacks[COMBAT_GRID_CELLS];

    long ourGroup = estimate.getGroup();
    long enemyGroup = estimate.getEnemyGroup();
    army* bestTarget = NULL;
    long bestValue = 0;
    long bestTime = 0;
    long bestHexValue = 0;
    unsigned char bestIsBlockingAction = 0;
    long markedEnemies = 0;
    long bestHex = -1;
    long budget = 127;
    memset(enemyAttacks, 0, sizeof(enemyAttacks));

    markFirewalls(currentArmy, enemyAttacks, &estimate);
    if (g_game->m_gameVersion >= 2)
        markMoat(currentArmy, enemyAttacks, &estimate);
    if (g_game->m_setup.m_difficulty > 0 || IsHuman[ourGroup])
        markEnemyAttacks(currentArmy, enemyAttacks, markedEnemies,
                           estimate);
    if (g_game->m_setup.m_difficulty >= 2 || IsHuman[ourGroup])
        markFriendlyArmies(currentArmy, enemyAttacks, markedEnemies,
                             estimate);

    if (currentArmy->isIncapacitated())
        budget = 0;
    if (teleport)
        g_searchArray->markTeleport(currentArmy, ourGroup);
    else
        g_searchArray->seedCombatPosition(currentArmy, ourGroup, budget,
                                          m_creaturePlacement, -1);
    unsigned char stayingInCastle = shouldStayInCastle(&estimate);

    for (long i = 0; i < m_numArmies[enemyGroup]; i++) {
        army* enemy = &m_armies[enemyGroup][i];
        if (enemy->is(creatureImmobilized))
            continue;
        if (enemy->m_creatureType == CREATURE_ARROW_TOWER)
            continue;
        if (estimate.m_simulated && enemy->getTotalHitPoints(true) == 0)
            continue;
        if (currentArmy->getSpeed() == 0 || currentArmy->getSpellTime(SPELL_BIND)) {
            const pathCell* stand = g_searchArray->getHex(enemy->m_gridIndex);
            if (stand->m_cost > 0)
                continue;
        }
        if (stayingInCastle && !combatManager::inCastle(enemy->m_gridIndex)
                && (!enemy->is(creatureDoubleWide)
                    || !combatManager::inCastle(enemy->getSecondGridIndex())))
            continue;

        long change = 0;
        unsigned char isBlockingAction = 0;
        if (m_cells[enemy->m_gridIndex].m_validMove
                && (g_game->m_setup.m_difficulty >= 2 || IsHuman[ourGroup])
                && !currentArmy->cannotAttack()
                && !enemy->is(creatureMultiHeaded)) {
            const pathCell* reach = g_searchArray->getHex(enemy->m_gridIndex);
            if (reach->m_cost <= currentArmy->getSpeed())
                change = getAttackChange(currentArmy, enemy, estimate);
        }

        type_AI_attack_hex_chooser chooser(currentArmy, enemy, enemyAttacks,
                                           g_searchArray, estimate);
        if (!chooser.findAttackHex())
            continue;
        if (!currentArmy->cannotAttack()) {
            long distance = 0;
            if (chooser.getAttackTime() == 1) {
                const pathCell* attackCell = g_searchArray->getHex(chooser.getBestHex());
                distance = attackCell->m_cost;
            }
            change += estimate.getSimpleAttackEffect(*(currentArmy), *(enemy), false, distance);
        }

        if (chooser.getHexValue() <= 0 || currentArmy->is(creatureSummoned)
                || (g_game->m_setup.m_difficulty == 0 && !IsHuman[ourGroup])) {
            change += chooser.getHexValue();
        } else if (currentArmy->m_creatureType == CREATURE_HARPY
                   || currentArmy->m_creatureType == CREATURE_HARPY_HAG) {
            if (change < chooser.getHexValue()) {
                isBlockingAction = 1;
                change = chooser.getHexValue();
            }
        } else if (change < 0 && hasRangedAdvantage(estimate)) {
            change = chooser.getHexValue();
            isBlockingAction = 1;
        } else {
            change += chooser.getHexValue();
        }
        if (change < 0
                && (g_game->m_setup.m_difficulty > 0 || IsHuman[ourGroup])
                && chooser.getHexValue() < enemyAttacks[chooser.getBestHex()])
            continue;

        long randomFactor = ::random(75, 100);
        long score = randomFactor * change / 100;
        if (bestTarget != NULL) {
            if (enemy->isIncapacitated() && !bestTarget->isIncapacitated())
                continue;
            if (!(bestTarget->isIncapacitated() && !enemy->isIncapacitated())) {
                if (bestTime < chooser.getAttackTime())
                    continue;
                if (bestTime == chooser.getAttackTime()) {
                    if (bestValue > score)
                        continue;
                    if (bestValue == score) {
                        if (bestTarget->m_topCreatureDamage
                                > enemy->m_topCreatureDamage)
                            continue;
                        if (bestTarget->m_topCreatureDamage
                                == enemy->m_topCreatureDamage) {
                            const pathCell* held = g_searchArray->getHex(bestHex);
                            const pathCell* offered
                                    = g_searchArray->getHex(chooser.getBestHex());
                            if (held->m_cost < offered->m_cost)
                                continue;
                        }
                    }
                }
            }
        }
        bestTarget = enemy;
        bestIsBlockingAction = isBlockingAction;
        bestHex = chooser.getBestHex();
        bestTime = chooser.getAttackTime();
        bestHexValue = chooser.getHexValue() * randomFactor / (bestTime * 100);
        bestValue = score / bestTime;
    }

    actionValue = max(bestValue, bestHexValue);
    if (teleport) {
        if (bestTarget != NULL && actionValue >= 0) {
            m_nextAction = AI_ORDER_MOVE_AND_ATTACK;
            m_nextActionExtra = bestHex;
            m_nextActionGridIndex = bestTarget->m_gridIndex;
            return true;
        }
        m_nextAction = 3;
        return true;
    }
    if (!estimate.m_simulated && !m_creaturePlacement
            && chooseSpellAction(currentArmy, &actionValue, &estimate))
        return true;
    if (bestIsBlockingAction) {
        actionValue = bestHexValue;
        if (bestHex == currentArmy->m_gridIndex)
            return false;
        moveToward(currentArmy, bestHex, enemyAttacks,
                    static_cast<unsigned char>(!estimate.m_simulated
                                               && bestTime > 1));
        return true;
    }

    if (bestTarget == NULL) {
        if (m_fortificationLevel > 0 && m_currentSide == 0) {
            long hex = g_castleWallColumns[combatManager::gridY(currentArmy->m_gridIndex)];
            while (hex > currentArmy->m_gridIndex) {
                const pathCell* cell = g_searchArray->getHex(hex);
                if (cell->m_visited) {
                    if (!isInMoat(hex, NULL)) {
                        if (!currentArmy->is(creatureDoubleWide))
                            break;
                        if (!isInMoat(hex + currentArmy->offsetToFront(-1), NULL))
                            break;
                    }
                }
                hex--;
            }
            if (hex > currentArmy->m_gridIndex) {
                moveToward(currentArmy, hex, enemyAttacks, 0);
                return true;
            }
            m_nextAction = 3;
            return true;
        }
    }
    if (bestTarget == NULL
            || (bestValue < 0 && bestValue < bestHexValue
                && !currentArmy->is(creatureSummoned)
                && (g_game->m_setup.m_difficulty > 0 || IsHuman[ourGroup])
                && hasRangedAdvantage(estimate))) {
        actionValue = 0;
        if (!estimate.m_simulated
                && getAreaEffect(enemyGroup, currentArmy,
                                   markedEnemies,
                                   estimate) == 0
                && attemptShooterDefense(currentArmy, g_searchArray, &estimate))
            return true;
        if (bestTarget == NULL) {
            if (!estimate.m_simulated
                    && chooseToRun(currentArmy, enemyAttacks, g_searchArray))
                return true;
            return false;
        }
    }

    actionValue = bestValue;
    if (bestTime <= 1 && !m_creaturePlacement) {
        m_nextActionExtra = bestHex;
        m_nextAction = AI_ORDER_MOVE_AND_ATTACK;
        m_nextActionGridIndex = bestTarget->m_gridIndex;
        return true;
    }
    if (bestHex == currentArmy->m_gridIndex)
        return false;
    // An ordinary int 0/1 argument.
    int shouldMoveToward = !estimate.m_simulated && bestTime > 1;
    moveToward(currentArmy, bestHex, enemyAttacks,
               shouldMoveToward);
    return true;
}

VA(0x00421f80, 0xD5)
DC_ADDRESS(0x026ee0, 0xc6)
MAC_ADDRESS(0x0242d4, 0x124)
// Original DC public ?choose_melee_action@combatManager@@QAAJPBVarmy@@_N1J@Z.
long combatManager::chooseMeleeAction(const army* currentArmy, bool teleport, bool simulated, long side)
{
    type_AI_combat_parameters data(this, side);
    data.m_simulated = simulated;
    findMoveOrder(NULL);
    findAITargets(side, currentArmy, 1, &data, NULL);
    long actionValue = 0;
    if (chooseMeleeTarget(currentArmy, teleport, actionValue, data))
        return actionValue;
    if (!simulated && chooseSpellAction(currentArmy, &actionValue, &data))
        return actionValue;
    if (!m_inSecondPhase && (g_game->m_setup.m_difficulty >= 2 || IsHuman[side])) {
        m_nextAction = 8;
        return 0;
    }
    m_nextAction = 3;
    return 0;
}

VA(0x00422060, 0x18E)
DC_ADDRESS(0x026fa8, 0x18e)
MAC_ADDRESS(0x0243f8, 0x1ec)
void combatManager::placeShooter(const army* currentArmy)
{
    long bestHex;
    long bestOpenHexes;
    long newHex;
    if (!currentArmy->getSpeed() ||
        (!g_game->m_setup.m_difficulty && !IsHuman[m_currentSide])) {
        m_nextAction = 8;
        return;
    }
    bestHex = currentArmy->m_gridIndex;
    bestOpenHexes = 100;
    g_searchArray->seedCombatPosition(currentArmy, m_currentSide, 127,
                                      m_creaturePlacement, -1);
    for (newHex = 0; newHex < COMBAT_GRID_CELLS; newHex++) {
        if (!validHex(newHex) || isOutsidePlacementBoundry(m_currentSide, newHex))
            continue;
        if (!g_searchArray->getHex(newHex)->m_visited)
            continue;
        long value = 0;
        for (long dir = 0; dir < COMBAT_DIRECTION_WIDE_LOWER + 1; dir++) {
            if (dir >= COMBAT_DIRECTION_COUNT && !currentArmy->is(creatureDoubleWide))
                continue;
            long adjacent = currentArmy->getAdjacentHex(newHex, dir);
            if (!validHex(adjacent))
                continue;
            army* other = m_cells[adjacent].getArmy();
            if (other != NULL && other != currentArmy) {
                if (other->is(creatureShootingArmy))
                    value = 1000;
            } else {
                value++;
            }
        }
        if (value > bestOpenHexes)
            continue;
        if (value == bestOpenHexes && newHex != currentArmy->m_gridIndex)
            continue;
        bestHex = newHex;
        bestOpenHexes = value;
    }
    if (bestHex == currentArmy->m_gridIndex) {
        m_nextAction = 8;
        return;
    }
    m_nextAction = 2;
    m_nextActionGridIndex = bestHex;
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
void combatManager::doCompAI(int whichGroup)
{
    m_lastMovedArmy = NULL;
    turnOffHighlighter(true);
    army* currentArmy = getCurrentArmy();
    currentArmy->groupToAttack = -1;
    currentArmy->indexToAttack = -1;
    long action;
    if (currentArmy->canShoot(NULL)
            || currentArmy->m_creatureType == CREATURE_BALLISTA)
        action = 1;
    else if (currentArmy->is(creatureFlyingArmy))
        action = 2;
    else
        action = 3;
    m_nextAction = 3;
    if (action == 1) {
        if (m_creaturePlacement)
            placeShooter(currentArmy);
        else
            chooseShooterAction(currentArmy, false, m_currentSide);
    } else {
        chooseMeleeAction(currentArmy, false, false, m_currentSide);
    }
}

// This function shows that groupToAttack/indexToAttack (army+0x10/+0x14)
// are the chosen target, not the stack's own identity: its first two
// statements copy the target's group and index into them, and it clears
// both back to -1 the moment it decides to walk instead of strike.
// ValidAttack sees the same fact from the other end: it checks that the
// hex still holds the chosen target.

// Three outcomes, keyed off the path length: no path at all is
// AI_ORDER_NONE, a one-cell path (already adjacent) is
// AI_ORDER_MOVE_AND_ATTACK aimed from where the stack stands, and anything
// longer is that order aimed at the first step - unless the target is further away than one turn's movement,
// in which case the order is dropped and move_toward walks instead.
VA(0x004222c0, 0x175)
DC_ADDRESS(0x027200, 0x116)
MAC_ADDRESS(0x0246f4, 0x1f0)
void combatManager::berserkAttack(army* currentArmy, const army* target)
{
    currentArmy->groupToAttack = target->group;
    currentArmy->indexToAttack = target->index;
    long hex = target->m_gridIndex;
    if (inInvisibleColumn(hex) && target->is(creatureDoubleWide))
        hex = target->getSecondGridIndex();
    g_searchArray->findCombatPath(currentArmy, -1, hex, m_creaturePlacement,
                                  127, -1);
    if (g_searchArray->getPathSteps() == 0) {
        m_nextAction = AI_ORDER_NONE;
        return;
    }
    if (g_searchArray->getPathSteps() == 1) {
        m_nextAction = AI_ORDER_MOVE_AND_ATTACK;
        m_nextActionExtra = currentArmy->m_gridIndex;
        m_nextActionGridIndex = target->m_gridIndex;
        if (target->group == currentArmy->group)
            m_playDoh[target->group] = 1;
        return;
    }
    long step = g_searchArray->getStepCell(1)->m_x;
    const pathCell* cell = g_searchArray->getHex(target->m_gridIndex);
    if (cell->m_cost > currentArmy->getSpeed()) {
        currentArmy->groupToAttack = -1;
        currentArmy->indexToAttack = -1;
        moveToward(currentArmy, step, NULL, 0);
        return;
    }
    m_nextAction = AI_ORDER_MOVE_AND_ATTACK;
    m_nextActionExtra = step;
    m_nextActionGridIndex = target->m_gridIndex;
    if (target->group == currentArmy->group)
        m_playDoh[target->group] = 1;
}

// DC ai.cpp:2378 calls includes.h's value-returning min wrapper before
// GetFireShieldStrength at 2382; the capped damage is its own statement.
VA(0x00422440, 0x99)
DC_ADDRESS(0x027318, 0xc0)
MAC_ADDRESS(0x0248e4, 0x120)
long combatManager::computeFireShieldDamage(long damage, const army* attacker, const army* target, long targetHits) const
{
    if (!target->getSpellTime(SPELL_FIRE_SHIELD)
            && target->m_creatureType != CREATURE_EFREET_SULTAN)
        return 0;
    if (attacker->is(creatureImmuneToFireSpells))
        return 0;
    damage = min(damage, targetHits);
    damage = static_cast<long>(target->getFireShieldStrength() * damage);
    hero* targetHero = attacker->getController();
    hero* castingHero = target->getController();
    return modifySpellDamage(damage, SPELL_FIRE_SHIELD, castingHero,
                             targetHero, attacker, 0);
}

// E:\gamedcs\ai.cpp:2397. Canonical static single-exchange scorer, inlined
// at all three melee call sites. DC line 2409 tests ranged first, then
// breath_attack, before computing fire-shield retaliation.
DC_ADDRESS(0x0273d8, 0x92)
MAC_ADDRESS(0x024a04, 0xc4)
static void simulateSimpleAttack(army* currentArmy, army* target,
                                   long distance, unsigned char ranged,
                                   unsigned char breathAttack)
{
    long hits = currentArmy->getTotalHitPoints(true);
    if (hits <= 0)
        return;
    long damage = aiGetAttackDamage(*(currentArmy), hits, *(target), ranged, distance);
    if (!ranged && !breathAttack) {
        long targetHits = target->getTotalHitPoints(true);
        long burn = g_combatManager->computeFireShieldDamage(
            damage, currentArmy, target, targetHits);
        if (burn > 0)
            currentArmy->setAIExpectedDamage(
                currentArmy->getAIExpectedDamage() + burn);
    }
    target->setAIExpectedDamage(target->getAIExpectedDamage() + damage);
}

VA(0x004224e0, 0x2B4)
DC_ADDRESS(0x02746c, 0x17c)
MAC_ADDRESS(0x024ac8, 0x1f0)
void combatManager::simulateMeleeAttack(army* currentArmy, long hex,
                                          army* target, long enemyHex,
                                          long ourGroup)
{
    if (currentArmy->is(creatureMultiHeaded)) {
        long directions = currentArmy->getMultiHeadDirections(hex, target,
                                                                  enemyHex);
        long hit = 0;
        long direction = 8;
        while (direction-- > 0) {
            if (!(directions & (1 << direction)))
                continue;
            long adjacent = currentArmy->getAdjacentHex(hex, direction);
            if (!validHex(adjacent))
                continue;
            army* victim = m_cells[adjacent].getArmy();
            if (!victim)
                continue;
            long bit = 1 << victim->index;
            if (hit & bit)
                continue;
            if (victim->group == ourGroup)
                continue;
            hit |= bit;
            simulateSimpleAttack(currentArmy, victim, 0, 0, 0);
        }
        return;
    }

    simulateSimpleAttack(currentArmy, target,
                           g_searchArray->getHex(hex)->m_cost, 0, 0);

    if (currentArmy->is(creatureHasExtendedAttack)) {
        long direction = currentArmy->getAttackDirection(hex, target,
                                                            enemyHex);
        long behindHex = currentArmy->getAdjacentHex(hex, direction);
        behindHex = currentArmy->getAdjacentCellIndex(behindHex, direction);
        if (!validHex(behindHex))
            return;
        army* behind = m_cells[behindHex].getArmy();
        if (!behind || behind == target)
            return;
        simulateSimpleAttack(currentArmy, behind, 0, 0, 1);
    }
}

VA(0x004227a0, 0xDB)
DC_ADDRESS(0x0275e8, 0xb0)
MAC_ADDRESS(0x024cb8, 0x140)
void combatManager::simulateMeleeAttack(army* currentArmy, army* target,
                                          long ourGroup)
{
    long hex = m_nextActionExtra;
    if (!validHex(hex))
        return;

    long hitPoints = target->getTotalHitPoints(false);
    simulateMeleeAttack(currentArmy, hex, target, target->m_gridIndex,
                          ourGroup);

    if (target->canRetaliate(*currentArmy)
        && (g_game->m_setup.m_difficulty > 0 || IsHuman[ourGroup]))
        simulateMeleeAttack(target, target->m_gridIndex, currentArmy, hex,
                              1 - ourGroup);

    if (currentArmy->is(creatureTwoAttacks) && target->getAIExpectedDamage() < hitPoints)
        simulateMeleeAttack(currentArmy, hex, target, target->m_gridIndex,
                              ourGroup);
}

VA(0x00422880, 0x1B5)
DC_ADDRESS(0x027698, 0x15c)
MAC_ADDRESS(0x024df8, 0x22c) // MAC_ABSTRACTION_FROM(tokens1:bd8843fe9317,99.6403): isIncapacitated now reads durations through getSpellTime; native Mac 0x24e4c expands spell slots 62/70/74.
long combatManager::simulateActions(std::vector<army*>& list, long i,
                                     long ourGroup)
{
    type_AI_combat_parameters data(this, ourGroup);

    for (; i < list.size(); i++) {
        army* currentArmy = list[i];
        if (currentArmy->cannotAttack() || currentArmy->getSpellTime(SPELL_BERSERK))
            continue;
        if (currentArmy->m_creatureType == CREATURE_CATAPULT)
            continue;
        if (currentArmy->getTotalHitPoints(true) == 0)
            continue;
        if (currentArmy->getControllingSide() != ourGroup)
            return i;

        unsigned char shooting = currentArmy->canShoot(NULL);
        if (shooting) {
            chooseShooterAction(currentArmy, true, ourGroup);
            if (m_nextAction != AI_ORDER_SHOOT)
                continue;
        } else {
            chooseMeleeAction(currentArmy, false, true, ourGroup);
            if (m_nextAction != AI_ORDER_MOVE_AND_ATTACK)
                continue;
        }

        long hex = m_nextActionGridIndex;
        if (!validHex(hex))
            continue;
        army* target = m_cells[hex].getArmy();
        if (!target)
            continue;
        if (shooting) {
            simulateSimpleAttack(currentArmy, target, 0, 1, 0);
        } else {
            simulateMeleeAttack(currentArmy, target, ourGroup);
        }
    }
    return i;
}

VA(0x00422a40, 0xD8)
DC_ADDRESS(0x0277f4, 0x92)
MAC_ADDRESS(0x025024, 0xdc)
void combatManager::simulateCombat(long ourGroup, unsigned char checkingSurrender)
{
    std::vector<army*> order;
    long savedAction = m_nextAction;
    long savedExtra = m_nextActionExtra;
    long savedGridIndex = m_nextActionGridIndex;
    long savedGridIndex2 = m_nextActionGridIndex2;

    findMoveOrder(&order);
    for (unsigned i = 0; i < order.size(); i++)
        order[i]->setAIExpectedDamage(0);
    long stoppedAt = simulateActions(order, 0, ourGroup);
    if (checkingSurrender)
        simulateActions(order, stoppedAt, 1 - ourGroup);

    m_nextAction = savedAction;
    m_nextActionExtra = savedExtra;
    m_nextActionGridIndex = savedGridIndex;
    m_nextActionGridIndex2 = savedGridIndex2;
}

// E:\gamedcs\ai.cpp:2608..2693: separate outer/inner pointer inductions, a
// split shooter guard, and source calls to getSpellTime and clearAIValues.
// Complete clears four AI target fields without clearing expectedDamage,
// unlike the older DC helper.
VA(0x00422b20, 0x278)
DC_ADDRESS(0x027888, 0x28e)
MAC_ADDRESS(0x025100, 0x2d4)  // anchor-caller(choose_shooter_action/choose_melee_action) + anchor-callee(SeedCombatPosition)
void combatManager::findAITargets(long ourGroup, const army* currentArmy,
                                    unsigned char meleeOnly,
                                    const type_AI_combat_parameters* data,
                                    searchArray* currentSearchArray)
{
    long enemyGroup = 1 - ourGroup;
    if (currentSearchArray == NULL)
        currentSearchArray = g_searchArray;

    long i;
    long j;
    army* ours = m_armies[ourGroup];
    army* theirs;
    bool shooter;
    for (i = 0; i < m_numArmies[ourGroup]; i++, ours++) {
        ours->clearAIValues();
        if (ours->is(creatureImmobilized))
            continue;
        if (ours->is(creatureSiegeWeapon)
            && ours->m_creatureType != CREATURE_BALLISTA)
            continue;
        if (data->m_simulated && ours->getTotalHitPoints(true) == 0)
            continue;
        if (ours->getSpellTime(SPELL_STONE) > 1)
            continue;
        if (ours->getSpellTime(SPELL_BLIND) > 1)
            continue;
        if (ours->getSpellTime(SPELL_HYPNOTIZE))
            continue;
        if (ours->getSpellTime(SPELL_BERSERK))
            continue;
        if (ours == currentArmy)
            continue;

        shooter = ours->canShoot(NULL);
        if (shooter && meleeOnly)
            continue;
        if (!shooter) {
            if (meleeOnly)
                currentSearchArray->seedCombatPosition(
                    ours, ourGroup, ours->getSpeed(), m_creaturePlacement, -1);
            else
                currentSearchArray->seedCombatPosition(
                    ours, ourGroup, 0x7f, m_creaturePlacement, -1);
        }

        theirs = m_armies[enemyGroup];
        for (j = 0; j < m_numArmies[enemyGroup]; j++, theirs++) {
            if (theirs->m_creatureType == CREATURE_ARROW_TOWER)
                continue;
            if (meleeOnly && theirs->m_expectedMoveOrder >= ours->m_expectedMoveOrder)
                continue;
            if (!shooter && !m_cells[theirs->m_gridIndex].m_validMove)
                continue;
            if (data->m_simulated && theirs->getTotalHitPoints(true) == 0)
                continue;

            long time;
            if (shooter) {
                time = 1;
            } else {
                time = currentSearchArray->getHex(theirs->m_gridIndex)->m_cost;
                if (ours->getSpeed() == 0 && time > 0)
                    continue;
            }
            long effect;
            if (time > ours->getSpeed())
                effect = data->getSimpleAttackEffect(*(ours), *(theirs), shooter, 0);
            else
                effect = data->getSimpleAttackEffect(*(ours), *(theirs), shooter, time);
            ours->considerAttack(theirs, effect, time);
        }
    }
}

VA(0x00422da0, 0x1AD)
DC_ADDRESS(0x027b18, 0x15c)
MAC_ADDRESS(0x0253d4, 0x170)
bool combatManager::doSpellAI()
{
    m_nextAction = 0;
    if (m_spellsCast[m_currentSide])
        return false;
    if (m_creaturePlacement)
        return false;
    if (getCurrentArmy()->is(creatureSiegeWeapon))
        return false;
    if (m_playerIds[m_currentSide] >= 0
        && g_game->isHuman(m_playerIds[m_currentSide])
        && !((m_autoCombatOn || g_goSolo)
             && g_config.m_combatAutoSpells)
        && !isQuickCombat())
        return false;
    long side = m_currentSide;
    if (!canCastSpells(side, true))
        return false;

    type_AI_spellcaster caster(this, m_currentSide, 0);
    if (caster.castSpell(aiCheckRetreat()))
        return true;
    m_nextAction = 0;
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
unsigned char func_moves_before::operator()(const army* a, const army* b)
{
    if (a->m_expectedMoveOrder > b->m_expectedMoveOrder)
        return true;
    if (a->m_expectedMoveOrder < b->m_expectedMoveOrder)
        return false;
    return a->index < b->index;
}
