#include "era.h"
#include "includes.h"

#include <math.h>
#include <string.h>

#include "ai_tactical.h"
#include "era_arcana.h"
#include "era_battle_hooks.h"
#include "era_gifts.h"

#include "csprite.h"
#include "findpath.h"
#include "difficulty.h"
#include "game.h"
#include "hdoptions.h"
#include "misc.h"
#include "sample.h"
#include "spells.h"
#include "terrain.h"

// AI_value_of_morale and AI_value_of_luck weigh one point of morale or
// luck as these fractions of an army's value. The bad morale weight is
// -1/12 to four places, the chance per point that a stack loses its
// turn (CheckApplyBadMorale). The good weights are not the 1/24 chance
// per point of an extra move or of double damage.
const double g_aiGoodMoraleValue = 0.0173;
const double g_aiBadMoraleValue = -0.0833;
const float g_aiGoodLuckValue = 0.0173f;
const float g_aiBadLuckValue = -0.0122f;

bool special_terrain_boosts_school(SpellID spell, TSpecialTerrainType terrain)
{
    const TSpellSchool schools = boostedSpellSchools(terrain);
    return schools == eSchoolAll
        || (schools != const_invalid_school && (akSpellTraits[spell].m_school & schools) != 0);
}

// Retail bug: A gain from negative luck or morale always uses the
// crossing-zero formula.
static double value_of_luck_and_morale(i32 value, i32 change, double good_value_multiplier, double bad_value_multiplier)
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

double AI_value_of_morale(i32 morale, i32 change)
{
    return value_of_luck_and_morale(morale, change, g_aiGoodMoraleValue,
                                g_aiBadMoraleValue);
}

double AI_value_of_luck(i32 luck, i32 change)
{
    // Bad luck strikes twice as often in ERA as the AI's weight assumes.
    return value_of_luck_and_morale(luck, change, g_aiGoodLuckValue,
        Era::plugins() ? 2 * g_aiBadLuckValue : g_aiBadLuckValue);
}

