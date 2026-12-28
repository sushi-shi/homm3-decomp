#ifndef HOMM3_OBJECTMASK_H
#define HOMM3_OBJECTMASK_H

// The four footprint masks share an 8 by 6 frame, even when the sprite
// uses only part of it. Line up the lower right corner with the map tile
// that holds the object. This is the frame in objects.txt, maps and saves.
//
//       x-7             x
//   y-5  . . . . . . . .
//        . . . . . . . .
//        . . . . . . . .
//        . . . . . # # .
//        . . . . # # # #
//     y  . . . . . # # @    @ anchor, # example occupied tile
//
// Drawing, shadow, passability and interaction can cover different cells.
enum EObjectMaskFrame {
    OBJECT_MASK_WIDTH = 8,
    OBJECT_MASK_HEIGHT = 6,
    OBJECT_MASK_CELLS = OBJECT_MASK_WIDTH * OBJECT_MASK_HEIGHT
};

#endif
