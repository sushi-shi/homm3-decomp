#ifndef HOMM3_AI_SPELLVALUE_H
#define HOMM3_AI_SPELLVALUE_H

#include <vector>

#include "ai_creature_value.h"
#include "armygrp.h"

class hero;

// The AI's class of a spell (bits 15..20 of TSpellTraits::m_flags, which
// get_raw_spell_value switches on) is armygrp.h's SPELL_FLAG_AI_* in
// ESpellTraitFlags, beside the record.

class type_spellvalue {
public:
    type_spellvalue(const hero* new_hero);

    bool can_cast_spells() const { return power > 0; }

    // Its located siblings are one-line header accessors five lines apart
    // (can_cast_spells :84, get_mana :99, set_power :114), and :89/:94 and
    // :109 are free for these
    long get_duration() const { return duration; }
    long get_power() const { return power; }

    // AI_set_hero_bonuses reads this initial pool for the well/spring
    // valuations.
    long get_mana() const { return mana; }
    long get_stack_value() const { return stack_value; }
    long get_best_spell_value(long bits) const;
    long get_value_of_increase(long base_value, long power_change,
                               long duration_change, long mana_change);
    long get_raw_spell_value(SpellID spell) const;

    void set_duration(long arg) { duration = arg; }

    void set_power(long arg) { power = arg; }

    void set_mana(long arg) { mana = arg; }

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
