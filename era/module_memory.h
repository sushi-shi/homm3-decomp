#ifndef ERA_MODULE_MEMORY_H
#define ERA_MODULE_MEMORY_H

#include "bridge.h"

#include "era_actor.h"

namespace Era {
// A stack-local proposal, abandoned simply by returning without commit.
class PendingMemory {
    char m_module[65];
    int m_slot, m_values[16];
    unsigned m_keys[16];
    unsigned m_edits, m_revision;
    PendingMemory(const PendingMemory&);
    PendingMemory& operator=(const PendingMemory&);
    friend bool prepareMemory(const Listener&, const MemoryActor&, const int*, const MemoryEdit*, PendingMemory&, int);
    friend void commitMemory(PendingMemory&);
public:
    PendingMemory() : m_edits(0) {}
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
