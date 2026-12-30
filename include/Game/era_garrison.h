#ifndef HOMM3_ERA_GARRISON_H
#define HOMM3_ERA_GARRISON_H

class NewmapCell;
struct type_point;
namespace Era {
// The kinds of garrisons whose gate stands upright, after EGarrisonType.
enum { UprightGate = 2, UprightAntiMagicGate = 3 };
void normalizeGate(NewmapCell& cell);
void loadGarrisons();
// Closes a pass with a garrison that nobody holds. Its entrance is this
// square. False if the game lacks the drawing.
bool buildGate(const type_point& entrance, bool upright, bool antiMagic);
}
#endif
