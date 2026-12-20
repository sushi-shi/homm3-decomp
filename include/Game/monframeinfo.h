#ifndef HOMM3_MONFRAMEINFO_H
#define HOMM3_MONFRAMEINFO_H

#include "va.h"
#include "armygrp.h"

// CRANIM.TXT stores the high, level and low launch points in this order.
enum EMissilePose {
    MISSILE_POSE_UP = 0,
    MISSILE_POSE_LEVEL = 1,
    MISSILE_POSE_DOWN = 2,
    MISSILE_POSE_COUNT = 3
};

// Pixels per animation frame for straight shots by stacks and towers.
const int ARROW_STEP = 40;

// Projectile origins, travel angles and animation timings for one
// creature type.
struct SMonFrameInfo {
    short iMissileOffset[MISSILE_POSE_COUNT][2];  // +0x00
    float fArrowAngle[12];       // +0x0c
    int iExtraNumTroopsXOffset;  // +0x3c
    int iAttackFrames;           // +0x40
    int iFidgetFrequency;        // +0x44
    int iWalkCycleTime;          // +0x48
    int iAttackStartCycleTime;   // +0x4c
    int iFlightPixelSpan;        // +0x50
};
SIZE(SMonFrameInfo, 84);

// The game reads the table through a constant reference.
//
// Evidence: Dreamcast has 122 entries. In Complete, the interval
// 0x6998e0..0x69ca18 holds 150 records of 84 bytes each.
extern const SMonFrameInfo (&gMonFrameInfo)[kNumCreatureAndSiegeWeaponTypes];

#endif  /* HOMM3_MONFRAMEINFO_H */
