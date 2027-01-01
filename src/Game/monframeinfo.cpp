#include "creaturetablerows.h"
#include "expansion.h"

#include <stdlib.h>
#include <vector>
#include <string>

#include "monframeinfo.h"

#include "resourcemanager.h"
#include "textresource.h"

static void InitializeCreatureAnimationTraits(i32 id,
    const std::vector<char*, std::allocator<char*> >& row);

// CRANIM.TXT fills the 149 entries through the ammo cart. The arrow
// tower has no animation row.
static SMonFrameInfo g_monFrameInfoTable[kMaxCreatureRows];

// Readers share a read-only reference to the populated table.
const SMonFrameInfo (&gMonFrameInfo)[kMaxCreatureRows] = g_monFrameInfoTable;

void setUnitAnimation(int id, const SMonFrameInfo& timing)
{
    if (id >= kNumCreatureAndSiegeWeaponTypes && id < kMaxCreatureRows)
        g_monFrameInfoTable[id] = timing;
}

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
    i32 t;
    i32 row = 0;
    i32 id = 0;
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
    // Behind the header and eleven gaps.
    enum { EXPANSION_ROW_OFFSET = 35, ANIMATION_SHEET_COLUMNS = 24 };
    if (sheet) {
        for (id = eCreatureSupremeArchangel; id <= eCreatureDracolich; ++id) {
            row = id + EXPANSION_ROW_OFFSET;
            if (row < sheet->GetNumberOfRows() && sheet->GetNumberOfColumns(row) >= ANIMATION_SHEET_COLUMNS)
                InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        }
        delete sheet;
    }
    return true;
}

static void InitializeCreatureAnimationTraits(i32 id,
    const std::vector<char*, std::allocator<char*> >& row)
{
    SMonFrameInfo& traits = g_monFrameInfoTable[id];

    traits.iFidgetFrequency = static_cast<i32>(atof(row[0])
        * 9000.0);
    traits.iWalkCycleTime = static_cast<i32>(atof(row[1]) * 500.0);
    traits.iAttackStartCycleTime = static_cast<i32>(atof(row[2]) * 500.0);
    traits.iFlightPixelSpan = static_cast<i32>(atof(row[3])
        * 115.0);
    traits.iMissileOffset[MISSILE_POSE_UP][0] = static_cast<i16>(atoi(row[4]));
    traits.iMissileOffset[MISSILE_POSE_UP][1] = static_cast<i16>(atoi(row[5]));
    traits.iMissileOffset[MISSILE_POSE_LEVEL][0] = static_cast<i16>(atoi(row[6]));
    traits.iMissileOffset[MISSILE_POSE_LEVEL][1] = static_cast<i16>(atoi(row[7]));
    traits.iMissileOffset[MISSILE_POSE_DOWN][0] = static_cast<i16>(atoi(row[8]));
    traits.iMissileOffset[MISSILE_POSE_DOWN][1] = static_cast<i16>(atoi(row[9]));
    i32 column = 10;
    const i32 angles = sizeof(traits.fArrowAngle) / sizeof(traits.fArrowAngle[0]);
    for (i32 i = 0; i < angles; ++i) {
        traits.fArrowAngle[i] = static_cast<float>(atof(row[column]));
        ++column;
    }
    traits.iExtraNumTroopsXOffset = atoi(row[22]);
    traits.iAttackFrames = atoi(row[23]);
}
