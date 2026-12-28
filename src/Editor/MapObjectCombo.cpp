// The combos of the map's towns, heroes and monsters.
#include "Editor/common.h"

#include <algorithm>

#include "Dialogs/Dialog.h"
#include "Editor/MapObjectCombo.h"

void fillObjectCombo(dialogs::Combo& combo, const TGameMap& gameMap, const std::vector<TMapObjectRef>& objects,
                     std::string (*createStr)(const TGameMap&, const TMapObjectRef&))
{
    for (u32 i = 0; i < objects.size(); i++) {
        i32 index = combo.add(createStr(gameMap, objects[i]));
        combo.setItemData(index, i);
    }
}

void selectObject(dialogs::Combo& combo, const std::vector<TMapObjectRef>& objects, const TMapObjectRef& ref)
{
    combo.select(combo.itemWith(std::find(objects.begin(), objects.end(), ref) - objects.begin()));
}

TMapObjectRef getSelectedObject(const dialogs::Combo& combo, const std::vector<TMapObjectRef>& objects)
{
    u32 itemData = combo.itemData(combo.selected());
    return itemData < objects.size() ? objects[itemData] : TMapObjectRef();
}
