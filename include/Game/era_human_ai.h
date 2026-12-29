#ifndef HOMM3_ERA_HUMAN_AI_H
#define HOMM3_ERA_HUMAN_AI_H
#include "armygrp.h"
class hero;
namespace Era {
struct HeroLevel;
void describeRival(const hero& h,HeroLevel& e);
// HE:A2, HE:A- and HE:A of WoG.
int artifactCopies(const hero* who,int id,bool worn);
void stowWornArtifacts(hero* who,int id,int keep=0);
void preferArtifact(hero* who,int id,int previous);
void stowArtifact(hero* who,int id);
// What both sides had before a battle, for the rules that see the winner.
class ArmyRecord {
    armyGroup army[2];
    int id[2], owner[2], mana;
    bool noted, human;
public:
    ArmyRecord() : mana(-1), noted(false), human(false) {}
    void begin(const hero* left,const armyGroup* attack,const hero* right,const armyGroup* defense,bool people);
    void won(hero* winner,int side) const;
};
}
#endif
