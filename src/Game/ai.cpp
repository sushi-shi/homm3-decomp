#include "va.h"
#include "includes.h"

#include <algorithm>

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
#include "hero.h"
#include "misc.h"
#include "prefs.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"

// Try a kill first when requested. If no target scores above zero,
// include partial damage too. The last stack wins a tie in either pass.
//
// SoD 3.1 (replaced in Complete): Both passes divide by the damage
// reduction factor. That makes a protected stack more attractive.
// Complete multiplies by the factor.
//
// Evidence: Both Mac scans and the Chinese SoD scan at 0x447ca9 divide,
// as do English SoD 3.0, 3.1 and 3.2 at 0x41e4b3, 0x41e203 and 0x41e3a3.
// Dreamcast and Complete multiply. At 0x41e223 and 0x41e35f, Complete
// converts average_damage to double before the call. With a single
// expression VC6 delays that conversion even with an explicit cast.
//
// Dead in retail (never read; confirmed in Complete): the caller supplies
// attack_skill. Both passes estimate hits from average_damage.
//
// Evidence: Dreamcast names the second parameter attack_skill.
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
    long result = NO_COMBAT_STACK;
    type_AI_combat_parameters estimate(this, 1 - target_group);
    double damage;

    find_AI_targets(target_group, NULL, false, estimate, NULL);

    for (i = 0; i < numArmies[target_group]; i++) {
        currentArmy = &Armies[target_group][i];
        if (currentArmy->Is(creatureDead))
            continue;
#ifdef HOMM3_TARGET_MAC
        hits = static_cast<long>(
            average_damage / currentArmy->ComputeDefenderDamageReduction(true));
#else
        damage = average_damage;
        hits = static_cast<long>(
            damage * currentArmy->ComputeDefenderDamageReduction(true));
#endif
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
#ifdef HOMM3_TARGET_MAC
        hits = static_cast<long>(
            average_damage / currentArmy->ComputeDefenderDamageReduction(true));
#else
        damage = average_damage;
        hits = static_cast<long>(
            damage * currentArmy->ComputeDefenderDamageReduction(true));
#endif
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

VA(0x0041e440, 0x129)
DC_ADDRESS(0x023750, 0x14c)
MAC_ADDRESS(0x01f664, 0x210)
DC_LOC(113, 45)
bool combatManager::failed_siege()
{
    DATA(0x0063abc0) static const TWallTargetId walls[] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };
    const long wallCount = sizeof(walls) / sizeof(walls[0]);

    long i;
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

// A retreating hero needs another tavern to return to. A town defender
// also needs the Stronghold's Escape Tunnel. If the attackers can no
// longer get through the walls, they leave without weighing the odds.
//
// Equipment and experience raise the share of the total fight value
// below which the AI will save its hero. A wipeout in the simulation
// skips the check for enough gold to surrender and rehire the hero.
//
// Evidence: Dreamcast records iSideFV as int[2] and tests creatureDone
// directly. SoD 3.1 /Od 0x448300 reuses i and value and applies the town
// bonus to iSideFV itself. Keep both float conversions in the ratio.
// A double ratio or a separate numerator changes the load order.
VA(0x0041e570, 0x546)
DC_ADDRESS(0x02389c, 0x690)
MAC_ADDRESS(0x01f874, 0x7e4)  // order-map(DC ai.obj head) + anchor-callee failed_siege
DC_LOC(162, 167)
bool combatManager::AICheckRetreat()
{
    if (!Heroes[currControl])
        return false;
    if (!IsHuman[currControl]) {
        if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY)
            return false;
        if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_NORMAL && Random(1, 100) <= 50)
            return false;
    }
    if ((Heroes[COMBAT_ATTACKER]
         && Heroes[COMBAT_ATTACKER]->IsWieldingArtifact(eArtifactShacklesOfWar))
        || (Heroes[COMBAT_DEFENDER]
            && Heroes[COMBAT_DEFENDER]->IsWieldingArtifact(eArtifactShacklesOfWar)))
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

    long artifactsValue = 0;
    long slot;
    type_artifact artifact;
    long value;
    for (slot = 0; slot < kNumArtifactSlots; slot++) {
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
    if (player->resources[GOLD] < surrender_cost + DEFAULT_HERO_GOLD_COST)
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
        if (combatTown && side == COMBAT_DEFENDER)
            iSideFV[side] =
                static_cast<long>(iSideFV[side] * 1.1);
    }
    iSideFV[1 - currControl] *= 1.1;

    // Evidence: Mac 0x1fef4 adds each increment to 0.16f. In single
    // precision 0.16f + 0.04f rounds one step below the literal 0.2f.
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
    ratio = (static_cast<float>(iSideFV[currControl])) /
            (static_cast<float>(iSideFV[0] + iSideFV[1]));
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

