#ifndef HOMM3_ERA_WORLD_API_H
#define HOMM3_ERA_WORLD_API_H

#include "era_world.h"

namespace Era {
namespace World {
// Every read and command of a running script, see era/world.py.
int __cdecl gate(Call* call);
}
}

#endif
