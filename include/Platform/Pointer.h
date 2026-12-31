#ifndef HOMM3_PLATFORM_POINTER_H
#define HOMM3_PLATFORM_POINTER_H

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The window system's own pointer with a picture of the game's. It moves
// at the desktop's pace whatever the game is doing. showSystemPointer
// (Window.h) shows and hides it.
namespace platform {

struct PointerPictureState;
typedef PointerPictureState* PointerPicture;

// Pixels are 0xAARRGGBB, row after row without a gap; the hot spot is the
// pixel that clicks. Null if the system cannot make it. Give each back with
// releasePointerPicture.
PointerPicture PLATFORM_CALL createPointerPicture(const u32* pixels, i32 width, i32 height,
                                                  i32 hotX, i32 hotY);
void PLATFORM_CALL releasePointerPicture(PointerPicture picture);
// Null gives the system's arrow back.
void PLATFORM_CALL usePointerPicture(PointerPicture picture);

}

#endif
