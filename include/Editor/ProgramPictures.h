// The pictures of the original editor's program that the windows show
// (EditorResources/EditorPictures.h). Without that program a toolbar has words,
// every cursor is the arrow, and a bitmap is one transparent pixel.
#ifndef HOMM3_EDITOR_PROGRAMPICTURES_H
#define HOMM3_EDITOR_PROGRAMPICTURES_H

#include "Dialogs/Canvas.h"
#include "Editor/T16bppBitmap.h"

// Read them, once, and give the map's objects their check marks. The archives
// must be open.
void loadProgramPictures();

// By the ids of resource.h. They stay where they are until the program ends.
const dialogs::Image& getToolbarPictures(i32 id);
const dialogs::Cursor& getProgramCursor(i32 id);
const T16bppBitmap& getProgramBitmap(i32 id);
// The program's icon in its sizes, none without the program.
const std::vector<dialogs::Image>& getProgramIcon();
// What shows while the editor starts, empty without the program.
const dialogs::Image& getSplashPicture();

#endif
