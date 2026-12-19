// The map editor's object types and palette slots: the rows of
// objects.txt, which ObjectType.cpp loads at start-up and binds
// kObjectTypeTable to, and the slots of apObjectSlotTraits the palette lists
// them in.
//
// Evidence: Loki h3maped objecttype.h. The table is at 0x5a2398 and the
// binding at 0x49291b.
#ifndef HOMM3_EDITOR_OBJECTTYPETABLE_H
#define HOMM3_EDITOR_OBJECTTYPETABLE_H

#include <functional>

#include "va.h"
#include "objecttype.h"

DATA(0x005a23a8) extern const TObjectTypeTable& kObjectTypeTable;

// Loads objects.txt into the table.
//
// Evidence: h3maped 0x492926; Loki's name.
void loadObjectTypeTable();

inline bool objectTypeInSlot(const TObjectType& objType, TObjectSlot slot)
{
    return apObjectSlotTraits[slot]->contains(objType);
}

// objectTypeInSlot as an adaptable predicate: the palette binds the slot.
//
// Evidence: h3maped 0x48d4c4, binder2nd's call operator.
struct TObjectTypeInSlotPred : public std::binary_function<TObjectType, TObjectSlot, bool> {
    bool operator()(const TObjectType& objType, TObjectSlot slot) const
    {
        return objectTypeInSlot(objType, slot);
    }
};

#endif  /* HOMM3_EDITOR_OBJECTTYPETABLE_H */
