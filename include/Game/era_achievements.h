#ifndef HOMM3_ERA_ACHIEVEMENTS_H
#define HOMM3_ERA_ACHIEVEMENTS_H

#include "era_choices.h"

struct type_point;
class NewmapCell;
class hero;
class army;
class combatManager;

namespace Era {
enum Merit {
    TreasureHunter = AchievementTreasure, Collector = AchievementCollector, Dragonbane = AchievementDragonbane,
    Raider = AchievementRaider, WisdomSeeker = AchievementWisdom, Inspector = AchievementInspector,
    Punisher = AchievementPunisher, Inquisitor = AchievementInquisitor, Ruffian = AchievementRuffian,
    Courier = AchievementCourier, Witcher = AchievementWitcher, Defender = AchievementDefender,
    Invader = AchievementInvader, Slayer = AchievementSlayer, MapScholar = AchievementScholar, MeritCount = AchievementNamesCount
};
// The window of the button in the hero screen.
void achievements(hero* who);
int merit(const hero* who, Merit kind);
void achieve(hero* who, Merit kind, bool announce, int gain = 1, int resource = 0, int amount = 0);
void defeatedMonsters(hero* who, int unit, int count, bool announce);

void battleMerits(combatManager& battle, const type_point& pos);
void drawMerits(combatManager& battle);
void raidersHurry(combatManager& battle);
void meritNotes();
void nextRound(combatManager& battle);
void towerHit(army* target);
void catapultChance();
bool catapultBonus();
bool fear(army* stack);
}
#endif
