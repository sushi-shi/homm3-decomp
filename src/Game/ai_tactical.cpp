#include "va.h"
#include "includes.h"

#include <math.h>
#include <string.h>

#include "ai_tactical.h"

#include "csprite.h"
#include "findpath.h"
#include "difficulty.h"
#include "game.h"
#include "misc.h"
#include "sample.h"
#include "spells.h"
#include "terrain.h"

// AI_value_of_morale and AI_value_of_luck weigh one point of morale or
// luck as these fractions of an army's value. The bad morale weight is
// -1/12 to four places, the chance per point that a stack loses its
// turn (CheckApplyBadMorale). The good weights are not the 1/24 chance
// per point of an extra move or of double damage.
//
// Evidence: The four weights precede time_ratios in .rdata.
// AI_value_of_luck at 0x435960 widens two floats before the call,
// while AI_value_of_morale reads doubles.
DATA(0x0063b780) const double g_aiGoodMoraleValue = 0.0173;
DATA(0x0063b788) const double g_aiBadMoraleValue = -0.0833;
DATA(0x0063b790) const float g_aiGoodLuckValue = 0.0173f;
DATA(0x0063b794) const float g_aiBadLuckValue = -0.0122f;

// Magic Plains grant expert mastery in all schools. Four other terrains
// boost just their matching school.
//
// Evidence: Mac 0x03ca2c and Chinese SoD 0x46dd80 retain the ordinary
// external helper. Its inferred signature fits jump position 3496.
MAC_ADDRESS(0x03ca2c, 0xd8)
bool special_terrain_boosts_school(SpellID spell, TSpecialTerrainType terrain)
{
    switch (terrain) {
    case MAGIC_TERRAIN_MAGIC_PLAINS:
        return true;
    case MAGIC_TERRAIN_LUCID_POOLS:
        return (akSpellTraits[spell].m_school & eSchoolWater) != 0;
    case MAGIC_TERRAIN_FIERY_FIELDS:
        return (akSpellTraits[spell].m_school & eSchoolFire) != 0;
    case MAGIC_TERRAIN_ROCKLANDS:
        return (akSpellTraits[spell].m_school & eSchoolEarth) != 0;
    case MAGIC_TERRAIN_MAGIC_CLOUDS:
        return (akSpellTraits[spell].m_school & eSchoolAir) != 0;
    }
    return false;
}

// Retail bug: A gain from negative luck or morale always uses the
// crossing-zero formula. For example, a rise from -2 to -1 counts two
// points of recovery and subtracts a point of positive luck or morale.
//
// Evidence: Complete 0x435850 compares the positive change with the
// negative value itself. The loss branch negates change first.
VA(0x00435850, 0x102)
DC_ADDRESS(0x03c29c, 0x2be)
MAC_ADDRESS(0x03cb04, 0x1a0)
DC_LOC(34, 37)
static double value_of_luck_and_morale(long value, long change, double good_value_multiplier, double bad_value_multiplier)
{
    if (change > 0) {
        if (value >= MORALE_LUCK_LIMIT)
            return 0.0;
        if (value + change > MORALE_LUCK_LIMIT)
            change = MORALE_LUCK_LIMIT - value;
        if (value >= 0)
            return change * good_value_multiplier;
        if (change <= value)
            return -bad_value_multiplier * change;
        return value * bad_value_multiplier
               + (change + value) * good_value_multiplier;
    }
    if (value <= -MORALE_LUCK_LIMIT)
        return 0.0;
    if (value + change < -MORALE_LUCK_LIMIT)
        change = -MORALE_LUCK_LIMIT - value;
    if (value <= 0)
        return -bad_value_multiplier * change;
    if (-change <= value)
        return change * good_value_multiplier;
    return -good_value_multiplier * value
           - (change + value) * bad_value_multiplier;
}

VA(0x00435830, 0x1E)
DC_ADDRESS(0x03c55c, 0x22)
MAC_ADDRESS(0x03cca4, 0x28)
OD_ADDRESS(0x46de90, 0x3a)
DC_LOC(83, 3)
double AI_value_of_morale(long morale, long change)
{
    return value_of_luck_and_morale(morale, change, g_aiGoodMoraleValue,
                                g_aiBadMoraleValue);
}

VA(0x00435960, 0x1E)
DC_ADDRESS(0x03c580, 0x88)
MAC_ADDRESS(0x03cccc, 0x28)
OD_ADDRESS(0x46dff0, 0x38)
DC_LOC(97, 3)
double AI_value_of_luck(long luck, long change)
{
    return value_of_luck_and_morale(luck, change, g_aiGoodLuckValue,
                                g_aiBadLuckValue);
}

// Evidence: Dreamcast 0x42aa8 copies the deque and four pointer vectors.
// Complete's implicit copy also retains the resource handles.
VA_COMPGEN(0x00437a00, 0x6FA, IMPLICIT_COPY_CTOR, army)

// Count each extra target once, including a wide stack that touches
// the attacker in two places. Secondary hits always count partial damage.
VA(0x00436620, 0x13A)
DC_ADDRESS(0x03c608, 0xfe)
MAC_ADDRESS(0x03ccf4, 0x184)
DC_LOC(109, 37)
static long get_multi_head_bonus(long our_group, const army* our_army, long our_hex, long troop_count, const army* enemy, long enemy_hex, const type_AI_combat_parameters& estimate)
{
    long i;
    long already_checked = 1 << enemy->index;
    long valid_directions = our_army->get_multi_head_directions(our_hex, enemy, enemy_hex);
    army* target;
    long hex;
    long value = 0;
    long damage;
    for (i = 0; i < COMBAT_DIRECTION_WIDE_COUNT; i++) {
        if (((1 << i) & valid_directions) == 0)
            continue;
        hex = our_army->get_adjacent_hex(our_hex, i);
        if (!gpCombatManager->ValidHex(hex))
            continue;
        target = gpCombatManager->cell[hex].get_army();
        if (target == NULL || target->group == our_group
            || (already_checked & (1 << target->index)))
            continue;
        damage = our_army->get_average_damage(*target, false, troop_count, true, 0);
        if (estimate.simulated)
            damage = min(damage, target->get_total_hit_points(true));
        value += target->get_loss_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense, false, damage, false);
        already_checked |= 1 << target->index;
    }
    return value;
}

VA(0x00436760, 0xDF)
DC_ADDRESS(0x03c708, 0x108)
MAC_ADDRESS(0x03ce78, 0x160)
DC_LOC(155, 33)
static long get_breath_bonus(long our_group, const army* our_army, long our_hex, long troop_count, const army* enemy, long enemy_hex, const type_AI_combat_parameters& estimate)
{
    // Follow the line of attack one hex past contact.
    //
    //     attacker --> enemy --> second hit
    //        A           E           *       friend or foe
    //        A           E           E       same wide stack, no extra hit
    long direction = our_army->get_attack_direction(our_hex, enemy, enemy_hex);
    long hex = our_army->get_adjacent_hex(our_hex, direction);
    hex = our_army->GetAdjacentCellIndex(hex, direction);
    if (!gpCombatManager->ValidHex(hex))
        return 0;
    army* target = gpCombatManager->cell[hex].get_army();
    if (target == NULL || target == enemy)
        return 0;
    long damage = our_army->get_average_damage(*target, false, troop_count, true, 0);
    if (estimate.simulated)
        damage = min(damage, target->get_total_hit_points(true));
    long value = target->get_loss_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense, false, damage,
                                               estimate.kills_only);
    if (target->group == our_group)
        return -value;
    return value;
}

VA(0x00435980, 0x2A)
DC_ADDRESS(0x03c810, 0x44)
MAC_ADDRESS(0x03cfd8, 0x44)
DC_LOC(200, 4)
long AI_get_attack_damage(const army& current_army, long our_hits, const army& enemy, bool ranged, long distance)
{
    long troops = (our_hits + current_army.sMonInfo.hitPoints - 1)
                  / current_army.sMonInfo.hitPoints;
    return current_army.get_average_damage(enemy, ranged, troops, true, distance);
}

DC_ADDRESS(0x03c854, 0x88)
MAC_ADDRESS(0x03d01c, 0xc0)
DC_LOC(215, 24)
void type_AI_combat_parameters::simulate_single_attack(const army& current_army, long& our_hits, const army& enemy, long& enemy_hits, bool ranged, long distance) const
{
    long damage = AI_get_attack_damage(current_army, our_hits, enemy, ranged,
                                   distance);
    if (!ranged) {
        long fire = gpCombatManager->compute_fire_shield_damage(
            damage, &current_army, &enemy, enemy_hits);
        if (fire > 0) {
            our_hits -= fire;
            if (our_hits < 0)
                our_hits = 0;
        }
    }
    enemy_hits -= damage;
    if (enemy_hits < 0)
        enemy_hits = 0;
}

VA(0x004359b0, 0x1D5)
DC_ADDRESS(0x03c8dc, 0xd0)
MAC_ADDRESS(0x03d0dc, 0x19c)
DC_LOC(249, 31)
void type_AI_combat_parameters::simulate_attack(const army& current_army, long& our_hits, const army& enemy, long& enemy_hits, bool ranged, long distance) const
{
    if (ranged)
        ranged = current_army.can_shoot(NULL);
    simulate_single_attack(current_army, our_hits, enemy, enemy_hits, ranged, distance);
    if (our_hits == 0 || enemy_hits <= 0 || ranged)
        return;
    if (!ranged && enemy.can_retaliate(current_army)
            && (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY
                || gpCombatManager->IsHuman[our_group])) {
        simulate_single_attack(enemy, enemy_hits, current_army, our_hits, false, 0);
        if (our_hits == 0 || enemy_hits == 0)
            return;
    }
    if (!ranged && current_army.Is(creatureTwoAttacks))
        simulate_single_attack(current_army, our_hits, enemy, enemy_hits, ranged, 0);
}

VA(0x00435b90, 0xD2)
DC_ADDRESS(0x03c9ac, 0xe8)
MAC_ADDRESS(0x03d278, 0x108)
OD_ADDRESS(0x46e2f0, 0xff)
DC_LOC(290, 30)
long type_AI_combat_parameters::get_simple_attack_effect(const army& current_army, long our_total, const army& enemy, long enemy_total, bool ranged, long distance) const
{
    long value;
    long our_hits;
    long enemy_hits;

    if (ranged)
        ranged = current_army.can_shoot(NULL);
    if (simulated) {
        our_total -= current_army.get_AI_expected_damage();
        if (our_total <= 0)
            return 0;
        enemy_total -= enemy.get_AI_expected_damage();
        if (enemy_total <= 0)
            return 0;
    }
    our_hits = our_total;
    enemy_hits = enemy_total;
    simulate_attack(current_army, our_hits, enemy, enemy_hits, ranged, distance);
    value = enemy.get_loss_combat_value(lowest_attack, lowest_defense, ranged,
                                              enemy_total - enemy_hits, kills_only);
    if (our_total > our_hits)
        value -= current_army.get_loss_combat_value(lowest_attack, lowest_defense,
                                                     ranged, our_total - our_hits, false);
    return value;
}

VA(0x00435c70, 0x3D)
DC_ADDRESS(0x03ca94, 0x4e)
MAC_ADDRESS(0x03d380, 0x7c)
OD_ADDRESS(0x46e430, 0x4f)
DC_LOC(329, 6)
long type_AI_combat_parameters::get_simple_attack_effect(const army& current_army, const army& enemy, bool ranged, long distance) const
{
    long our_total = current_army.get_total_hit_points(false);
    long enemyTotal = enemy.get_total_hit_points(false);
    return get_simple_attack_effect(current_army, our_total, enemy, enemyTotal, ranged, distance);
}

VA(0x00435cb0, 0x10E)
DC_ADDRESS(0x03cae4, 0xbc)
MAC_ADDRESS(0x03d3fc, 0x1dc)
DC_LOC(342, 17)
long type_AI_combat_parameters::get_ranged_attack_value(const army& current_army, const army& enemy) const
{
    long value = get_simple_attack_effect(current_army, enemy, true, 0);
    if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY
        && !gpCombatManager->IsHuman[our_group])
        return value;
    if (enemy.IsIncapacitated())
        return value / 10;
    if (enemy.cannot_attack() || enemy.get_AI_target() == NULL
        || enemy.get_AI_target_time() > AI_TARGET_TURN_LIMIT)
        value /= AI_TARGET_TURN_LIMIT;
    else
        value /= enemy.get_AI_target_time();
    return value;
}

// Estimate an attack followed by the surviving enemy's own turn.
//
// Evidence: Dreamcast 0x03cbd8 preserves enemy_total separately from
// the two hit counts passed by reference.
VA(0x00435dc0, 0xF3)
DC_ADDRESS(0x03cba0, 0xea)
MAC_ADDRESS(0x03d5d8, 0x144)
OD_ADDRESS(0x46e5a0, 0x144)
DC_LOC(367, 19)
long type_AI_combat_parameters::get_exchange_effect(const army& current_army, const army& enemy, long distance) const
{
    bool ranged = current_army.can_shoot(NULL);
    long value;
    long our_total = current_army.get_total_hit_points(simulated);
    long enemy_total = enemy.get_total_hit_points(simulated);
    long our_hits = our_total;
    long enemy_hits = enemy_total;
    simulate_attack(current_army, our_hits, enemy, enemy_hits, ranged, distance);
    if (enemy_hits > 0)
        simulate_attack(enemy, enemy_hits, current_army, our_hits, ranged, 0);
    value = enemy.get_loss_combat_value(lowest_attack, lowest_defense, ranged,
                                         enemy_total - enemy_hits,
                                         kills_only && !simulated);
    if (our_total > our_hits)
        value -= current_army.get_loss_combat_value(lowest_attack, lowest_defense, ranged,
                                                     our_total - our_hits,
                                                     kills_only && !simulated);
    return value;
}

// Use the lowest attack and defense modifiers among living stacks as
// the common baseline for both sides. Exclude arrow towers. When badly
// outmatched, prioritize outright kills.
VA(0x00435ec0, 0x1F7)
DC_ADDRESS(0x03cc8c, 0x22c)
MAC_ADDRESS(0x03d71c, 0x290)
DC_LOC(393, 79)
type_AI_combat_parameters::type_AI_combat_parameters(const combatManager* combat, long side)
{
    // Compare the stronger side's active value with the weaker side's.
    // The more uneven the fight, the fewer rounds we plan ahead.
    //
    //     stronger / weaker   >=2.60  1.90  1.50  1.31  1.20  1.13  <1.13
    //     rounds ahead           1      2     3     4     5     6      7
    DATA(0x0063b798) static const double time_ratios[] = {
        2.6, 1.9, 1.5, 1.31, 1.2, 1.13
    };
    long group;
    long i;
    bool ranged;
    const army* ourArmy;
    long attack;
    long defense;
    bool first = true;
    long high;
    long low;
    double ratio;
    this->our_group = side;
    enemy_group = 1 - side;
    lowest_attack = 0;
    lowest_defense = 0;
    kills_only = false;
    simulated = false;
    for (group = 0; group < combatManager::NUM_SIDES; group++) {
        for (i = 0; i < combat->numArmies[group]; i++) {
            ourArmy = &combat->Armies[group][i];
            if (ourArmy->numTroops > 0
                && ourArmy->armyType != eCreatureArrowTower) {
                ranged = ourArmy->can_shoot(NULL);
                attack = ourArmy->get_attack_modifier(NULL, ranged);
                defense = ourArmy->get_defense_modifier();
                if (first || lowest_attack > attack)
                    lowest_attack = attack;
                if (first || lowest_defense > defense)
                    lowest_defense = defense;
                first = false;
            }
        }
    }
    friendly_combat_value = combat->get_total_combat_value(this->our_group, lowest_attack,
                                               lowest_defense, true);
    awake_friendly_value = combat->get_total_combat_value(this->our_group, lowest_attack,
                                                    lowest_defense, false);
    enemy_combat_value = combat->get_total_combat_value(enemy_group, lowest_attack,
                                                 lowest_defense, true);
    awake_enemy_value = combat->get_total_combat_value(enemy_group, lowest_attack,
                                                      lowest_defense, false);
    if (friendly_combat_value * 2 < enemy_combat_value
            && (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY
                || gpCombatManager->IsHuman[this->our_group]))
        kills_only = true;
    high = awake_friendly_value;
    low = awake_enemy_value;
    if (high < low) {
        high = awake_enemy_value;
        low = awake_friendly_value;
    }
    if (low * 5 <= high || high == 0) {
        rounds_left = 1;
    } else {
        ratio = static_cast<double>(high) / low;
        rounds_left = 0;
        const int ratioCount = sizeof(time_ratios) / sizeof(time_ratios[0]);
        while (rounds_left < ratioCount && ratio < time_ratios[rounds_left])
            rounds_left++;
        rounds_left++;
    }
}

