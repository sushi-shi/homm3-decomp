#ifndef HOMM3_ERA_MASTERY_H
#define HOMM3_ERA_MASTERY_H
class army;
class hero;
class combatManager;
namespace Era {
// The running order, temporary influences and changes in the battlefield.
void clearMastery();
void masterOver();
void masterRound(combatManager& b);
void masterTurn(const army& actor);
// Before and after every action. "extra" is the parameter of the action, the
// spell of a cast. The expert effect is captured before restoring the table.
void masterOrder(combatManager& b,army* actor,int order,int hex,int extra);
void masterDone(combatManager& b,int expertEffect);
void masterStack(const army& a);
void masterWallRemoved(combatManager& b,int index,int hex);
int masterMorale(const army& a);
void masterApplied(army& a,int spell,const hero* caster);
void masterCanceled(army& a,int spell);
struct DamageContext;
struct PhysicalEffects;
void snapshotReaction(DamageContext& hit, const army& source, const army& target);
bool validReaction(const DamageContext& hit, const PhysicalEffects& effect);
void applyReaction(const DamageContext& hit, const PhysicalEffects& effect, army& source, army& target);
void snapshotWard(DamageContext& hit,const army& target);
bool masterSlayer(const army* a);
// Fire Shield: who never burns, and how much the others do.
bool flameProof(const army* a);
int shieldBurn(const army* burned,int damage);
void elementalCalled(army* a,int spell);
bool officerCall(army& a,int spell);
void burnStack(army& a,int damage);
// The flames at round start and a trapped Ammo Cart leave no corpse.
void burnDamage(army& a,int damage);
// The last fire spell of a hero, for the stacks that stand in its flames.
void incinerate(int damage);
// Land Mines of a Master that have not blown up a whole stack yet.
int masterMines();
void spendMine();
// The hex the next quicksand or land mine has to take, or -1.
int trapHex();
void layTrap(combatManager& battle,army* by,int spell,int hex,bool draw=true);
// The hexes around its centre that Berserk reaches.
int berserkReach(int mastery,int reach);
}
#endif
