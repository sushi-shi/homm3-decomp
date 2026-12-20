#include "creaturetablerows.h"
#include "expansion.h"
#include "va.h"

#include <stdlib.h>
#include <vector>
#include <string>

#include "monframeinfo.h"

#include "resourcemanager.h"
#include "textresource.h"

static void InitializeCreatureAnimationTraits(int id,
    const std::vector<char*, std::allocator<char*> >& row);

// CRANIM.TXT fills the 149 entries through the ammo cart. The arrow
// tower has no animation row.
static SMonFrameInfo g_monFrameInfoTable[kNumCreatureAndSiegeWeaponTypes];

// Readers share a read-only reference to the populated table.
const SMonFrameInfo (&gMonFrameInfo)[kNumCreatureAndSiegeWeaponTypes] = g_monFrameInfoTable;

bool InitializeCreatureAnimationTraitsTable()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "cranim.txt");
    if (!sheet)
        return false;
    // Retail bug: The last four rows read are 180..183.
    if (sheet->GetNumberOfRows() < CREATURE_SHEET_MIN_ROWS) {
        ResourceManager::Dispose(sheet);
        return false;
    }
    int t;
    int row = 0;
    int id = 0;
    row += CREATURE_SHEET_HEADER_ROWS;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < ORIGINAL_NEUTRAL_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < EXPANSION_NEUTRAL_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (t = 0; t < kNumSiegeWeaponTypes; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    ResourceManager::Dispose(sheet);
    sheet = ResourceManager::ExpansionSheet("cranim.txt");
    if (sheet) {
        for (id = eCreatureSupremeArchangel; id <= eCreatureDracolich; ++id) {
            row = id + 35;
            if (row < sheet->GetNumberOfRows() && sheet->GetNumberOfColumns(row) >= 24)
                InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        }
        delete sheet;
    }
    return true;
}

static void InitializeCreatureAnimationTraits(int id,
    const std::vector<char*, std::allocator<char*> >& row)
{
    SMonFrameInfo& traits = g_monFrameInfoTable[id];

    traits.iFidgetFrequency = static_cast<int>(atof(row[0])
        * 9000.0);
    traits.iWalkCycleTime = static_cast<int>(atof(row[1]) * 500.0);
    traits.iAttackStartCycleTime = static_cast<int>(atof(row[2]) * 500.0);
    traits.iFlightPixelSpan = static_cast<int>(atof(row[3])
        * 115.0);
    traits.iMissileOffset[MISSILE_POSE_UP][0] = static_cast<short>(atoi(row[4]));
    traits.iMissileOffset[MISSILE_POSE_UP][1] = static_cast<short>(atoi(row[5]));
    traits.iMissileOffset[MISSILE_POSE_LEVEL][0] = static_cast<short>(atoi(row[6]));
    traits.iMissileOffset[MISSILE_POSE_LEVEL][1] = static_cast<short>(atoi(row[7]));
    traits.iMissileOffset[MISSILE_POSE_DOWN][0] = static_cast<short>(atoi(row[8]));
    traits.iMissileOffset[MISSILE_POSE_DOWN][1] = static_cast<short>(atoi(row[9]));
    int column = 10;
    const int angles = sizeof(traits.fArrowAngle) / sizeof(traits.fArrowAngle[0]);
    for (int i = 0; i < angles; ++i) {
        traits.fArrowAngle[i] = static_cast<float>(atof(row[column]));
        ++column;
    }
    traits.iExtraNumTroopsXOffset = atoi(row[22]);
    traits.iAttackFrames = atoi(row[23]);
}
