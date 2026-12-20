#ifndef HOMM3_ERA_SITES_H
#define HOMM3_ERA_SITES_H

class hero;
class army;
class NewmapCell;
struct type_point;

namespace Era {
bool hasTemplate(int kind, int subtype);
bool replaceSite(NewmapCell* cell, const type_point& point, int kind, int subtype, int extra);
int randomArtifact(int category, bool monster);
bool seedSites();
void seedSite(NewmapCell* cell, const type_point& point);
bool harvest(NewmapCell* cell, int visitor, bool visible);
void siteHint(const NewmapCell* cell, int player, bool popup);
enum Lesson { StandardLesson, Stay, Learned };
Lesson scholar(hero* who, NewmapCell* cell, bool ask);
bool skeleton(hero* who, NewmapCell* cell, const type_point& point);
void guard(army& stack);
void reinforce(army* who);
}

#endif
