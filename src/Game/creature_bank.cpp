#include <stdlib.h>
#include <string.h>
#include <algorithm>

#include "terrain.h"
#include "creature_bank.h"

#include "creaturetype.h"
#include "game.h"
#include "hdoptions.h"
#include "misc.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "era_creature_bank.h"
#include "era_profile.h"
#include "era.h"
#include "era_bank_rewards.h"
#include "textresource.h"

// The loader fills the table directly. The rest of the game reads
// it through a const reference.
static type_creature_bank_traits g_creatureBankTypesImp[const_expanded_creature_bank_types];

const type_creature_bank_traits (&const_creature_bank_traits)[const_expanded_creature_bank_types] =
    g_creatureBankTypesImp;

// Each bank name and its four armies need construction.

// The sheet gives counts and chances. The caller supplies the creature
// types, so skip the columns containing their names.
static void initialize_creature_bank_level(
    type_creature_bank_level& traits,
    const TSpreadsheetResource::TStringVector& resource)
{
    i32 column = 2;
    i32 i;
    traits.m_chance = atoi(resource[column++]);
    traits.m_guards.numTroops[0] = atoi(resource[column++]);
    column++;
    traits.m_upgradeChance = atoi(resource[column++]);
    for (i = 1; i < CREATURE_BANK_GUARD_TYPE_COUNT; i++) {
        traits.m_guards.numTroops[i] = atoi(resource[column++]);
        column++;
        if (traits.m_guards.numTroops[i] == 0)
            traits.m_guards.armies[i] = eCreatureNone;
    }

    column++;
    for (i = 0; i < NUM_RESOURCES; i++)
        traits.m_resources[i] = atoi(resource[column++]);

    traits.m_rewardCreatures = atoi(resource[column++]);
    column++;
    if (traits.m_rewardCreatures == 0)
        traits.m_rewardCreature = eCreatureNone;

    traits.m_treasureArtifacts = atoi(resource[column++]);
    traits.m_minorArtifacts = atoi(resource[column++]);
    traits.m_majorArtifacts = atoi(resource[column++]);
    traits.m_relicArtifacts = atoi(resource[column++]);
}

namespace Era {
type_creature_bank_traits& bankTraits(i32 kind)
{
    if (freeBank(kind)) {
        if (type_creature_bank_traits* extra = addedBank(kind))
            return *extra;
    }
    assert(u32(kind) < const_expanded_creature_bank_types);
    return g_creatureBankTypesImp[kind];
}

static void expansionBanks()
{
    TSpreadsheetResource* sheet=ResourceManager::ExpansionSheet("zcrbank.txt");
    enum { HeaderRows = 2, NameColumn = 0, ColumnCount = 26 };
    if (!sheet)
        return;
    // Keep Complete's own rewards, including sulfur at Naga Banks.
    // WoG's zcrbank.txt adds four levels for each expansion bank.
    for (i32 kind=const_creature_bank_types; kind<const_wog_creature_bank_types; ++kind) {
        i32 row=HeaderRows+kind*CREATURE_BANK_LEVEL_COUNT;
        if (row+CREATURE_BANK_LEVEL_COUNT>sheet->GetNumberOfRows())
            break;
        type_creature_bank_traits& t=g_creatureBankTypesImp[kind];
        i32 total=0;
        i32 level;
        for (level=0; level<CREATURE_BANK_LEVEL_COUNT; ++level) {
            if (sheet->GetNumberOfColumns(row+level)<ColumnCount)
                break;
            type_creature_bank_level& dst=t.m_levels[level];
            dst.m_guards.Initialize();
            dst.m_rewardCreature=eCreatureNone;
            initialize_creature_bank_level(dst,sheet->GetRow(row+level));
            if (dst.m_chance<=0 || dst.m_chance>100)
                break;
            total+=dst.m_chance;
        }
        if (total==100 && level==CREATURE_BANK_LEVEL_COUNT)
            t.m_name=sheet->GetRow(row)[NameColumn];
    }
    delete sheet;
}

static bool loadBanks(type_creature_bank_traits* banks)
{
    if (!installed())
        return true;
    if (!menuRevision() && !prepareMenu())
        return false;
    expansionBanks();
    for (i32 kind = const_creature_bank_types; kind < const_expanded_creature_bank_types; ++kind)
        expansionBank(kind, banks[kind]);
    return true;
}
}

