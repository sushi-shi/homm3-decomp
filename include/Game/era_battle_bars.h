#ifndef HOMM3_ERA_BATTLE_BARS_H
#define HOMM3_ERA_BATTLE_BARS_H

#include "spell_type.h"

class combatManager;
struct message;

namespace Era {
// The bars beside the battle, on a screen with room for them (roomForPanels):
// the spells at the left, and the turns at the right unless the HD edition
// shows them in its queue under the battlefield. All coordinates here are
// relative to the battle window.
int queueCellAt(int x, int y);
// Move the hero and creature windows out of the way of the bars.
void battleInfoPositions(int& left, int& right);
void openBattleBars(combatManager& battle);
// After an action: the turns, also those in the HD edition's queue.
void refreshBattleBars(combatManager& battle);
void closeBattleBars();
// The message has screen coordinates.
bool battleBarInput(combatManager& battle, const message& msg);
void pointAtBar(combatManager& battle, int x, int y);
void markQueueStack(combatManager& battle, int hex, SpellID spell = eSpellNone);
}
#endif
