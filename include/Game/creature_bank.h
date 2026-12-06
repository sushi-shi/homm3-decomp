#ifndef HOMM3_CREATURE_BANK_H
#define HOMM3_CREATURE_BANK_H

#include <string>
#include <vector>

#include "creature_bank_types.h"

// Only the currently consumed name field is exposed.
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
    const_creature_bank_types
};

// The spreadsheet names at most four guard types. The loader adds one
// eCreatureNone terminator.
enum ECreatureBankGuardTypeCount {
    CREATURE_BANK_GUARD_TYPE_COUNT = 4
};

// The three guard shapes initialize_creature_bank's splitter knows, named
// because they are switch labels and the tree cases on enumerators.
enum type_creature_bank_guard_shape {
    CREATURE_BANK_GUARDS_ONE_STACK = 1,
    CREATURE_BANK_GUARDS_TWO_STACKS = 2,
    CREATURE_BANK_GUARDS_THREE_STACKS = 3
};

struct type_creature_bank_level {
    armyGroup m_guards;
    int m_resources[NUM_RESOURCES];
    TCreatureType m_rewardCreature;
    signed char m_rewardCreatures;
    signed char m_chance;
    signed char m_upgradeChance;
    signed char m_treasureArtifacts;
    signed char m_minorArtifacts;
    signed char m_majorArtifacts;
    signed char m_relicArtifacts;

    type_creature_bank_level();
};

// The constructor first initializes the 16-byte Dinkumware string
// consumed by the help-text selector, then the four levels above. This
// independently closes the 0x190 stride; only the old anonymous tail is
// retired.
enum ECreatureBankLevelCount {
    CREATURE_BANK_LEVEL_COUNT = 4
};

struct type_creature_bank_traits {
    std::string m_name;
    type_creature_bank_level m_levels[CREATURE_BANK_LEVEL_COUNT];

    type_creature_bank_traits();
};

extern const type_creature_bank_traits (&const_creature_bank_traits)[const_creature_bank_types];

void initialize_creature_bank(type_creature_bank& bank,
                              type_creature_bank_type type);

#endif
