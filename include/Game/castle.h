#ifndef HOMM3_CASTLE_H
#define HOMM3_CASTLE_H

#include "va.h"
#include "resourcedisplay.h"
#include "town_type.h"

class town;

// The building-name tables the retail lookup 0x4610e0 reads are declared
// in text.h: gNeutralBuildingNames (0x6a64e4) serves ids 0..14 and 16,
// gSpecialBuildingNames[10][11] the town-specific ids 15 and 17..29, and
// gDwellingNames[10][14] the dwellings from 30 on.

// Dreamcast names this ten-entry hall-page text table. Complete retail
// reads entries 0..9 at 0x6a7428..0x6a744c for the same Capitol, dock,
// prerequisite, affordability, help, and empty-rollover roles.
extern const char* cHallInfo[10];

const char* GetBuildingName(int townType, int buildingId);
int CanBuy(const town* currTown, int buildingId);

// SetupCastle fills one row. The town window lays out the same slots.
const int CASTLE_HALL_SLOT_COUNT = 18;

#endif  /* HOMM3_CASTLE_H */
