// The pictures of the editors as their dialogs and windows paint them.
#ifndef HOMM3_EDITORRESOURCES_PICTURE_H
#define HOMM3_EDITORRESOURCES_PICTURE_H

#include "fixed_ints.h"

#include <vector>

namespace editorresources {

// The top row first. A pixel has red in the lowest byte, then green, blue and
// the opacity, which is 0 or 255; a transparent pixel is 0 altogether.
struct Picture {
    i32 width = 0;
    i32 height = 0;
    std::vector<u32> pixels;
};

struct Cursor {
    Picture picture;
    // The pixel that points.
    i32 hotspotX = 0;
    i32 hotspotY = 0;
};

// The same icon in several sizes, the smallest first, each in the most colors
// that the program has it in.
using Icon = std::vector<Picture>;

}

#endif
