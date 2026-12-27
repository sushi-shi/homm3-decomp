// The number of an item in the building trees of a town and of its events:
//
//      31            16 15             0
//     +----------------+----------------+
//     |  state flags   |    building    |
//     +----------------+----------------+
#ifndef HOMM3_EDITOR_BUILDINGTREEITEM_H
#define HOMM3_EDITOR_BUILDINGTREEITEM_H

#include "fixed_ints.h"
#include "Dialogs/Control.h"

inline intptr_t buildingItemData(u32 building, u32 stateFlags)
{
    return building | stateFlags << 16;
}

inline u32 buildingOf(const dialogs::Tree::Item* pItem)
{
    return pItem->data & 0xffff;
}

inline u32 stateFlagsOf(const dialogs::Tree::Item* pItem)
{
    return pItem->data >> 16;
}

#endif
