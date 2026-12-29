#ifndef HOMM3_ERA_MASTERY_H
#define HOMM3_ERA_MASTERY_H
class hero;
class army;
class combatManager;
namespace Era {
struct SchoolEffects;
const SchoolEffects* schoolEffects(const hero* h);
int masteryOf(const hero* h,int spell);
void clearMastery();
void clearEnchantment(army& a);
void enchant(army& a,const hero* caster,int spell);
void expire(army& a,int spell);
bool keepSpell(army& a,int spell,const hero* caster,bool dispel);
void recover(army& a,const hero* caster,int spell);
void startCast(combatManager& b,const hero* caster,int spell);
void enchantedRound(combatManager& b);
int enchantedDamage(const army* a,const army* d,int damage,bool ranged,bool simulated);
void enchantedHit(army* a,army* d,int previousHp);
bool skipResponse(const army& a);
int impact(const army* a,const hero* h,int spell,int damage);
bool antiMagic(const army* a);
void forceField(combatManager& b,const hero* h);
void callElemental(army* target,const hero* h,int spell);
void martyr(combatManager& b,army* donor,const hero* h);
}
#endif
