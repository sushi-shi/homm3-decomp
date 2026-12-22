#ifndef HOMM3_ERA_ENGINEERING_H
#define HOMM3_ERA_ENGINEERING_H
class hero;
class army;
class combatManager;
class town;
namespace Era {
struct Engineering;
struct EngineeringEffects;
void engineering(const hero* who,Engineering& plan);
bool workshopMenu(town& city,bool enchantment);
bool workshopInfo(hero* who,int machine);
bool buyImprovement(hero* who,int page,int choice,bool ask);
void improveMachines(hero* who);
int supplyDistance(const hero* who);
bool flexibleDeployment(const hero* who);
int spareMachine(const hero* who,int amount);
void serviceEquipment(hero* who,int lost,bool attack);
void startEquipment(combatManager& battle);
void prepareEquipment(army& a,hero* who,const EngineeringEffects& effects,bool machine);
void equipmentTurn(combatManager& b,army* a);
void equipmentRound(combatManager& b);
void treatment(army* target,hero* who,int restored);
int machinePower(const army* a,int damage);
void machineImpact(army* attacker,army* defender,bool ranged,int previous);
int machineProtection(const army* target,int damage,bool apply);
bool machineWard(const army* target);
}
#endif
