#ifndef HOMM3_ERA_RULE_SITES_H
#define HOMM3_ERA_RULE_SITES_H

#include "fixed_ints.h"

class hero;
class NewmapCell;
struct type_point;
namespace Era {
namespace Rules {

bool visit(hero& h, const NewmapCell& object, const type_point& point, bool human);
bool siteValue(i32& value, const hero& visitor, const NewmapCell& object, const type_point& point);
bool siteName(char* text, const NewmapCell& object);
void forgetSite(const type_point& point);
void scatterSites();
int encounter();
int takeCatch(hero& h, const type_point& point, bool generated);
int fish(hero& h, const type_point& point, bool generated);
bool challenge(hero& h, const type_point& point, bool human, const char* choice, int unit, int count);
void battleExit(const type_point& point, const hero* attacker, bool retreated, bool surrendered);
void cleared(hero& h, const type_point& point, bool human, int species, int number, bool peaceful);

}
}
#endif
