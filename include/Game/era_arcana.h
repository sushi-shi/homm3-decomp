#ifndef HOMM3_ERA_ARCANA_H
#define HOMM3_ERA_ARCANA_H
class army;
class hero;
class combatManager;
namespace Era {
struct Adventurer;
struct CastOrder;
// Use side -1 for a hero on the adventure map.
void snapshotCastingHero(const hero& who,int side,Adventurer& leader,CastOrder& order);
// The table of the spells, once the scripts have written theirs.
void keepSpells();
void clearCasts();
void castField(combatManager& battle);
void castVisible(combatManager& battle);
void castRound(combatManager& battle);
void castTurn(combatManager& battle);
void castOver(combatManager& battle);
void battlemageCast(combatManager& battle,int side);
void recallMagic(combatManager& battle,bool afterTactics=false);
void rememberMagic(hero* const* sides);
// The spell book shows the costs and the damage of its hero.
void bookOpened(const hero& who,bool battle,int terrain);
// Outside combat the adventure map and the hero screen restore spell costs.
void bookClosed();
// Ordinary elemental cost after closing the adventure book, before WoG 74.
int summonPrice(const hero& who,int spell,int terrain);
// The descriptions without the numbers of a hero.
void plainSpells(bool town);
// On stack orders the Ballista morale roll comes between these two draws.
void stackWeek(const combatManager& battle);
void stackLesson(const combatManager& battle);
void castBegin(combatManager& battle,int spell,int hex);
void castEnd(combatManager& battle);
// The picture of a spell effect during this cast.
const char* castSprite(const char* name);
bool castBoosted();
// The right button on the spell book, and the line below a target.
bool castSummary(combatManager& battle);
void castHint(combatManager& battle,int spell,const army* target,bool first,char* text);
void noteSpellChance(const combatManager& battle,int side,const army* target,int spell,int success);
bool openingSpell(int side,int spell);
void castStruck(const army* target,int spell);
void castArrow(const army* target);
bool spellPermitted(const hero* caster,int spell);
bool recast(const hero* caster,int spell);
bool spellStudy(hero* who);
}
#endif
