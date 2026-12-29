#ifndef HOMM3_ERA_ACHIEVEMENTS_H
#define HOMM3_ERA_ACHIEVEMENTS_H

struct type_point;
class hero;
class army;
class combatManager;

namespace Era {
enum Merit {
    TreasureHunter, Collector, Dragonbane, Raider, WisdomSeeker, Inspector,
    Punisher, Inquisitor, Ruffian, Courier, Witcher, Defender, Invader, Slayer,
    MapScholar, MeritCount
};
bool achievements(hero* who);
int merit(const hero* who, Merit kind);
void achieve(hero* who, Merit kind, bool announce, int gain = 1);
int treasure(const hero* who, int gold);
int extraResources(const hero* who, int type);
void inspectMine(hero* who, int type, bool announce);
void defeatedMonsters(hero* who, int unit, int count, bool announce);
int primaryBeforeVisit(hero* who, int object);
void siegeWon(hero* who, bool offense, bool announce);
void battleMerits(combatManager& battle, const type_point& pos);
void nextRound(combatManager& battle);
void towerHit(army* target);
bool catapultBonus();
bool fear(army* stack);
}
#endif
