#ifndef HOMM3_BUILDINGINFO_H
#define HOMM3_BUILDINGINFO_H

// The building-description tables read by townmgr.cpp's GetBuildingInfo,
// one per building-id band, mirroring castle.h's gBuildingNames* name
// tables (identical type*11 / type*14 strides) with a per-town-type
// blacksmith column and the Rampart custom-building columns. text.cpp
// defines them and text.h declares them (cBuildingInfoNeutral at
// 0x6a7e24, gBuildingInfoSpecial, ...).

// The .bss scratch GetBuildingInfo assembles its result into and returns.
extern char g_buildingInfoText[];                       // 0x6aa820

#endif  // HOMM3_BUILDINGINFO_H
