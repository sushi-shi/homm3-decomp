#ifndef HOMM3_AI_COMBAT_H
#define HOMM3_AI_COMBAT_H

#include <vector>

#include "fixed_ints.h"
#include "ai_tactical.h"
#include "armygrp.h"

class hero;
class town;
class NewmapCell;

// Quick combat resolves ranged attacks before the melee speed bands.
enum type_speed_catagory {
    const_ranged = 0,
    const_very_fast = 1,
    const_fast = 2,
    const_average = 3,
    const_slow = 4,
    const_max_catagories = 5
};

// One entry per stack, retaining its original army slot. Damage reduces
// total_value. Rounding up by value gives the surviving creature count.
struct type_monster_data {
public:
    i32 index;
    TCreatureType type;
    i32 number;
    i32 original_number;
    i32 speed;
    double melee_modifier;
    double final_melee_modifier;
    double ranged_modifier;
    double combat_value_per_hit;
    type_speed_catagory catagory;
    i32 value;
    i32 total_value;
    i32 get_spell_damage(SpellID spell, const hero* casting_hero,
                         const hero* target_hero, i32 damage) const;

    i32 get_enchantment_value(type_spell_choice& choice,
                              const hero* casting_hero,
                              const hero* target_hero) const;
    i32 get_resurrection_value(type_spell_choice& choice,
                               const hero* casting_hero) const;
    void cast_enchantment(i32 spell_value, bool increase);
    void cast_resurrection(type_spell_choice& choice,
                           const hero* casting_hero);
    i32 take_damage(i32 damage);

    bool operator<(const type_monster_data& arg) const
    {
        return value < arg.value;
    }
};

// One side of a quick combat. The simulation changes its copy of each
// stack and adjust_army applies the surviving counts to current_army.
class type_AI_combat_data {
public:
    i32 get_mana() const;

protected:
    std::vector<type_monster_data> creatures;

public:
    TSpecialTerrainType m_magicTerrain;

    type_AI_combat_data(const hero* new_hero, const armyGroup* new_army,
                        double base_modifier, const hero* _enemy_hero,
                        const town* enemy_town, NewmapCell* map_cell);
    type_AI_combat_data(const type_AI_combat_data& __that);
    void adjust_army(bool dismiss_hero);
    bool shootsOverWalls(TCreatureType creature) const;
    void do_aftermath(type_AI_combat_data& defender, town* city, i32 winningGroup);

    // The total combat value remaining on this side.
    i32 get_total() const;
    void simulate_combat(type_AI_combat_data& defender);

protected:
    void cast_area_effect(type_spell_choice& choice, type_AI_combat_data& defender,
                          i32 damage, i32 extra_targets) const;
    void cast_chain_lightning(type_spell_choice& choice,
                              type_AI_combat_data& defender, i32 damage) const;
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
                        i32 damage, i32 extra_targets) const;
    armyGroup* get_army() const;

    i32 get_attack(type_speed_catagory speed_limit,
                   bool shooters_blocked) const;
    void get_damage_spell_value(type_spell_choice& choice,
                                const type_AI_combat_data& defender) const;
    type_speed_catagory get_catagory(TCreatureType creature, i32 speed) const;
    void get_chain_lightning_value(type_spell_choice& choice,
                                   const type_AI_combat_data& defender,
                                   i32 damage) const;
    void get_enchantment_value(type_spell_choice& choice,
                               const hero* casting_hero) const;
    void get_enchantment_value(type_spell_choice& choice,
                               type_AI_combat_data& defender) const;
    i32 get_fastest_speed() const;
    i32 get_final_melee_value() const;
    hero* get_hero() const;
    i32 get_mass_damage_value(type_spell_choice& choice,
                              const hero* casting_hero) const;
    void get_mass_damage_value(type_spell_choice& choice,
                               type_AI_combat_data& defender) const;
    i32 get_next_chain_lightning_target(i32 excluded,
                                        const type_AI_combat_data& defender,
                                        i32 start, i32 damage) const;
    void get_summoning_value(type_spell_choice& choice) const;
    bool has_creature(TCreatureType creature) const;
    i32 inflict_catagory_damage(i32 damage, type_speed_catagory catagory);
    void inflict_damage(i32 damage, i32 blocker_speed);
    i32 inflict_melee_damage(i32 damage, i32 start, i32 speed_limit);
    void initialize_creatures(double base_modifier, const hero* enemy_hero);
    void kill();

    i32 mana;

    bool can_cast_spells;
    i32 total_combat_value;

    // The attacker's excess Tactics mastery, clamped to zero.
    i32 tactics_advantage;

    hero* current_hero;
    armyGroup* current_army;

    const hero* enemy_hero;

    bool wall_archery_penalty;
    i16 wall_speed_limit;
};

inline i32 type_AI_combat_data::get_mana() const
{
    return mana;
}

inline armyGroup* type_AI_combat_data::get_army() const
{
    return current_army;
}

inline i32 type_AI_combat_data::get_total() const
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
i32 AI_value_of_combat(const hero* attacking_hero,
                       const hero* defending_hero,
                       const armyGroup& defending_army,
                       const town* defending_town,
                       NewmapCell* cell);

i32 AI_value_of_combat(const hero* attacking_hero, TCreatureType type, i32 size,
                     NewmapCell* cell);

i32 AI_approximate_strength(const hero* current_hero);
i32 AI_approximate_strength(const hero* current_hero, const armyGroup& current_army);

#endif
