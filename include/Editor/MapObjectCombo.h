// The combos of towns, heroes and monsters of the map, from which the pages
// of the special victory and loss conditions choose. An item's data is the
// object's place in the list that the combo was filled from.
#ifndef HOMM3_EDITOR_MAPOBJECTCOMBO_H
#define HOMM3_EDITOR_MAPOBJECTCOMBO_H

#include "Platform/Utf8.h"
#include <vector>

#include "Editor/MapObjectRef.h"

class TGameMap;

namespace dialogs {
class Combo;
}

// Lists the objects by the names that createStr gives them (MapObjectName.h).
void fillObjectCombo(dialogs::Combo& combo, const TGameMap& gameMap, const std::vector<TMapObjectRef>& objects,
                     utf8::Text (*createStr)(const TGameMap&, const TMapObjectRef&));

void selectObject(dialogs::Combo& combo, const std::vector<TMapObjectRef>& objects, const TMapObjectRef& ref);
// No object if none is selected or if the item stands for none.
TMapObjectRef getSelectedObject(const dialogs::Combo& combo, const std::vector<TMapObjectRef>& objects);

#endif
