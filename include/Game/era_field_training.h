#ifndef ERA_FIELD_TRAINING_H
#define ERA_FIELD_TRAINING_H
class hero;
class army;
class combatManager;
namespace Era {
struct BattleTrainingResult;
void clearTraining();
void fieldTraining(combatManager& battle);
void fieldVisible(combatManager& battle);
void deployTraining(combatManager& battle);
void openingRays(combatManager& battle);
void trainingRound(combatManager& battle,bool afterTactics=false);
void volleyLosses(combatManager& battle);
// The damage of the volley before the first round, 0 at any other time.
int openingShot();
int luckOf(const army* striker,const army* victim,bool& show,bool& good);
void showLots(army* striker,bool good);
struct SpellShareResult;
struct SpellPower;
void spellPower(const hero* h,int side,SpellPower& p);
bool spellShare(const hero* h,int spell,const army* target,bool battle,SpellShareResult& r);
void castLots(combatManager& battle,army* source,int targetHex,bool shot);
// The luck the enemy hero takes from a stack, whatever its luck is.
int omen(const army* a);
int extraBallistaShots(const hero* who);
int tentBudget(const hero* who);
void spendTent(const hero* who,int left);
const BattleTrainingResult* fieldBonuses(const hero* who);
}
#endif
