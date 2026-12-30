#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "text.h"
#include "kb.h"
#include "cmbtmgr.h"
#include "winmgr.h"
#include "combatwindow.h"
#include "townmgr.h"
#include "creaturetype.h"
#include "era.h"
#include "era_before_battle.h"
#include "module_memory.h"
#include "era_landmarks.h"
#include "era_troops.h"
#include <limits.h>
#include "era_language.h"
#include "misc.h"
#include "bridge.h"

#include <string.h>
#include <string>

// Two Commanders take creatures from the enemy before a battle. A Succubus of
// Inferno wins them over for good, an Astral Spirit of Conflux sends them home
// until the battle is over (npc.cpp, NPCAttack0 and NPCAttack).
namespace Era {

enum { Slots = armyGroup::ARMY_GROUP_SLOT_COUNT };

// A returning stack prefers its old slot. A new recruit merges with one
// existing stack before looking for an empty slot.
static bool receive(armyGroup& group, TCreatureType type, int count, int original)
{
    int slot = -1;
    for (int i = 0; i < Slots; ++i) {
        const bool same = group.armies[i] == type && group.numTroops[i] <= INT_MAX - count;
        if (!same && group.armies[i] != eCreatureNone)
            continue;
        if (i == original) {
            slot = i;
            break;
        }
        if (slot < 0 || (same && group.armies[slot] == eCreatureNone))
            slot = i;
    }
    if (slot < 0)
        return false;
    // Older saves can have a count left in an empty slot.
    if (group.armies[slot] == eCreatureNone)
        group.numTroops[slot] = 0;
    group.Add(type, count, slot);
    return true;
}

static std::string s_guestHeading;

std::string guestHeading()
{
    const std::string heading = s_guestHeading;
    s_guestHeading = "";
    return heading;
}

bool winOver(hero& who, armyGroup& from, const int* counts, const char* heading)
{
    int taken[Slots];
    int i;
    for (i = 0; i < Slots; ++i)
        taken[i] = counts[i];
    if (gpGame->IsLocalHuman(who.playerOwner)) {
        armyGroup guests;
        guests.Initialize();
        for (i = 0; i < Slots; ++i)
            if (taken[i])
                guests.Add(from.armies[i], taken[i], i);
        // The window lets the player take a part and change the places.
        s_guestHeading = heading;
        do_monster_join_dialog(&who, guests, true);
        s_guestHeading = "";
        for (int j = 0; j < Slots; ++j) {
            int back = guests.numTroops[j];
            for (i = 0; i < Slots && back > 0; ++i)
                if (taken[i] && from.armies[i] == guests.armies[j]) {
                    const int count = min(back, taken[i]);
                    taken[i] -= count;
                    back -= count;
                }
        }
    } else {
        // Check every incoming stack before touching either army.
        armyGroup next = who.heroArmy;
        for (i = 0; i < Slots; ++i)
            if (taken[i] && !receive(next, from.armies[i], taken[i], -1))
                return false;
        who.heroArmy = next;
        Troops::settle(who.heroArmy);
    }
    for (i = 0; i < Slots; ++i)
        if (taken[i]) {
            from.numTroops[i] -= taken[i];
            if (!from.numTroops[i])
                from.Dismiss(i);
        }
    Troops::settle(from);
    return true;
}
}
