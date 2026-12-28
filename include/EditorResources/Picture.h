// The pictures of the editors as their dialogs and windows paint them.
#ifndef HOMM3_EDITORRESOURCES_PICTURE_H
#define HOMM3_EDITORRESOURCES_PICTURE_H

#include "Dialogs/Control.h"

#include <vector>

namespace editorresources {

// The top row first. The opacity is 0 or 255, and a transparent pixel is 0
// altogether.
using Picture = dialogs::Image;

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
