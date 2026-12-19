#ifndef HOMM3_CREATURE_BANK_H
#define HOMM3_CREATURE_BANK_H

#include <string>
#include <vector>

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
    int m_resources[NUM_RESOURCES];
    TCreatureType m_rewardCreature;
    signed char m_rewardCreatures;
    signed char m_chance;
    signed char m_upgradeChance;
    signed char m_treasureArtifacts;
    signed char m_minorArtifacts;
    signed char m_majorArtifacts;
    signed char m_relicArtifacts;
};
SIZE(type_creature_bank_level, 0x60);

// Evidence: The constructor at 0x47aad0 builds four levels, 0x60 bytes apart.
enum ECreatureBankLevelCount {
    CREATURE_BANK_LEVEL_COUNT = 4
};

struct type_creature_bank_traits {
    std::string m_name;
    type_creature_bank_level m_levels[CREATURE_BANK_LEVEL_COUNT];
};
SIZE(type_creature_bank_traits, 0x190);

extern const type_creature_bank_traits (&const_creature_bank_traits)[const_creature_bank_types];

void initialize_creature_bank(type_creature_bank& bank,
                              type_creature_bank_type type);

#endif  /* HOMM3_CREATURE_BANK_H */
