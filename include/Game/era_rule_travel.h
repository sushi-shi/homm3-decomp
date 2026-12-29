#ifndef HOMM3_ERA_RULE_TRAVEL_H
#define HOMM3_ERA_RULE_TRAVEL_H

class hero;
class NewmapCell;
struct type_point;
namespace Era {
namespace Rules {
bool canCross(const hero& traveler, const NewmapCell& from, const type_point& origin, bool explain = false);
bool crossing(const hero& traveler, const NewmapCell& from, const type_point& origin,
              const type_point& destination, bool human);
}
}
#endif
