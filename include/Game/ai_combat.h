#ifndef HOMM3_AI_COMBAT_H
#define HOMM3_AI_COMBAT_H

#include <vector>

#include "ai_tactical.h"
#include "armygrp.h"

class hero;
class town;
class NewmapCell;

// The AI's quick-combat speed bands.
enum type_speed_catagory {
    const_ranged = 0,
    const_very_fast = 1,
    const_fast = 2,
    const_average = 3,
    const_slow = 4,
    const_max_catagories = 5
};

struct type_monster_data {
public:
    long index;
    TCreatureType type;
    long number;
    long original_number;
    long speed;
    double melee_modifier;
    double final_melee_modifier;
    double ranged_modifier;
    double combat_value_per_hit;
    type_speed_catagory catagory;
    long value;
    long total_value;
    long get_spell_damage(SpellID spell, const hero* casting_hero,
                          const hero* target_hero, long damage) const;

    long get_enchantment_value(type_spell_choice& choice,
                               const hero* casting_hero,
                               const hero* target_hero) const;
    long get_resurrection_value(type_spell_choice& choice,
                                const hero* casting_hero) const;
    void cast_enchantment(long spell_value, bool increase);
    void cast_resurrection(type_spell_choice& choice,
                           const hero* casting_hero);
    long take_damage(long damage);

    bool operator<(const type_monster_data& arg) const
    {
        return value < arg.value;
    }
};

// type_AI_combat_data - the quick-combat simulation side.
class type_AI_combat_data {
public:
    long get_mana() const;

protected:
    std::vector<type_monster_data> creatures;

public:
    // The battlefield's magic terrain, the value combatManager keeps as
    // m_magicTerrain: set from the cell's special terrain and passed with it
    // to hero::get_spell_level and getManaCost.
    long m_magicTerrain;

    type_AI_combat_data(const hero* new_hero, const armyGroup* new_army,
                        double base_modifier, const hero* _enemy_hero,
                        const town* enemy_town, NewmapCell* map_cell);
    type_AI_combat_data(const type_AI_combat_data& __that);
    void adjust_army(bool dismiss_hero);
    void do_aftermath(type_AI_combat_data& defender, town* enemy_town);

    // Load this+24 and return. Vector cardinality is creatures.size(),
    // not this game accessor.
    long get_total() const;
    void simulate_combat(type_AI_combat_data& defender);

protected:
    void cast_area_effect(type_spell_choice& choice, type_AI_combat_data& defender,
                          long damage, long extra_targets) const;
    void cast_chain_lightning(type_spell_choice& choice,
                              type_AI_combat_data& defender, long damage) const;
    void cast_damage_spell(type_spell_choice& choice,
                           type_AI_combat_data& defender) const;
    void cast_enchantment(type_spell_choice& choice, const hero* casting_hero,
                          bool increase);
    void cast_enchantment(type_spell_choice& choice, type_AI_combat_data& defender);
    void cast_mass_damage_spell(type_spell_choice& choice,
                                const hero* casting_hero);
    void cast_summoning(type_spell_choice& choice);
    void cast_spell(type_AI_combat_data& defender, type_speed_catagory round);
    void cast_spells(type_AI_combat_data& defender, type_speed_catagory round);
    void check_wall_archery_penalty(const town* enemy_town);
    bool choose_melee(const type_AI_combat_data& enemy,
                      type_speed_catagory current_round) const;
    void do_melee_combat(type_speed_catagory attacker_speed,
                         type_AI_combat_data& defender);
    void do_melee_combat(type_AI_combat_data& defender);
    void do_general_melee(type_AI_combat_data& defender);
    void do_ranged_combat(type_AI_combat_data& defender);
    void get_area_value(type_spell_choice& choice,
                        const type_AI_combat_data& defender,
                        long damage, long extra_targets) const;
    armyGroup* get_army() const;

    long get_attack(type_speed_catagory speed_limit,
                    bool shooters_blocked) const;
    void get_damage_spell_value(type_spell_choice& choice,
                                const type_AI_combat_data& defender) const;
    type_speed_catagory get_catagory(TCreatureType creature, long speed) const;
    void get_chain_lightning_value(type_spell_choice& choice,
                                   const type_AI_combat_data& defender,
                                   long damage) const;
    void get_enchantment_value(type_spell_choice& choice,
                               const hero* casting_hero) const;
    void get_enchantment_value(type_spell_choice& choice,
                               type_AI_combat_data& defender) const;
    long get_fastest_speed() const;
    long get_final_melee_value() const;
    hero* get_hero() const;
    long get_mass_damage_value(type_spell_choice& choice,
                               const hero* casting_hero) const;
    void get_mass_damage_value(type_spell_choice& choice,
                               type_AI_combat_data& defender) const;
    long get_next_chain_lightning_target(long excluded,
                                         const type_AI_combat_data& defender,
                                         long start, long damage) const;
    void get_summoning_value(type_spell_choice& choice) const;
    bool has_creature(TCreatureType creature) const;
    long inflict_catagory_damage(long damage, type_speed_catagory catagory);
    void inflict_damage(long damage, long blocker_speed);
    long inflict_melee_damage(long damage, long start, long speed_limit);
    void initialize_creatures(double base_modifier, const hero* enemy_hero);
    void kill();

    long mana;

    bool can_cast_spells;
    // Sum of the units' combat values, rather than their hit points.
    long total_combat_value;

    // The attacker's Tactics edge over the defender.
    long tactics_advantage;

    hero* current_hero;
    armyGroup* current_army;

    const hero* enemy_hero;

    bool wall_archery_penalty;
    short wall_speed_limit;
};

inline long type_AI_combat_data::get_mana() const
{
    return mana;
}

inline armyGroup* type_AI_combat_data::get_army() const
{
    return current_army;
}

inline long type_AI_combat_data::get_total() const
{
    return total_combat_value;
}

inline hero* type_AI_combat_data::get_hero() const
{
    return current_hero;
}

bool AI_quick_combat(hero* attacking_hero, hero* defending_hero,
                              armyGroup& defending_army, town* defending_town,
                              NewmapCell* cell);
void AI_auto_combat(hero* attacking_hero, hero* defending_hero,
                    armyGroup& attacking_army, armyGroup& defending_army,
                    const town* defending_town, NewmapCell* cell);
long AI_value_of_combat(const hero* attacking_hero,
                        const hero* defending_hero,
                        const armyGroup& defending_army,
                        const town* defending_town,
                        NewmapCell* cell);

long AI_value_of_combat(const hero* attacking_hero, TCreatureType type, long size,
                     NewmapCell* cell);

long AI_approximate_strength(const hero* current_hero);
long AI_approximate_strength(const hero* current_hero, const armyGroup& current_army);

#endif
