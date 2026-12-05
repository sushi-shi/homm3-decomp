// 2 functions in link order.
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

// The parse target. File-static (the Dreamcast dump publishes only the
// gMonFrameInfo reference below, never the array); name provisional.
// Extent proof: bss 0x6998e0 up to mousemgr.cpp's timer latches at
// 0x69ca18 is exactly 150 * 0x54.
DATA(0x006998e0)
static SMonFrameInfo g_monFrameInfoTable[150];

// Dreamcast public ?gMonFrameInfo@@3AAY0HK@$$CBUSMonFrameInfo@@A - the
// const-reference view the rest of the game reads. Retail keeps it as
// the .data cell 0x67ff24 -> 0x6998e0, directly before this TU's
// "cranim.txt" literal (monframeinfo.obj's whole .data contribution).
// The DC bound is 122 (RoE-era roster); retail's extent proves 150.
DATA(0x0067ff24)
const SMonFrameInfo (&gMonFrameInfo)[150] = g_monFrameInfoTable;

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
