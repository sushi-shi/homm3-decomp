#ifndef HOMM3_ERA_HUMAN_AI_H
#define HOMM3_ERA_HUMAN_AI_H
class hero;
class armyGroup;
class town;
namespace Era {
void aiTurn(int player,bool end);
void aiPromotion(hero* who);
void aiPassage(hero* who);
void aiVisit(hero* who,town* site);
void aiGear(hero* who);
void aiRecovery(hero* winner,const armyGroup& before,const armyGroup& enemy,int mana);
}
#endif
