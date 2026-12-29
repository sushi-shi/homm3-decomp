#ifndef HOMM3_ERA_OFFICERS_H
#define HOMM3_ERA_OFFICERS_H
class hero;
class army;
class combatManager;
namespace Era {
struct Commander;
struct CommanderStatsResult;
struct BattleTrainingResult;
void forgetOfficer(int heroId);
void officerTraits(hero* who, const Commander& npc, CommanderStatsResult& s, bool deploy);
void beginOfficers();
int officerRegen(const army* a);
void joinOfficer(army* a, hero* who);
void officerForces(combatManager& battle, int side, BattleTrainingResult& field);
int officerTent(int side);
void officerAuras(combatManager& battle, bool newRound);
void finishOfficer(hero* who, int side);
int officerDamage(const army* attacker, const army* defender, int damage, bool ranged, bool simulated);
void officerHit(army* attacker, army* target, bool ranged, int previousHp);
bool officerCloseShot(const army* a);
bool officerFear(const army* target);
bool officerHostile(const army* a);
bool officerCast(army& a, int hex, int id, int power);
int officerQuantity(int spell,int raw);
bool officerPanel(hero* who);
void officerClue(hero* who, int number);
}
#endif
