#ifndef HOMM3_MONFRAMEINFO_H
#define HOMM3_MONFRAMEINFO_H

#include "va.h"
#include "armygrp.h"

// Projectile origins, travel angles and animation timings for one
// creature type.
struct SMonFrameInfo {
    // One x/y pair for each shot direction, high, level and low.
    short iMissileOffset[3][2];
    float fArrowAngle[12];
    int iExtraNumTroopsXOffset;
    int iAttackFrames;
    int iFidgetFrequency;
    int iWalkCycleTime;
    int iAttackStartCycleTime;
    int iFlightPixelSpan;
};

// The game reads the table through a constant reference.
extern const SMonFrameInfo (&gMonFrameInfo)[kNumCreatureAndSiegeWeaponTypes];

#endif
