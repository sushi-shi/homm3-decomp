#ifndef HOMM3_HSV_H
#define HOMM3_HSV_H

#include "fixed_ints.h"

// Multiply hue by six to select a sector of the color wheel.
enum THueSector {
    HSV_RED_SECTOR,
    HSV_YELLOW_SECTOR,
    HSV_GREEN_SECTOR,
    HSV_CYAN_SECTOR,
    HSV_BLUE_SECTOR,
    HSV_MAGENTA_SECTOR
};

// The strongest component is the value of a color, and what the weakest lacks
// of it gives the saturation.
inline u32 strongest(u32 r, u32 g, u32 b)
{
    const u32 most = r > g ? r : g;
    return most > b ? most : b;
}

inline u32 weakest(u32 r, u32 g, u32 b)
{
    const u32 least = r < g ? r : g;
    return least < b ? least : b;
}

// Any adjustment below zero leaves its component as it is (AdjustHSV).
const float HSV_UNCHANGED = -1.0f;

#endif
