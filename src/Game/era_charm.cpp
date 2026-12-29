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
#include "era_commanders.h"
#include "era_commander_window.h"
#include "era_before_battle.h"
#include "module_memory.h"
#include "era_landmarks.h"
#include "era_ranks.h"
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

static std::string s_guestTitle;

std::string guestTitle()
{
    std::string title = s_guestTitle;
    s_guestTitle = "";
    return title;
}

static bool sameArmy(const armyGroup& group, const Gift* slots)
{
    for (int i = 0; i < Slots; ++i)
        if (group.armies[i] != slots[i].unit ||
            (slots[i].unit >= 0 && group.numTroops[i] != slots[i].count))
            return false;
    return true;
}

bool BattlePreparation::transfer(const Listener& listener, const BattlePrepare& e, const BattlePrepareResult& r,
                                 hero& actor, hero* rival, armyGroup& own, armyGroup& enemy, bool reserve)
{
    bool any = false, stays = false;
    int taken[Slots];
    int i;
    for (i = 0; i < Slots; ++i) {
        taken[i] = r.take[i];
        if (taken[i] > e.enemy[i].count)
            return false;
        any = any || taken[i] > 0;
        stays = stays || taken[i] < e.enemy[i].count;
    }
    if (!any)
        return !r.prompt[0];
    if (!stays || !sameArmy(own, e.army) || !sameArmy(enemy, e.enemy))
        return false;
    if (reserve) {
        if (!rival || !e.localAttacker || rival == &actor)
            return false;
        Reserve& away = m_reserve[1 - e.side];
        if (away.id != -1 && (away.id != rival->id || away.owner != rival->playerOwner))
            return false;
        for (i = 0; i < Slots; ++i)
            if (taken[i] && away.count[i] &&
                (away.type[i] != e.enemy[i].unit || away.count[i] > INT_MAX - taken[i]))
                return false;
        away.id = rival->id;
        away.owner = rival->playerOwner;
        for (i = 0; i < Slots; ++i)
            if (taken[i]) {
                away.type[i] = e.enemy[i].unit;
                away.count[i] += taken[i];
            }
    } else {
        // Extended bug fixes (0x75A615) protect other players' garrisons.
        if (e.defendingPlayer >= 0 || e.defender >= 0 || (e.localAttacker && &own != &actor.heroArmy))
            return false;
        if (e.localAttacker) {
            armyGroup guests;
            guests.Initialize();
            for (i = 0; i < Slots; ++i)
                if (taken[i])
                    guests.Add(TCreatureType(e.enemy[i].unit), taken[i], i);
            // The creatures window permits partial acceptance and slot changes.
            const MemoryActor before = MemoryActor::forHero(actor.id, actor.playerOwner);
            // Native dialogs use the Commander message as their default title.
            s_guestTitle = r.prompt[0] ? std::string(r.prompt) : CommanderTexts::notice(CommanderTexts::WonOver);
            do_monster_join_dialog(&actor, guests, true);
            s_guestTitle = "";
            if (!activeListener(listener) || !before.current() || s_current != this ||
                gpGame->GetHero(THeroID(e.id)) != &actor || !sameArmy(enemy, e.enemy))
                return false;
            for (int j = 0; j < Slots; ++j) {
                int back = guests.numTroops[j];
                for (i = 0; i < Slots && back > 0; ++i)
                    if (taken[i] && e.enemy[i].unit == guests.armies[j]) {
                        const int count = min(back, taken[i]);
                        taken[i] -= count;
                        back -= count;
                    }
            }
        } else {
            // Validate every incoming stack before touching either army.
            armyGroup next = own;
            for (i = 0; i < Slots; ++i)
                if (taken[i] && !receive(next, TCreatureType(e.enemy[i].unit), taken[i], -1))
                    return false;
            own = next;
            Troops::settle(own);
        }
    }
    for (i = 0; i < Slots; ++i)
        if (taken[i]) {
            enemy.numTroops[i] -= taken[i];
            if (!enemy.numTroops[i])
                enemy.Dismiss(i);
        }
    Troops::settle(enemy);
    return true;
}

// "wog native dialogs.era" (0x1001B6B0). It leaves out WoG's messages before and
// after the battle (0x76D03B, 0x76D2CD, 0x76C695).
void tellAbsent(combatManager& battle)
{
    if (!BattlePreparation::s_current)
        return;
    for (int side = 0; side < 2; ++side) {
        const BattlePreparation::Reserve& taken = BattlePreparation::s_current->m_reserve[side];
        std::string text;
        for (int i = 0; i < Slots; ++i) {
            if (!taken.count[i])
                continue;
            const TCreatureType type = TCreatureType(taken.type[i]);
            const char* name = GetArmyName(type, taken.count[i]);
            text += format_string("%s%d %s", text.empty() ? "" : ", ", taken.count[i], name);
        }
        if (text.empty())
            continue;
        text += ".";
        const char* heading = side ? "wnd.combat.army_decreased_attacker" : "wnd.combat.army_decreased_defender";
        battle.mainWindow->combat_message(modText(heading), true, false);
        battle.mainWindow->combat_message(text.c_str(), true, false);
    }
}

void welcomeBack(int winner)
{
    if (!BattlePreparation::s_current)
        return;
    for (int side = 0; side < 2; ++side) {
        BattlePreparation::Reserve& held = BattlePreparation::s_current->m_reserve[side];
        const BattlePreparation::Reserve taken = held;
        memset(&held, 0, sizeof held);
        held.id = -1;
        if (side != winner || taken.id < 0)
            continue;
        hero* who = gpGame->GetHero(THeroID(taken.id));
        if (!who || who->id != taken.id || who->playerOwner != taken.owner)
            continue;
        for (int i = 0; i < Slots; ++i) {
            const int count = taken.count[i];
            const TCreatureType type = TCreatureType(taken.type[i]);
            if (!count || receive(who->heroArmy, type, count, i))
                continue;
            if (who->heroArmy.IsMember(type)) {
                // All seven slots are occupied and even adding to an existing
                // stack would overflow. Fill any spare capacity without wrapping.
                int left = count;
                for (int j = 0; j < Slots && left; ++j)
                    if (who->heroArmy.armies[j] == type) {
                        const int add = min(left, INT_MAX - who->heroArmy.numTroops[j]);
                        who->heroArmy.numTroops[j] += add;
                        left -= add;
                    }
                if (left)
                    report("Returning troops exceed the army's storage capacity");
            } else
                joinArmy(who, type, count, gpGame->IsLocalHuman(who->playerOwner));
        }
        Troops::settle(who->heroArmy);
    }
}

}
