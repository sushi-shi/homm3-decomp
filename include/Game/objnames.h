#ifndef HOMM3_OBJNAMES_H
#define HOMM3_OBJNAMES_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"

enum {
    // One entry for each row consumed from OBJNAMES.TXT.
    ADVENTURE_OBJECT_TRAIT_COUNT = 232
};

// Object types keep their own names even when they share a template.
struct TAdvObjectTypeTraits {
    // A flying hero cannot land on this trigger.
    bool m_stopOnTrigger;
    // Allow entry and exit on the north side of the trigger cell.
    // Other objects accept only east, west and the three southern steps.
    bool m_approachFromAnyDirection;
    // The random map generator can count this square as passable after
    // the object is cleared, for example by collecting a resource.
    bool m_clearedOnVisit;
    utf8::View m_name;
    // The type used to look up the object template.
    i32 m_baseType;
    // Terrain view draws decorations alongside the ground.
    bool m_isDecoration;
};

extern const TAdvObjectTypeTraits* akAdvObjectTypeTraits;

void InitializeAdvObjectTypeTraitsTable();
// Take the names of the selected language; keep the other traits.
void RefreshAdvObjectTypeNames();

#endif
