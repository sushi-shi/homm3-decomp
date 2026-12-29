#ifndef ERA_DIFFICULTY_H
#define ERA_DIFFICULTY_H
class hero;
class NewmapCell;
struct type_point;
class armyGroup;
namespace Era {
struct Challenge;
void challenge(Challenge& options);
bool difficultyMenu();
// Choose aid on a new map and restore temporary spell restrictions on load.
void startOptions();
void loadOptions();
void challengeDay();
struct Listener;
struct Turn;
struct TurnResult;
bool objectWalkReady(const Listener& listener, const Turn& e, const TurnResult& r);
void objectWalkDone(const Listener& listener, const Turn& e, const TurnResult& r);
void turnMonster(Turn& e, const NewmapCell& c, const type_point& p, bool upgrades);
bool monsterEdits(const TurnResult& r);
bool applyMonster(const Listener& listener, const Turn& e, const TurnResult& r,
                  NewmapCell& c, const type_point& p, int& replacements);
// The creature that takes the place of this one if all neutral stacks rise a level, or -1.
int higherTier(int type);
void bankGrowth(armyGroup& group);
// Wild stacks beyond the 4000 creatures that a map can hold.
const char* legionName(const type_point& point);
bool raiseLegion(const type_point& point,armyGroup& group);
void settleLegion(const type_point& point,armyGroup& group,bool retreated,bool surrendered);
// What a stack of 4000 on this square stands for, or 0.
int legionSize(const NewmapCell* cell,const type_point& point);
void restoreDimensionDoor();
struct TurnActors;
bool beginActorOrder(const Listener&,const Turn& e,const TurnActors& plan);
void finishActorOrder(const TurnActors& plan);
void rivalReceipts(Turn& e);
bool postTurnNotice(const Listener& listener, const Turn& e, const TurnResult& r);
}
#endif
