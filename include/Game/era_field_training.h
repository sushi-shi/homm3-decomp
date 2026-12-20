#ifndef ERA_FIELD_TRAINING_H
#define ERA_FIELD_TRAINING_H
class hero;
class army;
class combatManager;
namespace Era {
struct BattleTrainingResult;
void fieldTraining(combatManager& battle,bool siege);
void trainingRound(combatManager& battle);
int attackBonus(const army* source,int damage,bool simulated);
int trainedMagic(const hero* caster,const hero* target,int spell,int damage,bool* critical);
int trainedShots(const army* source,int original);
int tentBudget(const hero* who);
int trainedHealing(const hero* who,int loss);
const BattleTrainingResult* fieldBonuses(const hero* who);
}
#endif
