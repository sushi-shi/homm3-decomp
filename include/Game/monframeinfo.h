#ifndef HOMM3_MONFRAMEINFO_H
#define HOMM3_MONFRAMEINFO_H

#include "fixed_ints.h"
#include "armygrp.h"

// CRANIM.TXT stores the high, level and low launch points in this order.
enum EMissilePose {
    MISSILE_POSE_UP = 0,
    MISSILE_POSE_LEVEL = 1,
    MISSILE_POSE_DOWN = 2,
    MISSILE_POSE_COUNT = 3
};

// Pixels per animation frame for straight shots by stacks and towers.
const i32 ARROW_STEP = 40;

// Projectile origins, travel angles and animation timings for one
// creature type.
struct SMonFrameInfo {
    i16 iMissileOffset[MISSILE_POSE_COUNT][2];
    float fArrowAngle[12];
    i32 iExtraNumTroopsXOffset;
    i32 iAttackFrames;
    i32 iFidgetFrequency;
    i32 iWalkCycleTime;
    i32 iAttackStartCycleTime;
    i32 iFlightPixelSpan;
};

// The game reads the table through a constant reference.
extern const SMonFrameInfo (&gMonFrameInfo)[kMaxCreatureRows];
void setUnitAnimation(int id, const SMonFrameInfo& timing);

#endif
