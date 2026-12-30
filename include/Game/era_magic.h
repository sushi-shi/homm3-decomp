#ifndef HOMM3_ERA_MAGIC_H
#define HOMM3_ERA_MAGIC_H

#include "spell_type.h"

class hero;
class combatManager;
class NewmapCell;
class army;
class armyGroup;

namespace Era {
// The spells of the map, those of a battle, and the effects that only
// creatures cause. Each spell of a hero is one of the first two.
inline bool adventureSpell(int id) { return unsigned(id) < kNumAdventureSpells; }
inline bool combatSpell(int id) { return id >= eSpellFirstCombatSpell && id < kNumSpells; }
inline bool creatureEffect(int id) { return id >= kNumSpells && id < kNumSpellsAndCreatureEffects; }
// All that can lie on a stack or strike it: the last two.
inline bool combatEffect(int id) { return id >= eSpellFirstCombatSpell && id < kNumSpellsAndCreatureEffects; }
// Summons an elemental of fire, earth, water or air.
inline bool summonsElemental(int id) { return id >= eSpellSummonFireElemental && id <= eSpellSummonAirElemental; }

// What a spell does to those it works on, TSpellTraits::m_karma.
enum Karma { HostileKarma = -1, HelpfulKarma = 1 };
// How a spell works beside its row in the table. A rule changes it on
// Configuring.
enum SpellRecipientNames { SpellRecipientAny, SpellRecipientLiving, SpellRecipientUndead, SpellRecipientNonliving };
enum SpellTrapNames { SpellTrapOrdinary, SpellTrapHidden, SpellTrapHostile };
struct SpellLimits {
    int ward;                   // a worn artifact that keeps it off, -1 for none
    int recipient, trap;
    bool creatureResistance;    // a target can resist the spell of a creature
    bool mixedSummons;          // of more than one kind on a side
    bool fullArmyWarning;
    bool renews;                // a second cast lengthens the first
    bool amountShown;           // the spell book tells how much it does
};
const SpellLimits& spellLimits(int spell);
// NULL outside of Configuring.
SpellLimits* changeLimits(int spell);
bool canLayTrap(int spell, bool enemyNative);
bool acceptsSpellTarget(int spell, unsigned attributes);
bool spellWard(int spell, const hero* defender);
bool reflectsSpell(const army* target, int spell, int side);
struct SpellQuote {
    int cost;
    bool available, affordable;
};
bool spellVisible(const hero& who, int spell, bool adventure);
SpellQuote spellQuote(const hero& who, int spell, const armyGroup* enemy, int terrain, bool adventure);
// What a right click on a scroll says, empty for the game's own text.
const char* scrollNote(int spell);
void writeScroll(int spell, const char* text);
// The names and texts of the spells up to `last` from a table with the columns
// of sptraits.txt: of Advanced Classes, or of the ERA scripts.
bool readSpells(const char* file, bool classes, int last);
bool readRumours(const char* file);
void keepSpellTable();
void restoreSpells();
// Without a live battle this computes the book or adventure-map value.
int elemental(const hero* who, int spell, int power, int level, int& creature,
              const combatManager* battle = NULL);
}
#endif
