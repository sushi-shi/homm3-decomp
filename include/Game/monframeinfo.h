#ifndef HOMM3_MONFRAMEINFO_H
#define HOMM3_MONFRAMEINFO_H

struct SMonFrameInfo {
    // An x/y pair for each of the upper, middle and lower missile
    // directions.
    short iMissileOffset[3][2];
    float fArrowAngle[12];
    int iExtraNumTroopsXOffset;
    int iAttackFrames;
    int iFidgetFrequency;
    int iWalkCycleTime;
    int iAttackStartCycleTime;
    int iFlightPixelSpan;
};

extern const SMonFrameInfo (&gMonFrameInfo)[150];

#endif