// A lich's death cloud spares the surrounding undead. Check both
// hexes of a wide stack before excluding it from the direct hit.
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
        // Retail bug: the cloud harms no neighbor that is not alive, but
        // only the undead are left out here. The computer still counts
        // golems, elementals and war machines as hit.
        if (current_army.Is(creatureUndead) && target->Is(creatureUndead)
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
// Dead in retail (never used; SoD 3.1 /Od 0x448d93, confirmed in Complete):
// The local targets vector stays empty. get_area_attack_value builds
// a separate list for each aim point.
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
    long best_target = INVALID_HEX_INDEX;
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

VA(0x0041eea0, 0x1B9)
DC_ADDRESS(0x02429c, 0x28e)
MAC_ADDRESS(0x0205c4, 0x3cc)
DC_LOC(475, 72)
bool combatManager::choose_cyclops_action(long best_value, long side, type_AI_combat_parameters& estimate)
{
    DATA(0x0063abd0) static const TWallTargetId walls[] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };
    const long wallCount = sizeof(walls) / sizeof(walls[0]);

    if (side == COMBAT_DEFENDER)
        return false;
    if (fortificationLevel == eFortificationNone)
        return false;

    long count = 0;
    long i;
    long value;
    long weakest;
    long strength;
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

VA(0x0041f060, 0xD1)
DC_ADDRESS(0x02452c, 0xd8)
MAC_ADDRESS(0x020990, 0x124)
DC_LOC(558, 31)
void combatManager::choose_shooter_action(const army* current_army, bool simulated, long side)
{
    long enemySide = 1 - side;
    long targetHex;
    long best_value = 0;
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

// Evidence: Dreamcast records a member with two arguments. Its source
// precedes get_move_order, yet both Dreamcast and SoD 3.1 at 0x450f00
// emit it with the sort helpers. The sort argument has no relocation.
class func_moves_before {
public:
    VA(0x004235c0, 0x44)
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
DC_ADDRESS(0x024604, 0x90)
MAC_ADDRESS(0x020ab4, 0xe0)
DC_LOC(610, 15)
static long get_move_order(const army* current_army)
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
VA(0x0041f140, 0x23F)
DC_ADDRESS(0x024694, 0x21e)
MAC_ADDRESS(0x020b94, 0x2b4)
DC_LOC(633, 55)
void combatManager::find_move_order(army_array* result)
{
    army_array list;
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
                list.push_back(current_army);
            }
        }
    }
    std::sort(list.begin(), list.end(), func_moves_before());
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
//
// Evidence: SoD 3.1 /Od 0x449dc0 and Complete 0x41f4d7 both add the
// remainder before the second division. Dreamcast gives combat_value
// type double and keeps the integer returns separate.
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

// Drawing the last retaliation can improve our allies' attacks.
// If two stacks already aiming here gain 6 and 3, and two others
// could switch targets for gains of 5 and 2, count 6 + 3 + 5 = 14.
VA(0x0041f3b0, 0x1C2)
DC_ADDRESS(0x024a34, 0x12e)
MAC_ADDRESS(0x020f94, 0x15c)
DC_LOC(731, 41)
long combatManager::get_attack_change(const army* current_army, const army* enemy, type_AI_combat_parameters& data)
{
    if (enemy->get_spell_time(eSpellStoneGaze) || enemy->retaliationCount == 0)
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

// Evidence: Dreamcast reads the side directly and calls get_spell_time.
// Its public symbol ends in PBJ_N. The rounded product at 0x24cbe is
// the local minimum_move.
VA(0x0041f580, 0x304)
DC_ADDRESS(0x024b64, 0x2f8)
MAC_ADDRESS(0x0210f0, 0x3cc)
DC_LOC(779, 112)
bool combatManager::move_toward(const army* current_army, long target_hex, const long* enemy_attacks, bool consider_waiting)
{
    long minimum_move;
    long limit;
    long step;
    long hex;
    long second_hex;
    long bestDanger;
    long start_danger;
    const pathCell* pathHex;
    bool committed;

    if (current_army->get_spell_time(eSpellBind) || !current_army->GetSpeed())
        return false;
    gpSearchArray->FindCombatPath(current_army, currControl, target_hex,
                                  InPlacementPhase, COMBAT_PATH_SEARCH_LIMIT);
    if (static_cast<long>(gpSearchArray->get_path_steps()) <= 0)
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
    while (step >= 0 && limit > 0) {
        hex = current_army->GetAdjacentCellIndex(
                hex, gpSearchArray->get_step(step));
        if (!ValidHex(hex))
            break;
        pathHex = gpSearchArray->get_hex(hex);
        if (pathHex->flight_cost == 0) {
            if (current_army->Is(creatureDoubleWide))
                second_hex = hex + current_army->OffsetToFront();
            else
                second_hex = hex;
            const bool compareDanger =
                (step + 1 <= minimum_move && committed) || consider_waiting;
            if (!compareDanger || enemy_attacks == NULL
                    || (enemy_attacks[hex] >= bestDanger
                        && enemy_attacks[second_hex] >= bestDanger)) {
                // Retail bug: only the rear hex is tested. In the tactics
                // phase the front of a wide stack can end one hex beyond
                // the line.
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
                    limit = 0;
            }
        }
        step--;
        limit--;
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
    if (Heroes[COMBAT_ATTACKER] != NULL
        && Heroes[COMBAT_ATTACKER]->IsWieldingArtifact(eArtifactOrbOfInhibition))
        return false;
    if (Heroes[COMBAT_DEFENDER] != NULL
        && Heroes[COMBAT_DEFENDER]->IsWieldingArtifact(eArtifactOrbOfInhibition))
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
            if (spell != eSpellFrostRing && spell != eSpellSpontaneousCombustion
                    && spell != eSpellFireblast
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
            direction = COMBAT_DIRECTION_WIDE_COUNT;
        else
            direction = COMBAT_DIRECTION_COUNT;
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

VA(0x00420060, 0x1FB)
DC_ADDRESS(0x025308, 0x9e)
MAC_ADDRESS(0x021a9c, 0x124)
DC_LOC(1097, 16)
static void find_attack_hexes(const army* our_army, long target_hex, long start, long stop, long limit_cost, const searchArray* search_array, std::vector<long>& result)
{
    const pathCell* cell;
    long direction;
    long hex;
    for (direction = start; direction < stop; direction++) {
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
DC_ADDRESS(0x0253a8, 0xa4)
MAC_ADDRESS(0x021bc0, 0x100)
DC_LOC(1121, 22)
static void find_attack_hexes(const army* our_army, const army* enemy, const searchArray* search_array, std::vector<long>& result)
{
    result.clear();
    long sides;
    if (our_army->Is(creatureDoubleWide))
        sides = COMBAT_DIRECTION_WIDE_COUNT;
    else
        sides = COMBAT_DIRECTION_COUNT;
    find_attack_hexes(our_army, our_army->gridIndex, 0, sides,
                      enemy->GetSpeed(), search_array, result);
    if (enemy->Is(creatureDoubleWide)) {
        long secondHex = our_army->gridIndex - enemy->OffsetToFront();
        if (enemy->facing == FACING_LEFT)
            find_attack_hexes(our_army, secondHex, 0, 3, enemy->GetSpeed(),
                              search_array, result);
        else
            find_attack_hexes(our_army, secondHex, 3, 6, enemy->GetSpeed(),
                              search_array, result);
    }
}

// Count each threatened hex once per ally that could be attacked.
// The first ally costs the full attack value, each extra ally one point.
// Reset marked for each ally and keep overlap_hex across the whole scan.
VA(0x0041fd60, 0x2F6)
DC_ADDRESS(0x02544c, 0x254)
MAC_ADDRESS(0x021cc0, 0x27c)  // anchor-callee
DC_LOC(1152, 82)
void combatManager::mark_multiheaded_enemy(const army* our_army, const army* enemy, long* enemy_attacks, long limit_value, searchArray* search_array, const type_AI_combat_parameters& estimate) const
{
    const army* allied_army = Armies[estimate.get_group()];
    long value = -estimate.get_simple_attack_effect(*enemy, *our_army, false, 0);
    unsigned char overlap_hex[COMBAT_GRID_CELLS];
    unsigned char marked[COMBAT_GRID_CELLS];
    std::vector<long> attack_hexes;
    long i;
    long j;
    long hex;
    long target;
    long direction;
    long directions;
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
            if (enemy->Is(creatureDoubleWide))
                direction = COMBAT_DIRECTION_WIDE_COUNT;
            else
                direction = COMBAT_DIRECTION_COUNT;
            while (direction-- > 0) {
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

// Count every exposed side of the shooter, even if we cannot reach it.
// Prefer a short trip, then cover as many sides as possible. On a tie
// stand farther forward in the direction the shooter faces.

VA(0x004205d0, 0x185)
DC_ADDRESS(0x025998, 0x172)
MAC_ADDRESS(0x0223e4, 0x1ec)  // linkorder
DC_LOC(1357, 80)
bool combatManager::choose_defense_hex(const army* current_army, const army* client, long& best_hex, long& open_hexes, const searchArray* search_array)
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
    best_hex = INVALID_HEX_INDEX;
    for (direction = 0; direction < COMBAT_DIRECTION_WIDE_COUNT; direction++) {
        if (direction >= COMBAT_DIRECTION_COUNT && !client->Is(creatureDoubleWide))
            continue;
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
        if (InPlacementPhase)
            travelTime = 1;
        else
            travelTime = search_array->get_travel_time(current_army, hex);
        if (current_army->Is(creatureDoubleWide)
                && client->is_adjacent(
                    hex + current_army->OffsetToFront()))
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

// Retail bug: The decision to stay put uses the last hex tested, even
// if an earlier shooter won. Movement uses the winning hex.
//
// Evidence: The comparison and move at 0x4208b4 and 0x4208cd read
// different locals. SoD 3.1 repeats this at 0x44bbad and 0x44bbc7.
VA(0x00420760, 0x187)
DC_ADDRESS(0x025b0c, 0x174)
MAC_ADDRESS(0x0225d0, 0x1ac)
DC_LOC(1445, 61)
bool combatManager::attempt_shooter_defense(const army* current_army, const searchArray* search_array, const type_AI_combat_parameters& estimate)
{
    const army* our_army = Armies[currControl];
    const army* bestClient = NULL;
    long open_hexes = 0;
    long value = 0;
    long i;
    long hex;
    long time;
    long bestTime = 0;
    long best_hex = INVALID_HEX_INDEX;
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

VA(0x004208f0, 0x184)
DC_ADDRESS(0x025c80, 0x178)
MAC_ADDRESS(0x02277c, 0x248)
DC_LOC(1513, 51)
bool combatManager::choose_to_run(const army* our_army, const long* enemy_attacks, const searchArray* search_array)
{
    if (gpGame->sSetup.difficulty < GAME_DIFFICULTY_HARD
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
    long values[NUM_SIDES];
    long stack_value[NUM_SIDES];

    for (side = 0; side < NUM_SIDES; side++) {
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
        int archers;
        int skill;
        combatTown->CalcNumLevelArchers(&archers, &skill);
        if (wallLevel[eWallSectionMainBuilding] > 0)
            values[1] += akCreatureTypeTraits[eCreatureLightCrossbowman].AI_value
                                * archers;
        if (fortificationLevel == eFortificationCastle) {
            if (wallLevel[eWallSectionLowerTower] > 0)
                values[1] +=
                    akCreatureTypeTraits[eCreatureLightCrossbowman].AI_value
                    * (archers + 1) / 2;
            if (wallLevel[eWallSectionUpperTower] > 0)
                values[1] +=
                    akCreatureTypeTraits[eCreatureLightCrossbowman].AI_value
                    * (archers + 1) / 2;
        }
    }

    return values[data.get_group()] > values[data.get_enemy_group()];
}

// CodeView's type_spellvalue destructor is compiler-generated (dc 0x28050).
VA_COMPGEN(0x00420cf0, 0x26, IMPLICIT_DTOR, type_spellvalue)

// Only Master Genies and Ogre Magi reach this switch. If an alternative
// scores above zero, only help allies worth at least as much as the caster.
// With any nonzero alternative, there is a 30% chance to skip the search.

VA(0x00420d20, 0x1D5)
DC_ADDRESS(0x02600c, 0x132)
MAC_ADDRESS(0x022cb8, 0x1ac)  // anchor-callee
DC_LOC(1635, 51)
bool combatManager::choose_creature_spell(const army* current_army, long& best_value, type_AI_combat_parameters& estimate)
{
    // Evidence: Complete caches the side. Dreamcast repeats get_group.
    long side = estimate.get_group();
    long i = numArmies[side];
    const army* target;
    long bestHex = INVALID_HEX_INDEX;
    long value;
    long our_value = current_army->get_total_combat_value(
            estimate.lowest_attack, estimate.lowest_defense);
    long targetValue;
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
//
// Evidence: SoD 3.1 /Od 0x44c520 reads the spell through the getter.
// choose_dragon_spell fits the incremental link table.
VA(0x00420f00, 0xFB)
MAC_ADDRESS(0x022e64, 0x130)
OD_ADDRESS(0x44c520, 0x135)
bool combatManager::choose_dragon_spell(
        const army* currentArmy, long& bestValue,
        type_AI_combat_parameters& estimate)
{
    long bestHex = INVALID_HEX_INDEX;
    long value;
    long hex;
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
VA(0x00421000, 0x275)
DC_ADDRESS(0x026140, 0x324)
MAC_ADDRESS(0x022f94, 0x2e4)  // anchor-callee
DC_LOC(1694, 93)
bool combatManager::choose_resurrect_action(const army* current_army, long& best_value, type_AI_combat_parameters& estimate)
{
    long i;
    const army* target;
    long hex;
    long best_target_hex = INVALID_HEX_INDEX;
    long value;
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
    case eCreaturePitFoe:
        if (choose_resurrect_action(current_army, best_value, estimate))
            return true;
        break;
    case eCreatureCaliph:
    case eCreatureOgreMage:
        if (choose_creature_spell(current_army, best_value, estimate))
            return true;
        break;
    case eCreatureFaerieDragon:
        if (choose_dragon_spell(current_army, best_value, estimate))
            return true;
        break;
    }
    return false;
}

// Keep the defenders inside while they have the ranged advantage.
// A breach only matters if the attackers can walk through it.
VA(0x004213f0, 0xF5)
DC_ADDRESS(0x0264fc, 0x102)
MAC_ADDRESS(0x0233c0, 0x160)
DC_LOC(1822, 36)
bool combatManager::should_stay_in_castle(type_AI_combat_parameters& estimate)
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
    if (estimate.get_group() != 1)
        return false;
    for (i = 0; i < sizeof(walls) / sizeof(walls[0]); i++) {
        target = walls[i];
        // Retail bug: A section number also indexes the eight targets.
        // Section 6 selects the lower tower with no blocked row. The
        // remaining four section numbers run past the target table.
        //
        // Evidence: Complete 0x42141d-0x421439 uses the same index
        // for wallLevel and the blocked row at 0x63be60 + 12 * target + 2.
        if (!wallLevel[target]
                && !HexIsBlocked(wallTargets[target].get_blocked_hex()))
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

// Retail bug: Moat losses use the attack floor for defense too.
//
// Evidence: A private mark_moats with the estimate by reference fits
// the SoD 3.1 jump table.
VA(0x00421590, 0xE1)
MAC_ADDRESS(0x0235fc, 0x128)
void combatManager::mark_moats(const army* currentArmy, long* enemyAttacks,
                           type_AI_combat_parameters& estimate)
{
    if (!bMoatOn)
        return;

    long row;
    for (row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
        long hex = moatCell[row];
        if (iDoorStatus != DOOR_UP && hex == COMBAT_HEX_GATE_MOAT)
            continue;
        long damage = g_moatDamage[combatTown->townType];
        damage = currentArmy->get_loss_combat_value(
                estimate.lowest_attack, estimate.lowest_attack, false,
                damage, estimate.kills_only);
        enemyAttacks[hex] -= damage;
    }

    if (moatIsWide) {
        for (row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
            long hex = moat2Cell[row];
            if (iDoorStatus != DOOR_UP && hex == COMBAT_HEX_OUTER_MOAT)
                continue;
            long damage = g_moatDamage[combatTown->townType];
            damage = currentArmy->get_loss_combat_value(
                    estimate.lowest_attack, estimate.lowest_attack, false,
                    damage, estimate.kills_only);
            enemyAttacks[hex] -= damage;
        }
    }
}

// Map hazards and nearby attacks before choosing a target. If the
// attackers cannot find one, scan left from the wall on the mover's
// row for a reachable spot that keeps both hexes clear of the moat.
//
// Evidence: Dreamcast reads both sides through the estimate, sets the
// limit conditionally and queries get_attack_time at each decision.
// The teleport path sets giNextAction first. The ordinary attack sets
// giNextActionExtra first.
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
    long bestHex = INVALID_HEX_INDEX;
    long best_hex_value = 0;
    long change;
    bool is_blocking_action;
    bool best_is_blocking_action = false;
    long budget = COMBAT_PATH_SEARCH_LIMIT;
    army* enemy;
    long enemy_attacks[COMBAT_GRID_CELLS];
    long marked_enemies = 0;
    bool staying_in_castle;
    long random_factor;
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
            long distance = 0;
            // Only a charge made this turn earns the jousting bonus.
            if (chooser.get_attack_time() == AI_ATTACK_THIS_TURN)
                distance = gpSearchArray->get_hex(chooser.get_best_hex())->cost;
            change += estimate.get_simple_attack_effect(*(current_army), *(enemy), false, distance);
        }

        if (chooser.get_hex_value() <= 0 || current_army->Is(creatureSummoned)
                || (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY && !IsHuman[our_group])) {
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
        // Retail bug: a wide stack's danger is the worse of its two hexes,
        // but it is compared with the rear hex alone. If only the front hex
        // is dangerous, as in a Fire Wall, the target is dropped whenever
        // the attack as a whole scores below zero.
        if (change < 0
                && (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY || IsHuman[our_group])
                && chooser.get_hex_value() < enemy_attacks[chooser.get_best_hex()])
            continue;

        random_factor = ::Random(AI_MIN_ACTION_PERCENT, 100);
        change = change * random_factor / 100;
        // Prefer active targets, then earlier strikes. If both attacks
        // take two turns, compare the new attack's full value with the
        // previous attack's value per turn.
        //
        //    first    100             store 100 / 2 = 50
        //    next      70 beats 50    store  70 / 2 = 35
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
        long row = combatManager::GridY(current_army->gridIndex);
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
        if (best_target == NULL) {
            if (!estimate.simulated
                    && choose_to_run(current_army, enemy_attacks, gpSearchArray))
                return true;
            return false;
        }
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
    if (in_second_phase
        || (gpGame->sSetup.difficulty < GAME_DIFFICULTY_HARD && !IsHuman[side]))
        giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
    else
        giNextAction = COMBAT_ACTION_ARMY_WAIT;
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
        for (dir = 0; dir < COMBAT_DIRECTION_WIDE_COUNT; dir++) {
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
// Evidence: Dreamcast tests the flying attribute and assigns 2 or 3
// separately. Complete also tests the attribute.
//
// Dead in retail (never read; confirmed in Complete): the combat manager
// supplies the active stack and side directly, so whichGroup is ignored.
//
// Dead in retail (never read; SoD 3.1 /Od 0x44e480, unconfirmed in Complete):
// Each path assigns an action before using it.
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

// Remember the exact stack for ValidAttack. A berserk army can strike
// an ally. If it can only approach this turn, forget the target.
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
    long stepHex = gpSearchArray->get_step_cell(1)->x;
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

// A shot or the second hit of a breath attack bypasses Fire Shield.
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
        long direction = COMBAT_DIRECTION_WIDE_COUNT;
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
        // Breath continues one hex in the same direction.
        //
        //    [attacker] -> [target] -> [behind]
        //
        // The extra hit can hurt a friend. A wide target covering both
        // hexes takes just one hit.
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
        && (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY || IsHuman[our_group]))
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
    army_array list;
    long savedAction = giNextAction;
    long savedExtra = giNextActionExtra;
    long savedGridIndex = giNextActionGridIndex;
    long savedGridIndex2 = giNextActionGridIndex2;

    find_move_order(&list);
    for (i = 0; i < list.size(); i++)
        list[i]->set_AI_expected_damage(0);
    i = simulate_actions(list, 0, our_group);
    if (checking_surrender)
        simulate_actions(list, i, 1 - our_group);

    giNextAction = savedAction;
    giNextActionExtra = savedExtra;
    giNextActionGridIndex = savedGridIndex;
    giNextActionGridIndex2 = savedGridIndex2;
}

// Clear each stack's target choices but keep damage already forecast
// for this simulation.
//
// Evidence: The older Dreamcast clear_AI_values also resets expectedDamage.
VA(0x00422b20, 0x278)
DC_ADDRESS(0x027888, 0x28e)
MAC_ADDRESS(0x025100, 0x2d4)  // anchor-caller(choose_shooter_action/choose_melee_action) + anchor-callee(SeedCombatPosition)
DC_LOC(2608, 86)
void combatManager::find_AI_targets(long our_group, const army* current_army,
                                    bool melee_only,
                                    const type_AI_combat_parameters& data,
                                    searchArray* search_array)
{
    long i;
    long j;
    army* ours;
    long enemy_group = 1 - our_group;
    army* theirs;
    long effect;
    bool shooter;
    long time;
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

VA(0x00422da0, 0x1AD)
DC_ADDRESS(0x027b18, 0x15c)
MAC_ADDRESS(0x0253d4, 0x170)
DC_LOC(2699, 21)
bool combatManager::DoSpellAI()
{
    giNextAction = COMBAT_ACTION_NONE;
    if (bSpellsCast[currControl] || InPlacementPhase
        || get_current_army()->Is(creatureSiegeWeapon))
        return false;
    if (iPlayer[currControl] >= 0 && gpGame->IsHuman(iPlayer[currControl])) {
        const bool autoCast = (autoCombatOn || gbGoSolo) && gConfig.AutoSpells;
        if (!autoCast && !IsQuickCombat())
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
