#ifndef HOMM3_ERA_SPELL_HINTS_H
#define HOMM3_ERA_SPELL_HINTS_H

#include <string>

class army;
class combatManager;
class hero;

namespace Era {
// The line under the battlefield while a target for a spell is chosen, with the damage or
// the health it brings. False if the game has to write its own line.
bool spellHint(combatManager& battle, int spell, int hex, bool first, bool originPicked);
// Sacrifice describes either the missing forces or a live donor for the selected hex.
bool sacrificeHint(combatManager& battle, int hex, bool first, char* text);
// The same for the spell of a Faerie Dragon or a commander on this target.
bool creatureSpellHint(const combatManager& battle, const army& target, char* text);
// The number of creatures an Archangel or a Pit Lord raises.
bool revivalHint(const army& actor, int hex, char* text);
// Adds the strength of the hero's spell to its description in the book.
bool bookNote(const hero& who, int spell, int mastery, std::string& text);
}
#endif
