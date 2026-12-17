#ifndef HOMM3_AI_COMBAT_H
#define HOMM3_AI_COMBAT_H

#include "va.h"

#include <vector>

#include "ai_tactical.h"
#include "armygrp.h"

class hero;
class town;
class NewmapCell;

// The AI's quick-combat speed bands. Retail compares the band against
// type_monster_data::catagory as a plain signed int (get_attack
// 0x4263d5 / inflict_melee_damage 0x426207); band 0 is the ranged band
// (get_attack 0x4263e0 routes catagory==0 with unblocked shooters
// through the ranged value), choose_melee proves slow == 4, and the DC
// enum supplies the intervening names and legacy `catagory` spelling.
enum type_speed_catagory {
    const_ranged = 0,
    const_very_fast = 1,
    const_fast = 2,
    const_average = 3,
    const_slow = 4,
    const_max_catagories = 5
};

// type_monster_data - PROVEN 72-byte record (0x48 stride: every
// consumer divides the vector's pointer difference by 72 through the
// 0x38e38e39 magic, e.g. vector::size at 0x42775d, and steps the element
// pointer by 0x48). Field offsets are byte-proven:
//   +0x00 slot        - armyGroup index: adjust_army (0x42492c) feeds
//                       it to Dismiss and indexes numTroops with it;
//                       get_area_value (0x424c45) takes |a-b|==1 over
//                       it for slot adjacency.
//   +0x04 creature    - get_spell_work_chance's TCreatureType argument
//                       (0x423e06) and modify_spell_damage's third.
//   +0x08 number      - take_damage zeroes it with total_value
//                       (0x423eb4) and recomputes it as
//                       ceil(total_value/value) (0x423ecc).
//   +0x0c original    - get_resurrection_value returns 0 unless it
//                       exceeds count (0x423d10).
//   +0x10 speed       - get_fastest_speed's max operand (0x4249a1).
//   +0x18/+0x20/+0x28/+0x30 doubles - get_attack multiplies
//                       count*hit_points by +0x28 for unblocked
//                       shooters and by +0x18 otherwise (0x4263f7 /
//                       0x426418); get_final_melee_value uses +0x20
//                       (0x426498); get_spell_damage caps raw damage
//                       through +0x30 (0x423e71).
//   +0x38 catagory    - get_attack's speed-band gate (0x4263d0).
//   +0x3c value       - take_damage's per-creature divisor (0x423ec9).
//   +0x40 total_value - the stack's remaining combat value.
// Combat value is computed from baseFightValue and forceModifier.
struct type_monster_data {
public:
    long index;  // +0x00
    TCreatureType type;  // +0x04
    long number;  // +0x08
    long original_number;  // +0x0c
    long speed;  // +0x10
    // +0x14 is alignment: Dreamcast type 0x5d4f and NH3API both place
    // the first double at +0x18 after speed at +0x10. The four-byte gap
    // is implicit under the proven eight-byte alignment.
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
    // Ordinary TU helper, expanded at both Complete call sites.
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

// The monster roster is a std::vector<type_monster_data>: three
// pointers, retail reading _First at +0x04 and _Last at +0x08 and the
// ctor (0x423f08) zeroing all three.

// type_AI_combat_data - the quick-combat simulation side. Offsets are
// byte-proven from the ctor's store sequence (0x423ee0) plus each
// accessor:
//   +0x00 creatures - allocator byte copied at 0x4276c4; the three
//                     pointers at +0x04/+0x08/+0x0c are zeroed by the
//                     primary ctor at 0x423f08.
//   +0x10 terrain   - -1 default, overwritten by the special-terrain
//                     jump table (0x423f74/0x423f9d).
//   +0x14 mana      - (short)hero[+0x18] widened (0x423f3d).
//   +0x18 can_cast  - set 1 then cleared by artifact tests (0x423f47).
//   +0x1c total_combat_value - kill() zeroes it (0x4262b8), adjust_army
//                     dismisses the whole group when it is 0
//                     (0x42488b), inflict_damage subtracts into it
//                     (0x42630a).
//   +0x24 current_hero - get_spell_work_chance's hero arguments
//                     (0x424a19/0x424c66), check_wall_archery_penalty's
//                     skill source (0x424824).
//   +0x28 current_army - armyGroup::Dismiss's this (0x424899) and the
//                     numTroops write target (0x42493d).
//   +0x2c enemy_hero - the ctor's fourth parameter (0x423f30).
//   +0x30 wall_archery_penalty / +0x32 wall_speed_limit -
//                     check_wall_archery_penalty's only outputs; the
//                     second is a speed-category floor (4, 5 or 6 by
//                     the walls' level), not a distance.
class type_AI_combat_data {
public:
    // DC ai_combat.h:245-246, dc 0x2c6a4; retained const mana getter.
    long get_mana() const;

protected:
    std::vector<type_monster_data> creatures;  // +0x00

public:
    // The battlefield's magic terrain, the value combatManager keeps as
    // m_magicTerrain: set from the cell's special terrain and passed with
    // it to hero::get_spell_level and GetManaCost. Dreamcast's byte here was
    // on_magic_plains; Complete widened it to the terrain kind.
    TSpecialTerrainType m_magicTerrain;  // +0x10

    type_AI_combat_data(const hero* new_hero, const armyGroup* new_army,
                        double base_modifier, const hero* _enemy_hero,
                        const town* enemy_town, NewmapCell* map_cell);
    type_AI_combat_data(const type_AI_combat_data& __that);
    void adjust_army(bool dismiss_hero);
    void do_aftermath(type_AI_combat_data& defender, town* enemy_town);

    // DC ai_combat.h:255-256, 0x2c6ac: load this+24 and return. Retail
    // expands the corresponding this+0x1c load in choose_melee. Vector
    // cardinality is creatures.size(), not this game accessor.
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
    // Sum of the units' combat values, rather than their hit points.
    long total_combat_value;  // +0x1c

    // The attacker's Tactics edge over the defender. A REAL FIELD, not
    // padding: initialize_creatures (0x424120) seeds it with 0, then
    // `movsx edx, byte [my_hero+0xdc]` (secondary-skill slot 19 =
    // Tactics) stores into it, subtracts the enemy hero's own slot 19
    // and clamps the result back to 0 on `jns` - which is what makes
    // the SIGNED long width byte-proven; 0x4267c0 reads it back.
    // The name is the DC's own (members.csv type_AI_combat_data,28 -
    // DC offset 28 == retail 0x20, the constant +4 shift this class
    // carries after `creatures` because VC6's std::vector is 16 B where
    // the DC's STLport is 12), and the semantics above corroborate it
    // independently.
    long tactics_advantage;  // +0x20

    hero* current_hero;  // +0x24
    armyGroup* current_army;  // +0x28

    const hero* enemy_hero;  // +0x2c, Dreamcast const hero*

    bool wall_archery_penalty;  // +0x30, natural padding at +0x31
    short wall_speed_limit;  // +0x32
};

// Getter body order recorded at ai_combat.h:245, 250, 255 and 260.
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
