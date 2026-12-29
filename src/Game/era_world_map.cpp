#include "era_world_impl.h"
#include "adventureobjecttype.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {
namespace World {

// ---------------------------------------------------------------- Object
// The call's id is the square. The cell alone does not know where it lies.

int objectKind(NewmapCell& self, Call& c) { return number(c, self.type); }
int objectSubtype(NewmapCell& self, Call& c) { return number(c, self.objectIndex); }
int objectX(NewmapCell&, Call& c) { return number(c, c.id & 255); }
int objectY(NewmapCell&, Call& c) { return number(c, (c.id >> 8) & 255); }
int objectZ(NewmapCell&, Call& c) { return number(c, (c.id >> 16) & 1); }
int objectSquare(NewmapCell&, Call& c) { return number(c, c.id); }

}
}
