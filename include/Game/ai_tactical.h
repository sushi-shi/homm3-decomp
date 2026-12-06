#ifndef HOMM3_AI_TACTICAL_H
#define HOMM3_AI_TACTICAL_H

#include "army.h"
#include "armygrp.h"
#include "cmbtmgr.h"
#include "herospec.h"
#include "hexcell.h"
#include "spellschool.h"

class hero;
class searchArray;
// findpath.h's cell record; get_attack_time takes one by pointer and
// this header does not need the definition.
struct pathCell;

struct type_AI_enemy_data {
public:
    const army* enemy;
    long damage;
    long count;
    long total_damage;
};

// The 0..3 rungs of that index. These are uses of the TSkillMastery
// ladder from herospec.h, not a second AI-only domain. TSpellSchool -
// get_protection_value takes it - is defined in spellschool.h; the
// mastery domain likewise comes from herospec.h above.

struct type_enchant_data {
public:
    SpellID spell;
    TSkillMastery mastery;
    long power;
    long duration;
    // Both ctors seed it to 1; no located consumer reads it yet.
    bool check_resistance;

    type_enchant_data(SpellID newSpell, TSkillMastery newMastery,
                      long newPower, long newDuration);
    long get_mastery_value() const;
};

struct type_spell_choice : public type_enchant_data {
public:
    // The ctors seed -1/-1/0/0.
    long target_hex;  // (-1)
    long second_target_hex;  // (-1)
    long value;  // (0)
    bool cast_now;  // (0)

    type_spell_choice();
    type_spell_choice(SpellID newSpell, TSkillMastery newMastery,
                      long newPower, long newDuration);
};

struct type_AI_combat_parameters {
public:
    type_AI_combat_parameters(const combatManager* combat, long side);
    long get_exchange_effect(const army& current_army, const army& enemy,
                             long distance) const;

    long get_enemy_group() const { return enemy_group; }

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
    void simulate_single_attack(const army& current_army, long& our_hits,
                                const army& enemy, long& enemy_hits,
                                bool ranged, long distance) const;
    long lowest_attack;
    long lowest_defense;
    // Bool inference: killsOnly is written only 0/1; simulated is written 0 or native
    // bool choose-action parameters.
    bool kills_only;
    bool simulated;
    long friendly_combat_value;  // get_total_combat_value(side, .., 1)
    long enemy_combat_value;  // ... (enemy_side, .., 1)
    long awake_friendly_value;  // ... (side, .., 0)
    long awake_enemy_value;  // ... (enemy_side, .., 0)
    long rounds_left;

protected:

    long our_group;
    long enemy_group;
};

struct type_AI_attack_hex_chooser {
public:
    type_AI_attack_hex_chooser(const army* attack_army, const army* enemy_army,
                               const long* enemy_attack_array,
                               searchArray* search_data,
                               const type_AI_combat_parameters& data);
    bool find_attack_hex();
    long get_attack_time(const pathCell* cell) const;

    long get_attack_time() const { return best_attack_time; }

    long get_best_hex() const { return best_hex; }

    long get_hex_value() const { return best_value; }

protected:
    void check_adjacent_hexes(long enemy_hex, long start_direction,
                              long stop_direction);
    long get_hex_attack_value(long hex, long& checked);
    const army* attacker;

    long speed;

    const army* enemy;
    const searchArray* search_array;
    const long* enemy_attacks;
    long retaliation_strength;
    long our_strength;

    long best_value;
    long best_hex;

    long best_attack_time;

    const type_AI_combat_parameters& estimate;
};

struct type_AI_spellcaster {
public:
    type_AI_spellcaster(combatManager* combat, long side,
                        bool creature_spell);
    // The DEPUTY's constructor - the one the public ctor reaches through
    // `new` for the other side's caster.
    type_AI_spellcaster(type_AI_spellcaster* parent, combatManager* combat,
                        long side, bool creature_spell);
    virtual ~type_AI_spellcaster();
    long get_caliph_value(const army* target) const;
    // choose_creature_spell dispatches to them on creatureType - 0x5b
    // (Dragon Fly) to the first, 0x25 (Master Genie) to the second.
    long get_ogre_mage_value(const army* target) const;

protected:
    void check_simulation();

    void initialize(combatManager* combat, long side);
    bool is_last_action() const;

    hero* current_hero;  // combat->[0x53cc + side*4]

    hero* enemy_hero;  // combat->[0x53cc + enemy_side*4]

    long our_group;
    long enemy_group;
    // Bitmask over army::index of the stacks this caster is allowed to
    // act against: should_attack_now answers 0 outright when the
    // enemy's bit is clear. Name pending a writer.
    long enemy_can_attack;
    long can_be_attacked;
    bool win_likely;
    bool is_creature_spell;
    type_AI_combat_parameters estimate;
    type_AI_spellcaster* enemy_caster;
    bool owns_enemy_caster;
    // Two parallel 20-record censuses, both indexed by army::index;
    // get_defense_boost_value sums total_damage from BOTH.
    type_AI_enemy_data melee_enemies[20];
    type_AI_enemy_data ranged_enemies[20];
    type_AI_enemy_data worst_enemies[20];

public:
    long getFaerieDragonSpellValue(long hex, long power, SpellID spell);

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
                                   army* target) const;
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
    // The luck twin of get_mirth_value / get_sorrow_value below;
    // get_enchantment_function address-takes it for the eSpellFortune
    // row of its dispatch.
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
    // The shape of every row in get_enchantment_function's table, and the
    // shape get_cancel_value and get_caliph_value call back through.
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
    // Const member with a writable type_spell_choice reference.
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

// --- globals ---

double AI_value_of_morale(long morale, long change);
double AI_value_of_luck(long luck, long change);
long AI_get_attack_damage(const army& current_army, long our_hits,
                          const army& enemy, bool ranged,
                          long distance);

#endif
