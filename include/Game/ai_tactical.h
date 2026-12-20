#ifndef HOMM3_AI_TACTICAL_H
#define HOMM3_AI_TACTICAL_H

#include "va.h"

#include "army.h"
#include "armygrp.h"
#include "cmbtmgr.h"
#include "herospec.h"
#include "hexcell.h"
#include "spellschool.h"

class hero;
class searchArray;
struct pathCell;

// A stack unable to attack gets the same weight as a threat five turns away.
const int AI_TARGET_TURN_LIMIT = 5;

// Melee attacks and spells keep a random 75..100 percent of their score.
const int AI_MIN_ACTION_PERCENT = 75;

// For one friendly stack, count its attackers and keep the worst attack.
struct type_AI_enemy_data {
public:
    const army* enemy;  // +0x00
    long damage;  // +0x04
    long count;  // +0x08
    long total_damage;  // +0x0c
};

// The combat AI passes this part of a spell choice by value.
//
// Dreamcast type 0x599a and the constructors at 0x436950 and 0x436980
// place the resistance flag after the four scalar values.
struct type_enchant_data {
public:
    SpellID spell;  // +0x00
    TSkillMastery mastery;  // +0x04
    long power;  // +0x08
    long duration;  // +0x0c
    // get_cancel_value clears this when pricing an existing enchantment.
    bool check_resistance;  // +0x10

    type_enchant_data(SpellID new_spell, TSkillMastery new_mastery,
                      long new_power, long new_duration);
    long get_mastery_value() const;
};
SIZE(type_enchant_data, 0x14);

// Both constructors initialize the target hexes to -1.
struct type_spell_choice : public type_enchant_data {
public:
    // In quick combat the targets are indices into the monster vector.
    long target_hex;  // +0x14
    long second_target_hex;  // +0x18
    long value;  // +0x1c
    bool cast_now;  // +0x20

    type_spell_choice();
    type_spell_choice(SpellID new_spell, TSkillMastery new_mastery,
                      long new_power, long new_duration);
};
SIZE(type_spell_choice, 0x24);

// The two sides' combat values include incapacitated stacks. The awake
// totals count the stacks that can still fight.
class type_AI_combat_parameters {
public:
    type_AI_combat_parameters(const combatManager* combat, long side);
    long get_exchange_effect(const army& current_army, const army& enemy,
                             long distance) const;

    DC_ADDRESS(0x027fd4, 0x4)
    DC_LOC(82, 2)  // DC stub
    long get_enemy_group() const { return enemy_group; }

    DC_ADDRESS(0x027fd8, 0x4)
    DC_LOC(87, 2)  // DC stub
    long get_group() const { return our_group; }
    long get_ranged_attack_value(const army& current_army, const army& enemy) const;
    long get_simple_attack_effect(const army& current_army, long our_total,
                                  const army& enemy, long enemy_total,
                                  bool ranged, long distance) const;
    long get_simple_attack_effect(const army& current_army, const army& enemy,
                                  bool ranged, long distance) const;
    void simulate_attack(const army& current_army, long& our_hits,
                         const army& enemy, long& enemy_hits,
                         bool ranged, long distance) const;
    // Dreamcast's decorated names give the hit counts by reference
    // and the ranged flag as bool for both simulation methods.
    void simulate_single_attack(const army& current_army, long& our_hits,
                                const army& enemy, long& enemy_hits,
                                bool ranged, long distance) const;
    long lowest_attack;  // +0x00
    long lowest_defense;  // +0x04
    // Evidence: Calls to get_loss_combat_value and get_total_hit_points pass the
    // two flags to bool parameters. Dreamcast stores both in bytes.
    bool kills_only;  // +0x08
    bool simulated;  // +0x09
    long friendly_combat_value;  // +0x0c
    long enemy_combat_value;  // +0x10
    long awake_friendly_value;  // +0x14
    long awake_enemy_value;  // +0x18
    long rounds_left;  // +0x1c  1..7, from the 0x63b798 ladder

protected:
    long our_group;  // +0x20
    long enemy_group;  // +0x24
};
SIZE(type_AI_combat_parameters, 0x28);

// Compare the hexes around a target using the stacks left after one
// exchange. Their strengths determine retaliation and subsequent attacks.
class type_AI_attack_hex_chooser {
public:
    type_AI_attack_hex_chooser(const army* attack_army, const army* enemy_army,
                               const long* enemy_attack_array,
                               searchArray* search_data,
                               const type_AI_combat_parameters& data);
    bool find_attack_hex();
protected:
    long get_attack_time(const pathCell* cell) const;
public:

