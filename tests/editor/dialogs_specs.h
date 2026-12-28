// The tests of the map editor's sheet of the map's specifications
// (docs/editors.md), on the maps of the installed game:
//
//     homm3_editor_dialogs_specs unchanged | rewritten | reshaped | edits | captions
//     homm3_editor_dialogs_specs pictures FOLDER
//
// The last one is no test: it writes pictures to look at.
#ifndef HOMM3_TESTS_EDITOR_DIALOGS_SPECS_H
#define HOMM3_TESTS_EDITOR_DIALOGS_SPECS_H

#include "map_test.h"

#include "Dialogs/Script.h"
#include "Editor/GameMap.h"

namespace specs_test {

using Step = dialogs::Script::Step;

// Opens the specifications on a copy of the map, as the window's command does
// (TMapView::OnToolsMapSpecifications), plays the step and keeps the copy if
// the sheet says that it changed something. Returns whether it did. The step
// closes the sheet. What it puts into the script is for the dialogs over it.
bool edit(TGameMap& map, dialogs::Script& script, const Step& step);

// The page of the sheet in front with this id, turned to by its tab.
dialogs::Page& turnTo(dialogs::Dialog& sheet, i32 pageId);
// All its pages in their order.
std::vector<i32> pagesOf(const dialogs::Dialog& sheet);
// The panel that shows inside a page or a panel; there is one.
dialogs::Dialog& panel(dialogs::Dialog& parent);

void edits();

}

#endif
