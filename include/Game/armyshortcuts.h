#ifndef HOMM3_ARMYSHORTCUTS_H
#define HOMM3_ARMYSHORTCUTS_H

#include <string>

#include "armygrp.h"

// Quick army management of the HD edition: a left click with modifier
// keys on an army slot acts at once, without the split window or a
// second click. The keys must be exactly these (message::qualifier), so
// another modifier or the right button leaves the click to the window.
//
//   Shift           even out the stacks of this creature; when they are
//                   even, give it one more stack (UI.QuickArmyManagement-
//                   Mode 1: split the stack in half)
//   Ctrl            one creature into the first empty slot; a single
//                   creature joins a larger stack of its kind instead
//   Ctrl+Shift      one creature into every empty slot
//   Alt             every stack of this creature joins this one
//   Alt+Shift       dismiss the stack, after the game's question
//   Ctrl+Alt        the stack to the other army; on the portrait, the
//                   whole army, strongest stacks first
//   Ctrl+Alt+Shift  the whole army to the other army, except one
//                   creature of this stack
//
// A hero's army never loses its last creature this way; a town garrison
// without a hero may be emptied. UI.QuickArmyManagementMode 1 also
// sends a moved stack to the same slot first instead of onto a stack of
// its kind (armyGroup::EStackLanding).
//
// The town, garrison, hero, trade and adventure map windows call
// ArmyShortcutClick for a left click on one of their army slots before
// their own handling, and use ArmyShortcutHint for the status line.

// Do the shortcut for a click on slot (0..6, or -1 for the army's
// portrait) of army. other is the army across the window, NULL when
// there is none. heroArmy: the army is a hero's. keepSlot: for a
// portrait move of a hero's army, the slot whose stack keeps one
// creature (-1: the weakest). Returns whether the click was taken; the
// window then clears its selection and redraws the armies. Without the
// HD data folder nothing is taken.
bool ArmyShortcutClick(int qualifier, armyGroup* army, int slot,
                       armyGroup* other, bool heroArmy, int keepSlot);

// The status line text for those keys over that slot, empty when they
// do nothing there.
std::string ArmyShortcutHint(int qualifier, const armyGroup* army, int slot,
                             const armyGroup* other);

// Shift, Ctrl or Alt: a window that shows the hint redraws it when one
// of these keys goes down or up.
bool IsArmyShortcutKey(int keyCode);

// Where a stack sent to another army lands, by UI.QuickArmyManagementMode.
armyGroup::EStackLanding GetArmyShortcutLanding();

#endif
