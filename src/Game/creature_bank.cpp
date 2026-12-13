#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "terrain.h"
#include "creature_bank.h"

#include "creaturetype.h"
#include "game.h"
#include "misc.h"
#include "resourcemanager.h"
#include "textresource.h"

// The bank traits table itself, and the pointer every consumer reads it
// through. Retail proves the split from both ends: the loader below
// addresses 0x695038 as an IMMEDIATE (a compiland-local array), while
// get_creature_bank_help_text at 0x40d3f0 reaches the same records with
// `mov edx, [0x67029c]` - a pointer LOAD. The array carries a constructor,
// so its cinit initializer at 0x47aa20 is retail's own and stays excluded.
// Name fits retail's .bss order; no native spelling.
DATA(0x00695038)
static type_creature_bank_traits g_creatureBankTypesImp[const_creature_bank_types];

DATA(0x0067029c)
const type_creature_bank_traits (&const_creature_bank_traits)[const_creature_bank_types] =
    g_creatureBankTypesImp;

// The name string and each level's armyGroup supply all the construction.
// SoD emits the traits constructor, its destructor and the level constructor
// in that order. Dreamcast attributes all three to creature_bank.cpp:25.
VA_COMPGEN(0x0047aad0, 0x5E, CLASS_CTOR, type_creature_bank_traits)
MAC_COMPGEN_ADDRESS(0x089f90, 0x54, CLASS_CTOR, type_creature_bank_traits)

// The Mac array-construction descriptor at TOC-0x75bc names this constructor.
MAC_COMPGEN_ADDRESS(0x089fe4, 0x30, CLASS_CTOR, type_creature_bank_level)

// original initialize_creature_bank_level.
// DC proves static linkage and both reference parameters; inlined in
// initialize_creature_bank_traits.
DC_ADDRESS(0x070fe0, 0x14a)
MAC_ADDRESS(0x0893bc, 0x19c)
DC_LOC(32, 30)
static void initialize_creature_bank_level(type_creature_bank_level& traits,
                                       const std::vector<char*>& resource)
{
    int column = 2;
    traits.m_chance = atoi(resource[column++]);
    traits.m_guards.numTroops[0] = atoi(resource[column]);
    column += 2;
    traits.m_upgradeChance = atoi(resource[column++]);
    for (int guard = 1; guard < CREATURE_BANK_GUARD_TYPE_COUNT; ++guard) {
        traits.m_guards.numTroops[guard] = atoi(resource[column]);
        column += 2;
        if (traits.m_guards.numTroops[guard] == 0)
            traits.m_guards.armies[guard] = eCreatureNone;
    }

    ++column;
    for (int resourceId = 0; resourceId < NUM_RESOURCES; ++resourceId)
        traits.m_resources[resourceId] = atoi(resource[column++]);

    traits.m_rewardCreatures = atoi(resource[column]);
    column += 2;
    if (traits.m_rewardCreatures == 0)
        traits.m_rewardCreature = eCreatureNone;

    traits.m_treasureArtifacts = atoi(resource[column++]);
    traits.m_minorArtifacts = atoi(resource[column++]);
    traits.m_majorArtifacts = atoi(resource[column]);
    traits.m_relicArtifacts = atoi(resource[column + 1]);
}

VA(0x0047ab30, 0x254)
DC_ADDRESS(0x07112c, 0xec)
MAC_ADDRESS(0x089558, 0x1ac)
DC_LOC(67, 75)
bool initialize_creature_bank_traits()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006703a8, creatureBankSpreadsheetName, "crbanks.txt"));
    if (!sheet)
        return false;
    // DC retains ResourceManager::Dispose; the wrapper is inlined.
    // Retail bug: the guard admits 13 rows (two headers and one per
    // bank), but the loop below reads a row per bank level, 2 + 11 * 4.
    if (sheet->GetNumberOfRows() < 13) {
        ResourceManager::Dispose(sheet);
        return false;
    }

    DATA(0x006702a0)
    static TCreatureType guard_types[const_creature_bank_types][CREATURE_BANK_GUARD_TYPE_COUNT + 1] = {
        { eCreatureCyclops, eCreatureNone },
        { eCreatureDwarf, eCreatureNone },
        { eCreatureGriffin, eCreatureNone },
        { eCreatureImp, eCreatureNone },
        { eCreatureMedusa, eCreatureNone },
        { eCreatureNagaSentinel, eCreatureNone },
        { eCreatureDragonFly, eCreatureNone },
        { eCreatureWight, eCreatureNone },
        { eCreatureWaterElemental, eCreatureNone },
        { eCreatureSkeleton, eCreatureWalkingDead,
          eCreatureWight, eCreatureVampire, eCreatureNone },
        { eCreatureGreenDragon, eCreatureRedDragon,
          eCreatureGoldDragon, eCreatureBlackDragon, eCreatureNone }
    };
    DATA(0x0067037c)
    static TCreatureType reward_types[const_creature_bank_types] = {
        eCreatureNone, eCreatureNone, eCreatureAngel, eCreatureNone,
        eCreatureNone, eCreatureNone, eCreatureWyvern, eCreatureNone,
        eCreatureNone, eCreatureNone, eCreatureNone
    };

    int row = 2;
    for (int bank = 0; bank < const_creature_bank_types; ++bank) {
        type_creature_bank_traits* traits = &g_creatureBankTypesImp[bank];
        const TSpreadsheetResource::TStringVector& resource = sheet->GetRow(row);
        traits->m_name = resource[0];

        type_creature_bank_level* level = traits->m_levels;
        for (int levelIndex = 0; levelIndex < CREATURE_BANK_LEVEL_COUNT; ++levelIndex) {
            level->m_guards.Initialize();
            for (int slot = 0; slot < CREATURE_BANK_GUARD_TYPE_COUNT + 1; ++slot) {
                if (guard_types[bank][slot] == eCreatureNone)
                    break;
                level->m_guards.armies[slot] = guard_types[bank][slot];
            }
            level->m_rewardCreature = reward_types[bank];

            initialize_creature_bank_level(*level, sheet->GetRow(row));

            ++row;
            ++level;
        }

    }

    ResourceManager::Dispose(sheet);
    return true;
}

