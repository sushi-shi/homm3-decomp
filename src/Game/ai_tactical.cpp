#include "includes.h"

#include <math.h>
#include <string.h>

#include "ai_tactical.h"

#include "csprite.h"
#include "findpath.h"
#include "game.h"
#include "homm3_quotient.h"
#include "misc.h"
#include "sample.h"
#include "spells.h"
#include "terrain.h"

// Hypnotize turns by mastery.
static long durations[kNumMasteries] = { 1, 1, 2, 3 };
// The AI's luck/morale weights.
const double g_aiGoodMoraleValue = 0.0173;
const double g_aiBadMoraleValue = -0.0833;
const float g_aiGoodLuckValue = 0.0173f;
const float g_aiBadLuckValue = -0.0122f;

static double value_of_luck_and_morale(long value, long change,
                                   double good_value_multiplier,
                                   double bad_value_multiplier);
static long get_multi_head_bonus(long our_group, const army* our_army, long our_hex,
                              long troop_count, const army* enemy,
                              long enemy_hex,
                              const type_AI_combat_parameters& estimate);
static long get_breath_bonus(long our_group, const army* our_army, long our_hex,
                           long troop_count, const army* enemy, long enemy_hex,
                           const type_AI_combat_parameters& estimate);

// The min/max calls below are includes.h's by-value wrappers, not
// <xutility>'s `const _Ty&` templates directly.

static bool spellIsExpertOnMagicTerrain(SpellID spell, int terrain)
{
    switch (terrain) {
    case COMBAT_SPELL_RESTRICTION_ALL_EXPERT:
        return true;
    case COMBAT_SPELL_RESTRICTION_WATER_EXPERT:
        return (akSpellTraits[spell].m_school & eSchoolWater) != 0;
    case COMBAT_SPELL_RESTRICTION_FIRE_EXPERT:
        return (akSpellTraits[spell].m_school & eSchoolFire) != 0;
    case COMBAT_SPELL_RESTRICTION_EARTH_EXPERT:
        return (akSpellTraits[spell].m_school & eSchoolEarth) != 0;
    case COMBAT_SPELL_RESTRICTION_AIR_EXPERT:
        return (akSpellTraits[spell].m_school & eSchoolAir) != 0;
    }
    return false;
}

double AI_value_of_morale(long morale, long change)
{
    return value_of_luck_and_morale(morale, change, g_aiGoodMoraleValue,
                                g_aiBadMoraleValue);
}

static double value_of_luck_and_morale(long value, long change, double good_value_multiplier, double bad_value_multiplier)
{
    if (change > 0) {
        if (value >= 3)
            return 0.0;
        if (value + change > 3)
            change = 3 - value;
        if (value >= 0)
            return static_cast<double>(change) * good_value_multiplier;
        if (change <= value)
            return -(static_cast<double>(change) * bad_value_multiplier);
        return static_cast<double>(value + change) * good_value_multiplier
               + static_cast<double>(value) * bad_value_multiplier;
    }
    if (value <= -3)
        return 0.0;
    if (value + change < -3)
        change = -3 - value;
    if (value <= 0)
        return -(static_cast<double>(change) * bad_value_multiplier);
    if (-change <= value)
        return static_cast<double>(change) * good_value_multiplier;
    return -(static_cast<double>(value) * good_value_multiplier)
           - static_cast<double>(value + change) * bad_value_multiplier;
}

double AI_value_of_luck(long luck, long change)
{
    return value_of_luck_and_morale(luck, change, g_aiGoodLuckValue,
                                g_aiBadLuckValue);
}

long AI_get_attack_damage(const army& current_army, long our_hits, const army& enemy, bool ranged, long distance)
{
    long troops = (current_army.sMonInfo.hitPoints + our_hits - 1)
                  / current_army.sMonInfo.hitPoints;
    return current_army.get_average_damage(enemy, ranged, troops, true, distance);
}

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

void type_AI_combat_parameters::simulate_attack(const army& current_army, long& our_hits, const army& enemy, long& enemy_hits, bool ranged, long distance) const
{
    if (ranged)
        ranged = current_army.can_shoot(NULL);
    simulate_single_attack(current_army, our_hits, enemy, enemy_hits, ranged, distance);
    if (our_hits == 0 || enemy_hits <= 0 || ranged)
        return;
    if (enemy.can_retaliate(current_army)
            && (gpGame->sSetup.difficulty > 0 || gpCombatManager->IsHuman[our_group])) {
        simulate_single_attack(enemy, enemy_hits, current_army, our_hits, false, 0);
        if (our_hits == 0 || enemy_hits == 0)
            return;
    }
    if (current_army.Is(creatureTwoAttacks))
        simulate_single_attack(current_army, our_hits, enemy, enemy_hits, false, 0);
}

long type_AI_combat_parameters::get_simple_attack_effect(const army& current_army, long our_total, const army& enemy, long enemy_total, bool ranged, long distance) const
{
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
    long value = enemy.get_loss_combat_value(lowest_attack, lowest_defense, ranged,
                                              enemy_total - enemy_hits, kills_only);
    if (our_total > our_hits)
        value -= current_army.get_loss_combat_value(lowest_attack, lowest_defense,
                                                     ranged, our_total - our_hits, false);
    return value;
}

long type_AI_combat_parameters::get_simple_attack_effect(const army& current_army, const army& enemy, bool ranged, long distance) const
{
    long our_total = current_army.get_total_hit_points(false);
    long enemyTotal = enemy.get_total_hit_points(false);
    return get_simple_attack_effect(current_army, our_total, enemy, enemyTotal, ranged, distance);
}

long type_AI_combat_parameters::get_ranged_attack_value(const army& current_army, const army& enemy) const
{
    long value = get_simple_attack_effect(current_army, enemy, true, 0);
    if (!gpGame->sSetup.difficulty && !gpCombatManager->IsHuman[our_group])
        return value;
    if (enemy.IsIncapacitated())
        return value / 10;
    return (!enemy.cannot_attack()
                    && enemy.get_AI_target() != NULL
                    && enemy.get_AI_target_time() <= 5)
            ? value / enemy.get_AI_target_time()
            : value / 5;
}

long type_AI_combat_parameters::get_exchange_effect(const army& current_army, const army& enemy, long distance) const
{
    bool ranged = current_army.can_shoot(NULL);
    long our_hits = current_army.get_total_hit_points(simulated);
    long enemy_hits = enemy.get_total_hit_points(simulated);
    long ourLeft = our_hits;
    long enemyLeft = enemy_hits;
    simulate_attack(current_army, ourLeft, enemy, enemyLeft, ranged, distance);
    if (enemyLeft > 0)
        simulate_attack(enemy, enemyLeft, current_army, ourLeft, ranged, 0);
    long value = enemy.get_loss_combat_value(lowest_attack, lowest_defense, ranged,
                                              enemy_hits - enemyLeft,
                                              kills_only && !simulated);
    if (our_hits > ourLeft)
        value -= current_army.get_loss_combat_value(lowest_attack, lowest_defense, ranged,
                                                     our_hits - ourLeft,
                                                     kills_only && !simulated);
    return value;
}

