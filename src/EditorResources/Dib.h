// The pictures inside the resources of a program. They throw Damaged.
#ifndef HOMM3_EDITORRESOURCES_DIB_H
#define HOMM3_EDITORRESOURCES_DIB_H

#include "EditorResources/Picture.h"
#include "EditorResources/ProgramFile.h"

namespace editorresources {

const u32 kOpaque = 0xff000000;

// A bitmap, every pixel of it opaque.
Picture readBitmap(Bytes dib);

// One size of an icon, and the bits in which the file has each pixel's color.
struct IconSize {
    Picture picture;
    i32 bitsPerPixel;
};
IconSize readIcon(Bytes dib);

// A cursor: the pixel that points, then its picture.
Cursor readCursor(Bytes cursor);

// The pixels of this color become transparent.
void makeTransparent(Picture& picture, u32 color);

}

#endif