VA(0x004360c0, 0xBC)
DC_ADDRESS(0x03ceb8, 0x98)
MAC_ADDRESS(0x03d9ac, 0xe4)
DC_LOC(482, 23)
type_AI_attack_hex_chooser::type_AI_attack_hex_chooser(const army* attack_army, const army* enemy_army, const long* enemy_attack_array, searchArray* search_data, const type_AI_combat_parameters& data)
    : estimate(data)
{
    attacker = attack_army;
    speed = attack_army->GetSpeed();
    enemy = enemy_army;
    enemy_attacks = enemy_attack_array;
    search_array = search_data;
    best_hex = combatManager::INVALID_HEX_INDEX;
    best_value = 0;
    best_attack_time = 0;
    long enemyHits = enemy_army->get_total_hit_points(data.simulated);
    long ourHits = attack_army->get_total_hit_points(data.simulated);
    enemyHits -= AI_get_attack_damage(*attack_army, ourHits, *enemy_army, false, 0);
    if (enemyHits < 0)
        enemyHits = 0;
    retaliation_strength = (enemyHits + enemy_army->sMonInfo.hitPoints - 1) / enemy_army->sMonInfo.hitPoints;
    our_strength = (ourHits + attack_army->sMonInfo.hitPoints - 1) / attack_army->sMonInfo.hitPoints;
}

VA(0x00436180, 0x17A)
DC_ADDRESS(0x03cf50, 0x204)
MAC_ADDRESS(0x03da90, 0x1f0)  // anchor-global
DC_LOC(511, 58)
long type_AI_attack_hex_chooser::get_hex_attack_value(long hex, long& checked)
{
    army* neighbor;
    long direction;
    long value = 0;
    long index;
    long share;
    long hits;
    double combat_value;
    if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY
        && !gpCombatManager->IsHuman[estimate.get_group()])
        return 0;
    for (direction = 0; direction < COMBAT_DIRECTION_COUNT; direction++) {
        index = gpCombatManager->gAdjacentIndex[hex].adjacent[direction];
        if (!gpCombatManager->ValidHex(index))
            continue;
        neighbor = gpCombatManager->cell[index].get_army();
        // Retail bug: the side comes from the stack whose turn it is, not
        // from the attacker. When the computer thinks through the enemy's
        // answer, friend and enemy are swapped here.
        if (!neighbor || neighbor->group == gpCombatManager->currControl)
            continue;
        if (neighbor == attacker)
            continue;
        if (checked & (1 << neighbor->index))
            continue;
        checked |= 1 << neighbor->index;
        // Retail bug: this only asks whether the shooter is free to shoot
        // now, not whether standing here would stop it. With the Bow of the
        // Sharpshooter, or when the attacker is a hypnotized stack of the
        // shooter's own side, it shoots on, but the computer still values
        // the block.
        if (!neighbor->can_shoot(attacker))
            continue;
        hits = neighbor->get_total_hit_points(estimate.simulated);
        if (hits == 0)
            continue;
        combat_value = neighbor->get_unit_combat_value(
                           estimate.lowest_attack, estimate.lowest_defense, true,
                           attacker);
        combat_value -= neighbor->get_unit_combat_value(
                           estimate.lowest_attack, estimate.lowest_defense, false, NULL);
        share = static_cast<long>(combat_value * static_cast<double>(hits)
                                       / static_cast<double>(neighbor->sMonInfo.hitPoints));
        if (share < 1)
            share = 1;
        value += share;
    }
    return value;
}

// Turn 1 is this turn, even if the attacker is already in position.
// Entering the moat adds a turn. At speed zero, 100 stands for
// an attack that would require moving.
DC_ADDRESS(0x03d154, 0x8e)
MAC_ADDRESS(0x03dc80, 0x6c)
DC_LOC(575, 16)
long type_AI_attack_hex_chooser::get_attack_time(const pathCell* cell) const
{
    if (speed == 0) {
        if (cell->cost > 0)
            return 100;
        return AI_ATTACK_THIS_TURN;
    }
    long turns = (cell->cost + speed - 1) / speed;
    // Retail bug: this also delays a stack that would arrive by Teleport.
    // Landing in quicksand or the moat does not stop its attack, and the
    // marks may be left from the search for another stack.
    if (search_array->is_moat(cell->x))
        turns++;
    if (turns < AI_ATTACK_THIS_TURN)
        turns = AI_ATTACK_THIS_TURN;
    return turns;
}

// Prefer an earlier strike, then a higher score. A wide attacker takes
// the worse threat score and counts a shooter it blocks from both hexes
// once.
// On Easy, computer sides omit extra hits and retaliation in this
// comparison. They also prefer a shorter path even for a jouster.
VA(0x00436300, 0x31C)
DC_ADDRESS(0x03d1e4, 0x25c)
MAC_ADDRESS(0x03dcec, 0x384)
DC_LOC(599, 101)
void type_AI_attack_hex_chooser::check_adjacent_hexes(long enemy_hex, long start_direction, long stop_direction)
{
    // Evidence: Dreamcast keeps the checked mask and attack time in
    // function scope. Retaliation uses the enemy's stored group.
    long hex;
    long otherHex;
    long direction;
    long checked;
    long value;
    long attack_time;
    const pathCell* cell;
    long enemy_value;
    long difference;
    for (direction = start_direction; direction < stop_direction; direction++) {
        hex = gpCombatManager->gAdjacentIndex[enemy_hex].adjacent[direction];
        if (gpCombatManager->ValidHex(hex)) {
            cell = search_array->get_hex(hex);
            if (!cell->visited || cell->flight_cost > 0)
                continue;
            attack_time = get_attack_time(cell);
            if (best_hex >= 0 && best_attack_time < attack_time)
                continue;
            checked = 0;
            value = get_hex_attack_value(hex, checked);
            if (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY
                    || gpCombatManager->IsHuman[estimate.get_group()]) {
                if (attacker->Is(creatureMultiHeaded))
                    value += get_multi_head_bonus(gpCombatManager->currControl,
                                                  attacker, hex, our_strength,
                                                  enemy, enemy->gridIndex,
                                                  estimate);
                if (attacker->Is(creatureHasExtendedAttack))
                    value += get_breath_bonus(gpCombatManager->currControl,
                                              attacker, hex, our_strength,
                                              enemy, enemy->gridIndex,
                                              estimate);
                if (enemy->can_retaliate(*attacker)) {
                    if (enemy->Is(creatureMultiHeaded))
                        value -= get_multi_head_bonus(enemy->group,
                                                      enemy,
                                                      enemy->gridIndex,
                                                      retaliation_strength,
                                                      attacker, hex, estimate);
                    if (enemy->Is(creatureHasExtendedAttack))
                        value -= get_breath_bonus(enemy->group,
                                                  enemy,
                                                  enemy->gridIndex,
                                                  retaliation_strength,
                                                  attacker, hex, estimate);
                }
            }
            enemy_value = enemy_attacks[hex];
            if (attacker->Is(creatureDoubleWide)) {
                otherHex = hex + attacker->OffsetToFront();
                value += get_hex_attack_value(otherHex, checked);
                enemy_value = min(enemy_attacks[otherHex], enemy_value);
            }
            value += enemy_value;
            if (best_hex >= 0 && attack_time == best_attack_time) {
                if (value < best_value)
                    continue;
                if (value == best_value) {
                    difference = cell->cost
                        - search_array->get_hex(best_hex)->cost;
                    if ((attacker->armyType == eCreatureCavalier
                                || attacker->armyType == eCreatureChampion)
                            && (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY
                                || gpCombatManager->IsHuman[estimate.get_group()])) {
                        if (difference <= 0)
                            continue;
                    } else {
                        if (difference >= 0)
                            continue;
                    }
                }
            }
            best_value = value;
            best_hex = hex;
            best_attack_time = attack_time;
        }
    }
}

VA(0x00436840, 0xEA)
DC_ADDRESS(0x03d440, 0xe2)
MAC_ADDRESS(0x03e070, 0x1a0)
DC_LOC(706, 34)
bool type_AI_attack_hex_chooser::find_attack_hex()
{
    best_value = 0;
    best_hex = combatManager::INVALID_HEX_INDEX;
    check_adjacent_hexes(enemy->gridIndex, COMBAT_DIRECTION_NORTHEAST,
                         COMBAT_DIRECTION_COUNT);
    if (enemy->Is(creatureDoubleWide))
        check_adjacent_hexes(enemy->get_second_grid_index(),
                             COMBAT_DIRECTION_NORTHEAST, COMBAT_DIRECTION_COUNT);
    // Right-facing attackers can reach an enemy with their front hex
    // while standing one step west of an ordinary attack position.
    //
    //        5             E   enemy
    //       4 W E          W   hex west of E
    //        3             3, 4, 5   extra rear-hex positions around W
    //
    // Mirror this search to the east for a left-facing attacker.
    if (attacker->Is(creatureDoubleWide)) {
        long hex = enemy->gridIndex;
        long offset = -attacker->OffsetToFront();
        if (enemy->Is(creatureDoubleWide)
                && offset == enemy->OffsetToFront())
            hex = enemy->get_second_grid_index();
        if (offset < 0) {
            hex = gpCombatManager->gAdjacentIndex[hex].adjacent[COMBAT_DIRECTION_WEST];
            if (gpCombatManager->ValidHex(hex))
                check_adjacent_hexes(hex, COMBAT_DIRECTION_SOUTHWEST,
                                     COMBAT_DIRECTION_COUNT);
        } else {
            hex = gpCombatManager->gAdjacentIndex[hex].adjacent[COMBAT_DIRECTION_EAST];
            if (gpCombatManager->ValidHex(hex))
                check_adjacent_hexes(hex, COMBAT_DIRECTION_NORTHEAST,
                                     COMBAT_DIRECTION_SOUTHWEST);
        }
    }
    return combatManager::ValidHex(best_hex);
}

DC_ADDRESS(0x03d524, 0x48)
MAC_ADDRESS(0x03e210, 0x1c)
DC_LOC(744, 7)
type_enchant_data::type_enchant_data(SpellID new_spell, TSkillMastery new_mastery, long new_power, long new_duration)
{
    spell = new_spell;
    mastery = new_mastery;
    power = new_power;
    duration = new_duration;
    check_resistance = true;
}

VA(0x00436930, 0x1A)
DC_ADDRESS(0x03d56c, 0x18)
MAC_ADDRESS(0x03e22c, 0x28)
OD_ADDRESS(0x46f950, 0x30)
DC_LOC(753, 2)
long type_enchant_data::get_mastery_value() const
{
    return akSpellTraits[spell].m_mastery_bonus[mastery];
}

VA(0x00436950, 0x23)
DC_ADDRESS(0x03d584, 0x2a)
MAC_ADDRESS(0x03e254, 0x58)
OD_ADDRESS(0x46f990, 0x4b)
DC_LOC(758, 6)
type_spell_choice::type_spell_choice()
    : type_enchant_data(eSpellNone, eMasteryNone, 0, 0)
{
    value = 0;
    target_hex = -1;
    second_target_hex = -1;
    cast_now = false;
}

VA(0x00436980, 0x35)
DC_ADDRESS(0x03d5b0, 0x2a)
MAC_ADDRESS(0x03e2ac, 0x48)
OD_ADDRESS(0x46f9f0, 0x55)
DC_LOC(768, 6)
type_spell_choice::type_spell_choice(SpellID new_spell, TSkillMastery new_mastery, long new_power, long new_duration)
    : type_enchant_data(new_spell, new_mastery, new_power, new_duration)
{
    value = 0;
    target_hex = -1;
    second_target_hex = -1;
    cast_now = false;
}

DC_ADDRESS(0x03d5dc, 0x28)
MAC_ADDRESS(0x03e2f4, 0x3c)
DC_LOC(779, 6)
void type_AI_spellcaster::initialize(combatManager* combat, long side)
{
    our_group = side;
    enemy_group = 1 - side;
    current_hero = combat->Heroes[side];
    enemy_hero = combat->Heroes[enemy_group];
    win_likely = false;
}

// Simulate the battle once, set targets for both sides and create an
// opposing caster to evaluate the other side's spells.
VA(0x004369c0, 0x22B)
DC_ADDRESS(0x03d604, 0xec)
MAC_ADDRESS(0x03e330, 0xec)  // anchor-callee
DC_LOC(793, 15)
type_AI_spellcaster::type_AI_spellcaster(combatManager* combat, long side,
                                         bool creature_spell)
    : estimate(combat, side)
{
    is_creature_spell = creature_spell;
    initialize(combat, side);
    combat->find_move_order(NULL);
    combat->simulate_combat(side, false);
    check_simulation();
    for (long group = 0; group < combatManager::NUM_SIDES; group++)
        gpCombatManager->find_AI_targets(group, NULL, false, estimate, NULL);
    find_enemy_attacks();
    enemy_caster = new type_AI_spellcaster(this, combat, 1 - side, creature_spell);
    owns_enemy_caster = true;
}

// The opposing caster borrows its parent and reuses the simulation.
DC_ADDRESS(0x03d6f0, 0x72)
MAC_ADDRESS(0x03e41c, 0x84)
DC_LOC(817, 9)
type_AI_spellcaster::type_AI_spellcaster(type_AI_spellcaster* parent,
                                                combatManager* combat, long side,
                                                bool creature_spell)
    : estimate(combat, side)
{
    is_creature_spell = creature_spell;
    initialize(combat, side);
    enemy_caster = parent;
    owns_enemy_caster = false;
    check_simulation();
    find_enemy_attacks();
}

VA_COMPGEN(0x00436bf0, 0x3A, SCALAR_DELETING_DTOR, type_AI_spellcaster)

VA(0x00436c30, 0x21)
DC_ADDRESS(0x03d764, 0x4a)
MAC_ADDRESS(0x03e4a0, 0x88)
OD_ADDRESS(0x46fd40, 0x5e)
DC_LOC(828, 4)
type_AI_spellcaster::~type_AI_spellcaster()
{
    if (enemy_caster && owns_enemy_caster)
        delete enemy_caster;
}

// Check whether any other active stack on our side can still act.
DC_ADDRESS(0x03d7b0, 0x86)
MAC_ADDRESS(0x03e528, 0xd8)
DC_LOC(837, 19)
bool type_AI_spellcaster::is_last_action() const
{
    const army* current = gpCombatManager->get_current_army();
    const army* other;
    for (long j = 0; j < gpCombatManager->numArmies[our_group]; j++) {
        other = &gpCombatManager->Armies[our_group][j];
        if (other->Is(creatureSiegeWeapon | creatureDead) || other->IsIncapacitated())
            continue;
        if (other->Is(creatureDone))
            continue;
        if (other != current)
            return false;
    }
    return true;
}