// The ctor establishes the whole AI's frame of reference for one
// combat: the WEAKEST attack and defense modifiers on the field (both
// sides, skipping empty stacks and the arrow tower), the four
// combat-value totals those two numbers price, whether the AI is far
// enough behind to start trading kills for kills, and how many turns
// ahead it is worth planning.
type_AI_combat_parameters::type_AI_combat_parameters(const combatManager* combat, long side)
{
    // The odds ladder: how lopsided the two sides' live combat values have
    // to be before the AI shortens its planning horizon.
    static const double time_ratios[6] = {
        2.6, 1.9, 1.5, 1.31, 1.2, 1.13
    };
    bool first = true;
    this->our_group = side;
    enemy_group = 1 - side;
    lowest_attack = 0;
    lowest_defense = 0;
    kills_only = false;
    simulated = false;
    for (long group = 0; group < combatManager::NUM_SIDES; group++) {
        for (long i = 0; i < combat->numArmies[group]; i++) {
            const army* ourArmy = &combat->Armies[group][i];
            if (ourArmy->numTroops <= 0)
                continue;
            if (ourArmy->armyType == eCreatureArrowTower)
                continue;
            bool ranged = ourArmy->can_shoot(NULL);
            long attack = ourArmy->get_attack_modifier(NULL, ranged);
            long defense = ourArmy->get_defense_modifier();
            if (first || lowest_attack > attack)
                lowest_attack = attack;
            if (first || lowest_defense > defense)
                lowest_defense = defense;
            first = false;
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
            && (gpGame->sSetup.difficulty > 0
                || gpCombatManager->IsHuman[this->our_group]))
        kills_only = true;
    long high = awake_friendly_value;
    long low = awake_enemy_value;
    if (high < low) {
        high = awake_enemy_value;
        low = awake_friendly_value;
    }
    if (low * 5 > high && high != 0) {
        double ratio = static_cast<double>(high) / static_cast<double>(low);
        for (rounds_left = 0; rounds_left < 6; rounds_left++) {
            if (ratio >= time_ratios[rounds_left])
                break;
        }
        rounds_left++;
    } else {
        rounds_left = 1;
    }
}

type_AI_attack_hex_chooser::type_AI_attack_hex_chooser(const army* attack_army, const army* enemy_army, const long* enemy_attack_array, searchArray* search_data, const type_AI_combat_parameters& data)
    : estimate(data)
{
    attacker = attack_army;
    speed = attack_army->GetSpeed();
    enemy = enemy_army;
    best_value = 0;
    best_attack_time = 0;
    enemy_attacks = enemy_attack_array;
    search_array = search_data;
    best_hex = -1;
    long enemyHits = enemy_army->get_total_hit_points(data.simulated);
    long ourHits = attack_army->get_total_hit_points(data.simulated);
    enemyHits -= AI_get_attack_damage(*attack_army, ourHits, *enemy_army, false, 0);
    if (enemyHits < 0)
        enemyHits = 0;
    retaliation_strength = (enemy_army->sMonInfo.hitPoints + enemyHits - 1) / enemy_army->sMonInfo.hitPoints;
    our_strength = (attack_army->sMonInfo.hitPoints + ourHits - 1) / attack_army->sMonInfo.hitPoints;
}

long type_AI_attack_hex_chooser::get_hex_attack_value(long hex, long& checked)
{
    double combat_value;
    long value = 0;
    if (!gpGame->sSetup.difficulty
        && !gpCombatManager->IsHuman[estimate.get_group()])
        return 0;
    for (long direction = 0; direction < COMBAT_DIRECTION_COUNT; direction++) {
        long index = gpCombatManager->gAdjacentIndex[hex].adjacent[direction];
        if (!gpCombatManager->ValidHex(index))
            continue;
        army* neighbor = gpCombatManager->cell[index].get_army();
        if (!neighbor)
            continue;
        if (neighbor->get_owning_side() == gpCombatManager->currControl)
            continue;
        if (neighbor == attacker)
            continue;
        if (checked & (1 << neighbor->index))
            continue;
        checked |= 1 << neighbor->index;
        if (!neighbor->can_shoot(attacker))
            continue;
        long hits = neighbor->get_total_hit_points(estimate.simulated);
        if (hits == 0)
            continue;
        combat_value = neighbor->get_unit_combat_value(
                           estimate.lowest_attack, estimate.lowest_defense, true,
                           attacker);
        combat_value -= neighbor->get_unit_combat_value(
                           estimate.lowest_attack, estimate.lowest_defense, false, NULL);
        long share = static_cast<long>(combat_value * static_cast<double>(hits)
                                       / static_cast<double>(neighbor->sMonInfo.hitPoints));
        if (share < 1)
            share = 1;
        value += share;
    }
    return value;
}

// How many turns this stack needs to reach the hex `cell` describes.
long type_AI_attack_hex_chooser::get_attack_time(const pathCell* cell) const
{
    if (speed == 0)
        return 0 < cell->cost ? 100 : 1;
    long turns = (cell->cost + speed - 1) / speed;
    if (search_array->is_moat(cell->x))
        turns++;
    if (turns < 1)
        turns = 1;
    return turns;
}

// The two seven-parameter statics below are added for the attacker's
// own multi-head and breath sweeps and SUBTRACTED for the enemy's
// retaliation, but only while the side is actually being played by the
// computer or the difficulty is above the lowest rung. The same gate
// guards the tie-break, where a JOUSTER (creatureType 10 or 11) breaks
// a tie toward the hex that costs MORE to reach - its charge bonus
// grows with distance - and everything else toward the cheaper hex.

// A double-wide attacker scores BOTH of its hexes: the second is one
// step in the direction it faces, its attack value is added, and the
// enemy threat taken is the SMALLER of the two hexes'.
void type_AI_attack_hex_chooser::check_adjacent_hexes(long enemy_hex, long start_direction, long stop_direction)
{
    long enemy_value;
    long direction;
    long checked;
    long attack_time;
    for (direction = start_direction; direction < stop_direction; direction++) {
        long hex = gpCombatManager->gAdjacentIndex[enemy_hex].adjacent[direction];
        if (!gpCombatManager->ValidHex(hex))
            continue;
        const pathCell* cell = search_array->get_hex(hex);
        if (!cell->visited)
            continue;
        if (cell->flight_cost > 0)
            continue;
        attack_time = get_attack_time(cell);
        if (get_best_hex() >= 0) {
            if (get_attack_time() < attack_time)
                continue;
        }
        checked = 0;
        long value = get_hex_attack_value(hex, checked);
        if (gpGame->sSetup.difficulty > 0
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
            long otherHex = hex + attacker->OffsetToFront(-1);
            value += get_hex_attack_value(otherHex, checked);
            enemy_value = min(enemy_attacks[otherHex], enemy_value);
        }
        value += enemy_value;
        if (get_best_hex() >= 0 && attack_time == get_attack_time()) {
            if (value < get_hex_value())
                continue;
            if (value == get_hex_value()) {
                const pathCell* bestCell = search_array->get_hex(get_best_hex());
                long difference = cell->cost - bestCell->cost;
                if ((attacker->armyType == eCreatureCavalier
                            || attacker->armyType == eCreatureChampion)
                        && (gpGame->sSetup.difficulty > 0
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

// The kills_only argument here is a literal 0, not estimate's own byte, and
// the ranged argument is 0 in both.
static long get_multi_head_bonus(long our_group, const army* our_army, long our_hex, long troop_count, const army* enemy, long enemy_hex, const type_AI_combat_parameters& estimate)
{
    long already_checked = 1 << enemy->index;
    long valid_directions = our_army->get_multi_head_directions(our_hex, enemy, enemy_hex);
    long value = 0;
    for (long i = 0; i < COMBAT_DIRECTION_WIDE_LOWER + 1; i++) {
        if ((valid_directions & (1 << i)) == 0)
            continue;
        long hex = our_army->get_adjacent_hex(our_hex, i);
        if (!gpCombatManager->ValidHex(hex))
            continue;
        army* target = gpCombatManager->cell[hex].get_army();
        if (target == NULL)
            continue;
        if (target->get_owning_side() == our_group)
            continue;
        if (already_checked & (1 << target->index))
            continue;
        long damage = our_army->get_average_damage(*target, false, troop_count, true, 0);
        if (estimate.simulated)
            damage = min(damage, target->get_total_hit_points(true));
        value += target->get_loss_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense, false, damage, false);
        already_checked |= 1 << target->index;
    }
    return value;
}

static long get_breath_bonus(long our_group, const army* our_army, long our_hex, long troop_count, const army* enemy, long enemy_hex, const type_AI_combat_parameters& estimate)
{
    long direction = our_army->get_attack_direction(our_hex, enemy, enemy_hex);
    long breathHex = our_army->get_adjacent_hex(our_hex, direction);
    long hex = our_army->GetAdjacentCellIndex(breathHex, direction);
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
    if (target->get_owning_side() == our_group)
        return -value;
    return value;
}

bool type_AI_attack_hex_chooser::find_attack_hex()
{
    best_value = 0;
    best_hex = -1;
    check_adjacent_hexes(enemy->gridIndex, 0, COMBAT_DIRECTION_COUNT);
    if (enemy->Is(creatureDoubleWide))
        check_adjacent_hexes(enemy->get_second_grid_index(), 0,
                           COMBAT_DIRECTION_COUNT);
    if (attacker->Is(creatureDoubleWide)) {
        long hex = enemy->gridIndex;
        long offset = -attacker->OffsetToFront(-1);
        if (enemy->Is(creatureDoubleWide)
                && offset == enemy->OffsetToFront(-1))
            hex = enemy->get_second_grid_index();
        if (offset < 0) {
            long second = gpCombatManager->gAdjacentIndex[hex].adjacent[4];
            if (gpCombatManager->ValidHex(second))
                check_adjacent_hexes(second, 3, COMBAT_DIRECTION_COUNT);
        } else {
            long second = gpCombatManager->gAdjacentIndex[hex].adjacent[1];
            if (gpCombatManager->ValidHex(second))
                check_adjacent_hexes(second, 0, 3);
        }
    }
    return combatManager::ValidHex(get_best_hex());
}

type_enchant_data::type_enchant_data(SpellID new_spell, TSkillMastery new_mastery, long new_power, long new_duration)
{
    spell = new_spell;
    mastery = new_mastery;
    power = new_power;
    duration = new_duration;
    check_resistance = true;
}

long type_enchant_data::get_mastery_value() const
{
    return akSpellTraits[spell].m_mastery_bonus[mastery];
}

type_spell_choice::type_spell_choice()
    : type_enchant_data(eSpellNone, eMasteryNone, 0, 0)
{
    value = 0;
    target_hex = -1;
    second_target_hex = -1;
    cast_now = false;
}

type_spell_choice::type_spell_choice(SpellID new_spell, TSkillMastery new_mastery, long new_power, long new_duration)
    : type_enchant_data(new_spell, new_mastery, new_power, new_duration)
{
    value = 0;
    target_hex = -1;
    second_target_hex = -1;
    cast_now = false;
}

void type_AI_spellcaster::initialize(combatManager* combat, long side)
{
    our_group = side;
    enemy_group = 1 - side;
    current_hero = combat->Heroes[side];
    enemy_hero = combat->Heroes[enemy_group];
    win_likely = false;
}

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

// The body is the public caster's whole setup.

// `1 - side` is a local, not a re-read of the member. The creature byte is
// stored immediately after constructing estimate, before the enemy local.
type_AI_spellcaster::type_AI_spellcaster(combatManager* combat, long side,
                                         bool creature_spell)
    : estimate(combat, side)
{
    is_creature_spell = creature_spell;
    long enemy = 1 - side;
    initialize(combat, side);
    combat->find_move_order(NULL);
    combat->simulate_combat(side, false);
    check_simulation();
    for (long group = 0; group < combatManager::NUM_SIDES; group++)
        gpCombatManager->find_AI_targets(group, NULL, false, estimate, NULL);
    find_enemy_attacks();
    enemy_caster = new type_AI_spellcaster(this, combat, enemy, creature_spell);
    owns_enemy_caster = true;
}

type_AI_spellcaster::~type_AI_spellcaster()
{
    if (enemy_caster && owns_enemy_caster)
        delete enemy_caster;
}

bool type_AI_spellcaster::is_last_action() const
{
    const army* current = gpCombatManager->get_current_army();
    for (long j = 0; j < gpCombatManager->numArmies[our_group]; j++) {
        const army* other = &gpCombatManager->Armies[our_group][j];
        if (other->Is(creatureSiegeWeapon | creatureImmobilized) || other->IsIncapacitated())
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
    if (estimate.kills_only)
        return true;
    if (is_last_action())
        return true;
    const army* current = gpCombatManager->get_current_army();
    if (current->get_owning_side() == our_group && current->get_AI_target() == &enemy
        && current->get_AI_target_time() == 1
        && !current->can_shoot(NULL)
        && !current->Is(creatureFreeAttack))
        return true;
    if ((enemy_can_attack & (1 << enemy.index)) == 0)
        return false;
    long total = gpCombatManager->numArmies[our_group];
    for (long j = 0; j < total; j++) {
        const army* ourArmy = &gpCombatManager->Armies[our_group][j];
        if (ourArmy->Is(creatureImmobilized) || ourArmy->IsIncapacitated())
            continue;
        if (ourArmy->armyType == eCreatureArrowTower)
            continue;
        if (ourArmy == current)
            continue;
        if (ourArmy->expected_move_order > enemy.expected_move_order)
            return false;
    }
    return true;
}

long type_AI_spellcaster::get_damage_value(SpellID spell, long base_damage, const hero* target_hero, const army* target) const
{
    if (target->Is(creatureImmobilized) || target->armyType == eCreatureArrowTower)
        return 0;
    long damage = gpCombatManager->ModifySpellDamage(base_damage, spell, current_hero,
                                                     target_hero, target, false);
    long creatureCast = is_creature_spell != 0;
    long value = static_cast<long>(
        gpCombatManager->SpellCastWorkChance(spell, our_group, target, false, true,
                                             creatureCast) * damage);
    if (value <= 0)
        return 0;
    long capped = min(target->get_total_hit_points(false), value);
    value = target->get_loss_combat_value(estimate.lowest_attack, estimate.lowest_defense,
                                          target->can_shoot(NULL), capped,
                                          estimate.kills_only);
    if (target->cannot_attack()) {
        long total = target->get_total_combat_value(estimate.lowest_attack,
                                                    estimate.lowest_defense);
        if (total > value)
            value = value * 2 - total;
    }
    return value;
}

long type_AI_spellcaster::get_damage_spell_value(const army* enemy, type_enchant_data caster) const
{
    long base_damage = akSpellTraits[caster.spell].m_power_factor * caster.power
                       + caster.get_mastery_value();
    return get_damage_value(caster.spell, base_damage, enemy_hero, enemy);
}

// The per-GROUP half of every mass-damage pricer: sum get_damage_value
// over one side's stacks, walking BACKWARDS.
long type_AI_spellcaster::get_group_damage_value(SpellID spell, long base_damage,
                                                        long group, hero* target_hero) const
{
    long value = 0;
    long count = gpCombatManager->numArmies[group];
    while (count--) {
        const army* target = &gpCombatManager->Armies[group][count];
        value += get_damage_value(spell, base_damage, target_hero, target);
    }
    return value;
}

long type_AI_spellcaster::get_mass_damage_effect(long enemy_damage, long friendly_damage) const
{
    if (enemy_damage <= 0)
        return 0;
    if (friendly_damage < 0)
        friendly_damage = 0;
    if (enemy_damage <= friendly_damage)
        return 0;
    long ourTotal = estimate.friendly_combat_value;
    if (static_cast<float>(enemy_damage) / static_cast<float>(estimate.enemy_combat_value)
            <= static_cast<float>(friendly_damage) / static_cast<float>(ourTotal))
        return 0;
    if (friendly_damage >= ourTotal)
        return 0;
    return enemy_damage - friendly_damage;
}

long type_AI_spellcaster::get_area_effect_value(SpellID spell, long base_damage, TSkillMastery mastery, long hex) const
{
    long friendly_damage = 0;
    long enemyDamage = 0;
    army_array targets;
    gpCombatManager->mark_area_effect(spell, hex, mastery, targets);
    for (long i = targets.size(); i-- > 0; ) {
        army* target = targets[i];
        if (target->get_owning_side() == our_group)
            friendly_damage += get_damage_value(spell, base_damage, current_hero, target);
        else
            enemyDamage += get_damage_value(spell, base_damage, enemy_hero, target);
    }
    return get_mass_damage_effect(enemyDamage, friendly_damage);
}

void type_AI_spellcaster::consider_area_effect(type_spell_choice& choice) const
{
    long baseDamage = akSpellTraits[choice.spell].m_power_factor * choice.power
                       + choice.get_mastery_value();
    for (long hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        if (combatManager::InInvisibleColumn(hex))
            continue;
        long value = get_area_effect_value(choice.spell, baseDamage,
                                           choice.mastery, hex);
        if (value > choice.value) {
            choice.target_hex = hex;
            choice.value = value;
            choice.cast_now = true;
        }
    }
}

// The hop itself is combatManager's: mark the stack in the `effected`
// block, ask GetNextChainLightningTarget for the next hex, and stop the
// moment it answers off-field. ClearEffects wipes the marks before the
// walk starts.
long type_AI_spellcaster::get_chain_lightning_value(long power, TSkillMastery mastery, army* target) const
{
    // Chain lightning bounces by mastery.
    static const int max_affected[kNumMasteries] = { 4, 4, 5, 5 };
    long affected = max_affected[mastery];
    long enemyDamage = 0;
    long friendlyDamage = 0;
    gpCombatManager->ClearEffects();
    long damage = akSpellTraits[eSpellChainLightning].m_mastery_bonus[mastery]
                  + akSpellTraits[eSpellChainLightning].m_power_factor * power;
    while (affected--) {
        if (target->get_owning_side() == our_group)
            friendlyDamage += get_damage_value(eSpellChainLightning, damage,
                                                current_hero, target);
        else
            enemyDamage += get_damage_value(eSpellChainLightning, damage,
                                             enemy_hero, target);
        gpCombatManager->ArmyEffected[target->get_owning_side()][target->index] = true;
        long hex = gpCombatManager->GetNextChainLightningTarget(target, 0);
        if (!gpCombatManager->ValidHex(hex))
            break;
        target = gpCombatManager->cell[hex].get_army();
        damage = damage / 2;
    }
    return get_mass_damage_effect(enemyDamage, friendlyDamage);
}

void type_AI_spellcaster::consider_chain_lightning(type_spell_choice& choice) const
{
    long targetSide = 1 - our_group;
    for (long i = 0; i < gpCombatManager->numArmies[targetSide]; ++i) {
        army* target = &gpCombatManager->Armies[targetSide][i];
        long creatureCast = is_creature_spell != 0;
        if (!target->Is(creatureImmobilized)
                && gpCombatManager->ValidSpellTargetArmy(eSpellChainLightning,
                                                   our_group, target, true,
                                                   creatureCast)) {
            long value = get_chain_lightning_value(choice.power,
                                                    choice.mastery, target);
            if (value > choice.value) {
                choice.value = value;
                choice.target_hex = target->gridIndex;
                choice.cast_now = true;
            }
        }
    }
}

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

long type_AI_spellcaster::get_age_value(const army* enemy, type_enchant_data caster) const
{
    if (win_likely)
        return 0;
    return enemy->get_total_combat_value(estimate.lowest_attack,
                                         estimate.lowest_defense) / 3;
}

long type_AI_spellcaster::get_attack_boost_value(const army* our_army,
    const army* enemy, long old_damage, long duration, double increase) const
{
    long new_damage = static_cast<long>(old_damage * increase);
    long enemyHits = enemy->get_total_hit_points(false);
    if (new_damage > enemyHits) {
        new_damage = enemyHits;
        increase = static_cast<double>(enemyHits) / old_damage;
    }
    if (new_damage <= old_damage)
        return 0;
    double modifier = get_duration(duration, our_army->Is(creatureDone));
    double total = static_cast<double>(our_army->get_total_combat_value(
        estimate.lowest_attack, estimate.lowest_defense));
    return static_cast<long>((sqrt(increase) - 1.0) * total * modifier);
}

long type_AI_spellcaster::get_attack_boost_value(const army* our_army,
    const army* enemy, long duration, double increase) const
{
    long old_damage = our_army->get_average_damage(*enemy, our_army->can_shoot(NULL),
        our_army->numTroops, true, 0);
    return get_attack_boost_value(our_army, enemy, old_damage, duration, increase);
}

long type_AI_spellcaster::get_bless_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL || our_army->get_AI_target_time() > 1)
        return 0;
    double average = our_army->get_average_damage();
    long blessed = akSpellTraits[eSpellBless].m_mastery_bonus[caster.mastery]
                   + our_army->sMonInfo.damageHighBound;
    double increase = blessed / average;
    return get_attack_boost_value(our_army, enemy, caster.duration, increase);
}

// Frenzy is the only member of the boost family that SIMULATES: it
// prices the stack's swing before the exchange, runs one
// simulate_attack to find out how much of the stack survives to swing
// again, and adds the second (halved for a shooter that already strikes
// twice) swing to the first. The ratio of the two-swing total to the
// one-swing total is then the same `factor` get_bless_value builds, and
// the tail is the shared `(sqrt(factor) - 1) * total * scale` ladder.
// `caster` reaches the body only through its duration. No traits row at
// all - the mastery bonus never enters the price.

long type_AI_spellcaster::get_frenzy_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL || our_army->get_AI_target_time() > 1)
        return 0;
    bool ranged = our_army->can_shoot(NULL);
    long our_hits = our_army->get_total_hit_points(false);
    long enemy_hits = enemy->get_total_hit_points(false);
    long oldDamage = AI_get_attack_damage(*our_army, our_hits, *enemy, ranged, 0);
    estimate.simulate_attack(*our_army, our_hits, *enemy, enemy_hits, ranged, 0);
    if (our_hits == 0)
        return 0;
    long newDamage = AI_get_attack_damage(*our_army, our_hits, *enemy, ranged, 0);
    if (ranged && our_army->Is(creatureTwoAttacks))
        newDamage /= 2;
    double increase = quotient(static_cast<double>(newDamage + oldDamage),
                               static_cast<double>(oldDamage));
    return get_attack_boost_value(our_army, enemy, caster.duration, increase);
}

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

long type_AI_spellcaster::get_blood_lust_value(const army* our_army, type_enchant_data caster) const
{
    if (!our_army->can_shoot(NULL)) {
        const army* enemy = our_army->get_AI_target();
        if (enemy != NULL
                && our_army->get_AI_target_time() <= 1) {
            long bonus = akSpellTraits[eSpellBloodLust].m_mastery_bonus[caster.mastery];
            return get_attack_skill_value(our_army, enemy, caster.duration, bonus);
        }
    }
    return 0;
}

long type_AI_spellcaster::get_mirth_value(const army* our_army, type_enchant_data caster) const
{
    if (our_army->Is(creatureNoMorale))
        return 0;
    long bonus = akSpellTraits[eSpellMirth].m_mastery_bonus[caster.mastery];
    double increase = AI_value_of_morale(our_army->GetMorale(true), bonus);
    if (increase == 0.0)
        return 0;
    double scale = get_duration(caster.duration, our_army->Is(creatureDone));
    double modifier = static_cast<double>(our_army->get_total_combat_value(estimate.lowest_attack,
                                                                        estimate.lowest_defense));
    return static_cast<long>(modifier * scale * increase);
}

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
    double increase = -AI_value_of_morale(enemy->GetMorale(true), -change);
    if (increase == 0.0)
        return 0;
    if (caster.check_resistance) {
        long creatureCast = is_creature_spell != 0;
        increase = increase * gpCombatManager->SpellCastWorkChance(eSpellSorrow, our_group, enemy,
                                                               false, true, creatureCast);
    }
    double scale = get_duration(caster.duration, enemy->Is(creatureDone));
    double modifier = static_cast<double>(enemy->get_total_combat_value(estimate.lowest_attack,
                                                                     estimate.lowest_defense));
    return static_cast<long>(modifier * scale * increase);
}

// The doubling is HoMM3's luck rule read backwards. Bad luck halves a
// strike and good luck doubles it, so the pricer runs the same
// `(sqrt(factor) - 1) * total * scale` tail twice: once over the HALF
// damage the stack's standing NEGATIVE luck is costing it, once over
// the FULL damage its resulting POSITIVE luck would add - each
// weighted by how many luck points that arm actually moves and
// divided by 24, which is the per-point chance a lucky strike fires.
long type_AI_spellcaster::get_fortune_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL || our_army->get_AI_target_time() > 1)
        return 0;
    long bonus = akSpellTraits[eSpellFortune].m_mastery_bonus[caster.mastery];
    long luck = our_army->GetLuck(false);
    long average_damage = our_army->get_average_damage(*enemy, our_army->can_shoot(NULL),
                                               our_army->numTroops, false, 0);
    long strikes;
    long value = 0;
    if (luck >= 3)
        return 0;
    if (bonus + luck <= -3)
        return 0;
    if (bonus + luck > 3)
        bonus = 3 - luck;
    if (luck < 0) {
        if (bonus + luck > 0)
            strikes = -luck;
        else
            strikes = bonus;
        value = get_attack_boost_value(our_army, enemy,
            average_damage / 2, caster.duration, 2.0) * strikes / 24;
    }
    if (bonus + luck > 0) {
        if (luck < 0)
            strikes = bonus + luck;
        else
            strikes = bonus;
        value += get_attack_boost_value(our_army, enemy,
            average_damage, caster.duration, 2.0) * strikes / 24;
    }
    return value;
}

