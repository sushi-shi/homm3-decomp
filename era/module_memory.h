#ifndef ERA_MODULE_MEMORY_H
#define ERA_MODULE_MEMORY_H

#include "bridge.h"

#include "era_actor.h"

namespace Era {
struct MemoryChange {
    const MemoryActor& actor;
    const int* before;
    const MemoryEdit* after;
};

// A listener can update the visitor and companion in a single transaction.
// They share a directory entry, a capacity budget and the commit revision.
class PendingMemory {
    char m_module[65];
    int m_slot, m_values[32];
    unsigned m_keys[32];
    unsigned m_edits, m_revision;
    PendingMemory(const PendingMemory&);
    PendingMemory& operator=(const PendingMemory&);
    friend void commitMemory(PendingMemory&);
public:
    PendingMemory() : m_edits(0) {}
    bool prepare(const Listener& who, const MemoryChange& primary, int ordinaryDelta,
                 const MemoryChange* second = 0);
};

// Net changes to the ordinary save fields and the module directory
// share one limit. Account for deletions in the same request.
bool fitsState(int ordinaryDelta, int memoryDelta = 0);

// Both checks report a rejected request once. Preflight after any dialogs
// and all other validation. Count any net new ordinary trailer rows in the
// same transaction. Apply the gameplay and commit without further dispatch.
bool readMemory(const Listener& who, const MemoryActor& actor, int* cells);
bool prepareMemory(const Listener& who, const MemoryActor& actor, const int* cells,
                   const MemoryEdit* edits, PendingMemory& pending, int ordinaryDelta = 0);
void commitMemory(PendingMemory& pending);
void forgetCompanionMemory(int heroId);
unsigned memoryRevision();

// Each listener sees just its own companion record. Before map startup a
// hypothetical hero has no saved training. Only a complete query publishes.
template<class View, class Result>
bool companionQuery(Event event, const MemoryActor& actor, View& e, Result& r)
{
    Listener who;
    if (!firstListener(event,who))
        return false;
    Result draft = r;
    const bool saved = actor.current();
    do {
        if ((saved && !readMemory(who,actor,e.memory)) || !emitOne(who,e,draft))
            return false;
    } while (nextListener(who));
    r = draft;
    return true;
}
}
#endif