VA(0x00436c60, 0x1C4)
DC_ADDRESS(0x03d838, 0x132)
MAC_ADDRESS(0x03e600, 0x1d4) // MAC_ABSTRACTION_FROM(tokens1:aa0e7a89ae41,95.7265): IsIncapacitated now reads durations through get_spell_time; native Mac 0x3e738 expands spell slots 62/70/74.
DC_LOC(862, 42)
bool type_AI_spellcaster::should_attack_now(const army& enemy) const
{
    const army* ourArmy;
    const army* current;
    long j;
    if (estimate.kills_only)
        return true;
    if (is_last_action())
        return true;
    current = gpCombatManager->get_current_army();
    if (current->group == our_group && current->get_AI_target() == &enemy
        && current->get_AI_target_time() == AI_ATTACK_THIS_TURN) {
        // An ordinary melee strike can draw a counterattack before the enemy moves.
        if (!current->can_shoot(NULL) && !current->Is(creatureFreeAttack))
            return true;
    }
    if ((enemy_can_attack & (1 << enemy.index)) == 0)
        return false;
    for (j = 0; j < gpCombatManager->numArmies[our_group]; j++) {
        ourArmy = &gpCombatManager->Armies[our_group][j];
        if (ourArmy->Is(creatureDead) || ourArmy->IsIncapacitated()
            || ourArmy->armyType == eCreatureArrowTower)
            continue;
        if (ourArmy == current)
            continue;
        if (ourArmy->expected_move_order > enemy.expected_move_order)
            return false;
    }
    return true;
}

VA(0x00436e30, 0x125)
DC_ADDRESS(0x03d96c, 0x110)
MAC_ADDRESS(0x03e7d4, 0x234) // MAC_ABSTRACTION_FROM(tokens1:8acf25749253,18.4397): IsIncapacitated now reads durations through get_spell_time; native Mac 0x3e930 expands spell slots 62/70/74.
DC_LOC(912, 34)
long type_AI_spellcaster::get_damage_value(SpellID spell, long base_damage, const hero* target_hero, const army* target) const
{
    if (target->Is(creatureDead) || target->armyType == eCreatureArrowTower)
        return 0;
    long damage = gpCombatManager->ModifySpellDamage(base_damage, spell, current_hero,
                                                     target_hero, target, false);
    combatManager::TSpellCasterType creatureCast =
        combatManager::TSpellCasterType(is_creature_spell != 0);
    damage = static_cast<long>(damage
        * gpCombatManager->SpellCastWorkChance(spell, our_group, target, false, true,
                                               creatureCast));
    if (damage <= 0)
        return 0;
    long hits = target->get_total_hit_points(false);
    damage = min(hits, damage);
    damage = target->get_loss_combat_value(estimate.lowest_attack, estimate.lowest_defense,
                                           target->can_shoot(NULL), damage,
                                           estimate.kills_only);
    if (target->cannot_attack()) {
        long total = target->get_total_combat_value(estimate.lowest_attack,
                                                    estimate.lowest_defense);
        if (total > damage)
            damage = damage * 2 - total;
    }
    return damage;
}

VA(0x00436f60, 0x45)
DC_ADDRESS(0x03da7c, 0x40)
MAC_ADDRESS(0x03ea08, 0x84)
OD_ADDRESS(0x470250, 0x54)
DC_LOC(953, 4)
long type_AI_spellcaster::get_damage_spell_value(const army* enemy, type_enchant_data caster) const
{
    long base_damage = akSpellTraits[caster.spell].m_power_factor * caster.power
                       + caster.get_mastery_value();
    return get_damage_value(caster.spell, base_damage, enemy_hero, enemy);
}

DC_ADDRESS(0x03dabc, 0x6e)
MAC_ADDRESS(0x03ea8c, 0x98)
DC_LOC(965, 13)
long type_AI_spellcaster::get_group_damage_value(SpellID spell, long base_damage,
                                                        long group, hero* target_hero) const
{
    long count;
    const army* target;
    long value = 0;
    count = gpCombatManager->numArmies[group];
    while (count--) {
        target = &gpCombatManager->Armies[group][count];
        value += get_damage_value(spell, base_damage, target_hero, target);
    }
    return value;
}

VA(0x00436fb0, 0x8A)
DC_ADDRESS(0x03db2c, 0x58)
MAC_ADDRESS(0x03eb24, 0xc4)
OD_ADDRESS(0x470370, 0x6c)
DC_LOC(986, 14)
long type_AI_spellcaster::get_mass_damage_effect(long enemy_damage, long friendly_damage) const
{
    if (enemy_damage <= 0)
        return 0;
    if (friendly_damage < 0)
        friendly_damage = 0;
    if (enemy_damage <= friendly_damage)
        return 0;
    if (static_cast<float>(enemy_damage) / static_cast<float>(estimate.enemy_combat_value)
            <= static_cast<float>(friendly_damage) / static_cast<float>(estimate.friendly_combat_value))
        return 0;
    if (friendly_damage >= estimate.friendly_combat_value)
        return 0;
    return enemy_damage - friendly_damage;
}

VA(0x00437040, 0x141)
DC_ADDRESS(0x03db84, 0xca)
MAC_ADDRESS(0x03ebe8, 0x100)
DC_LOC(1008, 21)
long type_AI_spellcaster::get_area_effect_value(SpellID spell, long base_damage, TSkillMastery mastery, long hex) const
{
    army* target;
    long i;
    long friendly_damage = 0;
    long enemyDamage = 0;
    army_array targets;
    gpCombatManager->mark_area_effect(spell, hex, mastery, targets);
    for (i = targets.size(); i-- > 0; ) {
        target = targets[i];
        if (target->group == our_group)
            friendly_damage += get_damage_value(spell, base_damage, current_hero, target);
        else
            enemyDamage += get_damage_value(spell, base_damage, enemy_hero, target);
    }
    return get_mass_damage_effect(enemyDamage, friendly_damage);
}

// Try every visible column and keep the first hex with the best score.
DC_ADDRESS(0x03dc50, 0x72)
MAC_ADDRESS(0x03ece8, 0x100)
DC_LOC(1035, 18)
void type_AI_spellcaster::consider_area_effect(type_spell_choice& choice) const
{
    long hex;
    long value;
    long baseDamage = akSpellTraits[choice.spell].m_power_factor * choice.power
                       + choice.get_mastery_value();
    for (hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        if (!combatManager::InInvisibleColumn(hex)) {
            value = get_area_effect_value(choice.spell, baseDamage,
                                          choice.mastery, hex);
            if (value > choice.value) {
                choice.target_hex = hex;
                choice.value = value;
                choice.cast_now = true;
            }
        }
    }
}

// Mark each stack already struck so the chain cannot return to it.
// Halve the damage after each jump. Hits on allies count against us.
VA(0x00437190, 0x17D)
DC_ADDRESS(0x03dcc4, 0x124)
MAC_ADDRESS(0x03ede8, 0x148)
DC_LOC(1059, 29)
long type_AI_spellcaster::get_chain_lightning_value(long power, TSkillMastery mastery,
                                                    const army* target) const
{
    // Chain lightning hits four targets at basic mastery or below, five above.
    DATA(0x0063b7c8) static const int max_affected[kNumMasteries + 1] = { 4, 4, 5, 5 };
    long affected = max_affected[mastery];
    long enemyDamage = 0;
    long friendlyDamage = 0;
    long hex;
    long damage;
    gpCombatManager->ClearEffects();
    damage = power * akSpellTraits[eSpellChainLightning].m_power_factor
             + akSpellTraits[eSpellChainLightning].m_mastery_bonus[mastery];
    while (affected--) {
        if (target->group == our_group)
            friendlyDamage += get_damage_value(eSpellChainLightning, damage,
                                                current_hero, target);
        else
            enemyDamage += get_damage_value(eSpellChainLightning, damage,
                                             enemy_hero, target);
        gpCombatManager->ArmyEffected[target->group][target->index] = true;
        hex = gpCombatManager->GetNextChainLightningTarget(target, 0);
        if (!gpCombatManager->ValidHex(hex))
            break;
        target = gpCombatManager->cell[hex].get_army();
        damage = damage / 2;
    }
    return get_mass_damage_effect(enemyDamage, friendlyDamage);
}

// Dead in retail (never read; SoD 3.1 /Od 0x470810, unconfirmed in Complete):
// bestValue starts at zero. The search keeps its best score in choice.
VA(0x00437310, 0xD1)
DC_ADDRESS(0x03dde8, 0xa8)
MAC_ADDRESS(0x03ef30, 0xe8)
OD_ADDRESS(0x470810, 0x115)
DC_LOC(1094, 25)
void type_AI_spellcaster::consider_chain_lightning(type_spell_choice& choice) const
{
    long targetSide = 1 - our_group;
    long bestValue = 0;
    long value;
    army* target;
    for (long i = 0; i < gpCombatManager->numArmies[targetSide]; ++i) {
        target = &gpCombatManager->Armies[targetSide][i];
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        if (target->Is(creatureDead)
                || !gpCombatManager->ValidSpellTargetArmy(eSpellChainLightning,
                                                    our_group, target, true,
                                                    creatureCast))
            continue;
        value = get_chain_lightning_value(choice.power, choice.mastery, target);
        if (value > choice.value) {
            choice.value = value;
            choice.target_hex = target->gridIndex;
            choice.cast_now = true;
        }
    }
}

DC_ADDRESS(0x03de90, 0x98)
MAC_ADDRESS(0x03f018, 0xc0)
DC_LOC(1126, 10)
void type_AI_spellcaster::consider_mass_damage(
    type_spell_choice& choice) const
{
    long baseDamage =
        akSpellTraits[choice.spell].m_power_factor * choice.power
        + choice.get_mastery_value();
    long enemyDamage = get_group_damage_value(choice.spell, baseDamage,
                                               enemy_group, enemy_hero);
    long friendlyDamage = get_group_damage_value(choice.spell, baseDamage,
                                                  our_group, current_hero);
    choice.value = get_mass_damage_effect(enemyDamage, friendlyDamage);
    choice.cast_now = true;
}

VA(0x004373f0, 0x34)
DC_ADDRESS(0x03df28, 0x32)
MAC_ADDRESS(0x03f0d8, 0x58)
OD_ADDRESS(0x470a40, 0x43)
DC_LOC(1142, 6)
long type_AI_spellcaster::get_age_value(const army* enemy, type_enchant_data caster) const
{
    if (win_likely)
        return 0;
    return enemy->get_total_combat_value(estimate.lowest_attack,
                                         estimate.lowest_defense) / 3;
}

DC_ADDRESS(0x03df5c, 0x1c4)
MAC_ADDRESS(0x03f130, 0x148)
DC_LOC(1158, 19)
long type_AI_spellcaster::get_attack_boost_value(const army* our_army,
    const army* enemy, long old_damage, long duration, double increase) const
{
    long new_damage = static_cast<long>(old_damage * increase);
    long enemyHits = enemy->get_total_hit_points(false);
    if (new_damage > enemyHits) {
        new_damage = enemyHits;
        increase = static_cast<double>(new_damage) / old_damage;
    }
    if (new_damage <= old_damage)
        return 0;
    // Chinese SoD 3.1 applies the duration modifier to the combat value
    // first. English SoD 3.0 through 3.2 and Complete multiply by it last.
    double modifier = get_duration(duration, our_army->Is(creatureDone));
    double total = static_cast<double>(our_army->get_total_combat_value(
        estimate.lowest_attack, estimate.lowest_defense));
    return static_cast<long>((sqrt(increase) - 1.0) * total * modifier);
}

DC_ADDRESS(0x03e120, 0x5c)
MAC_ADDRESS(0x03f278, 0x9c)
DC_LOC(1186, 4)
long type_AI_spellcaster::get_attack_boost_value(const army* our_army,
    const army* enemy, long duration, double increase) const
{
    long old_damage = our_army->get_average_damage(*enemy, our_army->can_shoot(NULL),
        our_army->numTroops, true, 0);
    return get_attack_boost_value(our_army, enemy, old_damage, duration, increase);
}

VA(0x00437430, 0x198)
DC_ADDRESS(0x03e17c, 0x104)
MAC_ADDRESS(0x03f314, 0xe8)
OD_ADDRESS(0x470bf0, 0x85)
DC_LOC(1197, 14)
long type_AI_spellcaster::get_bless_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    double old_average = our_army->get_average_damage();
    double new_average = our_army->sMonInfo.damageHighBound
                     + akSpellTraits[eSpellBless].m_mastery_bonus[caster.mastery];
    double increase = new_average / old_average;
    return get_attack_boost_value(our_army, enemy, caster.duration, increase);
}

// Add the damage the surviving attackers could deal in a second strike.
// Halve that extra hit for shooters that already attack twice.
//
// Evidence: Chinese SoD 0x470d94 divides the converted sum by an integer.
// Moving the conversion changes the load order in Complete.
VA(0x004375d0, 0x224)
DC_ADDRESS(0x03e280, 0x13a)
MAC_ADDRESS(0x03f3fc, 0x174)  // anchor-vtable
DC_LOC(1218, 29)
long type_AI_spellcaster::get_frenzy_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    bool ranged;
    long oldDamage;
    long newDamage;
    long our_hits;
    long enemy_hits;
    double increase;
    long value;
    if (enemy == NULL || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    ranged = our_army->can_shoot(NULL);
    our_hits = our_army->get_total_hit_points(false);
    enemy_hits = enemy->get_total_hit_points(false);
    oldDamage = AI_get_attack_damage(*our_army, our_hits, *enemy, ranged, 0);
    estimate.simulate_attack(*our_army, our_hits, *enemy, enemy_hits, ranged, 0);
    if (our_hits == 0)
        return 0;
    newDamage = AI_get_attack_damage(*our_army, our_hits, *enemy, ranged, 0);
    if (ranged && our_army->Is(creatureTwoAttacks))
        newDamage /= 2;
    increase = (static_cast<double>(newDamage + oldDamage)) / oldDamage;
    value = get_attack_boost_value(our_army, enemy, caster.duration, increase);
    return value;
}

VA(0x00437800, 0x1F5)
DC_ADDRESS(0x03e3bc, 0xe4)
MAC_ADDRESS(0x03f570, 0x598)
OD_ADDRESS(0x470e20, 0x120)
DC_LOC(1256, 18)
long type_AI_spellcaster::get_attack_skill_value(const army* our_army, const army* enemy, long duration, long bonus) const
{
    if (win_likely)
        return 0;
    army testArmy = *our_army;
    testArmy.sMonInfo.attackSkill += bonus;
    bool ranged = our_army->can_shoot(NULL);
    double old_modifier = our_army->getEstimatedDamage(enemy, 100, ranged, 0);
    double new_modifier = testArmy.getEstimatedDamage(enemy, 100, ranged, 0);
    double increase = new_modifier / old_modifier;
    return get_attack_boost_value(our_army, enemy, duration, increase);
}

VA(0x00438100, 0x64)
DC_ADDRESS(0x03e4a0, 0x6a)
MAC_ADDRESS(0x03fc4c, 0xd0)
OD_ADDRESS(0x471920, 0x79)
DC_LOC(1281, 14)
long type_AI_spellcaster::get_blood_lust_value(const army* our_army, type_enchant_data caster) const
{
    if (our_army->can_shoot(NULL))
        return 0;
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL
            || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    long bonus = akSpellTraits[eSpellBloodLust].m_mastery_bonus[caster.mastery];
    return get_attack_skill_value(our_army, enemy, caster.duration, bonus);
}

