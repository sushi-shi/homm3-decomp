// The order of the creature lists in the editor's dialogs, and a creature's
// place in it.
#include "Editor/common.h"

#include "Dialogs/Dialog.h"
#include "Editor/CreatureCombo.h"
#include "town_type.h"

// Whether lhs comes before rhs in the creature combos: by town, the
// neutrals after the towns, then by level, then by id.
bool compareCreatureType(TCreatureType lhs, TCreatureType rhs)
{
    TCreatureTypeTraits lhsTraits = akCreatureTypeTraits[lhs];
    TCreatureTypeTraits rhsTraits = akCreatureTypeTraits[rhs];
    i32 lhsTown = lhsTraits.townType == eTownNeutral ? kNumTownTypes : lhsTraits.townType;
    i32 rhsTown = rhsTraits.townType == eTownNeutral ? kNumTownTypes : rhsTraits.townType;
    if (lhsTown != rhsTown)
        return lhsTown < rhsTown;
    if (lhsTraits.level != rhsTraits.level)
        return lhsTraits.level < rhsTraits.level;
    return lhs < rhs;
}

// Inserts a creature in the list's order, its item data the creature.
void insertCreature(dialogs::Combo& combo, TCreatureType creature)
{
    i32 index = combo.count();
    while (index > 0 && compareCreatureType(creature, TCreatureType(combo.itemData(index - 1))))
        index--;
    combo.insert(index, akCreatureTypeTraits[creature].m_name);
    combo.setItemData(index, creature);
}
