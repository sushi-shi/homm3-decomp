#ifndef ERA_CHALLENGE_H
#define ERA_CHALLENGE_H
class army;
class combatManager;
struct type_point;

namespace Era {
void beginChallenge(combatManager& battle,const type_point& point);
void clearGuard(const army& stack);
bool guardCharge(const army* stack);
bool guardClose(const army* stack);
bool guardReturn(const army* stack);
bool guardRebirth(const army* stack);
bool guardWard(const army* stack,int spell);
int guardMagic(const army* stack,int amount);
int guardDamage(const army* attacker,const army* defender,int amount,bool simulated);
int guardOpening(const army& attacker,army& defender);
void guardHit(army* attacker,army* defender);
void guardRound(combatManager& battle);
void challengePrize(combatManager& battle,int winner);
}
#endif