// Dead in retail (never read; SoD 3.1 /Od 0x4719c0, unconfirmed in Complete):
// Mirth saves the stack's side without using it.
VA(0x00438170, 0x142)
DC_ADDRESS(0x03e50c, 0x14c)
MAC_ADDRESS(0x03fd1c, 0x14c)
OD_ADDRESS(0x4719c0, 0xc9)
DC_LOC(1302, 18)
long type_AI_spellcaster::get_mirth_value(const army* our_army, type_enchant_data caster) const
{
    if (our_army->Is(creatureNoMorale))
        return 0;
    long bonus = akSpellTraits[eSpellMirth].m_mastery_bonus[caster.mastery];
    long side = our_army->group;
    long morale = our_army->GetMorale(true);
    double increase = AI_value_of_morale(morale, bonus);
    if (increase == 0.0)
        return 0;
    double modifier = get_duration(caster.duration, our_army->Is(creatureDone));
    long combatValue = our_army->get_total_combat_value(estimate.lowest_attack,
                                                     estimate.lowest_defense);
    return static_cast<long>(combatValue * modifier * increase);
}

// Dead in retail (never read; SoD 3.1 /Od 0x471b20, unconfirmed in Complete):
// Sorrow saves the enemy's side without using it.
VA(0x004382c0, 0x1C6)
DC_ADDRESS(0x03e658, 0x224)
MAC_ADDRESS(0x03fe68, 0x1e8)
OD_ADDRESS(0x471b20, 0x15d)
DC_LOC(1327, 36)
long type_AI_spellcaster::get_sorrow_value(const army* enemy, type_enchant_data caster) const
{
    if (enemy->Is(creatureNoMorale))
        return 0;
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    if (win_likely)
        return 0;
    long change = akSpellTraits[eSpellSorrow].m_mastery_bonus[caster.mastery];
    long side = enemy->group;
    long morale = enemy->GetMorale(true);
    double increase = -AI_value_of_morale(morale, -change);
    if (increase == 0.0)
        return 0;
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        increase = increase * gpCombatManager->SpellCastWorkChance(eSpellSorrow, our_group, enemy,
                                                               false, true, creatureCast);
    }
    double modifier = get_duration(caster.duration, enemy->Is(creatureDone));
    long combatValue = enemy->get_total_combat_value(estimate.lowest_attack,
                                                  estimate.lowest_defense);
    return static_cast<long>(combatValue * modifier * increase);
}

// Fortune values each point below zero as a chance to restore a
// half-damage strike. Above zero it counts the chance to double a
// normal strike. Each point has weight 1/24.
//
// Dead in retail (never read; SoD 3.1 /Od 0x471ce0, unconfirmed in Complete):
// Fortune saves the stack's side without using it.
VA(0x00438490, 0x32B)
DC_ADDRESS(0x03e87c, 0x15c)
MAC_ADDRESS(0x040050, 0x1a0)
OD_ADDRESS(0x471ce0, 0x171)
DC_LOC(1370, 52)
long type_AI_spellcaster::get_fortune_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    long bonus = akSpellTraits[eSpellFortune].m_mastery_bonus[caster.mastery];
    long side = our_army->group;
    long luck = our_army->GetLuck(false);
    long average_damage = our_army->get_average_damage(*enemy, our_army->can_shoot(NULL),
                                               our_army->numTroops, false, 0);
    long strikes;
    long value = 0;
    if (luck >= MORALE_LUCK_LIMIT)
        return 0;
    if (luck + bonus <= -MORALE_LUCK_LIMIT)
        return 0;
    if (luck + bonus > MORALE_LUCK_LIMIT)
        bonus = MORALE_LUCK_LIMIT - luck;
    if (luck < 0) {
        if (luck + bonus > 0)
            strikes = -luck;
        else
            strikes = bonus;
        value = get_attack_boost_value(our_army, enemy,
            average_damage / 2, caster.duration, 2.0)
            * strikes / GOOD_MORALE_LUCK_ROLL;
    }
    if (luck + bonus > 0) {
        if (luck < 0)
            strikes = luck + bonus;
        else
            strikes = bonus;
        value += get_attack_boost_value(our_army, enemy,
            average_damage, caster.duration, 2.0)
            * strikes / GOOD_MORALE_LUCK_ROLL;
    }
    return value;
}

VA(0x004387c0, 0x14A)
DC_ADDRESS(0x03e9d8, 0x236)
MAC_ADDRESS(0x0401f0, 0x1d0)
DC_LOC(1429, 35)
long type_AI_spellcaster::get_defense_boost_value(const army* our_army, const army* enemy, long duration, double increase) const
{
    long old_damage = enemy->get_average_damage(*our_army, enemy->can_shoot(NULL),
                                            enemy->numTroops, false, 0);
    long reduced = static_cast<long>(static_cast<double>(old_damage) / increase);
    long hits = our_army->get_total_hit_points(false);
    if (old_damage > hits) {
        old_damage = hits;
        increase = static_cast<double>(old_damage) / reduced;
    }
    if (reduced >= old_damage)
        return 0;
    if (win_likely) {
        if (our_army->residualDamage + our_army->get_AI_expected_damage()
                < our_army->sMonInfo.hitPoints)
            return 0;
    }
    if ((melee_enemies[our_army->index].total_damage
                + ranged_enemies[our_army->index].total_damage) * estimate.rounds_left
            + our_army->residualDamage < our_army->sMonInfo.hitPoints)
        return 0;
    double modifier = get_duration(duration, false);
    return static_cast<long>(modifier * our_army->get_total_combat_value(estimate.lowest_attack,
        estimate.lowest_defense) * (sqrt(increase) - 1.0));
}

VA(0x00438910, 0xFB)
DC_ADDRESS(0x03ec10, 0x124)
MAC_ADDRESS(0x0403c0, 0x5a0)
OD_ADDRESS(0x4720a0, 0x139)
DC_LOC(1472, 19)
long type_AI_spellcaster::get_defense_skill_value(const army* our_army, long duration, long bonus) const
{
    const army* enemy = worst_enemies[our_army->index].enemy;
    if (!enemy)
        return 0;
    army testArmy = *our_army;
    testArmy.sMonInfo.defenseSkill += bonus;
    bool ranged = enemy->can_shoot(NULL);
    double old_modifier = enemy->getEstimatedDamage(our_army, 100, ranged, 0);
    double new_modifier = enemy->getEstimatedDamage(&testArmy, 100, ranged, 0);
    double increase = old_modifier / new_modifier;
    return get_defense_boost_value(our_army, enemy, duration, increase);
}

// The resistance check names Weakness instead of Disease, but it never
// runs. The AI only values Disease on a stack that already has it, and
// then skips the check.
//
// Evidence: Complete and Chinese SoD 0x4722db pass spell 45. Chinese
// SoD 0x4722b6 first converts the creature flag into a local caster type.
VA(0x00438a10, 0xAD)
DC_ADDRESS(0x03ed34, 0x174)
MAC_ADDRESS(0x040960, 0x174)
OD_ADDRESS(0x472230, 0xcf)
DC_LOC(1498, 18)
long type_AI_spellcaster::get_disease_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    long value = enemy->get_total_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense);
    value = static_cast<long>((value - value * 0.9) * caster.duration);
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        value = static_cast<long>(
            value
            * gpCombatManager->SpellCastWorkChance(eSpellWeakness, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return value;
}

// Dead in retail (never read; SoD 3.1 /Od 0x472340, unconfirmed in Complete):
// The defense estimate replaces the initial zero.
VA(0x00438ac0, 0x85)
DC_ADDRESS(0x03eea8, 0x7c)
MAC_ADDRESS(0x040ad4, 0xcc)
OD_ADDRESS(0x472340, 0xa3)
DC_LOC(1523, 15)
long type_AI_spellcaster::get_prayer_value(const army* our_army, type_enchant_data caster) const
{
    long bonus = akSpellTraits[eSpellPrayer].m_mastery_bonus[caster.mastery];
    long value = 0;
    const army* target = our_army->get_AI_target();
    value = get_defense_skill_value(our_army, caster.duration, bonus);
    value += get_speed_value(our_army, bonus, caster.duration);
    if (target != NULL
            && our_army->get_AI_target_time() == AI_ATTACK_THIS_TURN)
        value += get_attack_skill_value(our_army, target, caster.duration, bonus);
    return value;
}

VA(0x00438b50, 0x64)
DC_ADDRESS(0x03ef24, 0x6a)
MAC_ADDRESS(0x040ba0, 0xd0)
OD_ADDRESS(0x472410, 0x79)
DC_LOC(1545, 14)
long type_AI_spellcaster::get_precision_value(const army* our_army, type_enchant_data caster) const
{
    if (!our_army->can_shoot(NULL))
        return 0;
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL
            || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    long bonus = akSpellTraits[eSpellPrecision].m_mastery_bonus[caster.mastery];
    return get_attack_skill_value(our_army, enemy, caster.duration, bonus);
}

VA(0x00438bc0, 0x99)
DC_ADDRESS(0x03ef90, 0xf0)
MAC_ADDRESS(0x040c70, 0xd4)
OD_ADDRESS(0x4724b0, 0xc4)
DC_LOC(1566, 13)
long type_AI_spellcaster::get_air_shield_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = ranged_enemies[our_army->index].enemy;
    if (enemy == NULL)
        return 0;
    long melee = melee_enemies[our_army->index].total_damage;
    long ranged = ranged_enemies[our_army->index].total_damage;
    long shielded = ranged * akSpellTraits[eSpellAirShield].m_mastery_bonus[caster.mastery] / 100;
    double ratio = static_cast<double>(ranged + melee)
        / static_cast<double>(shielded + melee);
    return get_defense_boost_value(our_army, enemy, caster.duration, ratio);
}

VA(0x00438c60, 0x99)
DC_ADDRESS(0x03f080, 0xd6)
MAC_ADDRESS(0x040d44, 0xd4)
OD_ADDRESS(0x4725b0, 0xc1)
DC_LOC(1586, 13)
long type_AI_spellcaster::get_shield_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = melee_enemies[our_army->index].enemy;
    if (enemy == NULL)
        return 0;
    long ranged = ranged_enemies[our_army->index].total_damage;
    long melee = melee_enemies[our_army->index].total_damage;
    long shielded = melee * akSpellTraits[eSpellShield].m_mastery_bonus[caster.mastery] / 100;
    double ratio = static_cast<double>(melee + ranged)
        / static_cast<double>(shielded + ranged);
    return get_defense_boost_value(our_army, enemy, caster.duration, ratio);
}

VA(0x00438d00, 0x81)
DC_ADDRESS(0x03f158, 0xb0)
MAC_ADDRESS(0x040e18, 0xe8)
OD_ADDRESS(0x4726b0, 0xae)
DC_LOC(1606, 13)
long type_AI_spellcaster::get_slayer_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    if (!(enemy->Is(creatureKing1)
          || (enemy->Is(creatureKing2)
              && caster.mastery >= eMasteryAdvanced)
          || (enemy->Is(creatureKing3)
              && caster.mastery >= eMasteryExpert)))
        return 0;
    return get_attack_skill_value(our_army, enemy, caster.duration,
                                  akSpellTraits[eSpellSlayer]
                                      .m_mastery_bonus[caster.mastery]);
}

VA(0x00438d90, 0x25)
DC_ADDRESS(0x03f208, 0x22)
MAC_ADDRESS(0x040f00, 0x50)
OD_ADDRESS(0x472790, 0x36)
DC_LOC(1626, 3)
long type_AI_spellcaster::get_tough_skin_value(const army* our_army, type_enchant_data caster) const
{
    return get_defense_skill_value(our_army, caster.duration,
                                   akSpellTraits[eSpellToughSkin].m_mastery_bonus[caster.mastery]);
}

VA(0x00438dc0, 0x109)
DC_ADDRESS(0x03f22c, 0x1dc)
MAC_ADDRESS(0x040f50, 0x1c4)
DC_LOC(1638, 26)
long type_AI_spellcaster::get_disruptive_ray_value(const army* enemy, type_enchant_data caster) const
{
    long i;
    const army* our_army = gpCombatManager->Armies[our_group];
    long bonus;
    long value;
    combatManager::TSpellCasterType creatureCast;
    if (estimate.kills_only)
        return 0;
    for (i = 0; i < gpCombatManager->numArmies[our_group]; i++, our_army++) {
        if (our_army->get_AI_target() == enemy)
            break;
    }
    if (i == gpCombatManager->numArmies[our_group])
        return 0;
    bonus = akSpellTraits[eSpellDisruptiveRay].m_mastery_bonus[caster.mastery];
    value = enemy->get_total_combat_value(estimate.lowest_attack,
                                          estimate.lowest_defense);
    value = static_cast<long>(value - value * sqrt(1.0 - bonus * 0.05));
    if (caster.check_resistance) {
        creatureCast = combatManager::TSpellCasterType(is_creature_spell != 0);
        value = static_cast<long>(value
            * gpCombatManager->SpellCastWorkChance(eSpellDisruptiveRay, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return value;
}

VA(0x00438ed0, 0x8D)
DC_ADDRESS(0x03f408, 0x1e8)
MAC_ADDRESS(0x041114, 0x114)
OD_ADDRESS(0x4729a0, 0xab)
DC_LOC(1671, 19)
long type_AI_spellcaster::get_weakness_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    const army* target = enemy->get_AI_target();
    if (target == NULL
            || enemy->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    long change = akSpellTraits[eSpellWeakness].m_mastery_bonus[caster.mastery];
    change = min(change, enemy->sMonInfo.attackSkill);
    return get_attack_skill_value(enemy, target, caster.duration, change);
}

// Dead in retail (never read; SoD 3.1 /Od 0x472a80, unconfirmed in Complete):
// Misfortune saves the enemy's side without using it.
VA(0x00438f60, 0x199)
DC_ADDRESS(0x03f5f0, 0x200)
MAC_ADDRESS(0x041228, 0x1c0)
OD_ADDRESS(0x472a80, 0x12d)
DC_LOC(1697, 28)
long type_AI_spellcaster::get_misfortune_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    long change = akSpellTraits[eSpellMisfortune].m_mastery_bonus[caster.mastery];
    long side = enemy->group;
    long luck = enemy->GetLuck(true);
    double increase = -AI_value_of_luck(luck, -change);
    if (increase == 0.0)
        return 0;
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        increase = increase * gpCombatManager->SpellCastWorkChance(eSpellMisfortune, our_group, enemy,
                                                               false, true, creatureCast);
    }
    double modifier = get_duration(caster.duration, enemy->Is(creatureDone));
    long combatValue = enemy->get_total_combat_value(estimate.lowest_attack,
                                                  estimate.lowest_defense);
    return static_cast<long>(combatValue * modifier * increase);
}

VA(0x00439100, 0x169)
DC_ADDRESS(0x03f7f0, 0x1e0)
MAC_ADDRESS(0x0413e8, 0x1d8)
OD_ADDRESS(0x472c00, 0x12f)
DC_LOC(1732, 29)
long type_AI_spellcaster::get_blind_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (win_likely)
        return 0;
    long combat_value = enemy->get_total_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense);
    if (combat_value >= estimate.awake_enemy_value) {
        long bonus = akSpellTraits[eSpellBlind].m_mastery_bonus[caster.mastery];
        combat_value = static_cast<long>(static_cast<double>(combat_value)
                                         * (0.5 - sqrt(static_cast<double>(bonus) / 400.0)));
    } else {
        combat_value = static_cast<long>(
            combat_value * get_duration(caster.duration, enemy->Is(creatureDone)));
    }
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        combat_value = static_cast<long>(
            combat_value
            * gpCombatManager->SpellCastWorkChance(eSpellBlind, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return combat_value;
}

// Compare the two possible attack orders for the same pair of stacks.
DC_ADDRESS(0x03f9d0, 0x52)
MAC_ADDRESS(0x0415c0, 0x8c)
DC_LOC(1767, 14)
long type_AI_spellcaster::get_move_order_change_value(const army* our_army) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL)
        return 0;
    long ourValue = estimate.get_exchange_effect(*our_army, *enemy, 0);
    long enemyValue = -estimate.get_exchange_effect(*enemy, *our_army, 0);
    return ourValue - enemyValue;
}

