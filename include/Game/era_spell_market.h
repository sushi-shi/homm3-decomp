#ifndef HOMM3_ERA_SPELL_MARKET_H
#define HOMM3_ERA_SPELL_MARKET_H

class hero;
class NewmapCell;

// The Spell Market (AbyssPlace of kind SpellMarket), RMG_CustomizeObjectProperties.era. It has two
// spells of the fourth level, new ones each week. A hero can buy one of them for 2000 gold.
// No map of the release has one.
namespace Era {
// Two spells for the place with this number, and nobody has been there.
void stockMarket(const NewmapCell* cell);
// The spell on one of the two shelves, or eSpellNone.
int marketSpell(const NewmapCell* cell, int shelf);
const char* marketName(const NewmapCell* cell);
const char* marketHint(const NewmapCell* cell);
bool visitedMarket(const NewmapCell* cell, const hero* who);
}
#endif
