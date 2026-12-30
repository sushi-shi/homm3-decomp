#ifndef HOMM3_ERA_ARCANA_H
#define HOMM3_ERA_ARCANA_H
class army;
class hero;
class combatManager;
namespace Era {
// The table of the spells, once the scripts have written theirs.
void keepSpells();
void castField();
void castOver();
void castTurn(combatManager& battle);
// The spell book shows the costs and the damage of its hero.
void bookOpened(const hero& who,int terrain);
// Outside combat the adventure map and the hero screen restore spell costs.
void bookClosed();
// Ordinary elemental cost after closing the adventure book, before WoG 74.
int summonPrice(const hero& who,int spell,int terrain);
// The descriptions without the numbers of a hero.
void plainSpells(bool town);
// The spell table while a hero casts, see SpellNumber in era/schema.py.
void castBegin(combatManager& battle,int spell);
void castEnd();
// The right button on the spell book, and the line below a target.
bool castSummary(combatManager& battle);
void castHint(combatManager& battle,int spell,const army* target,bool first,char* text);
void noteSpellChance(const combatManager& battle,int side,const army* target,int spell,int success);
bool spellPermitted(const hero* caster,int spell);
bool recast(const hero* caster,int spell);
}
#endif