// Slow can let one of our stacks strike first this turn. A walker may
// also have to spend extra turns approaching. Limit that delay to the
// remaining spell duration and the rounds we expect the fight to last.
VA(0x00439270, 0x28B)
DC_ADDRESS(0x03fa24, 0x1fa)
MAC_ADDRESS(0x04164c, 0x330)  // anchor-vtable
DC_LOC(1788, 89)
long type_AI_spellcaster::get_muck_and_mire_value(const army* enemy, type_enchant_data caster) const
{
    if (enemy->get_AI_target() == NULL)
        return 0;
    if (win_likely)
        return 0;
    long attack_time = enemy->get_AI_target_time();
    if (attack_time > estimate.rounds_left)
        return 0;
    long turns = caster.duration;
    if (enemy->Is(creatureDone))
        turns--;
    if (turns == 0)
        return 0;
    long combat_value = 0;
    long current_speed = enemy->GetSpeed();
    long newSpeed = current_speed * akSpellTraits[eSpellMuckAndMire].m_mastery_bonus[caster.mastery] / 100;
    if (newSpeed < 1)
        newSpeed = 1;
    if (attack_time == AI_ATTACK_THIS_TURN) {
        const army* ourArmy = &gpCombatManager->Armies[our_group][0];
        for (long i = 0; i < gpCombatManager->numArmies[our_group]; i++, ourArmy++) {
            if (ourArmy->get_AI_target() != enemy || ourArmy->cannot_attack())
                continue;
            if (ourArmy->GetSpeed() <= current_speed
                && ourArmy->GetSpeed() > newSpeed) {
                long effect = get_move_order_change_value(ourArmy);
                if (effect > combat_value)
                    combat_value = effect;
            }
        }
    }
    if (!enemy->can_shoot(NULL)) {
        long newTime = enemy->get_AI_target_time(newSpeed) - attack_time;
        if (newTime > turns)
            newTime = turns;
        if (newTime > 0) {
            long total = enemy->get_total_combat_value(estimate.lowest_attack,
                                                       estimate.lowest_defense);
            long endTime = attack_time + newTime;
            if (endTime > estimate.rounds_left + 1)
                endTime = estimate.rounds_left + 1;
            long oldValue = total * (estimate.rounds_left - attack_time + 1)
                / estimate.rounds_left;
            long newValue = total * (estimate.rounds_left - endTime + 1)
                / estimate.rounds_left;
            combat_value += oldValue - newValue;
        }
    }
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        combat_value = static_cast<long>(combat_value
            * gpCombatManager->SpellCastWorkChance(eSpellMuckAndMire, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return combat_value;
}

VA(0x00439500, 0x4C)
DC_ADDRESS(0x03fc20, 0x5e)
MAC_ADDRESS(0x04197c, 0x8c)
OD_ADDRESS(0x473150, 0x70)
DC_LOC(1884, 11)
long type_AI_spellcaster::get_poison_value(const army* enemy, type_enchant_data caster) const
{
    if (win_likely)
        return 0;
    long damage = (enemy->sMonInfo.hitPoints - enemy->residualDamage) / 2;
    damage = enemy->get_loss_combat_value(estimate.lowest_attack,
                                          estimate.lowest_defense,
                                          enemy->can_shoot(NULL), damage,
                                          estimate.kills_only);
    return damage;
}

VA(0x00439550, 0x153)
DC_ADDRESS(0x03fc80, 0x138)
MAC_ADDRESS(0x041a08, 0x16c)
DC_LOC(1902, 56)
long type_AI_spellcaster::get_speed_value(const army* our_army, long increase, long duration) const
{
    if (our_army->get_AI_target() == NULL)
        return 0;
    if (win_likely)
        return 0;
    long turns = duration;
    if (our_army->Is(creatureDone))
        turns--;
    if (turns == 0)
        return 0;
    long value = 0;
    long current_speed = our_army->GetSpeed();
    long new_speed = our_army->origSpeed + increase;
    long oldTime = our_army->get_AI_target_time();
    long newTime = our_army->get_AI_target_time(new_speed);
    if (newTime > estimate.rounds_left)
        return 0;
    if (newTime == AI_ATTACK_THIS_TURN) {
        const army* target = our_army->get_AI_target();
        if (target->GetSpeed() >= current_speed && target->GetSpeed() < new_speed) {
            value = get_move_order_change_value(our_army);
            if (value < 0)
                value = 0;
        }
    }
    if (newTime < oldTime) {
        if (oldTime > estimate.rounds_left + 1)
            oldTime = estimate.rounds_left + 1;
        long total = our_army->get_total_combat_value(estimate.lowest_attack,
                                                      estimate.lowest_defense);
        long oldValue = total * (estimate.rounds_left - oldTime + 1)
            / estimate.rounds_left;
        long newValue = total * (estimate.rounds_left - newTime + 1)
            / estimate.rounds_left;
        value += newValue - oldValue;
    }
    return value;
}

VA(0x004396b0, 0x2E)
DC_ADDRESS(0x03fdb8, 0x2c)
MAC_ADDRESS(0x041b74, 0x64)
OD_ADDRESS(0x4733d0, 0x2e)
DC_LOC(1965, 2)
long type_AI_spellcaster::get_haste_value(const army* our_army, type_enchant_data caster) const
{
    return get_speed_value(our_army, caster.get_mastery_value(),
                           caster.duration);
}

// Value the largest loss the spell could prevent. Elemental protection
// leaves 70 or 50 percent of the incoming damage. Anti-Magic leaves none.
//
// Evidence: The four SPTRAITS.TXT rows supply the remaining percentage.
// The army stores it as a multiplier for ModifySpellDamageForSpells.
VA(0x004396e0, 0x2BC)
DC_ADDRESS(0x03fde4, 0x27c)
MAC_ADDRESS(0x041bd8, 0x2d8)
DC_LOC(1975, 95)
long type_AI_spellcaster::get_protection_value(const army* our_army,
    TSpellSchool school, long level, long duration, long amount) const
{
    long i;
    long manaCost;
    long enemy_power;
    TSkillMastery enemy_mastery;
    long value;
    long loss;
    long damage;
    long damageAfterProtection;
    bool ranged;
    long total_hits;
    const TSpellTraits* traits;
    armyGroup* enemy_army_group;
    if (!gpCombatManager->can_cast_spells(enemy_group, true))
        return 0;
    if (win_likely)
        return 0;
    if (our_army->Is(creatureClone))
        return 0;
    enemy_power = gpCombatManager->iSideSpellPower[enemy_group];
    value = 0;
    ranged = our_army->can_shoot(NULL);
    total_hits = our_army->get_total_hit_points(false);
    enemy_army_group = gpCombatManager->ArmyGroups[enemy_group];
    for (i = 0; i < kNumSpells; i++) {
        traits = &akSpellTraits[i];
        if ((traits->m_school & school) == 0)
            continue;
        if ((traits->m_flags & SPELL_FLAG_DAMAGE) == 0)
            continue;
        if ((traits->m_flags & SPELL_FLAG_COMBAT) == 0)
            continue;
        if (traits->m_level > level)
            continue;
        if (!enemy_hero->SpellIsAvailable(i))
            continue;
        if (!gpCombatManager->ValidSpellTargetArmy(SpellID(i), enemy_group, our_army, true,
                                                   combatManager::eCasterHero))
            continue;
        enemy_mastery = enemy_hero->get_spell_level(SpellID(i), gpCombatManager->m_magicTerrain);
        manaCost = enemy_hero->GetManaCost(
            SpellID(i), enemy_army_group, gpCombatManager->m_magicTerrain);
        if (manaCost > enemy_hero->mana)
            continue;
        damage = akSpellTraits[i].m_mastery_bonus[enemy_mastery]
            + akSpellTraits[i].m_power_factor * enemy_power;
        // Retail bug: The enemy supplies the spell and power, but the
        // protected side's hero supplies the damage modifiers.
        //
        // Evidence: Complete 0x43984c and Chinese SoD 0x473609 pass
        // current_hero as the caster.
        damage = gpCombatManager->ModifySpellDamage(
            damage, i, current_hero, enemy_hero, our_army, false);
        if (damage == 0)
            continue;
        damageAfterProtection = damage * amount / 100;
        if (damage > total_hits)
            damage = total_hits;
        if (damageAfterProtection >= damage)
            continue;
        damage -= damageAfterProtection;
        damage = static_cast<long>(damage
            * gpCombatManager->SpellCastWorkChance(SpellID(i), enemy_group, our_army, false, true,
                                                   combatManager::eCasterHero));
        loss = our_army->get_loss_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense,
                                               ranged, damage, false);
        if (loss > value)
            value = loss;
    }
    return static_cast<long>(static_cast<double>(value)
        * get_duration(duration, our_army->Is(creatureDone)));
}

VA(0x004399a0, 0x29)
DC_ADDRESS(0x040060, 0x2a)
MAC_ADDRESS(0x041eb0, 0x58)
OD_ADDRESS(0x4737c0, 0x3a)
DC_LOC(2077, 3)
long type_AI_spellcaster::get_air_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolAir, MAX_SPELL_LEVEL, caster.duration,
        akSpellTraits[eSpellProtectionFromAir].m_mastery_bonus[caster.mastery]);
}

VA(0x004399d0, 0x29)
DC_ADDRESS(0x04008c, 0x2a)
MAC_ADDRESS(0x041f08, 0x58)
OD_ADDRESS(0x473810, 0x3a)
DC_LOC(2087, 3)
long type_AI_spellcaster::get_fire_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolFire, MAX_SPELL_LEVEL, caster.duration,
        akSpellTraits[eSpellProtectionFromFire].m_mastery_bonus[caster.mastery]);
}

VA(0x00439a00, 0x32)
DC_ADDRESS(0x0400b8, 0x3a)
MAC_ADDRESS(0x041f60, 0x6c)
OD_ADDRESS(0x473860, 0x32)
DC_LOC(2097, 3)
long type_AI_spellcaster::get_earth_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolEarth, MAX_SPELL_LEVEL, caster.duration,
        caster.get_mastery_value());
}

VA(0x00439a40, 0x32)
DC_ADDRESS(0x0400f4, 0x3a)
MAC_ADDRESS(0x041fcc, 0x6c)
OD_ADDRESS(0x4738a0, 0x32)
DC_LOC(2107, 3)
long type_AI_spellcaster::get_water_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolWater, MAX_SPELL_LEVEL, caster.duration,
        caster.get_mastery_value());
}

// Count the fraction of the remaining fight covered by the spell.
// A stack that already moved misses this turn's benefit.
DC_ADDRESS(0x040130, 0x118)
MAC_ADDRESS(0x042038, 0x94)
DC_LOC(2116, 14)
double type_AI_spellcaster::get_duration(long turns, bool moved_this_turn) const
{
    double result;
    if (turns >= estimate.rounds_left)
        result = 1.0;
    else
        result = static_cast<double>(turns) / estimate.rounds_left;
    if (moved_this_turn) {
        result -= 1.0 / estimate.rounds_left;
        if (result < 0.0)
            return 0.0;
    }
    return result;
}

VA(0x00439a80, 0x135)
DC_ADDRESS(0x040248, 0xfe)
MAC_ADDRESS(0x0420cc, 0x18c)
DC_LOC(2136, 37)
long type_AI_spellcaster::get_cancel_value(army& current_army, bool bad_spells_only) const
{
    long total = 0;
    long duration;
    type_enchant_func valueOf;
    SpellID spell;
    for (spell = eSpellFirstCombatSpell;
         spell < kNumSpellsAndCreatureEffects; spell = SpellID(spell + 1)) {
        duration = current_army.get_spell_time(spell);
        if (duration == 0)
            continue;
        if (bad_spells_only && akSpellTraits[spell].m_karma >= 0)
            continue;
        if (!bad_spells_only && spell == eSpellPoison)
            continue;
        valueOf = get_enchantment_function(spell);
        if (valueOf == NULL)
            continue;
        type_enchant_data caster(spell,
                                 current_army.get_spell_level(spell),
                                 duration, duration);
        caster.check_resistance = false;
        // Retail bug: ending Hypnotize links Unicorns and their neighbors
        // anew, but current_army is only a temporary copy. The stacks
        // beside it then point to the copy after it is gone, which can
        // crash the game.
        current_army.CancelIndividualSpell(spell);
        if ((akSpellTraits[spell].m_karma < 0)
            == (current_army.group == our_group))
            total += (enemy_caster->*valueOf)(&current_army, caster);
        else
            total -= (this->*valueOf)(&current_army, caster);
    }
    return total;
}

VA(0x00439bc0, 0x6E)
DC_ADDRESS(0x040348, 0x78)
MAC_ADDRESS(0x042258, 0x4f0)
OD_ADDRESS(0x473b60, 0x7c)
DC_LOC(2180, 4)
long type_AI_spellcaster::get_dispel_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    return get_cancel_value(current_army, false);
}

VA(0x00439c30, 0x10F)
DC_ADDRESS(0x0403c0, 0x1b0)
MAC_ADDRESS(0x042748, 0x61c)
DC_LOC(2191, 22)
long type_AI_spellcaster::get_cure_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    long value = get_cancel_value(current_army, true);
    int healed = caster.get_mastery_value()
                 + akSpellTraits[eSpellCure].m_power_factor * caster.power;
    int damage = our_army->residualDamage;
    healed = min(healed, damage);
    if (win_likely) {
        if (our_army->residualDamage + our_army->get_AI_expected_damage()
                < our_army->sMonInfo.hitPoints)
            healed = 0;
    }
    if (healed > 0)
        value += our_army->get_unit_combat_value(estimate.lowest_attack,
                                                 estimate.lowest_defense,
                                                 our_army->can_shoot(NULL), NULL)
            * healed / our_army->sMonInfo.hitPoints;
    return value;
}

VA(0x00439d40, 0x94)
DC_ADDRESS(0x040570, 0x64)
MAC_ADDRESS(0x042d64, 0x538)
OD_ADDRESS(0x473db0, 0xbb)
DC_LOC(2220, 8)
long type_AI_spellcaster::get_antimagic_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    long value = get_cancel_value(current_army, false);
    value += get_protection_value(our_army, eSchoolAll,
                                  akSpellTraits[eSpellAntiMagic].m_mastery_bonus[caster.mastery],
                                  caster.duration, 0);
    return value;
}

VA(0x00439de0, 0x94)
DC_ADDRESS(0x0405d4, 0x54)
MAC_ADDRESS(0x04329c, 0x520)
OD_ADDRESS(0x473ea0, 0x9d)
DC_LOC(2235, 7)
long type_AI_spellcaster::get_backlash_value(const army* our_army, type_enchant_data caster) const
{
    // Dead in retail (never read; SoD 3.1 /Od 0x473ece, confirmed in Complete):
    // The copy is constructed and destroyed. The estimate uses the original.
    army current_army = *our_army;
    // Retail bug: a Faerie Dragon reflects some spells by nature, so Magic
    // Mirror adds less to it. The computer counts the full chance.
    long value = get_protection_value(
        our_army, eSchoolAll, MAX_SPELL_LEVEL, caster.duration,
        100 - caster.get_mastery_value() * 2);
    return value;
}