long type_AI_spellcaster::get_defense_boost_value(const army* our_army, const army* enemy, long duration, double increase) const
{
    long old_damage = enemy->get_average_damage(*our_army, enemy->can_shoot(NULL),
                                            enemy->numTroops, false, 0);
    long reduced = static_cast<long>(static_cast<double>(old_damage) / increase);
    long hits = our_army->get_total_hit_points(false);
    if (old_damage > hits) {
        increase = static_cast<double>(hits) / static_cast<double>(reduced);
        old_damage = hits;
    }
    if (reduced >= old_damage)
        return 0;
    if (win_likely) {
        if (our_army->get_AI_expected_damage() + our_army->residualDamage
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

// The SpellCastWorkChance creature-spell flag is a named local.
long type_AI_spellcaster::get_disease_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    double total = static_cast<double>(enemy->get_total_combat_value(estimate.lowest_attack,
                                                                     estimate.lowest_defense));
    long value = static_cast<long>((total - total * 0.9)
                                   * static_cast<double>(caster.duration));
    if (caster.check_resistance) {
        long creatureCast = is_creature_spell != 0;
        value = static_cast<long>(
            gpCombatManager->SpellCastWorkChance(eSpellWeakness, our_group, enemy, false, true,
                                                 creatureCast) * value);
    }
    return value;
}

long type_AI_spellcaster::get_prayer_value(const army* our_army, type_enchant_data caster) const
{
    long bonus = akSpellTraits[eSpellPrayer].m_mastery_bonus[caster.mastery];
    const army* target = our_army->get_AI_target();
    long value = get_defense_skill_value(our_army, caster.duration, bonus);
    value += get_speed_value(our_army, bonus, caster.duration);
    if (target != NULL
            && our_army->get_AI_target_time() == 1)
        value += get_attack_skill_value(our_army, target, caster.duration, bonus);
    return value;
}

long type_AI_spellcaster::get_precision_value(const army* our_army, type_enchant_data caster) const
{
    if (our_army->can_shoot(NULL)) {
        const army* enemy = our_army->get_AI_target();
        if (enemy != NULL
                && our_army->get_AI_target_time() <= 1) {
            long bonus = akSpellTraits[eSpellPrecision].m_mastery_bonus[caster.mastery];
            return get_attack_skill_value(our_army, enemy, caster.duration, bonus);
        }
    }
    return 0;
}

long type_AI_spellcaster::get_air_shield_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = ranged_enemies[our_army->index].enemy;
    if (enemy == NULL)
        return 0;
    long melee = melee_enemies[our_army->index].total_damage;
    long ranged = ranged_enemies[our_army->index].total_damage;
    double ratio = static_cast<double>(ranged + melee)
        / static_cast<double>(ranged * akSpellTraits[eSpellAirShield].m_mastery_bonus[caster.mastery] / 100
                              + melee);
    return get_defense_boost_value(our_army, enemy, caster.duration, ratio);
}

long type_AI_spellcaster::get_shield_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = melee_enemies[our_army->index].enemy;
    if (enemy == NULL)
        return 0;
    long ranged = ranged_enemies[our_army->index].total_damage;
    long melee = melee_enemies[our_army->index].total_damage;
    double ratio = static_cast<double>(melee + ranged)
        / static_cast<double>(melee * akSpellTraits[eSpellShield].m_mastery_bonus[caster.mastery] / 100
                              + ranged);
    return get_defense_boost_value(our_army, enemy, caster.duration, ratio);
}

