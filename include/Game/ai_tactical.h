#ifndef HOMM3_AI_TACTICAL_H
#define HOMM3_AI_TACTICAL_H

#include "fixed_ints.h"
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
const i32 AI_TARGET_TURN_LIMIT = 5;

// Melee attacks and spells keep a random 75..100 percent of their score.
const i32 AI_MIN_ACTION_PERCENT = 75;

// For one friendly stack, count its attackers and keep the worst attack.
struct type_AI_enemy_data {
public:
    const army* enemy;
    i32 damage;
    i32 count;
    i32 total_damage;
};

// The combat AI passes this part of a spell choice by value.
struct type_enchant_data {
public:
    SpellID spell;
    TSkillMastery mastery;
    i32 power;
    i32 duration;
    // get_cancel_value clears this when pricing an existing enchantment.
    bool check_resistance;

    type_enchant_data(SpellID new_spell, TSkillMastery new_mastery,
                      i32 new_power, i32 new_duration);
    i32 get_mastery_value() const;
};

// Both constructors initialize the target hexes to -1.
struct type_spell_choice : public type_enchant_data {
public:
    // In quick combat the targets are indices into the monster vector.
    i32 target_hex;
    i32 second_target_hex;
    i32 value;
    bool cast_now;

    type_spell_choice();
    type_spell_choice(SpellID new_spell, TSkillMastery new_mastery,
                      i32 new_power, i32 new_duration);
};

// The two sides' combat values include incapacitated stacks. The awake
// totals count the stacks that can still fight.
class type_AI_combat_parameters {
public:
    type_AI_combat_parameters(const combatManager* combat, ECombatSide side);
    i32 get_exchange_effect(const army& current_army, const army& enemy,
                            i32 distance) const;

    ECombatSide get_enemy_group() const { return enemy_group; }

    ECombatSide get_group() const { return our_group; }
    i32 get_ranged_attack_value(const army& current_army, const army& enemy) const;
    i32 get_simple_attack_effect(const army& current_army, i32 our_total,
                                 const army& enemy, i32 enemy_total,
                                 bool ranged, i32 distance) const;
    i32 get_simple_attack_effect(const army& current_army, const army& enemy,
                                 bool ranged, i32 distance) const;
    void simulate_attack(const army& current_army, i32& our_hits,
                         const army& enemy, i32& enemy_hits,
                         bool ranged, i32 distance) const;
    void simulate_single_attack(const army& current_army, i32& our_hits,
                                const army& enemy, i32& enemy_hits,
                                bool ranged, i32 distance) const;
    i32 lowest_attack;
    i32 lowest_defense;
    bool kills_only;
    bool simulated;
    i32 friendly_combat_value;
    i32 enemy_combat_value;
    i32 awake_friendly_value;
    i32 awake_enemy_value;
    i32 rounds_left;

protected:
    ECombatSide our_group;
    ECombatSide enemy_group;
};

// Compare the hexes around a target using the stacks left after one
// exchange. Their strengths determine retaliation and subsequent attacks.
class type_AI_attack_hex_chooser {
public:
    type_AI_attack_hex_chooser(const army* attack_army, const army* enemy_army,
                               const i32* enemy_attack_array,
                               searchArray* search_data,
                               const type_AI_combat_parameters& data);
    bool find_attack_hex();
protected:
    i32 get_attack_time(const pathCell* cell) const;
public:

    i32 get_attack_time() const { return best_attack_time; }

    i32 get_best_hex() const { return best_hex; }

    i32 get_hex_value() const { return best_value; }

protected:
    void check_adjacent_hexes(i32 enemy_hex, ECombatDirection start_direction,
                              i32 stop_direction);
    i32 get_hex_attack_value(i32 hex, i32& checked);
    const army* attacker;

    i32 speed;

    const army* enemy;
    const searchArray* search_array;
    const i32* enemy_attacks;
    i32 retaliation_strength;
    i32 our_strength;

    i32 best_value;
    i32 best_hex;

    i32 best_attack_time;

    const type_AI_combat_parameters& estimate;
};