// Count only retaliations that would otherwise be missed. A Griffin
// already has two and a Royal Griffin has no limit. Melee stacks with
// two attacks also get an extra strike in the baseline estimate.
VA(0x00439e80, 0x290)
DC_ADDRESS(0x040628, 0x1be)
MAC_ADDRESS(0x0437bc, 0x20c)
DC_LOC(2249, 58)
long type_AI_spellcaster::get_counterstroke_value(const army* our_army, type_enchant_data caster) const
{
    long mult = 1;
    long count;
    long bonus;
    const army* target;
    long ourHits;
    long combined;
    long totalDamage;
    long newDamage;
    long enemy_hits;
    double increase;
    if (our_army->armyType == eCreatureGriffin)
        mult++;
    if (our_army->armyType == eCreatureRoyalGriffin)
        return 0;
    if (win_likely)
        return 0;
    count = melee_enemies[our_army->index].count;
    bonus = akSpellTraits[eSpellCounterstroke].m_mastery_bonus[caster.mastery];
    bonus = min(count - mult, bonus);
    if (bonus <= 0)
        return 0;
    target = melee_enemies[our_army->index].enemy;
    if (target == NULL)
        return 0;
    ourHits = our_army->get_total_hit_points(false);
    ourHits -= target->get_average_damage(*our_army, false, target->numTroops, true, 0);
    if (ourHits <= 0)
        return 0;
    enemy_hits = target->get_total_hit_points(false);
    totalDamage = our_army->get_average_damage(*target, false, our_army->numTroops, true, 0);
    newDamage = AI_get_attack_damage(*our_army, ourHits, *target, false, 0);
    if (newDamage > enemy_hits)
        newDamage = enemy_hits;
    totalDamage += newDamage * mult;
    if (our_army->Is(creatureTwoAttacks) && !our_army->Is(creatureShootingArmy))
        totalDamage += newDamage;
    combined = totalDamage + newDamage * bonus;
    increase = static_cast<double>(combined) / static_cast<double>(totalDamage);
    return get_attack_boost_value(our_army, target, caster.duration, increase);
}

// An Efreet Sultan already reflects 20 percent of melee damage.
VA(0x0043a110, 0x222)
DC_ADDRESS(0x0407e8, 0x140)
MAC_ADDRESS(0x0439c8, 0x1ac)
OD_ADDRESS(0x4741b0, 0x137)
DC_LOC(2314, 39)
long type_AI_spellcaster::get_fire_shield_value(const army* our_army, type_enchant_data caster) const
{
    if (win_likely)
        return 0;
    long enemies = melee_enemies[our_army->index].count;
    long amount = caster.get_mastery_value();
    if (our_army->armyType == eCreatureEfreetSultan)
        amount -= 20;
    if (amount <= 0)
        return 0;
    const army* target = melee_enemies[our_army->index].enemy;
    if (!target || target->Is(creatureImmuneToFireSpells))
        return 0;
    long reflected = target->get_average_damage(*our_army, false,
        target->numTroops, true, 0);
    reflected = reflected * amount / 100;
    reflected = min(reflected, our_army->get_total_hit_points(false));
    long oldDamage = our_army->get_average_damage(*target, false,
        our_army->numTroops, true, 0);
    long combined = enemies * reflected + oldDamage;
    double increase = static_cast<double>(combined)
                      / static_cast<double>(oldDamage);
    return get_attack_boost_value(our_army, target, caster.duration, increase);
}

VA(0x0043a340, 0xBE)
DC_ADDRESS(0x040928, 0xde)
MAC_ADDRESS(0x043b74, 0xf0)
DC_LOC(2360, 26)
long type_AI_spellcaster::get_traitor_value(const army* enemy, const army* target) const
{
    long value = 0;
    long our_hits;
    long target_hits;
    long enemyDamage;
    long targetDamage;
    bool ranged = enemy->can_shoot(NULL);
    if (target->group == our_group)
        return 0;
    our_hits = enemy->get_total_hit_points(false);
    enemyDamage = our_hits;
    target_hits = target->get_total_hit_points(false);
    targetDamage = target_hits;
    estimate.simulate_attack(*enemy, our_hits, *target, target_hits, ranged, 0);
    enemyDamage -= our_hits;
    targetDamage -= target_hits;
    value = enemy->get_loss_combat_value(estimate.lowest_attack, estimate.lowest_defense,
                                         ranged, enemyDamage,
                                         estimate.kills_only);
    value += target->get_loss_combat_value(estimate.lowest_attack, estimate.lowest_defense,
                                           ranged, targetDamage,
                                           estimate.kills_only);
    return value;
}

VA(0x0043a400, 0xF8)
DC_ADDRESS(0x040a08, 0xb6)
MAC_ADDRESS(0x043c64, 0xdc)
OD_ADDRESS(0x474470, 0x115)
DC_LOC(2393, 16)
long type_AI_spellcaster::get_berserk_value(const army* enemy, type_enchant_data caster) const
{
    army_array list;
    unsigned i;
    if (win_likely)
        return 0;
    enemy->get_berserk_targets(list);
    if (list.size() == 0)
        return 0;
    long total = 0;
    for (i = 0; i < list.size(); i++)
        total += get_traitor_value(enemy, list[i]);
    return total / list.size();
}

// Choose the most valuable attack the hypnotized stack can reach
// before control expires.
VA(0x0043a500, 0x16E)
DC_ADDRESS(0x040ac0, 0xf6)
MAC_ADDRESS(0x043d40, 0x228)
DC_LOC(2416, 32)
long type_AI_spellcaster::get_hypnotize_value(const army* enemy, type_enchant_data caster) const
{
    DATA(0x00660858) static long durations[kNumMasteries + 1] = { 1, 1, 2, 3 };
    long count;
    long total;
    long value;
    const army* enemyRow;
    long turns;
    if (win_likely || enemy->cannot_attack())
        return 0;
    total = 0;
    enemyRow = gpCombatManager->Armies[enemy_group];
    // Retail bug: Hypnotize lasts as long as the hero's power allows, not
    // one to three rounds by mastery. The computer leaves out targets that
    // the stack could reach only later. Below Advanced it gives no value to
    // a stack that has already acted.
    turns = durations[caster.mastery];
    turns = min(turns, estimate.rounds_left);
    if (enemy->Is(creatureDone))
        turns--;
    if (turns == 0)
        return 0;
    gpSearchArray->SeedCombatPosition(enemy, our_group, enemy->sMonInfo.speed * turns, false);
    count = gpCombatManager->numArmies[enemy_group];
    for (; count-- > 0; enemyRow++) {
        if (enemyRow == enemy || enemyRow->Is(creatureDead))
            continue;
        if (!gpCombatManager->cell[enemyRow->gridIndex].bValidMove)
            continue;
        value = get_traitor_value(enemy, enemyRow);
        total = max(value, total);
    }
    return total;
}

VA(0x0043a670, 0x291)
DC_ADDRESS(0x040bb8, 0x210)
MAC_ADDRESS(0x043f68, 0x2cc)
DC_LOC(2455, 52)
void type_AI_spellcaster::consider_single_enchantment(type_spell_choice& choice, long group) const
{
    const army* target;
    long i;
    type_enchant_func value_func = get_enchantment_function(choice.spell);
    long value;
    const army* best = NULL;
    combatManager::TSpellCasterType creatureCast;
    for (i = 0; i < gpCombatManager->numArmies[group]; i++) {
        target = &gpCombatManager->Armies[group][i];
        if (target->cannot_attack())
            continue;
        creatureCast = combatManager::TSpellCasterType(is_creature_spell != 0);
        if (!gpCombatManager->ValidSpellTargetArmy(choice.spell, our_group, target, true,
                                             creatureCast))
            continue;
        if (target->get_spell_time(choice.spell))
            continue;
        value = (this->*value_func)(target, choice);
        if (target->get_spell_time(eSpellBacklash)
                && group != our_group && value > 0
                && choice.spell != eSpellDispel)
            value = value * (100 - target->get_backlash_chance() * 2) / 100;
        if (value > choice.value) {
            choice.value = value;
            choice.target_hex = target->gridIndex;
            best = target;
        }
    }
    if (best == NULL)
        return;
    if (group == our_group) {
        choice.cast_now = best == gpCombatManager->get_current_army()
                || is_last_action()
                || (akSpellTraits[choice.spell].m_flags & SPELL_FLAG_AI_CAST_AT_ONCE);
    } else {
        choice.cast_now = should_attack_now(*best);
    }
    if (choice.spell == eSpellTailWind)
        choice.cast_now = true;
}

// A single-target spell picks one stack. A mass spell replaces the
// choice's value with the sum for this side.
VA(0x0043a910, 0x150)
DC_ADDRESS(0x040dc8, 0xf6)
MAC_ADDRESS(0x044234, 0x1dc)
OD_ADDRESS(0x474a40, 0x172)
DC_LOC(2513, 35)
void type_AI_spellcaster::consider_enchantment(type_spell_choice& choice, long group) const
{
    if (SpellTargetsASingleArmy(choice.spell, choice.mastery)) {
        consider_single_enchantment(choice, group);
        return;
    }
    type_enchant_func value_func = get_enchantment_function(choice.spell);
    const army* target;
    long i;
    // Dead in retail (never read; SoD 3.1 /Od 0x474a40, unconfirmed in Complete):
    // The mass-spell loop never uses the saved flags.
    unsigned long flags = akSpellTraits[choice.spell].m_flags;
    long value = 0;
    for (i = 0; i < gpCombatManager->numArmies[group]; i++) {
        target = &gpCombatManager->Armies[group][i];
        if (target->cannot_attack())
            continue;
        if (target->get_spell_time(choice.spell))
            continue;
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        if (!gpCombatManager->ValidSpellTargetArmy(choice.spell, our_group, target, true,
                                             creatureCast))
            continue;
        value += (this->*value_func)(target, choice);
    }
    choice.cast_now = true;
    choice.value = value;
}

// Compare the stack's best ordinary attack with the best attack after
// Teleport. Both trials change the AI targets, so restore both sides'
// choices even if no teleport was worth taking.
VA(0x0043aa60, 0x235)
DC_ADDRESS(0x040ec0, 0x15c)
MAC_ADDRESS(0x044410, 0x218)  // anchor-callee // MAC_ABSTRACTION_FROM(tokens1:d3c7e499796f,32.4627): IsIncapacitated now reads durations through get_spell_time; native Mac 0x44568 expands spell slots 62/70/74.
DC_LOC(2553, 48)
void type_AI_spellcaster::consider_teleport(type_spell_choice& choice) const
{
    const army* ourArmy;
    long i;
    long gain;
    long old_value;
    bool moved = false;
    combatManager::TSpellCasterType creatureCast;
    ourArmy = gpCombatManager->Armies[our_group];
    i = gpCombatManager->numArmies[our_group];
    for (; i-- > 0; ++ourArmy) {
        if (ourArmy->Is(creatureDead) || ourArmy->Is(creatureDone))
            continue;
        creatureCast = combatManager::TSpellCasterType(is_creature_spell != 0);
        if (!gpCombatManager->ValidSpellTargetArmy(eSpellTeleport, our_group, ourArmy, true,
                                             creatureCast))
            continue;
        if (ourArmy->can_shoot(NULL))
            continue;
        //        teleport           melee
        //     A  ----------->  H  -------->  E
        //     |                |             |
        //   target_hex   second_target_hex   giNextActionGridIndex
        moved = true;
        old_value = gpCombatManager->choose_melee_action(ourArmy, false, false, our_group);
        gain = gpCombatManager->choose_melee_action(ourArmy, true, false, our_group);
        gain -= old_value;
        // The melee order names the enemy in giNextActionGridIndex.
        // Its attack position is in giNextActionExtra.
        if (gpCombatManager->giNextAction != COMBAT_ACTION_ARMY_MELEE_ATTACK
            || gpCombatManager->giNextActionGridIndex == ourArmy->gridIndex)
            continue;
        if (gain > choice.value) {
            choice.value = gain;
            choice.target_hex = ourArmy->gridIndex;
            choice.second_target_hex = gpCombatManager->giNextActionExtra;
            choice.cast_now =
                ourArmy == gpCombatManager->get_current_army()
                || ourArmy->IsIncapacitated()
                || is_last_action();
        }
    }
    if (moved) {
        for (i = 0; i < combatManager::NUM_SIDES; i++)
            gpCombatManager->find_AI_targets(i, NULL, false, estimate, NULL);
    }
}

// Look for a stack that can use the healing. A wide stack may be
// reachable only on its second hex. In a likely win, skip temporary
// Resurrection and allow more healing to go to waste.
VA(0x0043aca0, 0x2AE)
DC_ADDRESS(0x04101c, 0x25c)
MAC_ADDRESS(0x044628, 0x2e0)  // anchor-callee; MAC_ABSTRACTION_FROM(tokens1:4d0275565ac1,28.9402): the only change since this checkpoint is the DC-proven akSpellTraits table and field spelling (2245b30a8, 72ee10712); CW addresses the restored table declaration differently.
DC_LOC(2608, 69)
void type_AI_spellcaster::consider_resurrect(type_spell_choice& choice) const
{
    const army* ourArmy = gpCombatManager->Armies[our_group];
    long i = gpCombatManager->numArmies[our_group];
    long value;
    long hex;
    combatManager::TSpellCasterType creatureCast;
    long healingPoints;
    long healable;
    long dead;
    for (; i-- > 0; ++ourArmy) {
        creatureCast = combatManager::TSpellCasterType(is_creature_spell != 0);
        if (!gpCombatManager->ValidSpellTargetArmy(choice.spell, our_group, ourArmy, true,
                                             creatureCast))
            continue;
        hex = ourArmy->gridIndex;
        if (gpCombatManager->find_resurrection_target(
                choice.spell, our_group, hex, combatManager::eCasterHero)
                != ourArmy) {
            if (!ourArmy->Is(creatureDoubleWide))
                continue;
            hex = ourArmy->get_second_grid_index();
            if (gpCombatManager->find_resurrection_target(
                    choice.spell, our_group, hex, combatManager::eCasterHero)
                    != ourArmy)
                continue;
        }
        healingPoints = akSpellTraits[choice.spell].m_power_factor * choice.power
                        + akSpellTraits[choice.spell].m_mastery_bonus[choice.mastery];
        healable = healingPoints / ourArmy->sMonInfo.hitPoints;
        dead = ourArmy->origNumTroops - ourArmy->numTroops;
        if (healable > dead) {
            if (dead < ourArmy->origNumTroops * 3 / 4) {
                if (!win_likely)
                    continue;
            }
        }
        healable = min(healable, dead);
        if (healable < 1)
            continue;
        if (choice.spell == eSpellResurrection
                && choice.mastery < eMasteryAdvanced && win_likely)
            continue;
        value = static_cast<long>(
            ourArmy->get_unit_combat_value(estimate.lowest_attack,
                                            estimate.lowest_defense,
                                            ourArmy->can_shoot(NULL), NULL)
            * healable);
        if (estimate.awake_friendly_value > estimate.awake_enemy_value && estimate.rounds_left <= 1)
            value *= 2;
        if (value > choice.value) {
            choice.value = value;
            choice.target_hex = hex;
            choice.cast_now =
                ourArmy == gpCombatManager->get_current_army()
                || win_likely
                || is_last_action();
        }
    }
}

