#ifndef ERA_MODULE_MEMORY_H
#define ERA_MODULE_MEMORY_H

#include "bridge.h"

#include "era_actor.h"

namespace Era {
// Net changes to the ordinary save fields and the module directory
// share one limit. Account for deletions in the same request.
bool fitsState(int ordinaryDelta, int memoryDelta = 0);

}
#endif
