#ifndef HOMM3_AI_SPELLVALUE_H
#define HOMM3_AI_SPELLVALUE_H

#include <vector>

#include "fixed_ints.h"
#include "ai_creature_value.h"
#include "armygrp.h"

class hero;

// Evaluate a hero's spells against the army's combat value.
class type_spellvalue {
public:
    type_spellvalue(const hero* new_hero);

    bool can_cast_spells() const { return power > 0; }

    i32 get_duration() const { return duration; }
    i32 get_power() const { return power; }

    i32 get_mana() const { return mana; }
    i32 get_stack_value() const { return stack_value; }
    i32 get_best_spell_value(i32 bits) const;
    // Temporarily change power, duration and mana and return the change
    // in the best spell's value.
    i32 get_value_of_increase(i32 base_value, i32 power_change,
                              i32 duration_change, i32 mana_change);
    i32 get_raw_spell_value(SpellID spell) const;

    void set_duration(i32 arg) { duration = arg; }

    void set_power(i32 arg) { power = arg; }

    void set_mana(i32 arg) { mana = arg; }

    // has_ranged_advantage supplies the whole side's combat value.
    void set_stack_value(i32 arg) { stack_value = arg; }

protected:
    void fill_creature_value_list();
    i32 get_damage_spell_value(SpellID spell, TSkillMastery mastery,
                               i32 times_castable, i32 combat_value) const;
    i32 get_enchantment_value(SpellID spell, TSkillMastery mastery,
                              i32 times_castable) const;
    i32 get_mass_damage_spell_value(SpellID spell, TSkillMastery mastery,
                                    i32 times_castable) const;
    i32 get_summoning_value(i32 damage, i32 times_castable) const;
    const hero* our_hero;
    i32 stack_value;
    i32 power;
    i32 duration;
    i32 mana;
    std::vector<type_creature_value> list;
};

#endif
