#ifndef HOMM3_ERA_ARCANA_H
#define HOMM3_ERA_ARCANA_H
class army;
class hero;
class combatManager;
namespace Era {
void castField();
void castOver();
// The spell table while a hero casts, see SpellNumber in era/schema.py.
void castBegin(combatManager& battle,int spell);
void castEnd();
// What the spell table says at a rank. In a battle the skill of the hero whose
// troops act counts, also for the computer and the lines of help.
int spellEffect(int spell,int rank);
bool spellPermitted(const hero* caster,int spell);
bool recast(const hero* caster,int spell);
}
#endif