// For this recipient, try each living donor. Subtract the donor's full
// value from the troops that could be brought back.
VA(0x0043af50, 0x284)
DC_ADDRESS(0x041278, 0x228)
MAC_ADDRESS(0x044908, 0x274)  // anchor-callee
DC_LOC(2685, 60)
void type_AI_spellcaster::consider_sacrifice(type_spell_choice& choice, const army* healed_army, long target_hex) const
{
    army* target = gpCombatManager->Armies[our_group];
    long count = gpCombatManager->numArmies[our_group];
    long value;
    combatManager::TSpellCasterType creatureCast;
    long healingPoints;
    long resurrected;
    long missing;
    for (; count-- > 0; ++target) {
        if (target->Is(creatureDead) || target == healed_army)
            continue;
        creatureCast = combatManager::TSpellCasterType(is_creature_spell != 0);
        if (!gpCombatManager->ValidSpellTargetArmy(choice.spell, our_group, target, false,
                                             creatureCast))
            continue;
        healingPoints = (choice.power + choice.get_mastery_value()
                         + akCreatureTypeTraits[target->armyType].hitPoints)
                        * target->numTroops;
        resurrected = healingPoints / healed_army->sMonInfo.hitPoints;
        missing = healed_army->origNumTroops - healed_army->numTroops;
        if (resurrected > missing
                && missing < healed_army->origNumTroops * 3 / 4
                && !win_likely)
            continue;
        resurrected = min(resurrected, missing);
        if (resurrected < 1)
            continue;
        // Retail bug: The recovered troops are valued with the donor's
        // ability to shoot.
        //
        // Evidence: Complete 0x43b071 and Chinese SoD 0x4753be call
        // can_shoot on the donor before pricing the recipient.
        value = static_cast<long>(
            healed_army->get_unit_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense,
                                               target->can_shoot(NULL), NULL) * resurrected);
        value -= target->get_total_combat_value(estimate.lowest_attack,
                                                estimate.lowest_defense);
        if (value <= 0)
            continue;
        if (estimate.awake_friendly_value > estimate.awake_enemy_value && estimate.rounds_left <= 1)
            value *= 2;
        if (value > choice.value) {
            choice.value = value;
            choice.target_hex = target_hex;
            choice.second_target_hex = target->gridIndex;
            choice.cast_now =
                healed_army == gpCombatManager->get_current_army()
                || win_likely
                || is_last_action();
        }
    }
}

VA(0x0043b1e0, 0xF2)
DC_ADDRESS(0x0414a0, 0xb8)
MAC_ADDRESS(0x044b7c, 0x134)
DC_LOC(2751, 31)
void type_AI_spellcaster::consider_sacrifice(type_spell_choice& choice) const
{
    const army* candidateHealedArmy = gpCombatManager->Armies[our_group];
    long count = gpCombatManager->numArmies[our_group];
    long candidateTargetHex;
    combatManager::TSpellCasterType creatureCast;
    for (; count-- > 0; ++candidateHealedArmy) {
        creatureCast = combatManager::TSpellCasterType(is_creature_spell != 0);
        if (!gpCombatManager->ValidSpellTargetArmy(
                choice.spell, our_group, candidateHealedArmy, true, creatureCast))
            continue;

        candidateTargetHex = candidateHealedArmy->gridIndex;
        if (gpCombatManager->find_resurrection_target(
                choice.spell, our_group, candidateTargetHex, combatManager::eCasterHero)
                != candidateHealedArmy) {
            if (!candidateHealedArmy->Is(creatureDoubleWide))
                continue;
            candidateTargetHex = candidateHealedArmy->get_second_grid_index();
            if (gpCombatManager->find_resurrection_target(
                    choice.spell, our_group, candidateTargetHex, combatManager::eCasterHero)
                    != candidateHealedArmy)
                continue;
        }
        consider_sacrifice(choice, candidateHealedArmy, candidateTargetHex);
    }
}

VA(0x0043b2e0, 0x85)
DC_ADDRESS(0x041558, 0xcc)
MAC_ADDRESS(0x044cb0, 0xe4)
OD_ADDRESS(0x4756d0, 0xae)
DC_LOC(2788, 18)
long type_AI_spellcaster::get_clone_value(const army* our_army, type_enchant_data caster) const
{
    if (win_likely || our_army->Is(creatureDone))
        return 0;
    const army* target = our_army->get_AI_target();
    if (target == NULL
            || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    long damage = our_army->get_average_damage(*target, our_army->can_shoot(NULL),
                                               our_army->numTroops, true, 0);
    return target->get_loss_combat_value(estimate.lowest_attack,
                                         estimate.lowest_defense,
                                         target->can_shoot(NULL), damage,
                                         estimate.kills_only);
}

VA(0x0043b370, 0x18E)
DC_ADDRESS(0x041624, 0x26c)
MAC_ADDRESS(0x044d94, 0x1f8)
OD_ADDRESS(0x4757b0, 0x16d)
DC_LOC(2813, 27)
long type_AI_spellcaster::get_curse_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only || win_likely)
        return 0;
    long value = enemy->get_total_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense);
    double old_average = enemy->get_average_damage();
    double new_average = enemy->sMonInfo.damageLowBound - akSpellTraits[eSpellCurse].m_mastery_bonus[caster.mastery];
    if (new_average < 1.0)
        new_average = 1.0;
    double decrease = new_average / old_average;
    value = static_cast<long>(value - value * sqrt(decrease));
    value = static_cast<long>(value * get_duration(caster.duration, enemy->Is(creatureDone)));
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        value = static_cast<long>(
            value
            * gpCombatManager->SpellCastWorkChance(eSpellCurse, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return value;
}

VA(0x0043b500, 0x17D)
DC_ADDRESS(0x041890, 0x1e2)
MAC_ADDRESS(0x044f8c, 0x1e0)
OD_ADDRESS(0x475980, 0x142)
DC_LOC(2847, 23)
long type_AI_spellcaster::get_forgetfulness_value(const army* enemy, type_enchant_data caster) const
{
    if (!enemy->can_shoot(NULL) || enemy->Is(creatureClone))
        return 0;
    if (estimate.kills_only || win_likely)
        return 0;
    double unit_value = enemy->get_unit_combat_value(estimate.lowest_attack,
                                                     estimate.lowest_defense, true, NULL);
    unit_value -= enemy->get_unit_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense, false, NULL);
    long value = static_cast<long>(enemy->get_total_hit_points(false) * unit_value
                                   / enemy->sMonInfo.hitPoints);
    value = static_cast<long>(value * get_duration(caster.duration, enemy->Is(creatureDone)));
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        value = static_cast<long>(
            value
            * gpCombatManager->SpellCastWorkChance(eSpellForgetfulness, our_group, enemy,
                                                   false, true, creatureCast));
    }
    return value;
}

VA(0x0043b680, 0x10)
DC_ADDRESS(0x041a74, 0x8)
MAC_ADDRESS(0x04516c, 0x8)
OD_ADDRESS(0x475b20, 0x17)
DC_LOC(2876, 2)
long type_AI_spellcaster::unimplemented(const army* enemy,
                                        type_enchant_data caster) const
{
    return 0;
}

VA(0x0043b690, 0x251)
DC_ADDRESS(0x041a7c, 0x1b2)
MAC_ADDRESS(0x045174, 0x500)
OD_ADDRESS(0x475b40, 0x264)
DC_LOC(2884, 124)
type_AI_spellcaster::type_enchant_func type_AI_spellcaster::get_enchantment_function(SpellID spell) const
{
    switch (spell) {
    case eSpellAge:
        return &type_AI_spellcaster::get_age_value;
    case eSpellAirShield:
        return &type_AI_spellcaster::get_air_shield_value;
    case eSpellAntiMagic:
        return &type_AI_spellcaster::get_antimagic_value;
    case eSpellBacklash:
        return &type_AI_spellcaster::get_backlash_value;
    case eSpellBerserk:
        return &type_AI_spellcaster::get_berserk_value;
    case eSpellBless:
        return &type_AI_spellcaster::get_bless_value;
    case eSpellBlind:
    case eSpellParalyze:
        return &type_AI_spellcaster::get_blind_value;
    case eSpellBloodLust:
        return &type_AI_spellcaster::get_blood_lust_value;
    case eSpellClone:
        return &type_AI_spellcaster::get_clone_value;
    case eSpellCounterstroke:
        return &type_AI_spellcaster::get_counterstroke_value;
    case eSpellCure:
        return &type_AI_spellcaster::get_cure_value;
    case eSpellCurse:
        return &type_AI_spellcaster::get_curse_value;
    case eSpellDispel:
        return &type_AI_spellcaster::get_dispel_value;
    case eSpellDisruptiveRay:
        return &type_AI_spellcaster::get_disruptive_ray_value;
    case eSpellMagicBolt:
    case eSpellIceRay:
    case eSpellLightningBolt:
    case eSpellDecay:
    case eSpellTitansLightningBolt:
        return &type_AI_spellcaster::get_damage_spell_value;
    case eSpellDisease:
        return &type_AI_spellcaster::get_disease_value;
    case eSpellForgetfulness:
        return &type_AI_spellcaster::get_forgetfulness_value;
    case eSpellFortune:
        return &type_AI_spellcaster::get_fortune_value;
    case eSpellFireShield:
        return &type_AI_spellcaster::get_fire_shield_value;
    case eSpellFrenzy:
        return &type_AI_spellcaster::get_frenzy_value;
    case eSpellHypnotize:
        return &type_AI_spellcaster::get_hypnotize_value;
    case eSpellMirth:
        return &type_AI_spellcaster::get_mirth_value;
    case eSpellMisfortune:
        return &type_AI_spellcaster::get_misfortune_value;
    case eSpellMuckAndMire:
        return &type_AI_spellcaster::get_muck_and_mire_value;
    case eSpellPoison:
        return &type_AI_spellcaster::get_poison_value;
    case eSpellPrayer:
        return &type_AI_spellcaster::get_prayer_value;
    case eSpellPrecision:
        return &type_AI_spellcaster::get_precision_value;
    case eSpellProtectionFromAir:
        return &type_AI_spellcaster::get_air_protection_value;
    case eSpellProtectionFromEarth:
        return &type_AI_spellcaster::get_earth_protection_value;
    case eSpellProtectionFromFire:
        return &type_AI_spellcaster::get_fire_protection_value;
    case eSpellProtectionFromWater:
        return &type_AI_spellcaster::get_water_protection_value;
    case eSpellShield:
        return &type_AI_spellcaster::get_shield_value;
    case eSpellSlayer:
        return &type_AI_spellcaster::get_slayer_value;
    case eSpellSorrow:
        return &type_AI_spellcaster::get_sorrow_value;
    case eSpellTailWind:
        return &type_AI_spellcaster::get_haste_value;
    case eSpellToughSkin:
        return &type_AI_spellcaster::get_tough_skin_value;
    case eSpellWeakness:
        return &type_AI_spellcaster::get_weakness_value;
    case eSpellBind:
        return &type_AI_spellcaster::unimplemented;
    }
    return &type_AI_spellcaster::unimplemented;
}

// While every wall target has strength left, give full credit for a
// stack with no target. A shooter already targeting an enemy through
// the wall contributes one third of its value times the fraction of
// total wall strength that Earthquake can remove.
//
// Evidence: Complete 0x43ba91 and Chinese SoD 0x476028 skip full credit
// when the weakest wall has no strength. Both test shooting afterwards.
VA(0x0043b8f0, 0x224)
DC_ADDRESS(0x041c30, 0x22c)
MAC_ADDRESS(0x045674, 0x330) // MAC_ABSTRACTION_FROM(tokens1:ef626e7189f7,20.2206): IsIncapacitated now reads durations through get_spell_time; native Mac 0x45858 expands spell slots 62/70/74.
DC_LOC(3016, 72)
void type_AI_spellcaster::consider_earthquake(type_spell_choice& choice) const
{
    long weakest_wall;
    long strength;
    long total;
    long i;
    const army* enemy;
    long count;
    long value;
    const army* ourArmy;
    long damage;
    if (our_group == COMBAT_DEFENDER || win_likely)
        return;
    if (gpCombatManager->fortificationLevel == eFortificationNone)
        return;
    weakest_wall = 0x7fff;
    total = 0;
    for (i = 0; i < kNumWallTargets; i++) {
        strength = gpCombatManager->get_wall_strength(
            static_cast<TWallTargetId>(i));
        total += strength;
        weakest_wall = min(weakest_wall, strength);
    }
    if (total == 0)
        return;
    enemy = gpCombatManager->Armies[enemy_group];
    count = gpCombatManager->numArmies[enemy_group];
    for (; count-- > 0; ++enemy) {
        if (!enemy->Is(creatureDead)
            && enemy->armyType != eCreatureArrowTower
            && combatManager::InCastle(enemy->gridIndex))
            break;
    }
    if (count < 0)
        return;
    value = 0;
    ourArmy = gpCombatManager->Armies[our_group];
    damage = choice.get_mastery_value();
    damage = min(damage, total);
    count = gpCombatManager->numArmies[our_group];
    for (; count-- > 0; ++ourArmy) {
        if (ourArmy->Is(creatureDead) || ourArmy->cannot_attack())
            continue;
        enemy = ourArmy->get_AI_target();
        if (enemy == NULL) {
            if (weakest_wall > 0)
                value += ourArmy->get_total_combat_value(estimate.lowest_attack,
                                                          estimate.lowest_defense);
            continue;
        }
        if (!ourArmy->can_shoot(NULL))
            continue;
        if (gpCombatManager->ShotIsThroughWall(ourArmy, ourArmy->gridIndex,
                                               enemy->gridIndex))
            value += ourArmy->get_total_combat_value(estimate.lowest_attack,
                                                      estimate.lowest_defense)
                     * damage / (total * 3);
    }
    choice.value = value;
    choice.cast_now = true;
}

DC_ADDRESS(0x041e5c, 0x78)
MAC_ADDRESS(0x0459a4, 0xb0)
DC_LOC(3093, 16)
void type_AI_spellcaster::consider_summon(type_spell_choice& choice) const
{
    if (win_likely)
        return;
    if (!gpCombatManager->AbleToSummonElemental(choice.spell, our_group))
        return;
    long summonedCount = choice.get_mastery_value() * choice.power;
    if (estimate.kills_only) {
        choice.value = summonedCount * 1000;
    } else {
        choice.value = akCreatureTypeTraits[get_elemental_type(choice.spell)].AI_value
            * summonedCount;
    }
    choice.cast_now = true;
}