bool initialize_creature_bank_traits()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "crbanks.txt");
    if (!sheet)
        return false;
    // Retail bug: the guard admits 13 rows (two headers and one per
    // bank), but the loop below reads a row per bank level, 2 + 11 * 4.
    if (sheet->GetNumberOfRows() < const_creature_bank_types + 2) {
        ResourceManager::Dispose(sheet);
        return false;
    }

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
        { eCreatureSkeleton, eCreatureZombie,
          eCreatureWight, eCreatureVampire, eCreatureNone },
        { eCreatureGreenDragon, eCreatureRedDragon,
          eCreatureGoldDragon, eCreatureBlackDragon, eCreatureNone }
    };
    static TCreatureType reward_types[const_creature_bank_types] = {
        eCreatureNone, eCreatureNone, eCreatureAngel, eCreatureNone,
        eCreatureNone, eCreatureNone, eCreatureWyvern, eCreatureNone,
        eCreatureNone, eCreatureNone, eCreatureNone
    };

    i32 i;
    i32 row = 2;
    i32 j;
    i32 k;
    for (i = 0; i < const_creature_bank_types; i++) {
        const TSpreadsheetResource::TStringVector& resource = sheet->GetRow(row);
        g_creatureBankTypesImp[i].m_name = resource[0];

        for (j = 0; j < CREATURE_BANK_LEVEL_COUNT; j++) {
            type_creature_bank_level& level = g_creatureBankTypesImp[i].m_levels[j];
            level.m_guards.Initialize();
            for (k = 0; k < CREATURE_BANK_GUARD_TYPE_COUNT + 1; k++) {
                if (guard_types[i][k] == eCreatureNone)
                    break;
                level.m_guards.armies[k] = guard_types[i][k];
            }
            level.m_rewardCreature = reward_types[i];

            initialize_creature_bank_level(level, sheet->GetRow(row));

            row++;
        }
    }

    // The game's table pays Naga Banks in sulfur. HD+ makes it gems, the
    // rare resource of their Tower, unless the table has been changed; the
    // first level tells.
    const i32 firstLevelSulfur = 8;
    type_creature_bank_level* nagas = g_creatureBankTypesImp[const_naga_bank].m_levels;
    if (gHDOptions.active && gHDOptions.hdPlus
        && nagas[0].m_resources[SULFUR] == firstLevelSulfur) {
        for (j = 0; j < CREATURE_BANK_LEVEL_COUNT; j++)
            std::swap(nagas[j].m_resources[SULFUR], nagas[j].m_resources[GEMS]);
    }

    ResourceManager::Dispose(sheet);
    return Era::loadBanks(g_creatureBankTypesImp);
}

// Divide the remaining troops between the original stack and each
// new stack. Keep searching forward from the last free slot.
static void split_slot(armyGroup& army_group, i32 slot, i32 groups)
{
    // Expansion rows can keep a single guard in a non-leading slot.
    if (army_group.armies[slot] == eCreatureNone || army_group.numTroops[slot] < 2)
        return;
    i32 groupsLeft;
    i32 freeSlot = slot;
    for (groupsLeft = groups; groupsLeft > 1; --groupsLeft) {
        while (freeSlot < armyGroup::ARMY_GROUP_SLOT_COUNT
               && army_group.armies[freeSlot] != eCreatureNone)
            ++freeSlot;
        if (freeSlot == armyGroup::ARMY_GROUP_SLOT_COUNT)
            break;
        i32 amount = army_group.numTroops[slot] / groupsLeft;
        army_group.numTroops[slot] -= amount;
        army_group.Add(army_group.armies[slot], amount, freeSlot);
    }
}

// A roll above the first three weights selects the fourth level.
// Draw artifact rewards from the highest class down.
void initialize_creature_bank(type_creature_bank& bank,
                              i32 type, i32 bankIndex)
{
    const type_creature_bank_traits& traits = Era::bankTraits(type);
    i32 which;
    i32 roll = Random(1, 100);
    for (which = 0; which < CREATURE_BANK_LEVEL_COUNT - 1; ++which) {
        roll -= traits.m_levels[which].m_chance;
        if (roll <= 0)
            break;
    }

    const type_creature_bank_level* level =
        &traits.m_levels[which];
    bank.guards = level->m_guards;
    memcpy(bank.resources, level->m_resources, sizeof(bank.resources));
    bank.reward_creature = level->m_rewardCreature;
    bank.reward_creatures = level->m_rewardCreatures;

    if (bankIndex == -1 && gpGame)
        bankIndex = gpGame->creature_banks.size();
    Era::rollBankPrizes(bank, type, which, bankIndex);
    i32 drawn;
    for (drawn = 0; drawn < level->m_relicArtifacts; ++drawn)
        bank.artifacts.push_back(gpGame->GetRandomArtifactId(ArtifactClassRelic));
    for (drawn = 0; drawn < level->m_majorArtifacts; ++drawn)
        bank.artifacts.push_back(gpGame->GetRandomArtifactId(ArtifactClassMajor));
    for (drawn = 0; drawn < level->m_minorArtifacts; ++drawn)
        bank.artifacts.push_back(gpGame->GetRandomArtifactId(ArtifactClassMinor));
    for (drawn = 0; drawn < level->m_treasureArtifacts; ++drawn)
        bank.artifacts.push_back(gpGame->GetRandomArtifactId(ArtifactClassTreasure));

    // Each letter is one starting stack. Brackets mark the slot
    // tested for an upgrade after splitting.
    //
    //    A       ->   A  A [A] A  A
    //    A B     ->   A  B  B [A] A
    //    A B C   ->  [A] B  C  B  A
    //    A B C D ->  [A] B  C  D
    i32 slot = 0;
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
        if (bank.guards.armies[slot] != eCreatureNone && bank.guards.numTroops[slot] > 0 &&
            gpGame->is_base_creature_type(bank.guards.armies[slot]))
            bank.guards.armies[slot] = gpGame->get_upgraded_creature_type(bank.guards.armies[slot]);
    }
}
