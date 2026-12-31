#ifndef HOMM3_ERA_INVENTORY_H
#define HOMM3_ERA_INVENTORY_H

class hero;
struct type_artifact;
namespace Era {
bool canReceiveArtifact(const hero* who, int id, bool backpackOnly);
bool takeFromBag(hero* who, const type_artifact& item);
bool takeArtifact(hero* who, const type_artifact& item, bool wornFirst);
}

#endif
