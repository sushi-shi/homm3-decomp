#ifndef HOMM3_ERA_NEUTRAL_H
#define HOMM3_ERA_NEUTRAL_H
class NewmapCell;
class army;
class combatManager;
struct type_point;

namespace Era {
void guardBattle(combatManager& battle,const type_point& p);
// After the placement: the guards of a place, then the armies of computer
// players. These grow again in the first round.
void guardsPlaced(combatManager& battle);
void rivalsPlaced(combatManager& battle);
void rivalsRound(combatManager& battle);
// Marks the start of a battle; joinDefense treats every stack that enters it later.
void clearDefense();
void joinDefense(army& actor);
struct CommanderStatsResult;
void guardOfficer(army& actor,int flags,const CommanderStatsResult& stats);
void applyGuardOfficer(army& actor);
}
#endif
