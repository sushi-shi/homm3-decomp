#ifndef ERA_MODULE_MEMORY_H
#define ERA_MODULE_MEMORY_H

#include "bridge.h"

#include "era_actor.h"

namespace Era {
struct MemoryChange {
    const MemoryActor* actor;
    const int* before;
    const MemoryEdit* after;
};

// All changed owners share a directory entry, a capacity budget and a
// revision. No partial state survives a rejected action.
class PendingMemory {
    enum { MaxOwners=3, Cells=16 };
    char m_module[65];
    int m_slot, m_values[Cells*MaxOwners];
    unsigned m_keys[Cells*MaxOwners];
    unsigned m_count, m_revision;
    PendingMemory(const PendingMemory&);
    PendingMemory& operator=(const PendingMemory&);
    friend void commitMemory(PendingMemory&);
public:
    PendingMemory() : m_count(0) {}
    bool prepare(const Listener& who, const MemoryChange* changes, int count, int ordinaryDelta);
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

}
#endif