long type_AI_spellcaster::get_slayer_value(const army* our_army, type_enchant_data caster) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy != NULL && our_army->get_AI_target_time() <= 1) {
        if (enemy->Is(creatureKing1)
                || (enemy->Is(creatureKing2)
                    && caster.mastery >= eMasteryAdvanced)
                || (enemy->Is(creatureKing3)
                    && caster.mastery >= eMasteryExpert)) {
            return get_attack_skill_value(our_army, enemy, caster.duration,
                                          akSpellTraits[eSpellSlayer]
                                              .m_mastery_bonus[caster.mastery]);
        }
    }
    return 0;
}

long type_AI_spellcaster::get_tough_skin_value(const army* our_army, type_enchant_data caster) const
{
    return get_defense_skill_value(our_army, caster.duration,
                                   akSpellTraits[eSpellStoneSkin].m_mastery_bonus[caster.mastery]);
}

long type_AI_spellcaster::get_disruptive_ray_value(const army* enemy, type_enchant_data caster) const
{
    const combatManager* combat = gpCombatManager;
    const army* our_army = combat->Armies[our_group];
    if (estimate.kills_only)
        return 0;
    long count = combat->numArmies[our_group];
    long i;
    for (i = 0; i < count; i++)
        if (our_army[i].get_AI_target() == enemy)
            break;
    if (i == count)
        return 0;
    long bonus = akSpellTraits[eSpellDisruptingRay].m_mastery_bonus[caster.mastery];
    double total = static_cast<double>(enemy->get_total_combat_value(estimate.lowest_attack,
                                                                     estimate.lowest_defense));
    long value = static_cast<long>(
        total - total * sqrt(1.0 - static_cast<double>(bonus) * 0.05));
    if (caster.check_resistance) {
        long creatureCast = is_creature_spell != 0;
        value = static_cast<long>(
            gpCombatManager->SpellCastWorkChance(eSpellDisruptingRay, our_group, enemy, false, true,
                                                 creatureCast) * value);
    }
    return value;
}

long type_AI_spellcaster::get_weakness_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) != 0 && !estimate.kills_only) {
        const army* target = enemy->get_AI_target();
        if (target != NULL
                && enemy->get_AI_target_time() <= 1) {
            long change = min(
                static_cast<int>(akSpellTraits[eSpellWeakness]
                                     .m_mastery_bonus[caster.mastery]),
                static_cast<int>(enemy->sMonInfo.attackSkill));
            return get_attack_skill_value(enemy, target, caster.duration, change);
        }
    }
    return 0;
}

long type_AI_spellcaster::get_misfortune_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) == 0)
        return 0;
    if (estimate.kills_only)
        return 0;
    long change = akSpellTraits[eSpellMisfortune].m_mastery_bonus[caster.mastery];
    double increase = -AI_value_of_luck(enemy->GetLuck(true), -change);
    if (increase == 0.0)
        return 0;
    if (caster.check_resistance) {
        long creatureCast = is_creature_spell != 0;
        increase = increase * gpCombatManager->SpellCastWorkChance(eSpellMisfortune, our_group, enemy,
                                                               false, true, creatureCast);
    }
    double scale = get_duration(caster.duration, enemy->Is(creatureDone));
    double modifier = static_cast<double>(enemy->get_total_combat_value(estimate.lowest_attack,
                                                                     estimate.lowest_defense));
    return static_cast<long>(modifier * scale * increase);
}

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
        combat_value = static_cast<long>((0.5 - sqrt(static_cast<double>(bonus) / 400.0))
                                  * static_cast<double>(combat_value));
    } else {
        double scale = get_duration(caster.duration, enemy->Is(creatureDone));
        combat_value = static_cast<long>(static_cast<double>(combat_value) * scale);
    }
    if (caster.check_resistance) {
        long creatureCast = is_creature_spell != 0;
        combat_value = static_cast<long>(
            gpCombatManager->SpellCastWorkChance(eSpellBlind, our_group, enemy, false, true,
                                                 creatureCast) * combat_value);
    }
    return combat_value;
}

long type_AI_spellcaster::get_move_order_change_value(const army* our_army) const
{
    const army* enemy = our_army->get_AI_target();
    if (enemy == NULL)
        return 0;
    long ourValue = estimate.get_exchange_effect(*our_army, *enemy, 0);
    long enemyValue = -estimate.get_exchange_effect(*enemy, *our_army, 0);
    return ourValue - enemyValue;
}

// Muck and mire is priced as a SLOW: it reads the Slow mastery row for
// the speed it takes away and pushes the literal 0x36 into
// SpellCastWorkChance at the end, which is what pins both to
// eSpellSlow. The body is get_speed_value's shape run the other way
// round - the enemy is the one being slowed - and it prices two
// separate things, summing them into one running `value`:

//   - if the enemy is about to strike THIS turn (time == 1), the best
//     exchange any of our stacks that is targeting it could get instead
//     (the get_exchange_effect pair, exactly as in get_speed_value);
//   - if the enemy is a walker, the turns of approach the slow buys us,
//     priced through the same `(odds - t + 1) * total / odds` ladder
//     get_speed_value closes with.

