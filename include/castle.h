#ifndef HOMM3_CASTLE_H
#define HOMM3_CASTLE_H

#include "va.h"
#include "resourcedisplay.h"
#include "town_type.h"

class town;

// The building-name tables the retail lookup 0x4610e0 reads (four .bss
// string arrays keyed by (townType, buildingId), the dwelling ids 15 and
// 17..29 taking stride-10 and stride-15 town rows; gNeutralBuildingNames
// at 0x6a64e4 serves id < 15) are declared in text.h.

// Dreamcast names this ten-entry hall-page text table. Complete retail
// reads entries 0..9 at 0x6a7428..0x6a744c for the same Capitol, dock,
// prerequisite, affordability, help, and empty-rollover roles.
extern const char* cHallInfo[10];

const char* GetBuildingName(int townType, int buildingId);
int CanBuy(const town* currTown, int buildingId);

// The four parallel widget bands driven by SetupCastle. Values are the
// Complete message operands; the names are reconstructed from their roles.
enum ECastleHallWidgetId {
    CASTLE_BUILDING_NONE = -1,
    CASTLE_BUILD_FRAME_FIRST_ID = 0x190,
    CASTLE_BUILD_NAME_FIRST_ID = 0x258,
    CASTLE_BUILD_ICON_FIRST_ID = 0x2bc,
    CASTLE_BUILD_BUTTON_FIRST_ID = 0x320,
    CASTLE_HALL_SLOT_COUNT = 18,
    CASTLE_ROLLOVER_DRAW_FIRST_ID = 0x1f5,
    CASTLE_ROLLOVER_TEXT_ID = 0x1f6
};

// Retail extends the Dreamcast hall-screen table with Conflux while
// preserving the original 18-byte row width. SetupCastle copies one row
// into its working order and advances entries along their upgrade chains.
extern unsigned char g_hallBuildingIds[kNumTownTypes][CASTLE_HALL_SLOT_COUNT];
extern unsigned char g_hallBuildingCounts[kNumTownTypes];

#endif  /* HOMM3_CASTLE_H */
