#ifndef HOMM3_CREATURE_BANK_H
#define HOMM3_CREATURE_BANK_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "creature_bank_types.h"

// CRBANKS.TXT lists the banks in this order.
enum type_creature_bank_type {
    const_cyclops_bank = 0,
    const_dwarf_bank,
    const_griffin_bank,
    const_imp_bank,
    const_medusa_bank,
    const_naga_bank,
    const_dragonfly_bank,
    const_shipwreck_bank,
    const_derelict_bank,
    const_sepulcher_bank,
    const_dragon_bank,
    const_creature_bank_types,
    // WoG's zcrbank.txt ends here. The mod "WoG" of ERA adds banks of Horn of the
    // Abyss; 22 and 23 have no data.
    const_wog_creature_bank_types = 21,
    const_expanded_creature_bank_types = 32,
    const_first_creature_bank = const_cyclops_bank
};

// Up to four creature types plus an eCreatureNone terminator in guard_types.
enum ECreatureBankGuardTypeCount {
    CREATURE_BANK_GUARD_TYPE_COUNT = 4
};

// Initial stack counts that need splitting. A bank with all four
// guards keeps its original stacks.
enum type_creature_bank_guard_shape {
    CREATURE_BANK_GUARDS_ONE_STACK = 1,
    CREATURE_BANK_GUARDS_TWO_STACKS = 2,
    CREATURE_BANK_GUARDS_THREE_STACKS = 3
};

// Guards and rewards for one of the four possible encounters.
struct type_creature_bank_level {
    armyGroup m_guards;
    i32 m_resources[NUM_RESOURCES];
    TCreatureType m_rewardCreature;
    i8 m_rewardCreatures;
    i8 m_chance;
    i8 m_upgradeChance;
    i8 m_treasureArtifacts;
    i8 m_minorArtifacts;
    i8 m_majorArtifacts;
    i8 m_relicArtifacts;
};

enum ECreatureBankLevelCount {
    CREATURE_BANK_LEVEL_COUNT = 4
};

struct type_creature_bank_traits {
    std::string m_name;
    type_creature_bank_level m_levels[CREATURE_BANK_LEVEL_COUNT];
};

extern const type_creature_bank_traits (&const_creature_bank_traits)[const_expanded_creature_bank_types];

bool initialize_creature_bank_traits();
void initialize_creature_bank(type_creature_bank& bank,
                              i32 type, i32 bankIndex = -1);

#endif