// The delay uses this TU's overwrite-the-variable shape twice over:
// `new_time` is turned into a DELTA against `time`, capped at the
// spell's remaining turns, then turned back into an absolute time by
// adding `time` again before the odds cap.

// The null-target test is inverted so the zero arm comes first, and the army
// pointer is hoisted out of the loop with `j++, our_army++` in the
// increment, as in set_melee_enemies.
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
    long newSpeed = akSpellTraits[eSpellSlow].m_mastery_bonus[caster.mastery] * current_speed / 100;
    if (newSpeed < 1)
        newSpeed = 1;
    if (attack_time == 1) {
        const army* ourArmy = &gpCombatManager->Armies[our_group][0];
        for (long i = 0; i < gpCombatManager->numArmies[our_group]; i++, ourArmy++) {
            if (ourArmy->get_AI_target() != enemy || ourArmy->cannot_attack())
                continue;
            if (ourArmy->GetSpeed() > current_speed)
                continue;
            if (ourArmy->GetSpeed() <= newSpeed)
                continue;
            long effect = get_move_order_change_value(ourArmy);
            if (effect > combat_value)
                combat_value = effect;
        }
    }
    if (!enemy->can_shoot(NULL)) {
        long newTime = enemy->get_AI_target_time(newSpeed);
        newTime -= attack_time;
        if (newTime > turns)
            newTime = turns;
        if (newTime > 0) {
            long total = enemy->get_total_combat_value(estimate.lowest_attack,
                                                       estimate.lowest_defense);
            newTime += attack_time;
            if (newTime > estimate.rounds_left + 1)
                newTime = estimate.rounds_left + 1;
            combat_value += (estimate.rounds_left - attack_time + 1) * total / estimate.rounds_left
                     - (estimate.rounds_left - newTime + 1) * total / estimate.rounds_left;
        }
    }
    if (caster.check_resistance) {
        long creatureCast = is_creature_spell != 0;
        combat_value = static_cast<long>(
            gpCombatManager->SpellCastWorkChance(eSpellSlow, our_group, enemy, false, true,
                                                 creatureCast) * combat_value);
    }
    return combat_value;
}

long type_AI_spellcaster::get_poison_value(const army* enemy, type_enchant_data caster) const
{
    if (win_likely)
        return 0;
    long damage = (enemy->sMonInfo.hitPoints - enemy->residualDamage) / 2;
    return enemy->get_loss_combat_value(estimate.lowest_attack,
                                        estimate.lowest_defense,
                                        enemy->can_shoot(NULL), damage,
                                        estimate.kills_only);
}

long type_AI_spellcaster::get_speed_value(const army* our_army, long increase, long duration) const
{
    if (our_army->get_AI_target() == NULL)
        return 0;
    if (win_likely)
        return 0;
    long turns = duration;
    if (our_army->Is(creatureDone))
        turns = duration - 1;
    if (turns == 0)
        return 0;
    long value = 0;
    long current_speed = our_army->GetSpeed();
    long new_speed = our_army->origSpeed + increase;
    long oldTime = our_army->get_AI_target_time();
    long newTime = our_army->get_AI_target_time(new_speed);
    if (newTime > estimate.rounds_left)
        return 0;
    if (newTime == 1) {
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
        value += (estimate.rounds_left - newTime + 1) * total / estimate.rounds_left
                 - (estimate.rounds_left - oldTime + 1) * total / estimate.rounds_left;
    }
    return value;
}

long type_AI_spellcaster::get_haste_value(const army* our_army, type_enchant_data caster) const
{
    return get_speed_value(our_army, caster.get_mastery_value(),
                           caster.duration);
}

// canShoot's bool result goes straight to get_loss_combat_value's bool
// parameter.
long type_AI_spellcaster::get_protection_value(const army* our_army,
    TSpellSchool school, long level, long duration, long amount) const
{
    if (!gpCombatManager->can_cast_spells(enemy_group, true))
        return 0;
    if (win_likely)
        return 0;
    if (our_army->Is(creatureClone))
        return 0;
    long enemy_power = gpCombatManager->iSideSpellPower[enemy_group];
    long value = 0;
    bool ranged = our_army->can_shoot(NULL);
    long total_hits = our_army->get_total_hit_points(false);
    armyGroup* enemy_army_group = gpCombatManager->ArmyGroups[enemy_group];
    TSkillMastery enemy_mastery;
    for (long i = 0; i < kNumSpells; i++) {
        if ((school & akSpellTraits[i].m_school) == 0)
            continue;
        if ((akSpellTraits[i].m_flags & SPELL_FLAG_DAMAGE) == 0)
            continue;
        if ((akSpellTraits[i].m_flags & 1) == 0)
            continue;
        if (akSpellTraits[i].m_level > level)
            continue;
        if (!enemy_hero->SpellIsAvailable(i))
            continue;
        if (!gpCombatManager->ValidSpellTargetArmy(i, enemy_group, our_army, true, 0))
            continue;
        enemy_mastery = enemy_hero->get_spell_level(SpellID(i), gpCombatManager->m_magicTerrain);
        long manaCost = enemy_hero->GetManaCost(
            i, enemy_army_group, gpCombatManager->m_magicTerrain);
        if (manaCost > enemy_hero->mana)
            continue;
        long damage = akSpellTraits[i].m_mastery_bonus[enemy_mastery]
            + akSpellTraits[i].m_power_factor * enemy_power;
        damage = gpCombatManager->ModifySpellDamage(
            damage, i, current_hero, enemy_hero, our_army, false);
        if (damage == 0)
            continue;
        long reduction = damage * amount / 100;
        if (damage > total_hits)
            damage = total_hits;
        if (reduction >= damage)
            continue;
        long blocked = static_cast<long>(
            gpCombatManager->SpellCastWorkChance(i, enemy_group, our_army, false, true, 0)
            * (damage - reduction));
        long loss = our_army->get_loss_combat_value(estimate.lowest_attack,
                                                    estimate.lowest_defense,
                                                    ranged, blocked, false);
        if (loss > value)
            value = loss;
    }
    return static_cast<long>(static_cast<double>(value)
        * get_duration(duration, our_army->Is(creatureDone)));
}

long type_AI_spellcaster::get_air_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolAir, 5, caster.duration,
        akSpellTraits[eSpellProtectionFromAir].m_mastery_bonus[caster.mastery]);
}

long type_AI_spellcaster::get_fire_protection_value(const army* our_army, type_enchant_data caster) const
{
    return get_protection_value(
        our_army, eSchoolFire, 5, caster.duration,
        akSpellTraits[eSpellProtectionFromFire].m_mastery_bonus[caster.mastery]);
}

long type_AI_spellcaster::get_earth_protection_value(const army* our_army, type_enchant_data caster) const
{
    long amount = caster.get_mastery_value();
    return get_protection_value(our_army, eSchoolEarth, 5, caster.duration, amount);
}

long type_AI_spellcaster::get_water_protection_value(const army* our_army, type_enchant_data caster) const
{
    long amount = caster.get_mastery_value();
    return get_protection_value(our_army, eSchoolWater, 5, caster.duration, amount);
}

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

long type_AI_spellcaster::get_cancel_value(army& current_army, bool bad_spells_only) const
{
    long total = 0;
    for (SpellID spell = eSpellFirstCombatSpell;
         spell < kNumSpellsAndCreatureEffects; spell = SpellID(spell + 1)) {
        long duration = current_army.get_spell_time(spell);
        if (duration == 0)
            continue;
        if (bad_spells_only) {
            if (akSpellTraits[spell].m_karma >= 0)
                continue;
        } else {
            if (spell == eSpellPoison)
                continue;
        }
        type_enchant_func valueOf = get_enchantment_function(spell);
        if (valueOf == NULL)
            continue;
        type_enchant_data caster(spell,
                                 current_army.get_spell_level(spell),
                                 duration, duration);
        caster.check_resistance = false;
        current_army.CancelIndividualSpell(spell);
        long ours = current_army.get_owning_side() == our_group;
        long bad = akSpellTraits[spell].m_karma < 0;
        if (bad == ours)
            total += (enemy_caster->*valueOf)(&current_army, caster);
        else
            total -= (this->*valueOf)(&current_army, caster);
    }
    return total;
}

long type_AI_spellcaster::get_dispel_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    return get_cancel_value(current_army, false);
}

long type_AI_spellcaster::get_cure_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    long value = get_cancel_value(current_army, true);
    int mastery = caster.get_mastery_value();
    int damage = our_army->residualDamage;
    int healed = min(mastery + akSpellTraits[eSpellCure].m_power_factor * caster.power,
                       damage);
    if (win_likely) {
        if (our_army->residualDamage + our_army->get_AI_expected_damage()
                < our_army->sMonInfo.hitPoints)
            healed = 0;
    }
    if (healed > 0)
        value = static_cast<long>(
            our_army->get_unit_combat_value(estimate.lowest_attack,
                                            estimate.lowest_defense,
                                            our_army->can_shoot(NULL), NULL)
            * healed / our_army->sMonInfo.hitPoints + value);
    return value;
}

long type_AI_spellcaster::get_antimagic_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    long value = get_cancel_value(current_army, false);
    value += get_protection_value(our_army, eSchoolAll,
                                  akSpellTraits[eSpellAntiMagic].m_mastery_bonus[caster.mastery],
                                  caster.duration, 0);
    return value;
}

long type_AI_spellcaster::get_backlash_value(const army* our_army, type_enchant_data caster) const
{
    army current_army = *our_army;
    return get_protection_value(our_army, eSchoolAll, 5, caster.duration,
                                (50 - caster.get_mastery_value()) * 2);
}

// The griffins are the special cases, and they are what pin their two
// enumerators: the Griffin already retaliates twice, so each bought
// retaliation is worth double (`mult = 2`), while the Royal Griffin
// retaliates without limit and the spell is worth nothing to it.

