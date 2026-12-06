#ifndef HOMM3_CASTLE_H
#define HOMM3_CASTLE_H

#include "resourcedisplay.h"
#include "town_type.h"

class town;

extern const char* cHallInfo[10];

const char* GetBuildingName(int townType, int buildingId);
int CanBuy(const town* currTown, int buildingId);

// The four parallel widget bands driven by SetupCastle. Values are the
// Complete message operands.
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

// SetupCastle copies one row into its working order and advances entries
// along their upgrade chains.
extern unsigned char g_hallBuildingIds[kNumTownTypes][CASTLE_HALL_SLOT_COUNT];
extern unsigned char g_hallBuildingCounts[kNumTownTypes];

#endif
