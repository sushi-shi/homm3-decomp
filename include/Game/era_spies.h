#ifndef HOMM3_ERA_SPIES_H
#define HOMM3_ERA_SPIES_H
class hero;
namespace Era {
// A single duty determines the state. 0 none, 1 trained, +2 and up a
// destination, negative for the counter-spy guarding a friendly town.
enum SpyField { Duty, Departure, Successes, PriorDay, Attempts, SpyFieldCount };
class HeroAuthority;
struct HeroCommand;
struct HeroAssignmentResult;
struct Listener;
void resetHeroOrders(const hero& who);
void forgetSpy(int id);
bool hasSpy(int id);
bool trainSpy(int id);
void releaseCounterSpies(int city);
enum TownTask {
    NoTask, PostScout, PostGuard, RecallScout,
    Report, StealResource, StealScroll, GarrisonRaid, DwellingRaid, Sabotage
};
bool heroAssignment(const HeroAuthority&, const HeroCommand&, const Listener&);
// Perform the authorized action without showing its receipt. A posting
// uses the selected town. Later tasks always use that saved destination.
bool issueAssignment(hero& who, TownTask job, int index, HeroAssignmentResult& answer);
}
#endif
