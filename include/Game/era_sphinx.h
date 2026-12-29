#ifndef HOMM3_ERA_SPHINX_H
#define HOMM3_ERA_SPHINX_H
class hero;
class NewmapCell;

// The Sphinxes of WoG, objects 63/10 to 63/13. The engine serves them on every map.
namespace Era {
bool isSphinx(const NewmapCell* cell);
struct SphinxFate;
int riddleCount();
bool askRiddle(int number);
bool awardFate(hero* who, const SphinxFate& fate);
}
#endif
