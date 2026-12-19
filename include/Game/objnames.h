#ifndef HOMM3_OBJNAMES_H
#define HOMM3_OBJNAMES_H

#include "va.h"

enum {
    // One entry for each row consumed from OBJNAMES.TXT.
    ADVENTURE_OBJECT_TRAIT_COUNT = 232
};

// Object types keep their own names even when they share a template.
//
// Evidence: The type name follows Loki's aAdvObjectTypeTraitsImp and
// akAdvObjectTypeTraits. The Android port has parallel arrays for the
// first two flags. Their first 165 entries match the Windows lists.
struct TAdvObjectTypeTraits {
    // A flying hero cannot land on this trigger.
    bool m_stopOnTrigger;                // +0x00
    // Allow entry and exit on the north side of the trigger cell.
    // Other objects accept only east, west and the three southern steps.
    bool m_approachFromAnyDirection;     // +0x01
    // The random map generator can count this square as passable after
    // the object is cleared, for example by collecting a resource.
    bool m_clearedOnVisit;               // +0x02
    const char* m_name;                  // +0x04
    // The type used to look up the object template.
    int m_baseType;                      // +0x08
    // Terrain view draws decorations alongside the ground.
    bool m_isDecoration;                 // +0x0c
};
SIZE(TAdvObjectTypeTraits, 0x10);

extern const TAdvObjectTypeTraits* akAdvObjectTypeTraits;

void InitializeAdvObjectTypeTraitsTable();

#endif  /* HOMM3_OBJNAMES_H */