VA(0x0043bb20, 0x3FC)
DC_ADDRESS(0x041ed4, 0x1d8)
MAC_ADDRESS(0x045a54, 0x22c)
DC_LOC(3114, 70)
void type_AI_spellcaster::consider_spell(type_spell_choice& choice) const
{
    switch (choice.spell) {
    case eSpellResurrection:
    case eSpellAnimateDead:
        consider_resurrect(choice);
        return;
    case eSpellChainLightning:
        consider_chain_lightning(choice);
        return;
    case eSpellDeathRipple:
    case eSpellSacredBreath:
    case eSpellFirestorm:
        consider_mass_damage(choice);
        return;
    case eSpellDispel: {
        consider_enchantment(choice, our_group);
        if (choice.mastery == eMasteryAdvanced)
            consider_enchantment(choice, enemy_group);
        if (choice.mastery == eMasteryExpert) {
            type_spell_choice enemy_effect = choice;
            consider_enchantment(enemy_effect, enemy_group);
            choice.value += enemy_effect.value;
        }
        // Retail bug: Dispel falls through to the ordinary enchantment
        // checks below. At expert mastery the mass spell overwrites the
        // combined score, first with our side's and then the enemy's.
        //
        // Evidence: Dispel has flags 0x40041 and zero karma. Complete
        // 0x43bd49 and Chinese SoD 0x47638d retest the targeting bits.
        break;
    }
    case eSpellEarthquake:
        consider_earthquake(choice);
        return;
    case eSpellFrostRing:
    case eSpellSpontaneousCombustion:
    case eSpellFireblast:
    case eSpellMeteorShower:
        consider_area_effect(choice);
        return;
    case eSpellSacrifice:
        consider_sacrifice(choice);
        return;
    case eSpellSummonFireElemental:
    case eSpellSummonEarthElemental:
    case eSpellSummonWaterElemental:
    case eSpellSummonAirElemental:
        consider_summon(choice);
        return;
    case eSpellTeleport:
        consider_teleport(choice);
        return;
    }
    const TSpellTraits* traits = &akSpellTraits[choice.spell];
    // Retail bug: Berserk is aimed at an area and has none of the flags
    // below, so it is never considered. On the battlefield the computer
    // never casts it, although there is a function that rates it.
    if (traits->m_flags
        & (SPELL_TARGET_ALWAYS_SINGLE | SPELL_TARGET_MASS_AT_ADVANCED
           | SPELL_TARGET_MASS_AT_EXPERT)) {
        if (traits->m_karma >= 0)
            consider_enchantment(choice, our_group);
        if (traits->m_karma <= 0)
            consider_enchantment(choice, enemy_group);
    }
}

// Retail bug: Only the slot index advances. Every melee list starts
// with the first stack's target and damage estimate.
//
// Evidence: Complete 0x43bf20 and Chinese SoD 0x4764b0 keep the pointer.
VA(0x0043bf20, 0x119)
DC_ADDRESS(0x0420ac, 0xc4)
MAC_ADDRESS(0x045c80, 0x190)  // anchor-global // MAC_ABSTRACTION_FROM(tokens1:153aae567bb6,36.0000): IsIncapacitated now reads durations through get_spell_time; native Mac 0x45cc4 expands spell slots 62/70/74.
DC_LOC(3191, 24)
void type_AI_spellcaster::set_melee_enemies()
{
    const army* our_army = &gpCombatManager->Armies[our_group][0];
    const army* target;
    long i;
    memset(melee_enemies, 0, sizeof(melee_enemies));
    for (i = 0; i < gpCombatManager->numArmies[our_group]; i++) {
        if (our_army->cannot_attack() || our_army->get_spell_time(eSpellHypnotize))
            continue;
        target = our_army->get_AI_target();
        if (!target || our_army->can_shoot(NULL)
            || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
            continue;
        melee_enemies[i].enemy = target;
        melee_enemies[i].damage = target->get_average_damage(*our_army, false,
                                                             target->numTroops, false, 0);
        melee_enemies[i].total_damage = melee_enemies[i].damage;
        melee_enemies[i].count = 1;
    }
}

DC_ADDRESS(0x042170, 0xae)
MAC_ADDRESS(0x045e10, 0x84)
DC_LOC(3221, 9)
void type_AI_spellcaster::set_worst_enemies()
{
    for (long i = 0; i < gpCombatManager->numArmies[our_group]; i++) {
        worst_enemies[i] = melee_enemies[i];
        if (ranged_enemies[i].damage > worst_enemies[i].damage)
            worst_enemies[i] = ranged_enemies[i];
    }
}

DC_ADDRESS(0x042220, 0x5a)
MAC_ADDRESS(0x045e94, 0xa0)
DC_LOC(3237, 12)
void type_AI_spellcaster::add_enemy(type_AI_enemy_data& sum, const army* our_army,
                                 const army* enemy, bool ranged)
{
    long damage = enemy->get_average_damage(*our_army, ranged, enemy->numTroops, false, 0);
    sum.count++;
    sum.total_damage += damage;
    if (damage > sum.damage) {
        sum.damage = damage;
        sum.enemy = enemy;
    }
    enemy_can_attack |= 1 << enemy->index;
}

// Add enemy shooters and reachable melee attackers to each stack's
// threat estimates. Skip the melee opponent already counted, then
// keep the single most damaging attack of either kind.
VA(0x0043c040, 0x2E6)
DC_ADDRESS(0x04227c, 0x178)
MAC_ADDRESS(0x045f34, 0x244)  // anchor-global
DC_LOC(3254, 52)
void type_AI_spellcaster::find_enemy_attacks()
{
    can_be_attacked = 0;
    enemy_can_attack = 0;
    memset(worst_enemies, 0, sizeof(worst_enemies));
    memset(ranged_enemies, 0, sizeof(ranged_enemies));
    long i;
    long j;
    bool ranged;
    const army* ourArmy;
    army* enemy;
    const army* excluded;
    set_melee_enemies();
    ourArmy = &gpCombatManager->Armies[our_group][0];
    for (i = 0; i < gpCombatManager->numArmies[our_group]; i++, ourArmy++) {
        if (ourArmy->Is(creatureDead))
            continue;
        if (ourArmy->armyType == eCreatureArrowTower)
            continue;
        enemy = &gpCombatManager->Armies[enemy_group][0];
        excluded = melee_enemies[i].enemy;
        for (j = 0; j < gpCombatManager->numArmies[enemy_group]; j++, enemy++) {
            if (enemy->cannot_attack()
                || enemy->get_spell_time(eSpellHypnotize))
                continue;
            if (enemy->armyType == eCreatureArrowTower)
                continue;
            if (enemy->get_total_hit_points(true) == 0)
                continue;
            ranged = enemy->can_shoot(NULL);
            if (ranged) {
                add_enemy(ranged_enemies[i], ourArmy, enemy, true);
            } else if (enemy != excluded
                       && (enemy->get_AI_possible_targets() & (1 << i)) != 0) {
                can_be_attacked |= 1 << j;
                add_enemy(melee_enemies[i], ourArmy, enemy, false);
            }
        }
    }
    set_worst_enemies();
}

VA(0x0043c330, 0x16C)
DC_ADDRESS(0x0423f4, 0xd0)
MAC_ADDRESS(0x046178, 0xd8)
OD_ADDRESS(0x476aa0, 0xc3)
DC_LOC(3311, 17)
long type_AI_spellcaster::get_ogre_mage_value(const army* target) const
{
    if (target->get_spell_time(eSpellBloodLust))
        return 0;
    TSkillMastery mastery = eMasteryAdvanced;
    if (special_terrain_boosts_school(eSpellBloodLust,
                                      gpCombatManager->m_magicTerrain))
        mastery = eMasteryExpert;
    type_spell_choice choice(eSpellBloodLust, mastery,
                             CREATURE_ENCHANTMENT_POWER, CREATURE_ENCHANTMENT_POWER);
    if (SpellTargetsASingleArmy(eSpellBloodLust, mastery))
        return get_blood_lust_value(target, choice);
    consider_enchantment(choice, our_group);
    return choice.value;
}

VA(0x0043c4a0, 0x180)
DC_ADDRESS(0x0424c4, 0xe4)
MAC_ADDRESS(0x046250, 0x140)
DC_LOC(3335, 35)
long type_AI_spellcaster::get_caliph_value(const army* target) const
{
    long spell;
    long total = 0;
    long count = 0;
    type_enchant_func valueOf;
    TSkillMastery mastery;
    for (spell = eSpellFirstCombatSpell; spell < kNumSpells; spell++) {
        if (!is_valid_caliph_spell(SpellID(spell), target))
            continue;
        mastery = eMasteryAdvanced;
        if (special_terrain_boosts_school(SpellID(spell),
                                          gpCombatManager->m_magicTerrain))
            mastery = eMasteryExpert;
        count++;
        valueOf = get_enchantment_function(SpellID(spell));
        if (valueOf == NULL)
            continue;
        type_spell_choice choice(static_cast<SpellID>(spell), /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
                                  mastery, CREATURE_ENCHANTMENT_POWER,
                                  CREATURE_ENCHANTMENT_POWER);
        if (SpellTargetsASingleArmy(spell, mastery)) {
            total += (this->*valueOf)(target, choice);
        } else {
            consider_enchantment(choice, our_group);
            total += choice.value;
        }
    }
    if (count == 0)
        return 0;
    return total / count;
}

// Price the Faerie Dragon's chosen spell at this hex.
//
// Evidence: The name follows choose_dragon_spell and get_dragon_spell.
// With two int arguments it fits Chinese SoD 0x476d30, jump 1446.
VA(0x0043c620, 0x1DD)
MAC_ADDRESS(0x046390, 0x198)
long type_AI_spellcaster::get_dragon_value(
        int hex, int power, SpellID spell)
{
    TSkillMastery mastery = eMasteryAdvanced;
    if (special_terrain_boosts_school(spell,
                                      gpCombatManager->m_magicTerrain))
        mastery = eMasteryExpert;

    type_spell_choice choice(spell,
                              mastery, power, power);
    army* target = gpCombatManager->cell[hex].get_army();
    combatManager::TSpellCasterType creatureCast;
    long baseDamage;
    switch (spell) {
    case eSpellMagicBolt:
    case eSpellIceRay:
    case eSpellLightningBolt:
    case eSpellDecay:
        if (!target)
            return 0;
        return get_damage_spell_value(target, choice);

    case eSpellChainLightning:
        if (!target)
            return 0;
        creatureCast = combatManager::TSpellCasterType(is_creature_spell != 0);
        if (target->Is(creatureDead)
                || !gpCombatManager->ValidSpellTargetArmy(
                    eSpellChainLightning, our_group, target, true,
                    creatureCast))
            return 0;
        return get_chain_lightning_value(choice.power, choice.mastery, target);

    case eSpellFrostRing:
    case eSpellSpontaneousCombustion:
    case eSpellFireblast:
    case eSpellMeteorShower:
        baseDamage = akSpellTraits[choice.spell].m_power_factor * choice.power
                      + choice.get_mastery_value();
        return get_area_effect_value(choice.spell, baseDamage, choice.mastery,
                                     hex);
    }
    return 0;
}

// Predict a win if the simulation leaves no enemy troops other than
// siege weapons.
DC_ADDRESS(0x0425a8, 0x68)
MAC_ADDRESS(0x046528, 0xb0)
DC_LOC(3377, 15)
void type_AI_spellcaster::check_simulation()
{
    const army* enemy = gpCombatManager->Armies[enemy_group];
    long count = gpCombatManager->numArmies[enemy_group];
    for (; count-- > 0; ++enemy) {
        if (!enemy->Is(creatureDead)
                && enemy->get_total_hit_points(true) > 0
                && !enemy->Is(creatureSiegeWeapon)) {
            win_likely = false;
            return;
        }
    }
    win_likely = true;
}

// Even in a likely win, consider spells if we expect a casualty.
//
// Evidence: Complete adds the arrow tower exception to the Dreamcast test.
DC_ADDRESS(0x042610, 0xa0)
MAC_ADDRESS(0x0465d8, 0x8c)
DC_LOC(3398, 16)
bool type_AI_spellcaster::spells_not_required() const
{
    if (!win_likely)
        return false;
    const army* ourArmy = gpCombatManager->Armies[our_group];
    long count = gpCombatManager->numArmies[our_group];
    for (; count-- > 0; ++ourArmy) {
        if (!ourArmy->Is(creatureDead)
                && ourArmy->armyType != eCreatureArrowTower) {
            if (ourArmy->residualDamage + ourArmy->get_AI_expected_damage()
                    >= ourArmy->sMonInfo.hitPoints)
                return false;
        }
    }
    return true;
}

// Cursed Ground allows only first-level spells. A Recanter's Cloak on
// either side rules out spells above level two. A retreating hero
// considers only damage spells.
VA(0x0043c800, 0x308)
DC_ADDRESS(0x0426b0, 0x2e4)
MAC_ADDRESS(0x046664, 0x350)
DC_LOC(3420, 74)
bool type_AI_spellcaster::cast_spell(bool retreating)
{
    long spell;
    long spell_cost;
    type_spell_choice best_choice;
    long spell_power = gpCombatManager->iSideSpellPower[our_group];
    long spell_duration = spell_power;
    bool resurrection_only;
    armyGroup* enemy_army_group = gpCombatManager->ArmyGroups[enemy_group];
    bool recantersCloak = false;
    TSkillMastery mastery;
    if (current_hero->IsWieldingArtifact(eArtifactRecantersCloak))
        recantersCloak = true;
    if (enemy_hero) {
        if (enemy_hero->IsWieldingArtifact(eArtifactRecantersCloak))
            recantersCloak = true;
    }
    resurrection_only = spells_not_required();
    if (current_hero)
        spell_duration += current_hero->GetSpellDurationBonus();
    if (retreating)
        estimate.kills_only = true;
    for (spell = 0; spell < kNumSpells; spell++) {
        if (!current_hero->SpellIsAvailable(spell)
            || (akSpellTraits[spell].m_flags & SPELL_FLAG_COMBAT) == 0)
            continue;
        if (retreating) {
            if ((akSpellTraits[spell].m_flags & SPELL_FLAG_DAMAGE) == 0)
                continue;
        }
        if (gpCombatManager->m_magicTerrain
                == MAGIC_TERRAIN_CURSED_GROUND) {
            if (akSpellTraits[spell].m_level > MAX_SPELL_LEVEL_ON_CURSED_GROUND)
                continue;
        }
        if (recantersCloak) {
            if (akSpellTraits[spell].m_level > MAX_SPELL_LEVEL_WITH_RECANTERS_CLOAK)
                continue;
        }
        mastery = current_hero->get_spell_level(
            SpellID(spell), gpCombatManager->m_magicTerrain);
        spell_cost = current_hero->GetManaCost(SpellID(spell), enemy_army_group,
                                          gpCombatManager->m_magicTerrain);
        if (spell_cost > current_hero->mana)
            continue;
        if (resurrection_only) {
            if (spell != eSpellResurrection && spell != eSpellAnimateDead)
                continue;
        }
        type_spell_choice choice(static_cast<SpellID>(spell), /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
                                  mastery, spell_power, spell_duration);
        consider_spell(choice);
        if (choice.value <= 0)
            continue;
        if (current_hero->mana >= spell_cost * 7)
            choice.value = choice.value * 5 / 2;
        else
            choice.value = static_cast<long>(choice.value
                * sqrt(static_cast<double>(current_hero->mana / spell_cost)));
        choice.value = choice.value * Random(AI_MIN_ACTION_PERCENT, 100) / 100;
        if (choice.value > best_choice.value)
            best_choice = choice;
    }
    if (best_choice.spell != eSpellNone) {
        if (best_choice.cast_now || retreating) {
            gpCombatManager->giNextAction = COMBAT_ACTION_CAST_SPELL;
            gpCombatManager->giNextActionExtra = best_choice.spell;
            gpCombatManager->giNextActionGridIndex = best_choice.target_hex;
            // Retail bug: only a spell aimed with the mouse is tested
            // against Magic Mirror. What the computer casts, also in auto
            // combat, is never reflected, not even by Faerie Dragons.
            gpCombatManager->giNextActionGridIndex2 = best_choice.second_target_hex;
            return true;
        }
    }
    return false;
}

VA_COMPGEN(0x0043cb10, 0xC, IMPLICIT_DTOR, t_resource_ptr)

VA_COMPGEN(0x0043CB20, 0x2CF, DEQUE_PUSH_BACK, SpellID)

VA_COMPGEN(0x0043cdf0, 0x6D, DEQUE_GROWMAP, SpellID)
