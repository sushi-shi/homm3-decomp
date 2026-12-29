#ifndef ERA_CHALLENGE_H
#define ERA_CHALLENGE_H
class army;
class hero;
class combatManager;
struct type_point;

namespace Era {
// Choose a Commander only when an encounter actually begins.
void awaitVisitor(hero* attacker,const hero* leader,int owner,bool human);
void beginChallenge(combatManager& battle,const type_point& point);
void trainOfficers(combatManager& battle);
void challengeRound(combatManager& battle);
void clearGuard(const army& stack);
// The lines of a stack that has more than its kind, else NULL.
struct Talent;
const Talent* guardTalents(const army& stack);
void challengePrize(hero* attacker,bool human,bool humanOnly);
}
#endif
