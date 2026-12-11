// objnames.h - the adventure-object trait rows and the objnames.txt name
// table that fills them.

// Only objnames.cpp writes these rows. Readers share the const record pointer
// at retail 0x660428, whose initial value is the table address 0x691698.
#ifndef HOMM3_OBJNAMES_H
#define HOMM3_OBJNAMES_H

#include "va.h"

enum {
    // The loader's own bound: it zeroes 232 rows, walks 232 text rows
    // (`cmp edx,0x3a0` over a four-byte stride) and stops the name-copy
    // loop at 0x69251c, which is 0x69169c + 232 * 0x10.
    ADVENTURE_OBJECT_TRAIT_COUNT = 232
};

// 16-byte row, every offset written by the loader at 0x41b500 from the
// object-type id tables in objnames.cpp.
// The HD Android port (an older copy of the source) keeps the first two
// flags as the parallel tables bool bStopOnTrigger[165] (read by
// hero::can_land and advManager::get_normal_cursor) and
// bApproachFromAnyDirection[165]; their set entries are exactly this
// loader's two id lists below object 165. The members take those names.
struct TAdvObjectTraits {
    // Trigger-object landing veto (mapcell.h).
    bool m_stopOnTrigger;                // +0x00
    // The trigger cell can be entered from and left to every side, its
    // north side included (findpath, cursor); small objects such as
    // pickups and monsters. Others are approached from the five southern
    // directions only.
    bool m_approachFromAnyDirection;     // +0x01
    // Stops blocking once visited: pickups, monsters, prisons, guards,
    // border gates, events and heroes.
    bool m_clearedOnVisit;               // +0x02
    const char* m_name;                  // +0x04
    // The object type this one stands for: itself, or for the Shadow of
    // Death variants (165..205 and five more) the base type they copy.
    // readObjectType and the editor's placers map every template's type
    // through it; it never selects a name (m_name comes from line i).
    int m_baseType;                      // +0x08
    // Decorative obstacle (object types 114-211); drawn by View World's
    // terrain view and written first by the random map generator.
    bool m_isDecoration;                 // +0x0c
};
SIZE(TAdvObjectTraits, 0x10);

// One row of the loader's first .rdata override table: a variant object
// type and the base type it maps to (TAdvObjectTraits::m_baseType). The
// table and field spellings still say "name row", a misreading; the
// random-map generator's Rust exporter binds them, so they wait for it.
struct TAdvObjectNameRow {
    int m_objectType;
    int m_nameRow;
};

extern TAdvObjectTraits aAdvObjectTypeTraitsImp[ADVENTURE_OBJECT_TRAIT_COUNT];

extern const TAdvObjectTraits* akAdvObjectTypeTraits;

void InitializeAdvObjectTypeTraitsTable();

#endif  /* HOMM3_OBJNAMES_H */
