#ifndef HOMM3_PLATFORM_DISC_H
#define HOMM3_PLATFORM_DISC_H

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The drives that can hold the game's CD, for the original's disc check
// (docs/disc.md). A drive is a number from 0 for A: to 25 for Z:.
namespace platform {

bool PLATFORM_CALL isDiscDrive(i32 drive);
// Has the drive read its disc's identity, and returns when it is done: a
// disc that was just put in can be opened after that.
void PLATFORM_CALL readDiscIdentity(i32 drive);

}

#endif
