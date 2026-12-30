#ifndef HOMM3_ERA_TRAINER_H
#define HOMM3_ERA_TRAINER_H
#include "era_none.h"

class armyGroup;
class combatManager;
class hero;
class town;
struct type_point;

namespace Era {
struct EditDialog;
struct EditDialogResult;
void describeEditor(EditDialog& e,hero* who,town* city,const type_point* pointer);
// The points of stack experience of a place and the most that it can hold, 0
// without troops.
int training(const armyGroup& group,int slot,int& maximum);
bool canEditTile(const type_point& point,const EditDialogResult& change);
enum TrainerOption { Coordinates, ShowEvents, Passability, Builder, Scanner, Multicast, TrainerOptions };
// What EditMap does, the index of the result. The other numbers are an index
// of EditBuilding, EditPrimary and EditResources, and an owner.
enum MapChange { JumpHere = 1, ChangeOwner, EraseObject, PlaceObject, CloseMapEvent, OpenMapEvent, BuildAll, RazeAll };
enum { AllBuildings = -1, AllPrimary = 4, AllResources = 8, NeutralOwner = 8 };
// The tools belong to a local game of one person, see era/README.md.
void startTrainer(bool active);
// F2, F3 and F6, and a click with Alt held, on the adventure map or in a battle. True if a tool took it.
bool developerKey(int screen,int key,int modifiers,const type_point* pointer);
bool developerClick(int item,int slot,const type_point* pointer);
bool trainingOption(TrainerOption option);
void trainerAfterCast(combatManager& battle);
void tileHint(int x,int y,int z);
class TrainerOverlay {
    int m_level, m_playerBit;
    bool m_events, m_pass;
public:
    explicit TrainerOverlay(int level);
    void showMapFlags(int x,int y,int left,int top) const;
};
bool trainerAction(hero* who,town* city,const type_point* point,const EditDialogResult& change,bool ask,
                   int owner=NotSet);
}

#endif
