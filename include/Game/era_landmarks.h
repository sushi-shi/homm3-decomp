#ifndef HOMM3_ERA_LANDMARKS_H
#define HOMM3_ERA_LANDMARKS_H

#include "fixed_ints.h"

class hero;
class NewmapCell;
class NewfullMap;

namespace Era {
bool isSphinx(const NewmapCell* cell);
bool visitArtifactBan(int id);
// Add one to the artifacts that the map forbids. False for one that is never drawn.
bool banArtifact(int id);
int cachedMithril(const NewmapCell* cell);
bool prepareResourcePile(NewmapCell* cell);
bool isMithrilPile(const NewmapCell* cell);
extern i32 g_mapInMemory;
i32 mithrilWorth(const NewmapCell* cell, const double* weights, i32 fight);
int takeMithril(hero* who, NewmapCell* cell);
void readLandmarks(NewfullMap& map);
void joinArmy(hero* who, int type, int count, bool human);
int innateSkill(const hero* who, int skill);
}
#endif
