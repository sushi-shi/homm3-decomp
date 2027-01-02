#include "creaturetablerows.h"

#include <stdlib.h>
#include <vector>
#include <string>

#include "monframeinfo.h"

#include "resourcemanager.h"
#include "textresource.h"

static void InitializeCreatureAnimationTraits(i32 id,
    const TSpreadsheetResource::TStringVector& row);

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
    return true;
}

static void InitializeCreatureAnimationTraits(i32 id,
    const TSpreadsheetResource::TStringVector& row)
{
    SMonFrameInfo& traits = g_monFrameInfoTable[id];

    traits.iFidgetFrequency = static_cast<i32>(utf8::decimal(row[0])
        * 9000.0);
    traits.iWalkCycleTime = static_cast<i32>(utf8::decimal(row[1]) * 500.0);
    traits.iAttackStartCycleTime = static_cast<i32>(utf8::decimal(row[2]) * 500.0);
    traits.iFlightPixelSpan = static_cast<i32>(utf8::decimal(row[3])
        * 115.0);
    traits.iMissileOffset[MISSILE_POSE_UP][0] = static_cast<i16>(utf8::integer(row[4]));
    traits.iMissileOffset[MISSILE_POSE_UP][1] = static_cast<i16>(utf8::integer(row[5]));
    traits.iMissileOffset[MISSILE_POSE_LEVEL][0] = static_cast<i16>(utf8::integer(row[6]));
    traits.iMissileOffset[MISSILE_POSE_LEVEL][1] = static_cast<i16>(utf8::integer(row[7]));
    traits.iMissileOffset[MISSILE_POSE_DOWN][0] = static_cast<i16>(utf8::integer(row[8]));
    traits.iMissileOffset[MISSILE_POSE_DOWN][1] = static_cast<i16>(utf8::integer(row[9]));
    i32 column = 10;
    const i32 angles = sizeof(traits.fArrowAngle) / sizeof(traits.fArrowAngle[0]);
    for (i32 i = 0; i < angles; ++i) {
        traits.fArrowAngle[i] = static_cast<float>(utf8::decimal(row[column]));
        ++column;
    }
    traits.iExtraNumTroopsXOffset = utf8::integer(row[22]);
    traits.iAttackFrames = utf8::integer(row[23]);
}
