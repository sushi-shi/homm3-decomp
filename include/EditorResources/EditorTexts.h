// The words of the two editors, from the archives of the installed game:
// editor.txt for the map editor and CmpEditr.txt for the campaign editor.
// The resource manager must be open.
//
// The lines are in blocks, one for each dialog, page and menu, and each block
// has a heading. An editor reads them by their place:
//
//     line 0    a note to translators: "Do not change the headings"
//          1    General                              a heading
//          2    Heroes of Might and Magic(tm) III Map Editor
//               ...
//        250    Abandoned Mine Properties Dialog     a heading
//        251    ...
//
// docs/editors.md lists the blocks.
#ifndef HOMM3_EDITORRESOURCES_EDITORTEXTS_H
#define HOMM3_EDITORRESOURCES_EDITORTEXTS_H

#include "fixed_ints.h"

#include <string>
#include <vector>

namespace editorresources {

// A line in the code page of the game's language, as the file has it: a menu's
// words are followed by a tab and the name of the shortcut, "&New...\tCtrl+N",
// and an ellipsis can be the one byte 0x85. Throws std::runtime_error if the
// archives lack the file, and std::out_of_range if the file lacks the line.
std::string mapEditorText(i32 line);
std::string campaignEditorText(i32 line);

struct TextBlock {
    const char* heading; // as in the English file, in the line before first
    i32 first;
    i32 count;
};

// Every block, in the order of the file.
const std::vector<TextBlock>& mapEditorTextBlocks();
const std::vector<TextBlock>& campaignEditorTextBlocks();

}

#endif
