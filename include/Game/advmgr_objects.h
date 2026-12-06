#ifndef HOMM3_ADVMGR_OBJECTS_H
#define HOMM3_ADVMGR_OBJECTS_H

#include <bitset>
#include <string>
#include <vector>

#include "armygrp.h"
#include "mapcell.h"
#include "objecttype.h"

class CSprite;
class textWidget;
class hero;
class boat;

class type_cell_adjuster {
public:
    type_cell_adjuster();
    ~type_cell_adjuster();
    NewmapCell* get_trigger_cell(NewmapCell* map_cell, int x, int y);
    void restore_cell();

protected:
    hero* obscuring_hero;
    boat* obscuring_boat;
    hero* mobile_hero;
};

enum ECompleteDrawFps {
    COMPLETE_DRAW_FPS_FRAME_COUNT = 100
};

extern int g_completeDrawFpsFrame;
extern unsigned long g_completeDrawFpsLastTime;
extern int
    g_completeDrawFpsTimes[COMPLETE_DRAW_FPS_FRAME_COUNT];
extern char g_completeDrawFpsText[];

// GARRISON's two object subtypes (GetSoundId's garrison and anti-magic
// garrison sounds).
enum EGarrisonType {
    GARRISON_NORMAL = 0,
    GARRISON_ANTI_MAGIC = 1
};

extern const TCreatureType gCreatureGenerator1Types[];
extern TCreatureType gCreatureGenerator4Types[][4];

class CObjectType;

// readObjectType's two success answers. It returns 1 normally and 100 when
// the object's own .msk resource was missing and default.msk stood in.
// readMapObjects cases on the second value to collect the type indices it
// then reports against.
enum EReadObjectTypeResult {
    READ_OBJECT_TYPE_OK = 1,
    READ_OBJECT_TYPE_DEFAULT_MASK = 100
};

#endif