class type_AI_spellcaster {
public:
    type_AI_spellcaster(combatManager* combat, ECombatSide side,
                        bool creature_spell);
    // The opposing caster points back to its parent without owning it.
    type_AI_spellcaster(type_AI_spellcaster* parent, combatManager* combat,
                        ECombatSide side, bool creature_spell);
    virtual ~type_AI_spellcaster();
    i32 get_caliph_value(const army* target) const;
    // choose_creature_spell scores Master Genies and Ogre Magi separately.
    i32 get_ogre_mage_value(const army* target) const;
    i32 chooseCommanderTarget(const army& actor, i32& bestValue);

protected:
    // Check whether the simulation leaves any living enemy troops.
    void check_simulation();

    void initialize(combatManager* combat, ECombatSide side);
    // True when no other friendly stack can still act this round.
    bool is_last_action() const;

    hero* current_hero;

    hero* enemy_hero;

    ECombatSide our_group;
    ECombatSide enemy_group;
    // One bit for each enemy stack that can attack a friendly stack.
    i32 enemy_can_attack;
    i32 can_be_attacked;
    bool win_likely;
    bool is_creature_spell;
    type_AI_combat_parameters estimate;
    type_AI_spellcaster* enemy_caster;
    bool owns_enemy_caster;
    // Each array uses the friendly stack's index. Keep separate totals
    // for melee and ranged attackers.
    type_AI_enemy_data melee_enemies[combatManager::MAX_COMBAT_ARMIES];
    type_AI_enemy_data ranged_enemies[combatManager::MAX_COMBAT_ARMIES];
    // Keep the entry with the larger single attack for each stack.
    type_AI_enemy_data worst_enemies[combatManager::MAX_COMBAT_ARMIES];

public:
    i32 get_dragon_value(i32 hex, i32 power, SpellID spell);

protected:
    void consider_chain_lightning(type_spell_choice& choice) const;
    i32 get_age_value(const army* enemy, type_enchant_data caster) const;
    i32 get_air_protection_value(const army* our_army,
                                 type_enchant_data caster) const;
    i32 get_air_shield_value(const army* our_army, type_enchant_data caster) const;
    i32 get_antimagic_value(const army* our_army, type_enchant_data caster) const;
    i32 get_area_effect_value(SpellID spell, i32 base_damage,
                              TSkillMastery mastery, i32 hex) const;
    i32 get_attack_boost_value(const army* our_army, const army* enemy,
                            i32 old_damage, i32 duration, double increase) const;
    i32 get_attack_boost_value(const army* our_army, const army* enemy,
                            i32 duration, double increase) const;
    i32 get_attack_skill_value(const army* our_army, const army* enemy,
                               i32 duration, i32 bonus) const;
    i32 get_backlash_value(const army* our_army, type_enchant_data caster) const;
    i32 get_berserk_value(const army* enemy, type_enchant_data caster) const;
    i32 get_bless_value(const army* our_army, type_enchant_data caster) const;
    i32 get_blood_lust_value(const army* our_army, type_enchant_data caster) const;
    i32 get_blind_value(const army* enemy, type_enchant_data caster) const;
    i32 get_cancel_value(army& current_army, bool bad_spells_only) const;
    i32 get_chain_lightning_value(i32 power, TSkillMastery mastery,
                                  const army* target) const;
    i32 get_clone_value(const army* our_army, type_enchant_data caster) const;
    i32 get_counterstroke_value(const army* our_army, type_enchant_data caster) const;
    i32 get_cure_value(const army* our_army, type_enchant_data caster) const;
    i32 get_curse_value(const army* enemy, type_enchant_data caster) const;
    i32 get_damage_value(SpellID spell, i32 base_damage,
                         const hero* target_hero, const army* target) const;
    i32 get_damage_spell_value(const army* enemy, type_enchant_data caster) const;
    i32 get_defense_boost_value(const army* our_army, const army* enemy,
                                i32 duration, double increase) const;
    i32 get_defense_skill_value(const army* our_army, i32 duration,
                                i32 bonus) const;
    i32 get_disease_value(const army* enemy, type_enchant_data caster) const;
    i32 get_dispel_value(const army* our_army, type_enchant_data caster) const;
    double get_duration(i32 turns, bool moved_this_turn) const;
    i32 get_disruptive_ray_value(const army* enemy, type_enchant_data caster) const;
    i32 get_earth_protection_value(const army* our_army,
                                   type_enchant_data caster) const;
    i32 get_fire_protection_value(const army* our_army,
                                  type_enchant_data caster) const;
    i32 get_fire_shield_value(const army* our_army, type_enchant_data caster) const;
    i32 get_forgetfulness_value(const army* enemy, type_enchant_data caster) const;
    i32 get_fortune_value(const army* our_army, type_enchant_data caster) const;
    i32 get_frenzy_value(const army* our_army, type_enchant_data caster) const;
    i32 get_haste_value(const army* our_army, type_enchant_data caster) const;
    i32 get_hypnotize_value(const army* enemy, type_enchant_data caster) const;
    i32 get_mass_damage_effect(i32 enemy_damage, i32 friendly_damage) const;
    i32 get_mirth_value(const army* our_army, type_enchant_data caster) const;
    i32 get_misfortune_value(const army* enemy, type_enchant_data caster) const;
    i32 get_move_order_change_value(const army* our_army) const;
    i32 get_muck_and_mire_value(const army* enemy, type_enchant_data caster) const;
    i32 get_poison_value(const army* enemy, type_enchant_data caster) const;
    i32 get_prayer_value(const army* our_army, type_enchant_data caster) const;
    i32 get_precision_value(const army* our_army, type_enchant_data caster) const;
    i32 get_protection_value(const army* our_army, TSpellSchool school,
                             i32 level, i32 duration, i32 amount) const;
    i32 get_shield_value(const army* our_army, type_enchant_data caster) const;
    i32 get_slayer_value(const army* our_army, type_enchant_data caster) const;
    i32 get_sorrow_value(const army* enemy, type_enchant_data caster) const;
    i32 get_speed_value(const army* our_army, i32 increase, i32 duration) const;
    i32 get_tough_skin_value(const army* our_army, type_enchant_data caster) const;
    i32 get_traitor_value(const army* enemy, const army* target) const;
    i32 get_water_protection_value(const army* our_army,
                                   type_enchant_data caster) const;
    i32 get_weakness_value(const army* enemy, type_enchant_data caster) const;
    bool should_attack_now(const army& enemy) const;
    i32 unimplemented(const army* enemy, type_enchant_data caster) const;
    typedef i32 (type_AI_spellcaster::*type_enchant_func)(const army*,
                                                       type_enchant_data) const;

public:
    bool cast_spell(bool retreating);

protected:
    void add_enemy(type_AI_enemy_data& sum, const army* our_army,
                  const army* enemy, bool ranged);

