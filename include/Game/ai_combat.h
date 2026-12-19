#ifndef HOMM3_AI_COMBAT_H
#define HOMM3_AI_COMBAT_H

#include "va.h"

#include <vector>

#include "ai_tactical.h"
#include "armygrp.h"

class hero;
class town;
class NewmapCell;

// Quick combat resolves ranged attacks before the melee speed bands.
//
// Dreamcast supplies the spelling catagory. get_attack at 0x4263d0
// selects the ranged value for unblocked shooters in band zero.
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
//
// Evidence: take_damage at 0x423eb4 updates both fields. get_attack at 0x4263f7
// selects the ranged or melee modifier. The vector stride is 0x48.
struct type_monster_data {
public:
    long index;  // +0x00
    TCreatureType type;  // +0x04
    long number;  // +0x08
    long original_number;  // +0x0c
    long speed;  // +0x10
    // Dreamcast type 0x5d4f also aligns the first double at +0x18.
    double melee_modifier;  // +0x18
    double final_melee_modifier;  // +0x20
    double ranged_modifier;  // +0x28
    double combat_value_per_hit;  // +0x30
    type_speed_catagory catagory;  // +0x38
    long value;  // +0x3c
    long total_value;  // +0x40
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

    DC_ADDRESS(0x02c698, 0xa)
    MAC_ADDRESS(0x02a760, 0x20)
    DC_LOC(62, 2)
    bool operator<(const type_monster_data& arg) const
    {
        return value < arg.value;
    }
};
SIZE(type_monster_data, 0x48);

// One side of a quick combat. The simulation changes its copy of each
// stack and adjust_army applies the surviving counts to current_army.
//
// The VC6 vector is four bytes larger than Dreamcast's. The constructor
// at 0x423ee0 places the terrain at +0x10 and the hero at +0x24.
class type_AI_combat_data {
public:
    long get_mana() const;

protected:
    std::vector<type_monster_data> creatures;  // +0x00

public:
    // Dreamcast's on_magic_plains flag became a terrain type for
    // spell mastery and mana costs.
    TSpecialTerrainType m_magicTerrain;  // +0x10

    type_AI_combat_data(const hero* new_hero, const armyGroup* new_army,
                        double base_modifier, const hero* _enemy_hero,
                        const town* enemy_town, NewmapCell* map_cell);
    type_AI_combat_data(const type_AI_combat_data& __that);
    void adjust_army(bool dismiss_hero);
    void do_aftermath(type_AI_combat_data& defender, town* enemy_town);

    // The total combat value remaining on this side.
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

    long mana;  // +0x14

    bool can_cast_spells;  // +0x18, natural padding to +0x1c
    long total_combat_value;  // +0x1c

    // The attacker's excess Tactics mastery, clamped to zero.
    //
    // Evidence: initialize_creatures at 0x424120 reads skill 19 on each hero.
    // The field follows total_combat_value in both builds.
    long tactics_advantage;  // +0x20

    hero* current_hero;  // +0x24
    armyGroup* current_army;  // +0x28

    const hero* enemy_hero;  // +0x2c, Dreamcast const hero*

    bool wall_archery_penalty;  // +0x30, natural padding at +0x31
    short wall_speed_limit;  // +0x32
};

DC_ADDRESS(0x02c6a4, 0x4)
DC_LOC(245, 2)  // DC stub
inline long type_AI_combat_data::get_mana() const
{
    return mana;
}

DC_ADDRESS(0x02c6a8, 0x4)
DC_LOC(250, 2)  // DC stub
inline armyGroup* type_AI_combat_data::get_army() const
{
    return current_army;
}

DC_ADDRESS(0x02c6ac, 0x4)
DC_LOC(255, 2)  // DC stub
inline long type_AI_combat_data::get_total() const
{
    return total_combat_value;
}

DC_ADDRESS(0x02c6b0, 0x4)
DC_LOC(260, 2)  // DC stub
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

#endif  /* HOMM3_AI_COMBAT_H */
