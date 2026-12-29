#ifndef HOMM3_ERA_INVENTORY_H
#define HOMM3_ERA_INVENTORY_H

class hero;
struct type_artifact;
namespace Era {
bool canReceiveArtifact(const hero* who, int id, bool backpackOnly);
bool takeFromBag(hero* who, const type_artifact& item);
bool takeArtifact(hero* who, const type_artifact& item, bool wornFirst);
struct ItemUse;
struct HeroCommand;
bool artifactControl(const hero& h, HeroCommand& e);
bool currentArtifact(const hero& h, const HeroCommand& e);
bool useRequested(const ItemUse& use);
bool removeSelectedItem(hero& h, const ItemUse& use, int item, int spell);
bool canUseItem(const hero& h, const ItemUse& use, int item, int spell);
bool useItem(hero& h, const ItemUse& use, int item, int spell);
}

#endif
