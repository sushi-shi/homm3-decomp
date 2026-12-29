#ifndef HOMM3_ERA_NEUTRAL_H
#define HOMM3_ERA_NEUTRAL_H
class NewmapCell;
class army;
class combatManager;
struct type_point;

namespace Era {
bool guardGrowth();
void setGuardGrowth(bool on);
struct GuardView;
struct GuardChange;
void snapshotGuards(GuardView& view, const NewmapCell& c, const type_point& p);
bool guardEdits(const GuardChange& r);
bool applyGuards(const GuardView& view, const GuardChange& r, NewmapCell& c, const type_point& p);
// Script 21 switches on stack experience before either army takes its place.
bool guardEncounter(const combatManager& battle,const NewmapCell& cell);
void startBattleRanks(const combatManager& battle,const type_point& point);
void guardBattle(combatManager& battle,const type_point& p);
// After the placement: the guards of a place, then the armies of computer
// players. These grow again in the first round.
void guardsPlaced(combatManager& battle);
void rivalsPlaced(combatManager& battle);
void rivalsRound(combatManager& battle);
// Marks the start of a battle; joinDefense treats every stack that enters it later.
void clearDefense();
void joinDefense(army& actor);
void forgetRank(const army& actor);
// "exact" also lowers a higher rank.
void guardRank(army& actor,int rank,bool exact);
// The other neutral stacks get the experience points of the first one.
void shareRank(army* stacks,int count);
// The creature's rank table after the scripts have changed its 14 lines.
bool hasLine(int unit,char kind,int detail);
int freeLines(int unit);
struct CommanderStatsResult;
void guardOfficer(army& actor,int flags,const CommanderStatsResult& stats);
void applyGuardOfficer(army& actor);
}
#endif
