#ifndef HOMM3_ERA_ARCANA_H
#define HOMM3_ERA_ARCANA_H
class army;
class hero;
class combatManager;
namespace Era {
void resetArcana();
bool spellPermitted(const hero* caster,int spell);
bool spellTurn(combatManager& battle,const hero* caster,int spell);
bool recast(const hero* caster,int spell);
void cloneCost(hero* caster,const army* target);
int spellPotency(const hero* caster,int spell);
int weekPower(const hero* caster);
void studyMagic(combatManager& battle,int side,int strength);
void inheritMagic(combatManager& battle,int side);
void retainMagic(combatManager& battle,int winner);
bool spellStudy(hero* who);
int spellValue(const hero* who,int spell,int value);
int arcaneDamage(const hero* who,int spell,int damage);
int duration(const hero* who,int rounds);
int summonCount(const hero* who,int spell,int& type);

// The caster pays for one cast, even when a spell affects several stacks.
// Commit the lesson after every target has received damage.
class Practice {
    combatManager& m_battle;
    const hero* m_who;
    int m_spell, m_mastery;
    unsigned m_targets;
    Practice* m_previous;
    Practice(const Practice& other);
    Practice& operator=(const Practice& other);
public:
    Practice(combatManager& battle,const hero* who,int spell,int mastery);
    ~Practice();
    static void strike(const army* target,int spell,int damage);
};
}
#endif