// The second creatureId test is bit 15 (attacks twice) crossed with bit 2
// (shoots) clear: a melee double-attacker gets one more swing out of the
// deal than a shooter does.
long type_AI_spellcaster::get_counterstroke_value(const army* our_army, type_enchant_data caster) const
{
    long mult = 1;
    if (our_army->armyType == eCreatureGriffin)
        mult = 2;
    if (our_army->armyType == eCreatureRoyalGriffin)
        return 0;
    if (win_likely)
        return 0;
    long bonus = akSpellTraits[eSpellCounterstrike].m_mastery_bonus[caster.mastery];
    long extra = min(melee_enemies[our_army->index].count - mult, bonus);
    if (extra <= 0)
        return 0;
    const army* target = melee_enemies[our_army->index].enemy;
    if (target == NULL)
        return 0;
    long ourHits = our_army->get_total_hit_points(false);
    ourHits -= target->get_average_damage(*our_army, false, target->numTroops, true, 0);
    if (ourHits <= 0)
        return 0;
    long enemy_hits = target->get_total_hit_points(false);
    long totalDamage = our_army->get_average_damage(*target, false, our_army->numTroops, true, 0);
    long newDamage = AI_get_attack_damage(*our_army, ourHits, *target, false, 0);
    if (newDamage > enemy_hits)
        newDamage = enemy_hits;
    totalDamage += newDamage * mult;
    if (our_army->Is(creatureTwoAttacks) && !our_army->Is(creatureShootingArmy))
        totalDamage += newDamage;
    long combined = newDamage * extra + totalDamage;
    double increase = static_cast<double>(combined) / static_cast<double>(totalDamage);
    return get_attack_boost_value(our_army, target, caster.duration, increase);
}

// The Efreet Sultan already carries a fire shield, so its own casting
// is docked a flat 20 off the mastery row before the `<= 0` bail.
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

long type_AI_spellcaster::get_traitor_value(const army* enemy, const army* target) const
{
    bool ranged = enemy->can_shoot(NULL);
    if (target->get_owning_side() == our_group)
        return 0;
    long enemyHits = enemy->get_total_hit_points(false);
    long enemyDamage = enemyHits;
    long target_hits = target->get_total_hit_points(false);
    long targetDamage = target_hits;
    estimate.simulate_attack(*enemy, enemyHits, *target, target_hits, ranged, 0);
    enemyDamage -= enemyHits;
    targetDamage -= target_hits;
    long value = enemy->get_loss_combat_value(estimate.lowest_attack, estimate.lowest_defense,
                                              ranged, enemyDamage,
                                              estimate.kills_only);
    return value + target->get_loss_combat_value(estimate.lowest_attack, estimate.lowest_defense,
                                                 ranged, targetDamage,
                                                 estimate.kills_only);
}

long type_AI_spellcaster::get_berserk_value(const army* enemy, type_enchant_data caster) const
{
    army_array targets;
    if (win_likely)
        return 0;
    enemy->get_berserk_targets(targets);
    if (targets.size() == 0)
        return 0;
    long total = 0;
    for (unsigned i = 0; i < targets.size(); i++)
        total += get_traitor_value(enemy, targets[i]);
    return total / targets.size();
}

long type_AI_spellcaster::get_hypnotize_value(const army* enemy, type_enchant_data caster) const
{
    if (win_likely || enemy->cannot_attack())
        return 0;
    long total = 0;
    const army* enemyRow = gpCombatManager->Armies[enemy_group];
    long turns = min(durations[caster.mastery],
                       estimate.rounds_left);
    if (enemy->Is(creatureDone))
        turns--;
    if (turns == 0)
        return 0;
    gpSearchArray->SeedCombatPosition(enemy, our_group, enemy->sMonInfo.speed * turns, false, -1);
    long count = gpCombatManager->numArmies[enemy_group];
    for (; count-- > 0; enemyRow++) {
        if (enemyRow == enemy)
            continue;
        if (enemyRow->Is(creatureImmobilized))
            continue;
        if (!gpCombatManager->cell[enemyRow->gridIndex].bValidMove)
            continue;
        total = max(get_traitor_value(enemy, enemyRow), total);
    }
    return total;
}