    void consider_area_effect(type_spell_choice& choice) const;
    void consider_earthquake(type_spell_choice& choice) const;
    void consider_enchantment(type_spell_choice& choice, ECombatSide group) const;
    void consider_resurrect(type_spell_choice& choice) const;
    void consider_sacrifice(type_spell_choice& choice,
                            const army* healed_army, i32 target_hex) const;
    void consider_sacrifice(type_spell_choice& choice) const;
    void consider_single_enchantment(type_spell_choice& choice, ECombatSide group) const;
    void consider_spell(type_spell_choice& choice) const;
    void consider_summon(type_spell_choice& choice) const;
    void consider_mass_damage(type_spell_choice& choice) const;
    void consider_teleport(type_spell_choice& choice) const;
    void find_enemy_attacks();
    type_enchant_func get_enchantment_function(SpellID spell) const;
    i32 get_group_damage_value(SpellID spell, i32 base_damage, ECombatSide group,
                               hero* target_hero) const;
    void set_melee_enemies();
    void set_worst_enemies();
    bool spells_not_required() const;
};

double AI_value_of_morale(i32 morale, i32 change);
double AI_value_of_luck(i32 luck, i32 change);
i32 AI_get_attack_damage(const army& current_army, i32 our_hits,
                         const army& enemy, bool ranged,
                         i32 distance);

#endif
