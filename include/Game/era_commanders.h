#ifndef HOMM3_ERA_COMMANDERS_H
#define HOMM3_ERA_COMMANDERS_H
class hero;
class town;
class army;
class combatManager;
namespace Era {
struct Commander;
struct CommanderStatsResult;
enum CommanderSite { RecruitAtStart, RecruitInTown, Sanctuary, WitchLesson, PowerStone, BattleReturn };
bool commanderState(hero* who, Commander& c);
void saveCommander(int heroId, const Commander& c);
void resetCommander(int heroId);
bool commanderVisit(hero* who, CommanderSite place, town* city, int value, bool human);
void commanderXP(hero* who, int amount, bool interactive);
bool commanderStones();
bool commanderPanel(hero* who);
void commanderHint(char* buffer, const char* separator, int skill);
bool commanderStats(hero* who, CommanderStatsResult& stats, bool deploy=false);
army* placeCompanion(combatManager& battle, int side, int type);
void putCommanders(combatManager& battle);
void finishCommanders(combatManager& battle);
void commanderRound(army& actor);
bool commanderCanCast(const army& actor, int hex);
int commanderSpell(const army& actor);
bool commanderCast(army& actor, int hex);
bool commanderAI(army* actor);
int commanderDefense(const army* attacker, int defense);
bool commanderCharge(const army* attacker);
bool commanderBlock(const army* recipient);
bool commanderResist(const army* recipient);
bool commanderFear(const army* enemy);
void commanderHit(army* attacker, army* target);
int commanderRegen(const army* actor);
int commanderRetals(const army* actor);
}
#endif
