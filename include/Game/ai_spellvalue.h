// ai_spellvalue.h - E:\gamedcs\ai_spellvalue.h, the AI's per-hero spell
// valuer.
// HAND-OWNED. The Dreamcast roster gives this class its own header of
// exactly this name (cited by set_stack_value at ai.cpp:2457,
// can_cast_spells / set_power at ai_player.cpp:1756/1763 and get_mana /
// set_mana at philai.cpp:914/921), so the type lives here rather than in
// any one consumer's header. Every member below is Dreamcast-attested and
// every offset is retail-byte-proven by the philai.cpp bodies.
#ifndef HOMM3_AI_SPELLVALUE_H
#define HOMM3_AI_SPELLVALUE_H

#include "va.h"

#include <vector>

#include "ai_creature_value.h"
#include "armygrp.h"

class hero;

// The AI's class of a spell (bits 15..20 of TSpellTraits::m_flags, which
// get_raw_spell_value switches on) is armygrp.h's SPELL_FLAG_AI_* in
// ESpellTraitFlags, beside the record.

// Retail layout (36 B): the five Dreamcast scalars in DC order, then the
// creature-value vector.  DC reports 32 because its STLport vector is
// three pointers; VC6's Dinkumware vector carries the allocator byte
// first, so the retail object runs to 0x24 - which the constructor
// proves by storing the allocator at +0x14 and the three pointers at
// +0x18/+0x1c/+0x20.

// The size is corroborated FRAME-SIDE by a second body:
// combatManager::has_ranged_advantage (0x420a80) builds one as a local at
// [ebp-0x50] under a `sub esp,0x44` frame whose other ten dwords are all
// accounted for, which fixes sizeof at exactly 0x24; the same body pins
// stack_value at +0x04 (it writes the side's total combat value there
// before asking for a spell value) and the vector at +0x14 through the
// compiler-generated destructor it INLINES - `operator delete(+0x18)`
// followed by zero stores to +0x18/+0x1c/+0x20.
class type_spellvalue {
public:
    type_spellvalue(const hero* new_hero);

    // CodeView LF_ONEMETHOD marks ~type_spellvalue compiler-generated
    // (compgenx, attributes 0x103); ai.cpp enrolls the generated body.

    // ai_spellvalue.h:84 in the Dreamcast roster - the guard
    // AI_get_spell_value applies before appraising anything.
    // Original ?can_cast_spells@type_spellvalue@@QBA_NXZ proves bool.
    DC_ADDRESS(0x037e40, 0x8)
    DC_LOC(84, 2)
    bool can_cast_spells() const { return power > 0; }

    // Dreamcast declares get_duration/get_power here, get_stack_value after
    // get_mana and set_duration before set_power, and never calls them, so
    // no native image has a body. Its located siblings are one-line header
    // accessors five lines apart (can_cast_spells :84, get_mana :99,
    // set_power :114), and :89/:94 and :109 are free for these: written as
    // the same field accessors.
    // @dc-declaration-only: 0x4078
    long get_duration() const { return duration; }
    // @dc-declaration-only: 0x4078
    long get_power() const { return power; }

    // DC ai_spellvalue.h:99 (philai.obj). AI_set_hero_bonuses reads this
    // initial pool for the well/spring valuations.
    DC_ADDRESS(0x114bdc, 0x4)
    DC_LOC(99, 2)  // DC stub
    long get_mana() const { return mana; }
    // @dc-declaration-only: 0x4078
    long get_stack_value() const { return stack_value; }
    long get_best_spell_value(long bits) const;
    // E:\gamedcs\philai.cpp:1699 () - the what-if probe:
    // bump power/duration/mana, re-ask get_best_spell_value, restore,
    // return the delta against the caller's baseline.  DEFINED in
    // philai.cpp as the DC build does; retail keeps no out-of-line row
    // (AI_set_hero_bonuses expands it at all six probe sites).
    long get_value_of_increase(long base_value, long power_change,
                               long duration_change, long mana_change);
    long get_raw_spell_value(SpellID spell) const;

    // @dc-declaration-only: 0x407b
    void set_duration(long arg) { duration = arg; }

    // DC ai_spellvalue.h:114 - the one-store setter, inlined at both
    // type_school_artifact::get_value call sites.
    DC_ADDRESS(0x037e48, 0x4)
    DC_LOC(114, 2)  // DC stub
    void set_power(long arg) { power = arg; }

    // DC ai_spellvalue.h:119 (philai.obj). The same consumer
    // reseeds the valuer from hero::mana through this setter.
    DC_ADDRESS(0x114be0, 0x4)
    DC_LOC(119, 2)  // DC stub
    void set_mana(long arg) { mana = arg; }

    // DC ai_spellvalue.h:124 - the one-store setter, inlined at every call
    // site (DC retains an out-of-line copy).
    // combatManager::do_combat_ai writes the side's whole combat value
    // here before asking for a spell value.
    DC_ADDRESS(0x027c74, 0x4)
    DC_LOC(124, 2)  // DC stub
    void set_stack_value(long arg) { stack_value = arg; }

protected:
    // E:\\gamedcs\\philai.cpp:1610. Complete expands this one-call helper
    // into the constructor, but the Dreamcast member boundary and local
    // inventory remain authoritative source-shape evidence.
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
