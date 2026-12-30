#ifndef HOMM3_HSV_H
#define HOMM3_HSV_H

// Multiply hue by six to select a sector of the color wheel.
enum THueSector {
    HSV_RED_SECTOR,
    HSV_YELLOW_SECTOR,
    HSV_GREEN_SECTOR,
    HSV_CYAN_SECTOR,
    HSV_BLUE_SECTOR,
    HSV_MAGENTA_SECTOR
};

// Any adjustment below zero leaves its component as it is (AdjustHSV).
const float HSV_UNCHANGED = -1.0f;

#endif
