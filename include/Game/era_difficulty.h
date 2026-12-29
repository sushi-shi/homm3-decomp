#ifndef ERA_DIFFICULTY_H
#define ERA_DIFFICULTY_H
class hero;
class NewmapCell;
struct type_point;
namespace Era {
struct Challenge;
void challenge(Challenge& options);
bool difficultyMenu();
// Choose aid on a new map and restore temporary spell restrictions on load.
void startOptions();
void loadOptions();
struct Listener;
struct Turn;
struct TurnResult;
void restoreDimensionDoor();
struct TurnActors;
bool beginActorOrder(const Listener&,const Turn& e,const TurnActors& plan);
void finishActorOrder(const TurnActors& plan);
void rivalReceipts(Turn& e);
bool postTurnNotice(const Listener& listener, const Turn& e, const TurnResult& r);
}
#endif
