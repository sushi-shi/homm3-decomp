#ifndef HOMM3_CASTLE_H
#define HOMM3_CASTLE_H

#include "va.h"
#include "resourcedisplay.h"
#include "town_type.h"

class town;

// Help and rollover messages for the town hall.
extern const char* cHallInfo[10];

const char* GetBuildingName(int townType, int buildingId);
int CanBuy(const town* currTown, int buildingId);

// SetupCastle fills one row. The town window lays out the same slots.
const int CASTLE_HALL_SLOT_COUNT = 18;

#endif  /* HOMM3_CASTLE_H */
