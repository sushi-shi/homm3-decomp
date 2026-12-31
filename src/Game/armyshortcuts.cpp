#include "text.h"
#include "includes.h"

#include "armyshortcuts.h"

#include "armygrp.h"
#include "creaturetype.h"
#include "era.h"
#include "era_emissary.h"
#include "hdoptions.h"
#include "inputmgr.h"
#include "kb.h"
#include "message.h"
#include "misc.h"
#include "textresource.h"
#include "winmgr.h"

enum {
    SHORTCUT_SPLIT_EVENLY = MESSAGE_MODIFIER_SHIFT,
    SHORTCUT_SPLIT_ONE = MESSAGE_MODIFIER_CONTROL,
    SHORTCUT_SPLIT_ONE_TO_ALL = MESSAGE_MODIFIER_CONTROL | MESSAGE_MODIFIER_SHIFT,
    SHORTCUT_COMBINE = MESSAGE_MODIFIER_ALT,
    SHORTCUT_DISMISS = MESSAGE_MODIFIER_ALT | MESSAGE_MODIFIER_SHIFT,
    SHORTCUT_MOVE = MESSAGE_MODIFIER_CONTROL | MESSAGE_MODIFIER_ALT,
    SHORTCUT_MOVE_ALL_BUT_ONE =
        MESSAGE_MODIFIER_CONTROL | MESSAGE_MODIFIER_ALT | MESSAGE_MODIFIER_SHIFT
};

armyGroup::EStackLanding GetArmyShortcutLanding()
{
    return gHDOptions.quickArmyManagementMode == QUICK_ARMY_SAME_SLOT
        ? armyGroup::LAND_IN_SAME_SLOT : armyGroup::LAND_ON_SAME_CREATURE;
}

// Ctrl on a single creature puts it back on a larger stack of its kind;
// on a larger stack it splits one off.
static void SplitOrRejoinOne(armyGroup& army, i32 slot)
{
    if (army.numTroops[slot] != 1) {
        army.SplitOffOne(slot);
        return;
    }
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (i != slot && army.armies[i] == army.armies[slot]
            && army.numTroops[i] > 1) {
            army.Combine(slot, army, i, false);
            return;
        }
    }
}

// A garrison without a hero may be left empty.
static void DismissStack(armyGroup& army, i32 slot, bool keepLast)
{
    if (keepLast && army.GetNumArmies() < 2)
        return;
    NormalDialog((*GameText)[GENERAL_TEXT_DISMISS_ARMY_PROMPT],
                 NORMAL_DIALOG_YESNO);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
        Era::dismissTroops(army, slot);
}

bool ArmyShortcutClick(i32 qualifier, armyGroup* army, i32 slot,
                       armyGroup* other, bool heroArmy, i32 keepSlot)
{
    if (!gHDOptions.active || !army)
        return false;
    const armyGroup::EStackLanding landing = GetArmyShortcutLanding();
    // A hero keeps the last stack, or one of its creatures, unless a rule
    // lets heroes go without troops.
    const bool keepLast = heroArmy && !Era::mayGiveAll();

    // On the portrait only the whole-army move.
    if (slot < 0) {
        if (qualifier != SHORTCUT_MOVE || !other)
            return false;
        army->MoveArmy(*other, landing, keepLast, keepSlot);
        return true;
    }

    const bool empty = army->armies[slot] == eCreatureNone;
    switch (qualifier) {
    case SHORTCUT_SPLIT_EVENLY:
        if (empty)
            return false;
        if (landing == armyGroup::LAND_IN_SAME_SLOT)
            army->SplitInHalf(slot);
        else
            army->SplitEvenly(slot);
        return true;
    case SHORTCUT_SPLIT_ONE:
        if (empty)
            return false;
        SplitOrRejoinOne(*army, slot);
        return true;
    case SHORTCUT_SPLIT_ONE_TO_ALL:
        while (army->SplitOffOne(slot)) {
        }
        return true;
    case SHORTCUT_COMBINE:
        if (empty)
            return false;
        army->Combine(slot);
        return true;
    case SHORTCUT_DISMISS:
        if (empty)
            return false;
        DismissStack(*army, slot, keepLast);
        return true;
    case SHORTCUT_MOVE:
        if (!other)
            return false;
        army->MoveStack(slot, *other, landing, keepLast);
        return true;
    case SHORTCUT_MOVE_ALL_BUT_ONE:
        if (!other)
            return false;
        army->MoveArmy(*other, landing, heroArmy, slot);
        return true;
    }
    return false;
}