// Count each extra target once, including a wide stack that touches
// the attacker in two places. Secondary hits always count partial damage.
static i32 get_multi_head_bonus(ECombatSide our_group, const army* our_army, i32 our_hex, i32 troop_count, const army* enemy, i32 enemy_hex, const type_AI_combat_parameters& estimate)
{
    i32 already_checked = 1 << enemy->index;
    i32 valid_directions = our_army->get_multi_head_directions(our_hex, enemy, enemy_hex);
    army* target;
    i32 hex;
    i32 value = 0;
    i32 damage;
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST;
         direction < COMBAT_DIRECTION_WIDE_COUNT; direction = ECombatDirection(direction + 1)) {
        if (((1 << direction) & valid_directions) == 0)
            continue;
        hex = our_army->get_adjacent_hex(our_hex, direction);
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

static i32 get_breath_bonus(ECombatSide our_group, const army* our_army, i32 our_hex, i32 troop_count, const army* enemy, i32 enemy_hex, const type_AI_combat_parameters& estimate)
{
    // Follow the line of attack one hex past contact.
    //
    //     attacker --> enemy --> second hit
    //        A           E           *       friend or foe
    //        A           E           E       same wide stack, no extra hit
    const ECombatDirection direction = our_army->get_attack_direction(our_hex, enemy, enemy_hex);
    i32 hex = our_army->get_adjacent_hex(our_hex, direction);
    hex = our_army->GetAdjacentCellIndex(hex, direction);
    if (!gpCombatManager->ValidHex(hex))
        return 0;
    army* target = gpCombatManager->cell[hex].get_army();
    if (target == NULL || target == enemy)
        return 0;
    i32 damage = our_army->get_average_damage(*target, false, troop_count, true, 0);
    if (estimate.simulated)
        damage = min(damage, target->get_total_hit_points(true));
    i32 value = target->get_loss_combat_value(estimate.lowest_attack,
                                              estimate.lowest_defense, false, damage,
                                              estimate.kills_only);
    if (target->group == our_group)
        return -value;
    return value;
}

i32 AI_get_attack_damage(const army& current_army, i32 our_hits, const army& enemy, bool ranged, i32 distance)
{
    i32 troops = (our_hits + current_army.sMonInfo.hitPoints - 1)
                  / current_army.sMonInfo.hitPoints;
    return current_army.get_average_damage(enemy, ranged, troops, true, distance);
}

void type_AI_combat_parameters::simulate_single_attack(const army& current_army, i32& our_hits, const army& enemy, i32& enemy_hits, bool ranged, i32 distance) const
{
    i32 damage = AI_get_attack_damage(current_army, our_hits, enemy, ranged,
                                   distance);
    if (!ranged) {
        i32 fire = gpCombatManager->compute_fire_shield_damage(
            damage, &current_army, &enemy, enemy_hits, combatManager::EstimateDamage);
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

void type_AI_combat_parameters::simulate_attack(const army& current_army, i32& our_hits, const army& enemy, i32& enemy_hits, bool ranged, i32 distance) const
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

i32 type_AI_combat_parameters::get_simple_attack_effect(const army& current_army, i32 our_total, const army& enemy, i32 enemy_total, bool ranged, i32 distance) const
{
    i32 value;
    i32 our_hits;
    i32 enemy_hits;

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

i32 type_AI_combat_parameters::get_simple_attack_effect(const army& current_army, const army& enemy, bool ranged, i32 distance) const
{
    i32 our_total = current_army.get_total_hit_points(false);
    i32 enemyTotal = enemy.get_total_hit_points(false);
    return get_simple_attack_effect(current_army, our_total, enemy, enemyTotal, ranged, distance);
}

i32 type_AI_combat_parameters::get_ranged_attack_value(const army& current_army, const army& enemy) const
{
    i32 value = get_simple_attack_effect(current_army, enemy, true, 0);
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
i32 type_AI_combat_parameters::get_exchange_effect(const army& current_army, const army& enemy, i32 distance) const
{
    bool ranged = current_army.can_shoot(NULL);
    i32 value;
    i32 our_total = current_army.get_total_hit_points(simulated);
    i32 enemy_total = enemy.get_total_hit_points(simulated);
    i32 our_hits = our_total;
    i32 enemy_hits = enemy_total;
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
type_AI_combat_parameters::type_AI_combat_parameters(const combatManager* combat, ECombatSide side)
{
    // Compare the stronger side's active value with the weaker side's.
    // The more uneven the fight, the fewer rounds we plan ahead.
    //
    //     stronger / weaker   >=2.60  1.90  1.50  1.31  1.20  1.13  <1.13
    //     rounds ahead           1      2     3     4     5     6      7
    static const double time_ratios[] = {
        2.6, 1.9, 1.5, 1.31, 1.2, 1.13
    };
    i32 group;
    i32 i;
    bool ranged;
    const army* ourArmy;
    i32 attack;
    i32 defense;
    bool first = true;
    i32 high;
    i32 low;
    double ratio;
    this->our_group = side;
    enemy_group = opposite_combat_side(side);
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
        const i32 ratioCount = sizeof(time_ratios) / sizeof(time_ratios[0]);
        while (rounds_left < ratioCount && ratio < time_ratios[rounds_left])
            rounds_left++;
        rounds_left++;
    }
}

type_AI_attack_hex_chooser::type_AI_attack_hex_chooser(const army* attack_army, const army* enemy_army, const i32* enemy_attack_array, searchArray* search_data, const type_AI_combat_parameters& data)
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
    i32 enemyHits = enemy_army->get_total_hit_points(data.simulated);
    i32 ourHits = attack_army->get_total_hit_points(data.simulated);
    enemyHits -= AI_get_attack_damage(*attack_army, ourHits, *enemy_army, false, 0);
    if (enemyHits < 0)
        enemyHits = 0;
    retaliation_strength = (enemyHits + enemy_army->sMonInfo.hitPoints - 1) / enemy_army->sMonInfo.hitPoints;
    our_strength = (ourHits + attack_army->sMonInfo.hitPoints - 1) / attack_army->sMonInfo.hitPoints;
}

i32 type_AI_attack_hex_chooser::get_hex_attack_value(i32 hex, i32& checked)
{
    army* neighbor;
    i32 value = 0;
    i32 index;
    i32 share;
    i32 hits;
    double combat_value;
    if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY
        && !gpCombatManager->IsHuman[estimate.get_group()])
        return 0;
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST;
         direction < COMBAT_DIRECTION_COUNT; direction = ECombatDirection(direction + 1)) {
        index = gpCombatManager->gAdjacentIndex[hex][direction];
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
        share = static_cast<i32>(combat_value * static_cast<double>(hits)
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
i32 type_AI_attack_hex_chooser::get_attack_time(const pathCell* cell) const
{
    if (speed == 0) {
        if (cell->cost > 0)
            return 100;
        return AI_ATTACK_THIS_TURN;
    }
    i32 turns = (cell->cost + speed - 1) / speed;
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
// ERA knows every stack that charges, not the two cavalry kinds alone
// (0x436200). Flying stacks get no bonus from the distance there.
static bool charges(const army* attacker)
{
    return Era::plugins() && !attacker->Is(creatureFlyingArmy)
        && Era::marked(attacker, Era::TraitCharge);
}

void type_AI_attack_hex_chooser::check_adjacent_hexes(i32 enemy_hex,
                                                      ECombatDirection start_direction,
                                                      i32 stop_direction)
{
    for (ECombatDirection direction = start_direction; direction < stop_direction;
         direction = ECombatDirection(direction + 1)) {
        const i32 hex = gpCombatManager->gAdjacentIndex[enemy_hex][direction];
        if (!gpCombatManager->ValidHex(hex))
            continue;
        const pathCell* cell = search_array->get_hex(hex);
        if (!cell->visited || cell->flight_cost > 0)
            continue;
        const i32 attackTime = get_attack_time(cell);
        if (best_hex >= 0 && best_attack_time < attackTime)
            continue;

        i32 checked = 0;
        i32 value = get_hex_attack_value(hex, checked);
        if (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY
            || gpCombatManager->IsHuman[estimate.get_group()]) {
            if (attacker->Is(creatureMultiHeaded))
                value += get_multi_head_bonus(gpCombatManager->currControl,
                    attacker, hex, our_strength, enemy, enemy->gridIndex, estimate);
            if (attacker->Is(creatureHasExtendedAttack))
                value += get_breath_bonus(gpCombatManager->currControl,
                    attacker, hex, our_strength, enemy, enemy->gridIndex, estimate);
            if (enemy->can_retaliate(*attacker)) {
                if (enemy->Is(creatureMultiHeaded))
                    value -= get_multi_head_bonus(enemy->group, enemy, enemy->gridIndex,
                        retaliation_strength, attacker, hex, estimate);
                if (enemy->Is(creatureHasExtendedAttack))
                    value -= get_breath_bonus(enemy->group, enemy, enemy->gridIndex,
                        retaliation_strength, attacker, hex, estimate);
            }
        }

        i32 enemyValue = enemy_attacks[hex];
        if (attacker->Is(creatureDoubleWide)) {
            const i32 otherHex = hex + attacker->OffsetToFront();
            value += get_hex_attack_value(otherHex, checked);
            enemyValue = min(enemy_attacks[otherHex], enemyValue);
        }
        value += enemyValue;

        const bool sameTurn = best_hex >= 0 && attackTime == best_attack_time;
        if (sameTurn && value < best_value)
            continue;
        if (sameTurn && value == best_value) {
            const i32 difference = cell->cost - search_array->get_hex(best_hex)->cost;
            const bool preferLongCharge =
                (attacker->armyType == eCreatureCavalier || attacker->armyType == eCreatureChampion
                 || charges(attacker))
                && (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY
                    || gpCombatManager->IsHuman[estimate.get_group()]);
            if (preferLongCharge ? difference <= 0 : difference >= 0)
                continue;
        }

        best_value = value;
        best_hex = hex;
        best_attack_time = attackTime;
    }
}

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
        i32 hex = enemy->gridIndex;
        i32 offset = -attacker->OffsetToFront();
        if (enemy->Is(creatureDoubleWide)
                && offset == enemy->OffsetToFront())
            hex = enemy->get_second_grid_index();
        if (offset < 0) {
            hex = gpCombatManager->gAdjacentIndex[hex][COMBAT_DIRECTION_WEST];
            if (gpCombatManager->ValidHex(hex))
                check_adjacent_hexes(hex, COMBAT_DIRECTION_SOUTHWEST,
                                     COMBAT_DIRECTION_COUNT);
        } else {
            hex = gpCombatManager->gAdjacentIndex[hex][COMBAT_DIRECTION_EAST];
            if (gpCombatManager->ValidHex(hex))
                check_adjacent_hexes(hex, COMBAT_DIRECTION_NORTHEAST,
                                     COMBAT_DIRECTION_SOUTHWEST);
        }
    }
    return combatManager::ValidHex(best_hex);
}

type_enchant_data::type_enchant_data(SpellID new_spell, TSkillMastery new_mastery, i32 new_power, i32 new_duration)
{
    spell = new_spell;
    mastery = new_mastery;
    power = new_power;
    duration = new_duration;
    check_resistance = true;
}

i32 type_enchant_data::get_mastery_value() const
{
    return Era::spellEffect(spell, mastery);
}

type_spell_choice::type_spell_choice()
    : type_enchant_data(eSpellNone, eMasteryNone, 0, 0)
{
    value = 0;
    target_hex = -1;
    second_target_hex = -1;
    cast_now = false;
}

type_spell_choice::type_spell_choice(SpellID new_spell, TSkillMastery new_mastery, i32 new_power, i32 new_duration)
    : type_enchant_data(new_spell, new_mastery, new_power, new_duration)
{
    value = 0;
    target_hex = -1;
    second_target_hex = -1;
    cast_now = false;
}

void type_AI_spellcaster::initialize(combatManager* combat, ECombatSide side)
{
    our_group = side;
    enemy_group = opposite_combat_side(side);
    current_hero = combat->Heroes[side];
    enemy_hero = combat->Heroes[enemy_group];
    win_likely = false;
}

// Simulate the battle once, set targets for both sides and create an
// opposing caster to evaluate the other side's spells.
type_AI_spellcaster::type_AI_spellcaster(combatManager* combat, ECombatSide side,
                                         bool creature_spell)
    : estimate(combat, side)
{
    is_creature_spell = creature_spell;
    initialize(combat, side);
    combat->find_move_order(NULL);
    combat->simulate_combat(side, false);
    check_simulation();
    for (i32 group = 0; group < combatManager::NUM_SIDES; group++)
        gpCombatManager->find_AI_targets(ECombatSide(group), NULL, false, estimate, NULL);
    find_enemy_attacks();
    enemy_caster = new type_AI_spellcaster(this, combat, enemy_group, creature_spell);
    owns_enemy_caster = true;
}

// The opposing caster borrows its parent and reuses the simulation.
type_AI_spellcaster::type_AI_spellcaster(type_AI_spellcaster* parent,
                                                combatManager* combat, ECombatSide side,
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

type_AI_spellcaster::~type_AI_spellcaster()
{
    if (enemy_caster && owns_enemy_caster)
        delete enemy_caster;
}

// Check whether any other active stack on our side can still act.
bool type_AI_spellcaster::is_last_action() const
{
    const army* current = gpCombatManager->get_current_army();
    const army* other;
    for (i32 j = 0; j < gpCombatManager->numArmies[our_group]; j++) {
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

bool type_AI_spellcaster::should_attack_now(const army& enemy) const
{
    const army* ourArmy;
    const army* current;
    i32 j;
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

i32 type_AI_spellcaster::get_damage_value(SpellID spell, i32 base_damage, const hero* target_hero, const army* target) const
{
    if (target->Is(creatureDead) || target->armyType == eCreatureArrowTower)
        return 0;
    i32 damage = gpCombatManager->ModifySpellDamage(base_damage, spell, current_hero,
                                                    target_hero, target, combatManager::EstimateDamage);
    combatManager::TSpellCasterType creatureCast =
        combatManager::TSpellCasterType(is_creature_spell != 0);
    damage = static_cast<i32>(static_cast<float>(damage)
        * gpCombatManager->SpellCastWorkChance(spell, our_group, target, false, true,
                                               creatureCast));
    if (damage <= 0)
        return 0;
    i32 hits = target->get_total_hit_points(false);
    damage = min(hits, damage);
    damage = target->get_loss_combat_value(estimate.lowest_attack, estimate.lowest_defense,
                                           target->can_shoot(NULL), damage,
                                           estimate.kills_only);
    if (target->cannot_attack()) {
        i32 total = target->get_total_combat_value(estimate.lowest_attack,
                                                   estimate.lowest_defense);
        if (total > damage)
            damage = damage * 2 - total;
    }
    return damage;
}

i32 type_AI_spellcaster::get_damage_spell_value(const army* enemy, type_enchant_data caster) const
{
    i32 base_damage = akSpellTraits[caster.spell].m_power_factor * caster.power
                       + caster.get_mastery_value();
    return get_damage_value(caster.spell, base_damage, enemy_hero, enemy);
}

i32 type_AI_spellcaster::get_group_damage_value(SpellID spell, i32 base_damage,
                                                        ECombatSide group, hero* target_hero) const
{
    i32 count;
    const army* target;
    i32 value = 0;
    count = gpCombatManager->numArmies[group];
    while (count--) {
        target = &gpCombatManager->Armies[group][count];
        value += get_damage_value(spell, base_damage, target_hero, target);
    }
    return value;
}

i32 type_AI_spellcaster::get_mass_damage_effect(i32 enemy_damage, i32 friendly_damage) const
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

i32 type_AI_spellcaster::get_area_effect_value(SpellID spell, i32 base_damage, TSkillMastery mastery, i32 hex) const
{
    army* target;
    i32 i;
    i32 friendly_damage = 0;
    i32 enemyDamage = 0;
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
void type_AI_spellcaster::consider_area_effect(type_spell_choice& choice) const
{
    i32 hex;
    i32 value;
    i32 baseDamage = akSpellTraits[choice.spell].m_power_factor * choice.power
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
i32 type_AI_spellcaster::get_chain_lightning_value(i32 power, TSkillMastery mastery,
                                                   const army* target) const
{
    // Chain lightning hits four targets at basic mastery or below, five above.
    static const i32 max_affected[kNumMasteries + 1] = { 4, 4, 5, 5 };
    i32 affected = max_affected[mastery];
    i32 enemyDamage = 0;
    i32 friendlyDamage = 0;
    i32 hex;
    i32 damage;
    gpCombatManager->ClearEffects();
    damage = power * akSpellTraits[eSpellChainLightning].m_power_factor
             + Era::spellEffect(eSpellChainLightning, mastery);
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

void type_AI_spellcaster::consider_chain_lightning(type_spell_choice& choice) const
{
    const ECombatSide targetSide = enemy_group;
    i32 value;
    army* target;
    for (i32 i = 0; i < gpCombatManager->numArmies[targetSide]; ++i) {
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

void type_AI_spellcaster::consider_mass_damage(
    type_spell_choice& choice) const
{
    i32 baseDamage =
        akSpellTraits[choice.spell].m_power_factor * choice.power
        + choice.get_mastery_value();
    i32 enemyDamage = get_group_damage_value(choice.spell, baseDamage,
                                               enemy_group, enemy_hero);
    i32 friendlyDamage = get_group_damage_value(choice.spell, baseDamage,
                                                  our_group, current_hero);
    choice.value = get_mass_damage_effect(enemyDamage, friendlyDamage);
    choice.cast_now = true;
}

i32 type_AI_spellcaster::get_age_value(const army* enemy, type_enchant_data caster) const
{
    if (win_likely)
        return 0;
    return enemy->get_total_combat_value(estimate.lowest_attack,
                                         estimate.lowest_defense) / 3;
}

i32 type_AI_spellcaster::get_attack_boost_value(const army* our_army,
    const army* enemy, i32 old_damage, i32 duration, double increase) const
{
    i32 new_damage = static_cast<i32>(old_damage * increase);
    i32 enemyHits = enemy->get_total_hit_points(false);
    if (new_damage > enemyHits) {
        new_damage = enemyHits;
        increase = static_cast<double>(new_damage) / old_damage;
    }
    if (new_damage <= old_damage)
        return 0;
    double modifier = get_duration(duration, our_army->Is(creatureDone));
    double total = static_cast<double>(our_army->get_total_combat_value(
        estimate.lowest_attack, estimate.lowest_defense));
    return static_cast<i32>((sqrt(increase) - 1.0) * total * modifier);
}

i32 type_AI_spellcaster::get_attack_boost_value(const army* our_army,
    const army* enemy, i32 duration, double increase) const
{
    i32 old_damage = our_army->get_average_damage(*enemy, our_army->can_shoot(NULL),
        our_army->numTroops, true, 0);
    return get_attack_boost_value(our_army, enemy, old_damage, duration, increase);
}

i32 type_AI_spellcaster::get_bless_value(const army* our_army, type_enchant_data caster) const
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
i32 type_AI_spellcaster::get_frenzy_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    bool ranged;
    i32 oldDamage;
    i32 newDamage;
    i32 our_hits;
    i32 enemy_hits;
    double increase;
    i32 value;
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

i32 type_AI_spellcaster::get_attack_skill_value(const army* our_army, const army* enemy, i32 duration, i32 bonus) const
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

i32 type_AI_spellcaster::get_blood_lust_value(const army* our_army, type_enchant_data caster) const
{
    if (our_army->can_shoot(NULL))
        return 0;
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL
            || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    i32 bonus = akSpellTraits[eSpellBloodLust].m_mastery_bonus[caster.mastery];
    return get_attack_skill_value(our_army, enemy, caster.duration, bonus);
}

i32 type_AI_spellcaster::get_mirth_value(const army* our_army, type_enchant_data caster) const
{
    if (our_army->Is(creatureNoMorale))
        return 0;
    i32 bonus = akSpellTraits[eSpellMirth].m_mastery_bonus[caster.mastery];
    i32 morale = our_army->GetMorale(true);
    double increase = AI_value_of_morale(morale, bonus);
    if (increase == 0.0)
        return 0;
    double modifier = get_duration(caster.duration, our_army->Is(creatureDone));
    i32 combatValue = our_army->get_total_combat_value(estimate.lowest_attack,
                                                     estimate.lowest_defense);
    return static_cast<i32>(combatValue * modifier * increase);
}

i32 type_AI_spellcaster::get_sorrow_value(const army* enemy, type_enchant_data caster) const
{
    if (enemy->Is(creatureNoMorale))
        return 0;
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    if (win_likely)
        return 0;
    i32 change = akSpellTraits[eSpellSorrow].m_mastery_bonus[caster.mastery];
    i32 morale = enemy->GetMorale(true);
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
    i32 combatValue = enemy->get_total_combat_value(estimate.lowest_attack,
                                                  estimate.lowest_defense);
    return static_cast<i32>(combatValue * modifier * increase);
}

// Fortune values each point below zero as a chance to restore a
// half-damage strike. Above zero it counts the chance to double a
// normal strike. Each point has weight 1/24.
i32 type_AI_spellcaster::get_fortune_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    i32 bonus = akSpellTraits[eSpellFortune].m_mastery_bonus[caster.mastery];
    i32 luck = our_army->GetLuck(false);
    i32 average_damage = our_army->get_average_damage(*enemy, our_army->can_shoot(NULL),
                                               our_army->numTroops, false, 0);
    i32 strikes;
    i32 value = 0;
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
            * strikes / (Era::plugins() ? 12 : GOOD_MORALE_LUCK_ROLL);
    }
    if (luck + bonus > 0) {
        if (luck < 0)
            strikes = luck + bonus;
        else
            strikes = bonus;
        value += get_attack_boost_value(our_army, enemy,
            average_damage, caster.duration, 2.0)
            * strikes / (Era::plugins() ? 6 : GOOD_MORALE_LUCK_ROLL);
    }
    return value;
}

i32 type_AI_spellcaster::get_defense_boost_value(const army* our_army, const army* enemy, i32 duration, double increase) const
{
    i32 old_damage = enemy->get_average_damage(*our_army, enemy->can_shoot(NULL),
                                            enemy->numTroops, false, 0);
    i32 reduced = static_cast<i32>(static_cast<double>(old_damage) / increase);
    i32 hits = our_army->get_total_hit_points(false);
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
    return static_cast<i32>(modifier * our_army->get_total_combat_value(estimate.lowest_attack,
        estimate.lowest_defense) * (sqrt(increase) - 1.0));
}

i32 type_AI_spellcaster::get_defense_skill_value(const army* our_army, i32 duration, i32 bonus) const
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
i32 type_AI_spellcaster::get_disease_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    i32 value = enemy->get_total_combat_value(estimate.lowest_attack,
                                              estimate.lowest_defense);
    value = static_cast<i32>((value - value * 0.9) * caster.duration);
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        value = static_cast<i32>(
            static_cast<float>(value)
            * gpCombatManager->SpellCastWorkChance(eSpellWeakness, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return value;
}

// Never read.
// The defense estimate replaces the initial zero.
i32 type_AI_spellcaster::get_prayer_value(const army* our_army, type_enchant_data caster) const
{
    i32 bonus = akSpellTraits[eSpellPrayer].m_mastery_bonus[caster.mastery];
    i32 value = 0;
    const army* target = our_army->get_AI_target();
    value = get_defense_skill_value(our_army, caster.duration, bonus);
    value += get_speed_value(our_army, bonus, caster.duration);
    if (target != NULL
            && our_army->get_AI_target_time() == AI_ATTACK_THIS_TURN)
        value += get_attack_skill_value(our_army, target, caster.duration, bonus);
    return value;
}

i32 type_AI_spellcaster::get_precision_value(const army* our_army, type_enchant_data caster) const
{
    if (!our_army->can_shoot(NULL))
        return 0;
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL
            || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    i32 bonus = akSpellTraits[eSpellPrecision].m_mastery_bonus[caster.mastery];
    return get_attack_skill_value(our_army, enemy, caster.duration, bonus);
}

i32 type_AI_spellcaster::get_air_shield_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = ranged_enemies[our_army->index].enemy;
    if (enemy == NULL)
        return 0;
    i32 melee = melee_enemies[our_army->index].total_damage;
    i32 ranged = ranged_enemies[our_army->index].total_damage;
    i32 shielded = ranged * akSpellTraits[eSpellAirShield].m_mastery_bonus[caster.mastery] / 100;
    double ratio = static_cast<double>(ranged + melee)
        / static_cast<double>(shielded + melee);
    return get_defense_boost_value(our_army, enemy, caster.duration, ratio);
}

i32 type_AI_spellcaster::get_shield_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = melee_enemies[our_army->index].enemy;
    if (enemy == NULL)
        return 0;
    i32 ranged = ranged_enemies[our_army->index].total_damage;
    i32 melee = melee_enemies[our_army->index].total_damage;
    i32 shielded = melee * akSpellTraits[eSpellShield].m_mastery_bonus[caster.mastery] / 100;
    double ratio = static_cast<double>(melee + ranged)
        / static_cast<double>(shielded + ranged);
    return get_defense_boost_value(our_army, enemy, caster.duration, ratio);
}

i32 type_AI_spellcaster::get_slayer_value(const army* our_army, type_enchant_data caster) const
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

i32 type_AI_spellcaster::get_tough_skin_value(const army* our_army, type_enchant_data caster) const
{
    return get_defense_skill_value(our_army, caster.duration,
                                   akSpellTraits[eSpellToughSkin].m_mastery_bonus[caster.mastery]);
}

i32 type_AI_spellcaster::get_disruptive_ray_value(const army* enemy, type_enchant_data caster) const
{
    i32 i;
    const army* our_army = gpCombatManager->Armies[our_group];
    i32 bonus;
    i32 value;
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
    value = static_cast<i32>(value - value * sqrt(1.0 - bonus * 0.05));
    if (caster.check_resistance) {
        creatureCast = combatManager::TSpellCasterType(is_creature_spell != 0);
        value = static_cast<i32>(static_cast<float>(value)
            * gpCombatManager->SpellCastWorkChance(eSpellDisruptiveRay, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return value;
}

i32 type_AI_spellcaster::get_weakness_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    const army* target = enemy->get_AI_target();
    if (target == NULL
            || enemy->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    i32 change = akSpellTraits[eSpellWeakness].m_mastery_bonus[caster.mastery];
    change = min(change, enemy->sMonInfo.attackSkill);
    return get_attack_skill_value(enemy, target, caster.duration, change);
}

i32 type_AI_spellcaster::get_misfortune_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    i32 change = akSpellTraits[eSpellMisfortune].m_mastery_bonus[caster.mastery];
    i32 luck = enemy->GetLuck(true);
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
    i32 combatValue = enemy->get_total_combat_value(estimate.lowest_attack,
                                                  estimate.lowest_defense);
    return static_cast<i32>(combatValue * modifier * increase);
}

i32 type_AI_spellcaster::get_blind_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (win_likely)
        return 0;
    i32 combat_value = enemy->get_total_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense);
    if (combat_value >= estimate.awake_enemy_value) {
        i32 bonus = akSpellTraits[eSpellBlind].m_mastery_bonus[caster.mastery];
        combat_value = static_cast<i32>(static_cast<double>(combat_value)
                                        * (0.5 - sqrt(static_cast<double>(bonus) / 400.0)));
    } else {
        combat_value = static_cast<i32>(
            combat_value * get_duration(caster.duration, enemy->Is(creatureDone)));
    }
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        combat_value = static_cast<i32>(
            static_cast<float>(combat_value)
            * gpCombatManager->SpellCastWorkChance(eSpellBlind, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return combat_value;
}

// Compare the two possible attack orders for the same pair of stacks.
i32 type_AI_spellcaster::get_move_order_change_value(const army* our_army) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL)
        return 0;
    i32 ourValue = estimate.get_exchange_effect(*our_army, *enemy, 0);
    i32 enemyValue = -estimate.get_exchange_effect(*enemy, *our_army, 0);
    return ourValue - enemyValue;
}

// Slow can let one of our stacks strike first this turn. A walker may
// also have to spend extra turns approaching. Limit that delay to the
// remaining spell duration and the rounds we expect the fight to last.
i32 type_AI_spellcaster::get_muck_and_mire_value(const army* enemy, type_enchant_data caster) const
{
    if (enemy->get_AI_target() == NULL)
        return 0;
    if (win_likely)
        return 0;
    i32 attack_time = enemy->get_AI_target_time();
    if (attack_time > estimate.rounds_left)
        return 0;
    i32 turns = caster.duration;
    if (enemy->Is(creatureDone))
        turns--;
    if (turns == 0)
        return 0;
    i32 combat_value = 0;
    i32 current_speed = enemy->GetSpeed();
    i32 newSpeed = current_speed * akSpellTraits[eSpellMuckAndMire].m_mastery_bonus[caster.mastery] / 100;
    if (newSpeed < 1)
        newSpeed = 1;
    if (attack_time == AI_ATTACK_THIS_TURN) {
        const army* ourArmy = &gpCombatManager->Armies[our_group][0];
        for (i32 i = 0; i < gpCombatManager->numArmies[our_group]; i++, ourArmy++) {
            if (ourArmy->get_AI_target() != enemy || ourArmy->cannot_attack())
                continue;
            if (ourArmy->GetSpeed() <= current_speed
                && ourArmy->GetSpeed() > newSpeed) {
                i32 effect = get_move_order_change_value(ourArmy);
                if (effect > combat_value)
                    combat_value = effect;
            }
        }
    }
    if (!enemy->can_shoot(NULL)) {
        i32 newTime = enemy->get_AI_target_time(newSpeed) - attack_time;
        if (newTime > turns)
            newTime = turns;
        if (newTime > 0) {
            i32 total = enemy->get_total_combat_value(estimate.lowest_attack,
                                                      estimate.lowest_defense);
            i32 endTime = attack_time + newTime;
            if (endTime > estimate.rounds_left + 1)
                endTime = estimate.rounds_left + 1;
            i32 oldValue = total * (estimate.rounds_left - attack_time + 1)
                / estimate.rounds_left;
            i32 newValue = total * (estimate.rounds_left - endTime + 1)
                / estimate.rounds_left;
            combat_value += oldValue - newValue;
        }
    }
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        combat_value = static_cast<i32>(static_cast<float>(combat_value)
            * gpCombatManager->SpellCastWorkChance(eSpellMuckAndMire, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return combat_value;
}

i32 type_AI_spellcaster::get_poison_value(const army* enemy, type_enchant_data caster) const
{
    if (win_likely)
        return 0;
    i32 damage = (enemy->sMonInfo.hitPoints - enemy->residualDamage) / 2;
    damage = enemy->get_loss_combat_value(estimate.lowest_attack,
                                          estimate.lowest_defense,
                                          enemy->can_shoot(NULL), damage,
                                          estimate.kills_only);
    return damage;
}

i32 type_AI_spellcaster::get_speed_value(const army* our_army, i32 increase, i32 duration) const
{
    if (our_army->get_AI_target() == NULL)
        return 0;
    if (win_likely)
        return 0;
    i32 turns = duration;
    if (our_army->Is(creatureDone))
        turns--;
    if (turns == 0)
        return 0;
    i32 value = 0;
    i32 current_speed = our_army->GetSpeed();
    i32 new_speed = our_army->origSpeed + increase;
    i32 oldTime = our_army->get_AI_target_time();
    i32 newTime = our_army->get_AI_target_time(new_speed);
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
        i32 total = our_army->get_total_combat_value(estimate.lowest_attack,
                                                     estimate.lowest_defense);
        i32 oldValue = total * (estimate.rounds_left - oldTime + 1)
            / estimate.rounds_left;
        i32 newValue = total * (estimate.rounds_left - newTime + 1)
            / estimate.rounds_left;
        value += newValue - oldValue;
    }
    return value;
}

i32 type_AI_spellcaster::get_haste_value(const army* our_army, type_enchant_data caster) const
{
    return get_speed_value(our_army, caster.get_mastery_value(),
                           caster.duration);
}

// Value the largest loss the spell could prevent. Elemental protection
// leaves 70 or 50 percent of the incoming damage. Anti-Magic leaves none.
i32 type_AI_spellcaster::get_protection_value(const army* our_army,
    TSpellSchool school, i32 level, i32 duration, i32 amount) const
{
    i32 i;
    i32 manaCost;
    i32 enemy_power;
    TSkillMastery enemy_mastery;
    i32 value;
    i32 loss;
    i32 damage;
    i32 damageAfterProtection;
    bool ranged;
    i32 total_hits;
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
        damage = Era::spellEffect(i, enemy_mastery)
            + akSpellTraits[i].m_power_factor * enemy_power;
        // Retail bug: The enemy supplies the spell and power, but the
        // protected side's hero supplies the damage modifiers.
        damage = gpCombatManager->ModifySpellDamage(
            damage, i, current_hero, enemy_hero, our_army, combatManager::EstimateDamage);
        if (damage == 0)
            continue;
        damageAfterProtection = damage * amount / 100;
        if (damage > total_hits)
            damage = total_hits;
        if (damageAfterProtection >= damage)
            continue;
        damage -= damageAfterProtection;
        damage = static_cast<i32>(static_cast<float>(damage)
            * gpCombatManager->SpellCastWorkChance(SpellID(i), enemy_group, our_army, false, true,
                                                   combatManager::eCasterHero));
        loss = our_army->get_loss_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense,
                                               ranged, damage, false);
        if (loss > value)
            value = loss;
    }
    return static_cast<i32>(static_cast<double>(value)
        * get_duration(duration, our_army->Is(creatureDone)));
}

i32 type_AI_spellcaster::get_air_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolAir, MAX_SPELL_LEVEL, caster.duration,
        akSpellTraits[eSpellProtectionFromAir].m_mastery_bonus[caster.mastery]);
}

i32 type_AI_spellcaster::get_fire_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolFire, MAX_SPELL_LEVEL, caster.duration,
        akSpellTraits[eSpellProtectionFromFire].m_mastery_bonus[caster.mastery]);
}

i32 type_AI_spellcaster::get_earth_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolEarth, MAX_SPELL_LEVEL, caster.duration,
        caster.get_mastery_value());
}

i32 type_AI_spellcaster::get_water_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolWater, MAX_SPELL_LEVEL, caster.duration,
        caster.get_mastery_value());
}

// Count the fraction of the remaining fight covered by the spell.
// A stack that already moved misses this turn's benefit.
double type_AI_spellcaster::get_duration(i32 turns, bool moved_this_turn) const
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

i32 type_AI_spellcaster::get_cancel_value(army& current_army, bool bad_spells_only) const
{
    i32 total = 0;
    i32 duration;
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
#if HOMM3_FIX_BUGS
    // The callers pass a temporary copy. Unlink it from its neighbors.
    current_army.remove_aura();
#endif
    return total;
}

i32 type_AI_spellcaster::get_dispel_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    return get_cancel_value(current_army, false);
}

