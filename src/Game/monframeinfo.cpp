#include "creaturetablerows.h"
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
DATA(0x006998e0)
static SMonFrameInfo g_monFrameInfoTable[kNumCreatureAndSiegeWeaponTypes];

// Readers share a read-only reference to the populated table.
DATA(0x0067ff24)
const SMonFrameInfo (&gMonFrameInfo)[kNumCreatureAndSiegeWeaponTypes] = g_monFrameInfoTable;

VA(0x0050c810, 0x1E9)
DC_ADDRESS(0x0fe598, 0x1cc)
MAC_ADDRESS(0x131a88, 0x37c)
DC_LOC(36, 130)
bool InitializeCreatureAnimationTraitsTable()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x0067ff28, cranimSpreadsheetName, "cranim.txt"));
    if (!sheet)
        return false;
    // Retail bug: The last four rows read are 180..183. This check also
    // accepts a truncated table with only 179..183 rows.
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
    return true;
}

VA(0x0050ca00, 0x126)
DC_ADDRESS(0x0fe764, 0x270)
MAC_ADDRESS(0x131e04, 0x194)
DC_LOC(170, 31)
static void InitializeCreatureAnimationTraits(int id,
    const std::vector<char*, std::allocator<char*> >& row)
{
    SMonFrameInfo& traits = g_monFrameInfoTable[id];

    traits.iFidgetFrequency = static_cast<int>(atof(row[0])
        * DATA_COMPGEN(0x00640020, fidgetFrequencyScale, 9000.0));
    traits.iWalkCycleTime = static_cast<int>(atof(row[1]) * 500.0);
    traits.iAttackStartCycleTime = static_cast<int>(atof(row[2]) * 500.0);
    traits.iFlightPixelSpan = static_cast<int>(atof(row[3])
        * DATA_COMPGEN(0x00640018, flightPixelScale, 115.0));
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
