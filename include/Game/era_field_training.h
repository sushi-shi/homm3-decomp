#ifndef ERA_FIELD_TRAINING_H
#define ERA_FIELD_TRAINING_H
class hero;
class army;
class combatManager;
namespace Era {
struct BattleTrainingResult;
void clearTraining();
void fieldTraining(combatManager& battle,bool siege);
void trainingRound(combatManager& battle);
bool firstRoundWard(const army* target);
void battlemageCast(combatManager& battle,int side);
float pierceResistance(const hero* caster,const hero* target,float chance);
int attackBonus(const army* source,const army* target,int damage,bool simulated);
int relicSpell(const hero* caster,int spell,int value);
bool freeCast(const hero* caster);
bool fearless(const army* a);
bool champion(const army* a);
bool extraStrike(const army* a);
int moreCounters(const army* a);
int lucky(const army* a,int amount);
int battleSpirit(const hero* who,const hero* against,int n,bool luck);
void applyVenom(army* a,army* victim);
int trainedMagic(const hero* caster,const hero* target,int spell,int damage,bool* critical);
int trainedShots(const army* source,int original);
int tentBudget(const hero* who);
int trainedHealing(const hero* who,int loss);
const BattleTrainingResult* fieldBonuses(const hero* who);
}
#endif
