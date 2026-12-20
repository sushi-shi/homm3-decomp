#ifndef HOMM3_AI_SPELLVALUE_H
#define HOMM3_AI_SPELLVALUE_H

#include "va.h"

#include <vector>

#include "ai_creature_value.h"
#include "armygrp.h"

class hero;

// Evaluate a hero's spells against the army's combat value.
class type_spellvalue {
public:
    type_spellvalue(const hero* new_hero);

    bool can_cast_spells() const { return power > 0; }

    long get_duration() const { return duration; }
    long get_power() const { return power; }

    long get_mana() const { return mana; }
    long get_stack_value() const { return stack_value; }
    long get_best_spell_value(long bits) const;
    // Temporarily change power, duration and mana and return the change
    // in the best spell's value.
    long get_value_of_increase(long base_value, long power_change,
                               long duration_change, long mana_change);
    long get_raw_spell_value(SpellID spell) const;

    void set_duration(long arg) { duration = arg; }

    void set_power(long arg) { power = arg; }

    void set_mana(long arg) { mana = arg; }

    // has_ranged_advantage supplies the whole side's combat value.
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
    const hero* our_hero;
    long stack_value;
    long power;
    long duration;
    long mana;
    std::vector<type_creature_value> list;
};

#endif