    DC_ADDRESS(0x027fdc, 0x4)
    DC_LOC(471, 2)  // DC stub
    long get_attack_time() const { return best_attack_time; }

    DC_ADDRESS(0x027fe0, 0x4)
    DC_LOC(476, 2)  // DC stub
    long get_best_hex() const { return best_hex; }

    DC_ADDRESS(0x027fe4, 0x4)
    DC_LOC(481, 2)  // DC stub
    long get_hex_value() const { return best_value; }

protected:
    void check_adjacent_hexes(long enemy_hex, long start_direction,
                              long stop_direction);
    long get_hex_attack_value(long hex, long& checked);
    const army* attacker;  // +0x00

    long speed;  // +0x04

    const army* enemy;  // +0x08
    const searchArray* search_array;  // +0x0c
    const long* enemy_attacks;  // +0x10
    long retaliation_strength;  // +0x14
    long our_strength;  // +0x18

    long best_value;  // +0x1c
    long best_hex;  // +0x20

    long best_attack_time;  // +0x24

    const type_AI_combat_parameters& estimate;  // +0x28
};

class type_AI_spellcaster {
public:
    type_AI_spellcaster(combatManager* combat, long side,
                        bool creature_spell);
    // The opposing caster points back to its parent without owning it.
    type_AI_spellcaster(type_AI_spellcaster* parent, combatManager* combat,
                        long side, bool creature_spell);
    // Mac 0x3e444 stores the vtable pointer at +0 before building
    // estimate at +0x20. CodeWarrior lays it out at the first virtual.
    virtual ~type_AI_spellcaster();
    long get_caliph_value(const army* target) const;
    // choose_creature_spell scores Master Genies and Ogre Magi separately.
    long get_ogre_mage_value(const army* target) const;

protected:
    // Check whether the simulation leaves any living enemy troops.
    void check_simulation();

    void initialize(combatManager* combat, long side);
    // True when no other friendly stack can still act this round.
    bool is_last_action() const;

    hero* current_hero;  // +0x04

    hero* enemy_hero;  // +0x08

