#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "terrain.h"
#include "creature_bank.h"

#include "creaturetype.h"
#include "game.h"
#include "misc.h"
#include "resourcemanager.h"
#include "expansion.h"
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
    int column = 2;
    int i;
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

// WoG's zcrbank.txt supplies the four difficulties, prizes and counts.
// Its Cr1..Cr4 placeholders need the subtype-specific creature IDs.
namespace Era {
void expansionBanks()
{
    TSpreadsheetResource* sheet=ResourceManager::ExpansionSheet("zcrbank.txt");
    if (!sheet)
        return;
    static const int types[10][5]={
        {22,18,22,18,-1}, {33,29,33,29,-1},
        {0,2,4,6,160}, {14,16,18,20,161}, {28,30,32,34,162}, {42,44,46,48,163},
        {62,-1,-1,-1,63}, {62,-1,-1,-1,63}, {36,-1,-1,-1,36}, {73,75,73,75,-1}
    };
    for (int kind=11; kind<const_expanded_creature_bank_types; ++kind) {
        int row=2+kind*4;
        if (row+4>sheet->GetNumberOfRows())
            break;
        type_creature_bank_traits& t=g_creatureBankTypesImp[kind];
        int total=0;
        for (int level=0; level<4; ++level) {
            if (sheet->GetNumberOfColumns(row+level)<26)
                break;
            type_creature_bank_level& dst=t.m_levels[level];
            dst.m_guards.Initialize();
            for (int i=0; i<4; ++i) {
                int unit=types[kind-11][i];
                if (kind==11 && level==3)
                    ++unit;
                dst.m_guards.armies[i]=TCreatureType(unit);
            }
            dst.m_rewardCreature=TCreatureType(types[kind-11][4]);
            initialize_creature_bank_level(dst,sheet->GetRow(row+level));
            if (dst.m_chance<=0 || dst.m_chance>100)
                break;
            total+=dst.m_chance;
        }
        if (total==100 && level==4)
            t.m_name=sheet->GetRow(row)[0];
    }
    delete sheet;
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

    int i;
    int row = 2;
    int j;
    int k;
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

    ResourceManager::Dispose(sheet);
    Era::expansionBanks();
    return true;
}

// Divide the remaining troops between the original stack and each
// new stack. Keep searching forward from the last free slot.
static void split_slot(armyGroup& army_group, long slot, long groups)
{
    long groupsLeft;
    long freeSlot = slot;
    for (groupsLeft = groups; groupsLeft > 1; --groupsLeft) {
        while (freeSlot < armyGroup::ARMY_GROUP_SLOT_COUNT
               && army_group.armies[freeSlot] != eCreatureNone)
            ++freeSlot;
        if (freeSlot == armyGroup::ARMY_GROUP_SLOT_COUNT)
            break;
        long amount = army_group.numTroops[slot] / groupsLeft;
        army_group.numTroops[slot] -= amount;
        army_group.Add(army_group.armies[slot], amount, freeSlot);
    }
}

// A roll above the first three weights selects the fourth level.
// Draw artifact rewards from the highest class down.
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

    // Each letter is one starting stack. Brackets mark the slot
    // tested for an upgrade after splitting.
    //
    //    A       ->   A  A [A] A  A
    //    A B     ->   A  B  B [A] A
    //    A B C   ->  [A] B  C  B  A
    //    A B C D ->  [A] B  C  D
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
        if (gpGame->is_base_creature_type(bank.guards.armies[slot]))
            bank.guards.armies[slot] = gpGame->get_upgraded_creature_type(bank.guards.armies[slot]);
    }
}
