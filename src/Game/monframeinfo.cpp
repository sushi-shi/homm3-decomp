#include "creaturetablerows.h"

#include <stdlib.h>
#include <vector>
#include <string>

#include "monframeinfo.h"

#include "resourcemanager.h"
#include "textresource.h"

static void InitializeCreatureAnimationTraits(int id,
    const std::vector<char*, std::allocator<char*> >& row);

// The parse target.
static SMonFrameInfo g_monFrameInfoTable[150];

// The const-reference view the rest of the game reads.
const SMonFrameInfo (&gMonFrameInfo)[150] = g_monFrameInfoTable;

bool InitializeCreatureAnimationTraitsTable()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "cranim.txt");
    if (!sheet)
        return false;
    if (sheet->GetNumberOfRows() < 179) {
        ResourceManager::Dispose(sheet);
        return false;
    }
    int id = 0;
    int row = 2;
    int t;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < ORIGINAL_NEUTRAL_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < TOWN_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < EXPANSION_NEUTRAL_CREATURE_ROWS; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    row += 3;
    for (t = 0; t < WAR_MACHINE_ROWS - 1; ++t) {
        InitializeCreatureAnimationTraits(id, sheet->GetRow(row));
        ++id;
        ++row;
    }
    ResourceManager::Dispose(sheet);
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
    traits.iMissileOffset[0][0] = static_cast<short>(atoi(row[4]));
    traits.iMissileOffset[0][1] = static_cast<short>(atoi(row[5]));
    traits.iMissileOffset[1][0] = static_cast<short>(atoi(row[6]));
    traits.iMissileOffset[1][1] = static_cast<short>(atoi(row[7]));
    traits.iMissileOffset[2][0] = static_cast<short>(atoi(row[8]));
    traits.iMissileOffset[2][1] = static_cast<short>(atoi(row[9]));
    for (int i = 10; i < 22; ++i)
        traits.fArrowAngle[i - 10] = static_cast<float>(atof(row[i]));
    traits.iExtraNumTroopsXOffset = atoi(row[22]);
    traits.iAttackFrames = atoi(row[23]);
}