void type_AI_spellcaster::consider_single_enchantment(type_spell_choice& choice, long group) const
{
    type_enchant_func value_func = get_enchantment_function(choice.spell);
    const army* best = NULL;
    for (long i = 0; i < gpCombatManager->numArmies[group]; i++) {
        const army* target = &gpCombatManager->Armies[group][i];
        if (target->cannot_attack())
            continue;
        long creatureCast = is_creature_spell != 0;
        if (!gpCombatManager->ValidSpellTargetArmy(choice.spell, our_group, target, true,
                                             creatureCast))
            continue;
        if (target->get_spell_time(choice.spell))
            continue;
        long value = (this->*value_func)(target, choice);
        if (target->get_spell_time(eSpellMagicMirror)
                && group != our_group && value > 0
                && choice.spell != eSpellDispel)
            value = (50 - target->getMagicMirrorChance()) * value * 2 / 100;
        if (value > choice.value) {
            best = target;
            choice.value = value;
            choice.target_hex = target->gridIndex;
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
    if (choice.spell == eSpellHaste)
        choice.cast_now = true;
}

// The per-stack value goes through get_enchantment_function's
// pointer-to-member, so `*choice` is SLICED by value onto the stack
// exactly as in get_caliph_value: the family's second parameter is a
// type_enchant_data, and a type_spell_choice derives from it.

void type_AI_spellcaster::consider_enchantment(type_spell_choice& choice, long group) const
{
    if (SpellTargetsASingleArmy(choice.spell, choice.mastery)) {
        consider_single_enchantment(choice, group);
        return;
    }
    type_enchant_func valueOf = get_enchantment_function(choice.spell);
    long value = 0;
    for (long i = 0; i < gpCombatManager->numArmies[group]; i++) {
        const army* target = &gpCombatManager->Armies[group][i];
        if (target->cannot_attack())
            continue;
        if (target->get_spell_time(choice.spell))
            continue;
        long creatureCast = is_creature_spell != 0;
        if (gpCombatManager->ValidSpellTargetArmy(choice.spell, our_group, target, true,
                                            creatureCast))
            value += (this->*valueOf)(target, choice);
    }
    choice.cast_now = true;
    choice.value = value;
}

// Teleport is priced by SIMULATION, not by a formula: for each of our walkers
// that the spell would actually land on, ask choose_melee_action what the stack
// is worth staying put (melee_only
// 0) and what it would be worth allowed to relocate (melee_only 1), and
// take the difference. The two calls leave combatManager's scratch answer
// behind, which is why the body then reads giNextAction, giNextActionGridIndex
// and giNextActionExtra rather than anything it computed itself:
// COMBAT_ACTION_ARMY_MELEE_ATTACK is the order that relocates,
// giNextActionGridIndex is the hex chosen, and giNextActionExtra is what lands
// in choice.second_target_hex.

// Those calls also PERTURB the AI target state for both sides, so the
// body latches a flag the first time it commits to one and re-runs
// combatManager::find_AI_targets for group 0 and 1 on the way out. The
// flag is set before the first choose_melee_action, not after the
// choice is taken - the damage is done by asking, not by accepting.

void type_AI_spellcaster::consider_teleport(type_spell_choice& choice) const
{
    bool moved = false;
    const army* ourArmy = gpCombatManager->Armies[our_group];
    long count = gpCombatManager->numArmies[our_group];
    for (; count-- > 0; ++ourArmy) {
        if (ourArmy->Is(creatureImmobilized))
            continue;
        if (ourArmy->Is(creatureDone))
            continue;
        long creatureCast = is_creature_spell != 0;
        if (!gpCombatManager->ValidSpellTargetArmy(eSpellTeleport, our_group, ourArmy, true,
                                             creatureCast))
            continue;
        if (ourArmy->can_shoot(NULL))
            continue;
        moved = true;
        long old_value = gpCombatManager->choose_melee_action(ourArmy, false, false, our_group);
        long gain = gpCombatManager->choose_melee_action(ourArmy, true, false, our_group)
                    - old_value;
        if (gpCombatManager->giNextAction != COMBAT_ACTION_ARMY_MELEE_ATTACK)
            continue;
        if (gpCombatManager->giNextActionGridIndex == ourArmy->gridIndex)
            continue;
        if (gain <= choice.value)
            continue;
        choice.value = gain;
        choice.target_hex = ourArmy->gridIndex;
        choice.second_target_hex = gpCombatManager->giNextActionExtra;
        choice.cast_now =
            ourArmy == gpCombatManager->get_current_army()
            || ourArmy->IsIncapacitated()
            || is_last_action();
    }
    if (moved) {
        for (long group = 0; group < combatManager::NUM_SIDES; group++)
            gpCombatManager->find_AI_targets(group, NULL, false, estimate, NULL);
    }
}

// Resurrection and Animate Dead share one pricer: for each of our own
// stacks the spell would land on, how many creatures come back and what
// are they worth.

// Two refusals shaped by the AI's own caution: a stack the spell would
// more than refill that has lost less than three quarters of its troops
// is not worth healing unless the fight is already decided, and BASIC
// Resurrection is refused outright in a decided fight. A won fight (our
// live value ahead and the odds ladder at its bottom rung) doubles the
// value.

// The trailing choice.cast_now is consider_teleport's test once more,
// here with win_likely standing in for its IsIncapacitated call.

// The existing healable count is clamped through min rather than a second
// healed variable.
void type_AI_spellcaster::consider_resurrect(type_spell_choice& choice) const
{
    const army* ourArmy = gpCombatManager->Armies[our_group];
    long count = gpCombatManager->numArmies[our_group];
    for (; count-- > 0; ++ourArmy) {
        long creatureCast = is_creature_spell != 0;
        if (!gpCombatManager->ValidSpellTargetArmy(choice.spell, our_group, ourArmy, true,
                                             creatureCast))
            continue;
        long hex = ourArmy->gridIndex;
        if (gpCombatManager->find_resurrection_target(
                choice.spell, our_group, hex, false)
                != ourArmy) {
            if (!ourArmy->Is(creatureDoubleWide))
                continue;
            hex = ourArmy->get_second_grid_index();
            if (gpCombatManager->find_resurrection_target(
                    choice.spell, our_group, hex, false)
                    != ourArmy)
                continue;
        }
        long healable = (akSpellTraits[choice.spell].m_power_factor * choice.power
                         + akSpellTraits[choice.spell].m_mastery_bonus[choice.mastery])
                        / ourArmy->sMonInfo.hitPoints;
        long dead = ourArmy->origNumTroops - ourArmy->numTroops;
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
        long value = static_cast<long>(
            ourArmy->get_unit_combat_value(estimate.lowest_attack,
                                            estimate.lowest_defense,
                                            ourArmy->can_shoot(NULL), NULL)
            * healable);
        if (estimate.awake_friendly_value > estimate.awake_enemy_value && estimate.rounds_left <= 1)
            value += value;
        if (value <= choice.value)
            continue;
        choice.value = value;
        choice.target_hex = hex;
        choice.cast_now =
            ourArmy == gpCombatManager->get_current_army()
            || win_likely
            || is_last_action();
    }
}

// The three-argument Sacrifice pricer: given ONE stack to heal and the
// hex it stands on, find the friendly stack that is worth the least to
// spend on it. The victim's own combat value is subtracted from the
// resurrection it buys, so a stack only gets sacrificed when the trade
// is positive.

// The count it resurrects is the spell's mastery row plus the VICTIM's
// per-creature hit points (akCreatureTypeTraits[..].hitPoints) plus the
// caster's power, all scaled by how many of the victim there are and
// divided by the healed stack's own hit points.

void type_AI_spellcaster::consider_sacrifice(type_spell_choice& choice, const army* healed_army, long target_hex) const
{
    army* target = gpCombatManager->Armies[our_group];
    long count = gpCombatManager->numArmies[our_group];
    for (; count-- > 0; ++target) {
        if (target->Is(creatureImmobilized))
            continue;
        if (target == healed_army)
            continue;
        long creatureCast = is_creature_spell != 0;
        if (!gpCombatManager->ValidSpellTargetArmy(choice.spell, our_group, target, false,
                                             creatureCast))
            continue;
        int resurrected = (choice.get_mastery_value()
                            + akCreatureTypeTraits[target->armyType].hitPoints
                            + choice.power)
                           * target->numTroops / healed_army->sMonInfo.hitPoints;
        int missing = healed_army->origNumTroops - healed_army->numTroops;
        if (resurrected > missing
                && missing < healed_army->origNumTroops * 3 / 4
                && !win_likely)
            continue;
        long healed = min(resurrected, missing);
        if (healed < 1)
            continue;
        long value = static_cast<long>(
            healed_army->get_unit_combat_value(estimate.lowest_attack,
                                               estimate.lowest_defense,
                                               target->can_shoot(NULL), NULL) * healed);
        value -= target->get_total_combat_value(estimate.lowest_attack,
                                                estimate.lowest_defense);
        if (value <= 0)
            continue;
        if (estimate.awake_friendly_value > estimate.awake_enemy_value && estimate.rounds_left <= 1)
            value += value;
        if (value <= choice.value)
            continue;
        choice.value = value;
        choice.target_hex = target_hex;
        choice.second_target_hex = target->gridIndex;
        choice.cast_now =
            healed_army == gpCombatManager->get_current_army()
            || win_likely
            || is_last_action();
    }
}

void type_AI_spellcaster::consider_sacrifice(type_spell_choice& choice) const
{
    const army* candidateHealedArmy = gpCombatManager->Armies[our_group];
    long count = gpCombatManager->numArmies[our_group];
    for (; count-- > 0; ++candidateHealedArmy) {
        long creatureCast = is_creature_spell != 0;
        if (!gpCombatManager->ValidSpellTargetArmy(
                choice.spell, our_group, candidateHealedArmy, true, creatureCast))
            continue;

        long candidateTargetHex = candidateHealedArmy->gridIndex;
        army* target = gpCombatManager->find_resurrection_target(
            choice.spell, our_group, candidateTargetHex, false);

        if (target != candidateHealedArmy) {
            if (!candidateHealedArmy->Is(creatureDoubleWide))
                continue;
            candidateTargetHex = candidateHealedArmy->get_second_grid_index();
            target = gpCombatManager->find_resurrection_target(
                choice.spell, our_group, candidateTargetHex, false);
            if (target != candidateHealedArmy)
                continue;
        }
        consider_sacrifice(choice, candidateHealedArmy, candidateTargetHex);
    }
}

long type_AI_spellcaster::get_clone_value(const army* our_army, type_enchant_data caster) const
{
    if (!win_likely) {
        if (!our_army->Is(creatureDone)) {
            const army* target = our_army->get_AI_target();
            if (target != NULL
                    && our_army->get_AI_target_time() <= 1) {
                long damage = our_army->get_average_damage(*target, our_army->can_shoot(NULL),
                                                           our_army->numTroops, true, 0);
                return target->get_loss_combat_value(estimate.lowest_attack,
                                                     estimate.lowest_defense,
                                                     target->can_shoot(NULL), damage,
                                                     estimate.kills_only);
            }
        }
    }
    return 0;
}

long type_AI_spellcaster::get_curse_value(const army* enemy, type_enchant_data caster) const
{
    if ((enemy_can_attack & (1 << enemy->index)) != 0 && !estimate.kills_only && !win_likely) {
        long value = enemy->get_total_combat_value(estimate.lowest_attack,
                                                   estimate.lowest_defense);
        double old_average = enemy->get_average_damage();
        double new_average = enemy->sMonInfo.damageLowBound - akSpellTraits[eSpellCurse].m_mastery_bonus[caster.mastery];
        if (new_average < 1.0)
            new_average = 1.0;
        double decrease = new_average / old_average;
        value = static_cast<long>(value - sqrt(decrease) * value);
        double scale = get_duration(caster.duration, enemy->Is(creatureDone));
        value = static_cast<long>(value * scale);
        if (caster.check_resistance) {
            long creatureCast = is_creature_spell != 0;
            value = static_cast<long>(
                gpCombatManager->SpellCastWorkChance(eSpellCurse, our_group, enemy, false, true,
                                                     creatureCast) * value);
        }
        return value;
    }
    return 0;
}

long type_AI_spellcaster::get_forgetfulness_value(const army* enemy, type_enchant_data caster) const
{
    if (enemy->can_shoot(NULL)) {
        if (!enemy->Is(creatureClone) && !estimate.kills_only && !win_likely) {
            double unit_value = enemy->get_unit_combat_value(estimate.lowest_attack,
                                                         estimate.lowest_defense, true, NULL);
            unit_value -= enemy->get_unit_combat_value(estimate.lowest_attack,
                                                   estimate.lowest_defense, false, NULL);
            double hits = enemy->get_total_hit_points(false);
            long value = static_cast<long>(hits * unit_value / enemy->sMonInfo.hitPoints);
            double scale = get_duration(caster.duration, enemy->Is(creatureDone));
            value = static_cast<long>(value * scale);
            if (caster.check_resistance) {
                long creatureCast = is_creature_spell != 0;
                value = static_cast<long>(
                    gpCombatManager->SpellCastWorkChance(eSpellForgetfulness, our_group, enemy,
                                                         false, true, creatureCast) * value);
            }
            return value;
        }
    }
    return 0;
}

long type_AI_spellcaster::unimplemented(const army* enemy,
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
    case eSpellMagicMirror:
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
    case eSpellCounterstrike:
        return &type_AI_spellcaster::get_counterstroke_value;
    case eSpellCure:
        return &type_AI_spellcaster::get_cure_value;
    case eSpellCurse:
        return &type_AI_spellcaster::get_curse_value;
    case eSpellDispel:
        return &type_AI_spellcaster::get_dispel_value;
    case eSpellDisruptingRay:
        return &type_AI_spellcaster::get_disruptive_ray_value;
    case eSpellMagicArrow:
    case eSpellIceBolt:
    case eSpellLightningBolt:
    case eSpellImplosion:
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
    case eSpellSlow:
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
    case eSpellHaste:
        return &type_AI_spellcaster::get_haste_value;
    case eSpellStoneSkin:
        return &type_AI_spellcaster::get_tough_skin_value;
    case eSpellWeakness:
        return &type_AI_spellcaster::get_weakness_value;
    case eSpellBind:
        return &type_AI_spellcaster::unimplemented;
    }
    return &type_AI_spellcaster::unimplemented;
}

// The value is then "what would our shooters be worth if the wall were
// not in the way", and it is proportional: `damage / (3 * total)` of
// each blocked shooter's combat value, where `total` is the whole
// castle's remaining strength summed over wallTargets and `damage` is
// what one cast takes off, capped at that total. A shooter with NO
// target at all counts its FULL value instead, but only while some
// segment is already at zero strength - which is what the running
// minimum is for.
void type_AI_spellcaster::consider_earthquake(type_spell_choice& choice) const
{
    if (our_group == 1)
        return;
    if (win_likely)
        return;
    if (gpCombatManager->fortificationLevel == eFortificationNone)
        return;
    long lowest = 0x7fff;
    long total = 0;
    for (long i = 0; i < kNumWallTargets; i++) {
        long strength = gpCombatManager->get_wall_strength(
            static_cast<TWallTargetId>(i));
        total += strength;
        lowest = min(lowest, strength);
    }
    if (total == 0)
        return;
    const army* enemy = gpCombatManager->Armies[enemy_group];
    long count = gpCombatManager->numArmies[enemy_group];
    for (; count-- > 0; ++enemy) {
        if (enemy->Is(creatureImmobilized))
            continue;
        if (enemy->armyType == eCreatureArrowTower)
            continue;
        if (combatManager::InCastle(enemy->gridIndex))
            break;
    }
    if (count < 0)
        return;
    long value = 0;
    const army* ourArmy = gpCombatManager->Armies[our_group];
    long damage = min(choice.get_mastery_value(), total);
    long remaining = gpCombatManager->numArmies[our_group];
    for (; remaining-- > 0; ++ourArmy) {
        // Immobilization is tested before the three spell influences; the
        // broader cannot_attack helper covers the remaining cases.
        if (ourArmy->Is(creatureImmobilized) || ourArmy->cannot_attack())
            continue;
        const army* target = ourArmy->get_AI_target();
        if (target == NULL) {
            if (lowest > 0)
                value += ourArmy->get_total_combat_value(estimate.lowest_attack,
                                                          estimate.lowest_defense);
            continue;
        }
        if (!ourArmy->can_shoot(NULL))
            continue;
        if (!gpCombatManager->ShotIsThroughWall(ourArmy, ourArmy->gridIndex,
                                                target->gridIndex))
            continue;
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
    long power = choice.get_mastery_value() * choice.power;
    if (estimate.kills_only) {
        choice.value = power * 1000;
    } else {
        TCreatureType summoned = get_elemental_type(choice.spell);
        choice.value = akCreatureTypeTraits[summoned].AI_value * power;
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
    case eSpellDestroyUndead:
    case eSpellArmageddon:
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
        break;
    }
    case eSpellEarthquake:
        consider_earthquake(choice);
        return;
    case eSpellFrostRing:
    case eSpellFireball:
    case eSpellInferno:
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
    if ((traits->m_flags
         & (SPELL_TARGET_ALWAYS_SINGLE | SPELL_TARGET_MASS_AT_ADVANCED
            | SPELL_TARGET_MASS_AT_EXPERT)) == 0)
        return;
    if (traits->m_karma >= 0)
        consider_enchantment(choice, our_group);
    if (traits->m_karma <= 0)
        consider_enchantment(choice, enemy_group);
}

void type_AI_spellcaster::set_melee_enemies()
{
    const army* our_army = &gpCombatManager->Armies[our_group][0];
    memset(melee_enemies, 0, sizeof(melee_enemies));
    for (long i = 0; i < gpCombatManager->numArmies[our_group]; i++) {
        if (our_army->cannot_attack() || our_army->get_spell_time(eSpellHypnotize))
            continue;
        const army* target = our_army->get_AI_target();
        if (!target || our_army->can_shoot(NULL) || our_army->get_AI_target_time() > 1)
            continue;
        melee_enemies[i].enemy = target;
        long damage = target->get_average_damage(*our_army, false, target->numTroops, false, 0);
        melee_enemies[i].damage = damage;
        melee_enemies[i].total_damage = damage;
        melee_enemies[i].count = 1;
    }
}

void type_AI_spellcaster::set_worst_enemies()
{
    for (long i = 0; i < gpCombatManager->numArmies[our_group]; i++) {
        worst_enemies[i] = melee_enemies[i];
        if (ranged_enemies[i].damage > worst_enemies[i].damage)
            worst_enemies[i] = ranged_enemies[i];
    }
}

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

void type_AI_spellcaster::find_enemy_attacks()
{
    can_be_attacked = 0;
    enemy_can_attack = 0;
    memset(worst_enemies, 0, sizeof(worst_enemies));
    memset(ranged_enemies, 0, sizeof(ranged_enemies));
    set_melee_enemies();
    const army* ourArmy = &gpCombatManager->Armies[our_group][0];
    for (long i = 0; i < gpCombatManager->numArmies[our_group]; i++, ourArmy++) {
        if (ourArmy->Is(creatureImmobilized))
            continue;
        if (ourArmy->armyType == eCreatureArrowTower)
            continue;
        army* enemy = &gpCombatManager->Armies[enemy_group][0];
        const army* meleeEnemy = melee_enemies[i].enemy;
        for (long j = 0; j < gpCombatManager->numArmies[enemy_group]; j++, enemy++) {
            if (enemy->cannot_attack())
                continue;
            if (enemy->get_spell_time(eSpellHypnotize))
                continue;
            if (enemy->armyType == eCreatureArrowTower)
                continue;
            if (enemy->get_total_hit_points(true) == 0)
                continue;
            if (enemy->can_shoot(NULL)) {
                add_enemy(ranged_enemies[i], ourArmy, enemy, true);
            } else {
                if (enemy == meleeEnemy)
                    continue;
                if ((enemy->get_AI_possible_targets() & (1 << i)) == 0)
                    continue;
                can_be_attacked |= 1 << j;
                add_enemy(melee_enemies[i], ourArmy, enemy, false);
            }
        }
    }
    set_worst_enemies();
}

long type_AI_spellcaster::get_ogre_mage_value(const army* target) const
{
    if (target->get_spell_time(eSpellBloodLust))
        return 0;
    TSkillMastery mastery = eMasteryAdvanced;
    if (spellIsExpertOnMagicTerrain(eSpellBloodLust,
                                   gpCombatManager->m_magicTerrain))
        mastery = eMasteryExpert;
    type_spell_choice choice(eSpellBloodLust, mastery, 6, 6);
    if (SpellTargetsASingleArmy(eSpellBloodLust, mastery))
        return get_blood_lust_value(target, choice);
    consider_enchantment(choice, our_group);
    return choice.value;
}

long type_AI_spellcaster::get_caliph_value(const army* target) const
{
    long total = 0;
    long count = 0;
    for (long spell = eSpellFirstCombatSpell; spell < kNumSpells; spell++) {
        if (!is_valid_caliph_spell(SpellID(spell), target))
            continue;
        TSkillMastery mastery = eMasteryAdvanced;
        if (spellIsExpertOnMagicTerrain(SpellID(spell),
                                       gpCombatManager->m_magicTerrain))
            mastery = eMasteryExpert;
        count++;
        type_enchant_func valueOf = get_enchantment_function(SpellID(spell));
        if (valueOf != NULL) {
            type_spell_choice choice(static_cast<SpellID>(spell),
                                      mastery, 6, 6);
            if (SpellTargetsASingleArmy(spell, mastery)) {
                total += (this->*valueOf)(target, choice);
            } else {
                consider_enchantment(choice, our_group);
                total += choice.value;
            }
        }
    }
    if (count == 0)
        return 0;
    return total / count;
}

long type_AI_spellcaster::getFaerieDragonSpellValue(
        long hex, long power, SpellID spell)
{
    TSkillMastery mastery = eMasteryAdvanced;
    if (spellIsExpertOnMagicTerrain(spell,
                                   gpCombatManager->m_magicTerrain))
        mastery = eMasteryExpert;

    type_spell_choice choice(spell,
                              mastery, power, power);
    army* target = gpCombatManager->cell[hex].get_army();
    long baseDamage;
    switch (spell) {
    case eSpellMagicArrow:
    case eSpellIceBolt:
    case eSpellLightningBolt:
    case eSpellImplosion:
        if (!target)
            return 0;
        return get_damage_spell_value(target, choice);

    case eSpellChainLightning:
        if (target) {
            long creatureCast = is_creature_spell != 0;
            if (!target->Is(creatureImmobilized)
                    && gpCombatManager->ValidSpellTargetArmy(
                        eSpellChainLightning, our_group, target, true,
                        creatureCast)) {
                return get_chain_lightning_value(power, mastery, target);
            }
        }
        return 0;

    case eSpellFrostRing:
    case eSpellFireball:
    case eSpellInferno:
    case eSpellMeteorShower:
        baseDamage = choice.get_mastery_value()
                      + akSpellTraits[spell].m_power_factor * power;
        return get_area_effect_value(spell, baseDamage, mastery, hex);
    }
    return 0;
}

// The scan itself: walk the OTHER side's stacks and answer "the fight
// is already decided" in win_likely unless some enemy is still mobile
// (creatureImmobilized, bit 21, clear), still alive, and not a siege
// weapon (creatureSiegeWeapon, bit 6, clear). The walk is the TU's
// `count-- > 0` pointer form, as in consider_teleport.
void type_AI_spellcaster::check_simulation()
{
    const army* enemy = gpCombatManager->Armies[enemy_group];
    long count = gpCombatManager->numArmies[enemy_group];
    for (; count-- > 0; ++enemy) {
        if (enemy->Is(creatureImmobilized))
            continue;
        if (enemy->get_total_hit_points(true) <= 0)
            continue;
        if (enemy->Is(creatureSiegeWeapon))
            continue;
        win_likely = false;
        return;
    }
    win_likely = true;
}

bool type_AI_spellcaster::spells_not_required() const
{
    if (!win_likely)
        return false;
    const army* ourArmy = gpCombatManager->Armies[our_group];
    long count = gpCombatManager->numArmies[our_group];
    for (; count-- > 0; ++ourArmy) {
        if (ourArmy->Is(creatureImmobilized))
            continue;
        if (ourArmy->armyType == eCreatureArrowTower)
            continue;
        if (ourArmy->get_AI_expected_damage() + ourArmy->residualDamage
                >= ourArmy->sMonInfo.hitPoints)
            return false;
    }
    return true;
}

// Four refusals before the pricing - which is Cursed Ground's published rule and the same code cmbtmgr.h records as
// refusing creature casts. Either hero wearing Recanter's Cloak refuses every spell above level 2. The other two are the
// spell's own traits bits: bit 0 gates it at all, and bit 9 (0x200, the damage spells get_protection_value also selects) is
// all a RETREATING caster considers.
bool type_AI_spellcaster::cast_spell(bool retreating)
{
    type_spell_choice best_choice;
    long spell_power = gpCombatManager->iSideSpellPower[our_group];
    long spell_duration = spell_power;
    armyGroup* enemy_army_group = gpCombatManager->ArmyGroups[enemy_group];
    bool inhibited = false;
    if (current_hero->IsWieldingArtifact(eArtifactRecantersCloak))
        inhibited = true;
    if (enemy_hero) {
        if (enemy_hero->IsWieldingArtifact(eArtifactRecantersCloak))
            inhibited = true;
    }
    bool resurrection_only = spells_not_required();
    if (current_hero)
        spell_duration = current_hero->GetSpellDurationBonus() + spell_power;
    if (retreating)
        estimate.kills_only = true;
    for (long spell = 0; spell < kNumSpells; spell++) {
        if (!current_hero->SpellIsAvailable(spell))
            continue;
        if ((akSpellTraits[spell].m_flags & 1) == 0)
            continue;
        if (retreating) {
            if ((akSpellTraits[spell].m_flags & SPELL_FLAG_DAMAGE) == 0)
                continue;
        }
        if (gpCombatManager->m_magicTerrain
                == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS) {
            if (akSpellTraits[spell].m_level > 1)
                continue;
        }
        if (inhibited) {
            if (akSpellTraits[spell].m_level > 2)
                continue;
        }
        TSkillMastery mastery = current_hero->get_spell_level(
            SpellID(spell), gpCombatManager->m_magicTerrain);
        long spell_cost = current_hero->GetManaCost(spell, enemy_army_group,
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
            choice.value = static_cast<long>(
                sqrt(static_cast<double>(current_hero->mana / spell_cost)) * choice.value);
        choice.value = Random(75, 100) * choice.value / 100;
        if (choice.value > best_choice.value)
            best_choice = choice;
    }
    if (best_choice.spell != eSpellNone) {
        if (best_choice.cast_now || retreating) {
            gpCombatManager->giNextAction = COMBAT_ACTION_CAST_SPELL;
            gpCombatManager->giNextActionExtra = best_choice.spell;
            gpCombatManager->giNextActionGridIndex = best_choice.target_hex;
            gpCombatManager->giNextActionGridIndex2 = best_choice.second_target_hex;
            return true;
        }
    }
    return false;
}
