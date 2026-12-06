// objnames.h - the adventure-object trait rows and the objnames.txt name
// table that fills them.

// Only objnames.cpp writes these rows.
#ifndef HOMM3_OBJNAMES_H
#define HOMM3_OBJNAMES_H

enum {
    // The loader's own bound: it zeroes 232 rows, walks 232 text rows
    // and stops the name-copy loop.
    ADVENTURE_OBJECT_TRAIT_COUNT = 232
};

// 16-byte row, every offset written by the loader from the object-type
// id tables in objnames.cpp.
struct TAdvObjectTraits {
    // Trigger-object landing veto (mapcell.h).
    bool m_blocksLanding;
    // The trigger cell can be entered from and left to its north side
    // (findpath, cursor); small objects such as pickups and monsters.
    bool m_enterableFromNorth;
    // Stops blocking once visited: pickups, monsters, prisons, guards,
    // border gates, events and heroes.
    bool m_clearedOnVisit;
    const char* m_name;
    int m_nameRow;
    // Decorative obstacle (object types 114-211); drawn by View World's
    // terrain view and written first by the random map generator.
    bool m_isDecoration;
};

struct TAdvObjectNameRow {
    int m_objectType;
    int m_nameRow;
};

extern TAdvObjectTraits aAdvObjectTypeTraitsImp[ADVENTURE_OBJECT_TRAIT_COUNT];

extern const TAdvObjectTraits* akAdvObjectTypeTraits;

void InitializeAdvObjectTypeTraitsTable();

#endif