// Inlined at all five of
// initialize_creature_bank's call sites. The free-slot cursor starts AT the
// slot being split and is carried across the whole run.
DC_ADDRESS(0x071218, 0xb8)
MAC_ADDRESS(0x089704, 0x9c)
DC_LOC(146, 16)
static void split_slot(armyGroup& currentArmyGroup, long slot, long groups)
{
    long groupsLeft;
    long freeSlot = slot;
    for (groupsLeft = groups; groupsLeft > 1; --groupsLeft) {
        while (freeSlot < armyGroup::ARMY_GROUP_SLOT_COUNT
               && currentArmyGroup.armies[freeSlot] != eCreatureNone)
            ++freeSlot;
        if (freeSlot == armyGroup::ARMY_GROUP_SLOT_COUNT)
            break;
        long amount = currentArmyGroup.numTroops[slot] / groupsLeft;
        currentArmyGroup.numTroops[slot] -= amount;
        currentArmyGroup.Add(currentArmyGroup.armies[slot], amount, freeSlot);
    }
}

// One roll picks the level: the first three weights are walked down until
// the running roll goes non-positive, and falling off the end selects the
// fourth. The chosen record's guards, resource row, reward creature and
// reward count are copied straight into the bank, then four artifact loops
// draw from the relic, major, minor and treasure classes in that order.

// The guard split is a three-case switch on the army count, and its arms
// also decide which slot the upgrade roll may promote: one stack becomes
// five groups and slot 2 is the candidate, two become 2+3 with slot 3, and
// three become 2+2 with slot 0.

// DC records bank as
// type_creature_bank& (parameter sp+0x34).
VA(0x0047ad90, 0x36E)
DC_ADDRESS(0x0712d0, 0x210)
MAC_ADDRESS(0x0897a0, 0x348)
OD_ADDRESS(0x4d5590, 0x29e)
DC_LOC(166, 61)
void initialize_creature_bank(type_creature_bank& bank,
                              type_creature_bank_type type)
{
    int which;
    int roll = Random(1, 100);
    for (which = 0; which < CREATURE_BANK_LEVEL_COUNT - 1; ++which) {
        roll -= const_creature_bank_traits[type].m_levels[which].m_chance;
        if (roll <= 0)
            break;
    }

    const type_creature_bank_level* level =
        &const_creature_bank_traits[type].m_levels[which];
    bank.guards = level->m_guards;
    memcpy(bank.resources, level->m_resources, sizeof(bank.resources));
    bank.reward_creature = level->m_rewardCreature;
    bank.reward_creatures = level->m_rewardCreatures;

    int drawn;
    for (drawn = 0; drawn < level->m_relicArtifacts; ++drawn)
        bank.artifacts.push_back(gpGame->GetRandomArtifactId(ArtifactClassRelic));
    for (drawn = 0; drawn < level->m_majorArtifacts; ++drawn)
        bank.artifacts.push_back(gpGame->GetRandomArtifactId(ArtifactClassMajor));
    for (drawn = 0; drawn < level->m_minorArtifacts; ++drawn)
        bank.artifacts.push_back(gpGame->GetRandomArtifactId(ArtifactClassMinor));
    for (drawn = 0; drawn < level->m_treasureArtifacts; ++drawn)
        bank.artifacts.push_back(gpGame->GetRandomArtifactId(ArtifactClassTreasure));

    long slot = 0;
    switch (bank.guards.GetNumArmies()) {
    case CREATURE_BANK_GUARDS_ONE_STACK:
        split_slot(bank.guards, 0, 5);
        slot = 2;
        break;
    case CREATURE_BANK_GUARDS_TWO_STACKS:
        split_slot(bank.guards, 1, 2);
        split_slot(bank.guards, 0, 3);
        slot = 3;
        break;
    case CREATURE_BANK_GUARDS_THREE_STACKS:
        split_slot(bank.guards, 1, 2);
        split_slot(bank.guards, 0, 2);
        slot = 0;
        break;
    }

    if (Random(1, 100) <= level->m_upgradeChance) {
        if (gpGame->isBaseCreature(bank.guards.armies[slot]))
            bank.guards.armies[slot] = gpGame->upgradedCreatureType(bank.guards.armies[slot]);
    }
}