i32 type_AI_spellcaster::get_cure_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    i32 value = get_cancel_value(current_army, true);
    i32 healed = caster.get_mastery_value()
                 + akSpellTraits[eSpellCure].m_power_factor * caster.power;
    i32 damage = our_army->residualDamage;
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

i32 type_AI_spellcaster::get_antimagic_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    i32 value = get_cancel_value(current_army, false);
    value += get_protection_value(our_army, eSchoolAll,
                                  akSpellTraits[eSpellAntiMagic].m_mastery_bonus[caster.mastery],
                                  caster.duration, 0);
    return value;
}

i32 type_AI_spellcaster::get_backlash_value(const army* our_army, type_enchant_data caster) const
{
    // Never read.
    // The copy is constructed and destroyed. The estimate uses the original.
    army current_army = *our_army;
    // Retail bug: a Faerie Dragon reflects some spells by nature, so Magic
    // Mirror adds less to it. The computer counts the full chance.
    i32 value = get_protection_value(
        our_army, eSchoolAll, MAX_SPELL_LEVEL, caster.duration,
        100 - caster.get_mastery_value() * 2);
    return value;
}

// Count only retaliations that would otherwise be missed. A Griffin
// already has two and a Royal Griffin has no limit. Melee stacks with
// two attacks also get an extra strike in the baseline estimate.
i32 type_AI_spellcaster::get_counterstroke_value(const army* our_army, type_enchant_data caster) const
{
    i32 mult = 1;
    i32 count;
    i32 bonus;
    const army* target;
    i32 ourHits;
    i32 combined;
    i32 totalDamage;
    i32 newDamage;
    i32 enemy_hits;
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
i32 type_AI_spellcaster::get_fire_shield_value(const army* our_army, type_enchant_data caster) const
{
    if (win_likely)
        return 0;
    i32 enemies = melee_enemies[our_army->index].count;
    i32 amount = caster.get_mastery_value();
    if (our_army->armyType == eCreatureEfreetSultan)
        amount -= 20;
    if (amount <= 0)
        return 0;
    const army* target = melee_enemies[our_army->index].enemy;
    if (!target || target->Is(creatureImmuneToFireSpells))
        return 0;
    i32 reflected = target->get_average_damage(*our_army, false,
        target->numTroops, true, 0);
    reflected = reflected * amount / 100;
    reflected = min(reflected, our_army->get_total_hit_points(false));
    i32 oldDamage = our_army->get_average_damage(*target, false,
        our_army->numTroops, true, 0);
    i32 combined = enemies * reflected + oldDamage;
    double increase = static_cast<double>(combined)
                      / static_cast<double>(oldDamage);
    return get_attack_boost_value(our_army, target, caster.duration, increase);
}

i32 type_AI_spellcaster::get_traitor_value(const army* enemy, const army* target) const
{
    i32 value = 0;
    i32 our_hits;
    i32 target_hits;
    i32 enemyDamage;
    i32 targetDamage;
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

i32 type_AI_spellcaster::get_berserk_value(const army* enemy, type_enchant_data caster) const
{
    army_array list;
    u32 i;
    if (win_likely)
        return 0;
    enemy->get_berserk_targets(list);
    if (list.size() == 0)
        return 0;
    i32 total = 0;
    for (i = 0; i < list.size(); i++)
        total += get_traitor_value(enemy, list[i]);
    return total / list.size();
}

// Choose the most valuable attack the hypnotized stack can reach
// before control expires.
i32 type_AI_spellcaster::get_hypnotize_value(const army* enemy, type_enchant_data caster) const
{
    static i32 durations[kNumMasteries + 1] = { 1, 1, 2, 3 };
    i32 count;
    i32 total;
    i32 value;
    const army* enemyRow;
    i32 turns;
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

void type_AI_spellcaster::consider_single_enchantment(type_spell_choice& choice, ECombatSide group) const
{
    const army* target;
    i32 i;
    type_enchant_func value_func = get_enchantment_function(choice.spell);
    i32 value;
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
void type_AI_spellcaster::consider_enchantment(type_spell_choice& choice, ECombatSide group) const
{
    if (SpellTargetsASingleArmy(choice.spell, choice.mastery)) {
        consider_single_enchantment(choice, group);
        return;
    }
    type_enchant_func value_func = get_enchantment_function(choice.spell);
    const army* target;
    i32 i;
    i32 value = 0;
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
void type_AI_spellcaster::consider_teleport(type_spell_choice& choice) const
{
    const army* ourArmy;
    i32 i;
    i32 gain;
    i32 old_value;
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
            gpCombatManager->find_AI_targets(ECombatSide(i), NULL, false, estimate, NULL);
    }
}

// Look for a stack that can use the healing. A wide stack may be
// reachable only on its second hex. In a likely win, skip temporary
// Resurrection and allow more healing to go to waste.
void type_AI_spellcaster::consider_resurrect(type_spell_choice& choice) const
{
    const army* ourArmy = gpCombatManager->Armies[our_group];
    i32 i = gpCombatManager->numArmies[our_group];
    i32 value;
    i32 hex;
    combatManager::TSpellCasterType creatureCast;
    i32 healingPoints;
    i32 healable;
    i32 dead;
    for (; i-- > 0; ++ourArmy) {
        creatureCast = combatManager::TSpellCasterType(is_creature_spell != 0);
        if (!gpCombatManager->ValidSpellTargetArmy(choice.spell, our_group, ourArmy, true,
                                             creatureCast))
            continue;
        // A spell that a rule gave must point at an occupied hex, even when raising troops.
        if (is_creature_spell && ourArmy->Is(creatureDead))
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
        value = static_cast<i32>(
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
void type_AI_spellcaster::consider_sacrifice(type_spell_choice& choice, const army* healed_army, i32 target_hex) const
{
    army* target = gpCombatManager->Armies[our_group];
    i32 count = gpCombatManager->numArmies[our_group];
    i32 value;
    combatManager::TSpellCasterType creatureCast;
    i32 healingPoints;
    i32 resurrected;
    i32 missing;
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
        // Retail bug: The troops are valued with the donor's ability to
        // shoot.
        value = static_cast<i32>(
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

void type_AI_spellcaster::consider_sacrifice(type_spell_choice& choice) const
{
    const army* candidateHealedArmy = gpCombatManager->Armies[our_group];
    i32 count = gpCombatManager->numArmies[our_group];
    i32 candidateTargetHex;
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

// The copy is a new stack, so a side with 20 stacks cannot use Clone; a
// human player is refused the spell then. In the HD edition the computer
// values it at zero too. Otherwise it values and casts it as the game
// always did: the copy can still take the place of a dead summoned
// stack, and without one the spell fails (MirrorImage).
i32 type_AI_spellcaster::get_clone_value(const army* our_army, type_enchant_data caster) const
{
    if (gHDOptions.active
        && gpCombatManager->numArmies[our_army->group] >= combatManager::MAX_COMBAT_ARMIES)
        return 0;
    if (win_likely || our_army->Is(creatureDone))
        return 0;
    // ERA keeps the AI from cloning on a side with no place for a stack.
    if (Era::plugins()
        && gpCombatManager->numArmies[gpCombatManager->currControl] >= combatManager::MAX_COMBAT_ARMIES)
        return 0;
    const army* target = our_army->get_AI_target();
    if (target == NULL
            || our_army->get_AI_target_time() > AI_ATTACK_THIS_TURN)
        return 0;
    i32 damage = our_army->get_average_damage(*target, our_army->can_shoot(NULL),
                                              our_army->numTroops, true, 0);
    return target->get_loss_combat_value(estimate.lowest_attack,
                                         estimate.lowest_defense,
                                         target->can_shoot(NULL), damage,
                                         estimate.kills_only);
}

i32 type_AI_spellcaster::get_curse_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only || win_likely)
        return 0;
    i32 value = enemy->get_total_combat_value(estimate.lowest_attack,
                                              estimate.lowest_defense);
    double old_average = enemy->get_average_damage();
    double new_average = enemy->sMonInfo.damageLowBound - akSpellTraits[eSpellCurse].m_mastery_bonus[caster.mastery];
    if (new_average < 1.0)
        new_average = 1.0;
    double decrease = new_average / old_average;
    value = static_cast<i32>(value - value * sqrt(decrease));
    value = static_cast<i32>(value * get_duration(caster.duration, enemy->Is(creatureDone)));
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        value = static_cast<i32>(
            static_cast<float>(value)
            * gpCombatManager->SpellCastWorkChance(eSpellCurse, our_group, enemy, false, true,
                                                   creatureCast));
    }
    return value;
}

i32 type_AI_spellcaster::get_forgetfulness_value(const army* enemy, type_enchant_data caster) const
{
    if (!enemy->can_shoot(NULL) || enemy->Is(creatureClone))
        return 0;
    if (estimate.kills_only || win_likely)
        return 0;
    double unit_value = enemy->get_unit_combat_value(estimate.lowest_attack,
                                                     estimate.lowest_defense, true, NULL);
    unit_value -= enemy->get_unit_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense, false, NULL);
    i32 value = static_cast<i32>(enemy->get_total_hit_points(false) * unit_value
                                 / enemy->sMonInfo.hitPoints);
    value = static_cast<i32>(value * get_duration(caster.duration, enemy->Is(creatureDone)));
    if (caster.check_resistance) {
        combatManager::TSpellCasterType creatureCast =
            combatManager::TSpellCasterType(is_creature_spell != 0);
        value = static_cast<i32>(
            static_cast<float>(value)
            * gpCombatManager->SpellCastWorkChance(eSpellForgetfulness, our_group, enemy,
                                                   false, true, creatureCast));
    }
    return value;
}

i32 type_AI_spellcaster::unimplemented(const army* enemy,
                                       type_enchant_data caster) const
{
    return 0;
}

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
    default:
        return &type_AI_spellcaster::unimplemented;
    }
}

// While every wall target has strength left, give full credit for a
// stack with no target. A shooter already targeting an enemy through
// the wall contributes one third of its value times the fraction of
// total wall strength that Earthquake can remove.
void type_AI_spellcaster::consider_earthquake(type_spell_choice& choice) const
{
    i32 weakest_wall;
    i32 strength;
    i32 total;
    i32 i;
    const army* enemy;
    i32 count;
    i32 value;
    const army* ourArmy;
    i32 damage;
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

void type_AI_spellcaster::consider_summon(type_spell_choice& choice) const
{
    if (win_likely)
        return;
    if (!gpCombatManager->AbleToSummonElemental(choice.spell, our_group))
        return;
    i32 summonedCount = choice.get_mastery_value() * choice.power;
    if (estimate.kills_only) {
        choice.value = summonedCount * 1000;
    } else {
        choice.value = akCreatureTypeTraits[get_elemental_type(choice.spell)].AI_value
            * summonedCount;
    }
    choice.cast_now = true;
}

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
    default:
        // Evaluate the remaining spells by their traits below.
        break;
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
void type_AI_spellcaster::set_melee_enemies()
{
    const army* our_army = &gpCombatManager->Armies[our_group][0];
    const army* target;
    i32 i;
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

void type_AI_spellcaster::set_worst_enemies()
{
    for (i32 i = 0; i < gpCombatManager->numArmies[our_group]; i++) {
        worst_enemies[i] = melee_enemies[i];
        if (ranged_enemies[i].damage > worst_enemies[i].damage)
            worst_enemies[i] = ranged_enemies[i];
    }
}

void type_AI_spellcaster::add_enemy(type_AI_enemy_data& sum, const army* our_army,
                                 const army* enemy, bool ranged)
{
    i32 damage = enemy->get_average_damage(*our_army, ranged, enemy->numTroops, false, 0);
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
void type_AI_spellcaster::find_enemy_attacks()
{
    can_be_attacked = 0;
    enemy_can_attack = 0;
    memset(worst_enemies, 0, sizeof(worst_enemies));
    memset(ranged_enemies, 0, sizeof(ranged_enemies));
    i32 i;
    i32 j;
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

i32 type_AI_spellcaster::get_ogre_mage_value(const army* target) const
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

i32 type_AI_spellcaster::get_caliph_value(const army* target) const
{
    i32 spell;
    i32 total = 0;
    i32 count = 0;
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
        type_spell_choice choice(static_cast<SpellID>(spell),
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
i32 type_AI_spellcaster::get_dragon_value(
        i32 hex, i32 power, SpellID spell)
{
    TSkillMastery mastery = eMasteryAdvanced;
    if (special_terrain_boosts_school(spell,
                                      gpCombatManager->m_magicTerrain))
        mastery = eMasteryExpert;

    type_spell_choice choice(spell,
                              mastery, power, power);
    army* target = gpCombatManager->cell[hex].get_army();
    combatManager::TSpellCasterType creatureCast;
    i32 baseDamage;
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
    default:
        return 0;
    }
}

// Use the spell's actual effect and power in the same units as the alternative attack.
// The creature action needs an occupied target even for a mass spell or an elemental.
i32 type_AI_spellcaster::chooseGivenTarget(const army& actor, i32& bestValue)
{
    Era::GivenSpell given;
    const i32 id = Era::givenSpell(actor);
    if (u32(id) >= kNumSpells || !Era::castsGiven(actor, given))
        return combatManager::INVALID_HEX_INDEX;
    const SpellID spell = SpellID(id);
    const i32 power = given.power;
    const TSkillMastery mastery = special_terrain_boosts_school(spell, gpCombatManager->m_magicTerrain)
        ? eMasteryExpert : TSkillMastery(given.rank);
    type_spell_choice choice(spell, mastery, power, power);
    const bool area = spell == eSpellSpontaneousCombustion || spell == eSpellFrostRing ||
                      spell == eSpellFireblast || spell == eSpellMeteorShower;
    if (!area)
        consider_spell(choice);
    if (choice.target_hex < 0 && (area || choice.value > 0)) {
        for (i32 i = 0; i < COMBAT_GRID_CELLS; ++i) {
            if (!Era::canCastGiven(actor, i))
                continue;
            if (!area) {
                choice.target_hex = i;
                break;
            }
            const i32 score = get_dragon_value(i, power, spell);
            if (score > choice.value) {
                choice.value = score;
                choice.target_hex = i;
            }
        }
    }
    if (choice.value <= 0 || choice.value <= bestValue ||
        !Era::canCastGiven(actor, choice.target_hex))
        return combatManager::INVALID_HEX_INDEX;
    bestValue = choice.value;
    return choice.target_hex;
}

// Predict a win if the simulation leaves no enemy troops other than
// siege weapons.
void type_AI_spellcaster::check_simulation()
{
    const army* enemy = gpCombatManager->Armies[enemy_group];
    i32 count = gpCombatManager->numArmies[enemy_group];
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
bool type_AI_spellcaster::spells_not_required() const
{
    if (!win_likely)
        return false;
    const army* ourArmy = gpCombatManager->Armies[our_group];
    i32 count = gpCombatManager->numArmies[our_group];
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
bool type_AI_spellcaster::cast_spell(bool retreating)
{
    i32 spell;
    i32 spell_cost;
    type_spell_choice best_choice;
    i32 spell_power = gpCombatManager->iSideSpellPower[our_group];
    i32 spell_duration = spell_power;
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
        if (!current_hero->SpellIsAvailable(spell) || !Era::spellPermitted(current_hero,spell)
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
        type_spell_choice choice(static_cast<SpellID>(spell),
                                  mastery, spell_power, spell_duration);
        consider_spell(choice);
        if (choice.value <= 0)
            continue;
        if (current_hero->mana >= spell_cost * 7)
            choice.value = choice.value * 5 / 2;
        else
            choice.value = static_cast<i32>(choice.value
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
