#ifndef HOMM3_CASTLE_H
#define HOMM3_CASTLE_H

#include "resourcedisplay.h"
#include "town_type.h"

class town;

// Help and rollover messages for the town hall.
extern const char* cHallInfo[10];

const char* GetBuildingName(TTownType townType, int buildingId);
int CanBuy(const town* currTown, int buildingId);

// SetupCastle fills one row. The town window lays out the same slots.
const int CASTLE_HALL_SLOT_COUNT = 18;
extern const unsigned char g_hallBuildingCounts[kNumTownTypes];

// The frame, name, icon and button for each position share a slot number.
enum ECastleHallWidgetId {
    CASTLE_BUILDING_NONE = -1,
    CASTLE_BUILD_FRAME_FIRST_ID = 400,
    CASTLE_BUILD_NAME_FIRST_ID = 600,
    CASTLE_BUILD_ICON_FIRST_ID = 700,
    CASTLE_BUILD_BUTTON_FIRST_ID = 800,
    CASTLE_ROLLOVER_DRAW_FIRST_ID = 501,
    CASTLE_ROLLOVER_TEXT_ID = 502
};

#endif
