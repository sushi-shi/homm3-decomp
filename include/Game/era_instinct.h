#ifndef HOMM3_ERA_INSTINCT_H
#define HOMM3_ERA_INSTINCT_H

class army;
class combatManager;
namespace Era {
struct MonsterPerkResult;
void resetPerks();
void configurePerks();
void monsterMorning(int player);
const MonsterPerkResult& perks(int unit);
int exposure(int unit, int spell, int original, int damage);
void beginInstinct(combatManager& battle);
void instinctRound(combatManager& battle);
void instinctTurn(army& who);
int instinctSpeed(const army& who);
int extraReplies(int unit);
void instinctActivation(army& who);
void instinctAim(army& who);
bool instinctHit(army& source, army& target, bool ranged, bool answer);
void instinctEnd();
}
#endif