    long our_group;  // +0x0c
    long enemy_group;  // +0x10
    // One bit for each enemy stack that can attack a friendly stack.
    long enemy_can_attack;  // +0x14
    long can_be_attacked;  // +0x18
    bool win_likely;  // +0x1c
    bool is_creature_spell;  // +0x1d
    type_AI_combat_parameters estimate;  // +0x20
    type_AI_spellcaster* enemy_caster;  // +0x48
    bool owns_enemy_caster;  // +0x4c
    // Each array uses the friendly stack's index. Keep separate totals
    // for melee and ranged attackers.
    type_AI_enemy_data melee_enemies[combatManager::MAX_COMBAT_ARMIES];  // +0x50
    type_AI_enemy_data ranged_enemies[combatManager::MAX_COMBAT_ARMIES];  // +0x190
    // Keep the entry with the larger single attack for each stack.
    type_AI_enemy_data worst_enemies[combatManager::MAX_COMBAT_ARMIES];  // +0x2d0

public:
    long get_dragon_value(int hex, int power, SpellID spell);

protected:
    void consider_chain_lightning(type_spell_choice& choice) const;
    long get_age_value(const army* enemy, type_enchant_data caster) const;
    long get_air_protection_value(const army* our_army,
                                  type_enchant_data caster) const;
    long get_air_shield_value(const army* our_army, type_enchant_data caster) const;
    long get_antimagic_value(const army* our_army, type_enchant_data caster) const;
    long get_area_effect_value(SpellID spell, long base_damage,
                               TSkillMastery mastery, long hex) const;
    long get_attack_boost_value(const army* our_army, const army* enemy,
                            long old_damage, long duration, double increase) const;
    long get_attack_boost_value(const army* our_army, const army* enemy,
                            long duration, double increase) const;
    long get_attack_skill_value(const army* our_army, const army* enemy,
                                long duration, long bonus) const;
    long get_backlash_value(const army* our_army, type_enchant_data caster) const;
    long get_berserk_value(const army* enemy, type_enchant_data caster) const;
    long get_bless_value(const army* our_army, type_enchant_data caster) const;
    long get_blood_lust_value(const army* our_army, type_enchant_data caster) const;
    long get_blind_value(const army* enemy, type_enchant_data caster) const;
    long get_cancel_value(army& current_army, bool bad_spells_only) const;
    long get_chain_lightning_value(long power, TSkillMastery mastery,
                                   const army* target) const;
    long get_clone_value(const army* our_army, type_enchant_data caster) const;
    long get_counterstroke_value(const army* our_army, type_enchant_data caster) const;
    long get_cure_value(const army* our_army, type_enchant_data caster) const;
    long get_curse_value(const army* enemy, type_enchant_data caster) const;
    long get_damage_value(SpellID spell, long base_damage,
                          const hero* target_hero, const army* target) const;
    long get_damage_spell_value(const army* enemy, type_enchant_data caster) const;
    long get_defense_boost_value(const army* our_army, const army* enemy,
                                 long duration, double increase) const;
    long get_defense_skill_value(const army* our_army, long duration,
                                 long bonus) const;
    long get_disease_value(const army* enemy, type_enchant_data caster) const;
    long get_dispel_value(const army* our_army, type_enchant_data caster) const;
    double get_duration(long turns, bool moved_this_turn) const;
    long get_disruptive_ray_value(const army* enemy, type_enchant_data caster) const;
    long get_earth_protection_value(const army* our_army,
                                    type_enchant_data caster) const;
    long get_fire_protection_value(const army* our_army,
                                   type_enchant_data caster) const;
    long get_fire_shield_value(const army* our_army, type_enchant_data caster) const;
    long get_forgetfulness_value(const army* enemy, type_enchant_data caster) const;
    long get_fortune_value(const army* our_army, type_enchant_data caster) const;
    long get_frenzy_value(const army* our_army, type_enchant_data caster) const;
    long get_haste_value(const army* our_army, type_enchant_data caster) const;
    long get_hypnotize_value(const army* enemy, type_enchant_data caster) const;
    long get_mass_damage_effect(long enemy_damage, long friendly_damage) const;
    long get_mirth_value(const army* our_army, type_enchant_data caster) const;
    long get_misfortune_value(const army* enemy, type_enchant_data caster) const;
    long get_move_order_change_value(const army* our_army) const;
    long get_muck_and_mire_value(const army* enemy, type_enchant_data caster) const;
    long get_poison_value(const army* enemy, type_enchant_data caster) const;
    long get_prayer_value(const army* our_army, type_enchant_data caster) const;
    long get_precision_value(const army* our_army, type_enchant_data caster) const;
    long get_protection_value(const army* our_army, TSpellSchool school,
                              long level, long duration, long amount) const;
    long get_shield_value(const army* our_army, type_enchant_data caster) const;
    long get_slayer_value(const army* our_army, type_enchant_data caster) const;
    long get_sorrow_value(const army* enemy, type_enchant_data caster) const;
    long get_speed_value(const army* our_army, long increase, long duration) const;
    long get_tough_skin_value(const army* our_army, type_enchant_data caster) const;
    long get_traitor_value(const army* enemy, const army* target) const;
    long get_water_protection_value(const army* our_army,
                                    type_enchant_data caster) const;
    long get_weakness_value(const army* enemy, type_enchant_data caster) const;
    bool should_attack_now(const army& enemy) const;
    long unimplemented(const army* enemy, type_enchant_data caster) const;
    // Evidence: get_enchantment_function selects a const member. The VC6 callback
    // at 0x439a80 takes one code address and uses this unchanged.
    typedef long (type_AI_spellcaster::*type_enchant_func)(const army*,
                                                       type_enchant_data) const;

public:
    bool cast_spell(bool retreating);

protected:
    void add_enemy(type_AI_enemy_data& sum, const army* our_army,
                  const army* enemy, bool ranged);

    void consider_area_effect(type_spell_choice& choice) const;
    void consider_earthquake(type_spell_choice& choice) const;
    void consider_enchantment(type_spell_choice& choice, long group) const;
    void consider_resurrect(type_spell_choice& choice) const;
    void consider_sacrifice(type_spell_choice& choice,
                            const army* healed_army, long target_hex) const;
    void consider_sacrifice(type_spell_choice& choice) const;
    void consider_single_enchantment(type_spell_choice& choice, long group) const;
    void consider_spell(type_spell_choice& choice) const;
    void consider_summon(type_spell_choice& choice) const;
    void consider_mass_damage(type_spell_choice& choice) const;
    void consider_teleport(type_spell_choice& choice) const;
    void find_enemy_attacks();
    type_enchant_func get_enchantment_function(SpellID spell) const;
    long get_group_damage_value(SpellID spell, long base_damage, long group,
                                hero* target_hero) const;
    void set_melee_enemies();
    void set_worst_enemies();
    bool spells_not_required() const;
};
SIZE(type_AI_spellcaster, 0x410);

double AI_value_of_morale(long morale, long change);
double AI_value_of_luck(long luck, long change);
long AI_get_attack_damage(const army& current_army, long our_hits,
                          const army& enemy, bool ranged,
                          long distance);

#endif  /* HOMM3_AI_TACTICAL_H */
