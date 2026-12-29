#ifndef HOMM3_ERA_EDITOR_H
#define HOMM3_ERA_EDITOR_H

class hero;
class town;
struct type_point;
namespace Era {
// A local development session has one human seat and no remote or hotseat peers.
bool localDevelopment();
void markDevelopmentEdit();
void enterSolo();
// A negative selection chooses the tile. Otherwise this is a roster entry.
bool edit(hero* selected,const type_point* pointer,int entry,int selection);
void editBuildings(town& city,bool build);
bool editTraining(hero* who,int slot,int value,bool ranks,bool assign,bool& changedRank);
bool editOwner(hero* who,town* city,int player);
// HE:O and HE:K, CA:O. The hero and the town on the same tile go their own ways.
bool passHero(hero* who,int owner);
bool passTown(town* city,int owner);
}

#endif
