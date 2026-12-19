#ifndef HOMM3_AI_SPELLVALUE_H
#define HOMM3_AI_SPELLVALUE_H

#include "va.h"

#include <vector>

#include "ai_creature_value.h"
#include "armygrp.h"

class hero;

// Evaluate a hero's spells against the army's combat value.
//
// Dreamcast places these accessors in ai_spellvalue.h. The five scalars
// occupy 20 bytes in both builds. The VC6 vector includes an allocator
// and adds four bytes to the Dreamcast layout.
class type_spellvalue {
public:
    type_spellvalue(const hero* new_hero);

    // Dreamcast marks the destructor compiler-generated.
    DC_ADDRESS(0x037e40, 0x8)
    DC_LOC(84, 2)
    bool can_cast_spells() const { return power > 0; }

    // Dreamcast declares the four unused accessors. Their bodies follow
    // the neighboring getters and setters.
    // @dc-declaration-only: 0x4078
    long get_duration() const { return duration; }
    // @dc-declaration-only: 0x4078
    long get_power() const { return power; }

    DC_ADDRESS(0x114bdc, 0x4)
    DC_LOC(99, 2)  // DC stub
    long get_mana() const { return mana; }
    // @dc-declaration-only: 0x4078
    long get_stack_value() const { return stack_value; }
    long get_best_spell_value(long bits) const;
    // Temporarily change power, duration and mana and return the change
    // in the best spell's value.
    long get_value_of_increase(long base_value, long power_change,
                               long duration_change, long mana_change);
    long get_raw_spell_value(SpellID spell) const;

    // @dc-declaration-only: 0x407b
    void set_duration(long arg) { duration = arg; }

    DC_ADDRESS(0x037e48, 0x4)
    DC_LOC(114, 2)  // DC stub
    void set_power(long arg) { power = arg; }

    DC_ADDRESS(0x114be0, 0x4)
    DC_LOC(119, 2)  // DC stub
    void set_mana(long arg) { mana = arg; }

    // has_ranged_advantage supplies the whole side's combat value.
    DC_ADDRESS(0x027c74, 0x4)
    DC_LOC(124, 2)  // DC stub
    void set_stack_value(long arg) { stack_value = arg; }

protected:
    void fill_creature_value_list();
    long get_damage_spell_value(SpellID spell, TSkillMastery mastery,
                                long times_castable, long combat_value) const;
    long get_enchantment_value(SpellID spell, TSkillMastery mastery,
                               long times_castable) const;
    long get_mass_damage_spell_value(SpellID spell, TSkillMastery mastery,
                                     long times_castable) const;
    long get_summoning_value(long damage, long times_castable) const;
    const hero* our_hero;  // +0x00
    long stack_value;  // +0x04
    long power;  // +0x08
    long duration;  // +0x0c
    long mana;  // +0x10
    std::vector<type_creature_value> list;  // +0x14
};
SIZE(type_spellvalue, 0x24);

#endif  /* HOMM3_AI_SPELLVALUE_H */
