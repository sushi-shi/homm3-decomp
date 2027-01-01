#ifndef HOMM3_ERA_BATTLE_BARS_H
#define HOMM3_ERA_BATTLE_BARS_H

#include "spell_type.h"

class combatManager;
struct message;

namespace Era {
// The bar coordinates are relative to the field, as are the mouse messages.
int queueCellAt(int x, int y);
void battleInfoPositions(int& left, int& right);
void openBattleBars(combatManager& battle);
void refreshBattleBars(combatManager& battle);
void closeBattleBars();
void remapBattleBars(int oldGreenBits);
bool battleBarInput(combatManager& battle, const message& msg);
void pointAtBar(combatManager& battle, int x, int y);
void markQueueStack(combatManager& battle, int hex, SpellID spell = eSpellNone);
}
#endif
