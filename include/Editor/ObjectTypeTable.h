// ObjectTypeTable.h - the map editor's object types and palette slots: the
// rows of objects.txt, which ObjectType.cpp loads at start-up into the table
// and binds kObjectTypeTable to, and the slots of apObjectSlotTraits the
// palette lists them in.
#ifndef HOMM3_EDITOR_OBJECTTYPETABLE_H
#define HOMM3_EDITOR_OBJECTTYPETABLE_H

#include <functional>

#include "objecttype.h"

extern const TObjectTypeTable& kObjectTypeTable;

// Loads objects.txt into the table.
void loadObjectTypeTable();

inline bool objectTypeInSlot(const TObjectType& objType, TObjectSlot slot)
{
    return apObjectSlotTraits[slot]->contains(objType);
}

// objectTypeInSlot as an adaptable predicate: the palette binds the
// slot.
struct TObjectTypeInSlotPred : public std::binary_function<TObjectType, TObjectSlot, bool> {
    bool operator()(const TObjectType& objType, TObjectSlot slot) const
    {
        return objectTypeInSlot(objType, slot);
    }
};

#endif
