#ifndef ERA_CHALLENGE_H
#define ERA_CHALLENGE_H
class army;
class hero;
class combatManager;
struct type_point;

namespace Era {
// Choose a Commander only when an encounter actually begins.
void beginChallenge(combatManager& battle,const type_point& point);
void clearGuard(const army& stack);
// The lines of a stack that has more than its kind, else NULL.
struct Talent;
const Talent* guardTalents(const army& stack);
}
#endif
