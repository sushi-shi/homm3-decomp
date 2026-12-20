#ifndef HOMM3_ADVMGR_OBJECTS_H
#define HOMM3_ADVMGR_OBJECTS_H

#include <bitset>
#include <string>
#include <vector>

#include "armygrp.h"
#include "mapcell.h"

class CSprite;
class textWidget;
class hero;
class boat;

bool hasFlag(int objType);

// Temporarily uncover the trigger cell under a hero or boat.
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
SIZE(type_cell_adjuster, 0xc);

// The adventure map and the Conflux school charge the same tuition per skill.
#define UNIVERSITY_SKILL_COUNT 4
#define UNIVERSITY_TUITION 2000

enum EGarrisonType {
    GARRISON_NORMAL = 0,
    GARRISON_ANTI_MAGIC = 1
};

// Single-creature dwellings use just the first slot. The Golem Factory
// and Elemental Conflux have a separate population in every slot.
#define GENERATOR_CREATURE_SLOTS 4
extern const TCreatureType gCreatureGenerator1Types[];
extern TCreatureType gCreatureGenerator4Types[][GENERATOR_CREATURE_SLOTS];

class CObjectType;

// A missing object mask falls back to default.msk. readMapObjects
// collects these types so it can report the missing files together.
enum EReadObjectTypeResult {
    READ_OBJECT_TYPE_OK = 1,
    READ_OBJECT_TYPE_DEFAULT_MASK = 100
};

#endif /* HOMM3_ADVMGR_OBJECTS_H */
