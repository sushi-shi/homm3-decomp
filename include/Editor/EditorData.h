// What the map editor reads before its first map.
#ifndef HOMM3_EDITOR_EDITORDATA_H
#define HOMM3_EDITOR_EDITORDATA_H

#include "Platform/Utf8.h"

// Open the archives in the Data folder of the installed game, named by its
// path with a separator at the end, and load the editor's texts. Images are
// decoded to the editor's 5:5:5 pixels from here on, and the archives stay
// open until the program ends.
void openEditorData(const utf8::Text& path);

// Then load the tilesets and the tables of the objects, heroes, towns and
// the like, seed the random generator and the link ids, and give the maps
// their objects' factory.
void loadEditorTables();

#endif
