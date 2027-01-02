#ifndef HOMM3_CASTLE_H
#define HOMM3_CASTLE_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "resourcedisplay.h"
#include "town_type.h"

class town;

// Help and rollover messages for the town hall.
extern utf8::View cHallInfo[10];

utf8::View GetBuildingName(TTownType townType, i32 buildingId);
i32 CanBuy(const town* currTown, i32 buildingId);

// SetupCastle fills one row. The town window lays out the same slots.
const i32 CASTLE_HALL_SLOT_COUNT = 18;
extern const u8 g_hallBuildingCounts[kNumTownTypes];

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
