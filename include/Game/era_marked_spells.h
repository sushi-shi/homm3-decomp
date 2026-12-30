#ifndef HOMM3_ERA_MARKED_SPELLS_H
#define HOMM3_ERA_MARKED_SPELLS_H

#include "spell_type.h"

class combatManager;
class hero;
struct message;

namespace Era {
enum { SpellSlots = 10, SpellBarLeft = -63, SpellWidth = 60, SpellFirstY = 23, SpellStep = 60 };
int spellSlotAt(int x, int y);
int spellPanelSide(const combatManager& battle, int player);
SpellID markedSpell(int player, int slot);
void markSpell(int player, int slot, SpellID spell);
int spellChoices(const hero& who, SpellID (&spells)[kNumCombatSpells]);
SpellID spellOnKey(const combatManager& battle, int side, int key);
void markedSpellHint(combatManager& battle, int side, int slot);
bool canPayBattleSpell(const combatManager& battle, int side, SpellID spell);
bool markedSpellKey(combatManager& battle, int side, int key);
bool markedSpellClick(combatManager& battle, int side, int slot, const message& msg);
}
#endif
