#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "creaturetype.h"
#include "era_changes.h"
#include "era_world_impl.h"
#include "era_creatures.h"
#include "era_ranks.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <string.h>

namespace Era {

static bool hasWallet(int player)
{
    return gpGame && unsigned(player) < kNumPlayers && !gpGame->playerDead[player];
}

static int balance(int player, int index)
{
    return index == NUM_RESOURCES ? read(Mithril, player) : gpGame->player[player].resources[index];
}

bool snapshotWallet(Wallet& out, int player)
{
    if (!hasWallet(player))
        return false;
    out.player = player;
    for (int i = 0; i <= NUM_RESOURCES; ++i)
        out.resources[i] = balance(player, i);
    return true;
}

bool canAdjust(const Wallet& previous, const ResourceDelta& payment)
{
    if (!hasWallet(previous.player))
        return false;
    for (int i = 0; i <= NUM_RESOURCES; ++i) {
        const int change = payment.change[i];
        if (!change)
            continue;
        const int before = previous.resources[i];
        if (before != balance(previous.player, i))
            return false;
        // Earning resources may pay down an existing debt. A payment
        // cannot create debt, even when the recipient can afford its part.
        const __int64 after = __int64(before) + change;
        if ((change < 0 && after < 0) || after > INT_MAX)
            return false;
    }
    return true;
}

void applyChange(const Wallet& previous, const ResourceDelta& payment)
{
    for (int i = 0; i < NUM_RESOURCES; ++i)
        if (payment.change[i])
            gpGame->player[previous.player].resources[i] = previous.resources[i] + payment.change[i];
    if (payment.change[NUM_RESOURCES])
        store(Mithril, previous.player, previous.resources[NUM_RESOURCES] + payment.change[NUM_RESOURCES]);
}

bool canTransfer(const Wallet& sender, const Wallet& receiver, const int* amount,
                 ResourceDelta& debit, ResourceDelta& credit)
{
    if (sender.player == receiver.player)
        return false;
    for (int i = 0; i <= NUM_RESOURCES; ++i) {
        if (amount[i] < 0)
            return false;
        debit.change[i] = -amount[i];
        credit.change[i] = amount[i];
    }
    return canAdjust(sender, debit) && canAdjust(receiver, credit);
}

// Only the extension resource has a separate saved row. Check this
// after checking both balances, so the addition is representable.
int walletRows(const Wallet& previous, const ResourceDelta& payment)
{
    const int value = previous.resources[NUM_RESOURCES];
    return int(value + payment.change[NUM_RESOURCES] != 0) - int(value != 0);
}

bool snapshotArmy(TroopSlot* slots, const hero& actor)
{
    return snapshotArmy(slots, actor.heroArmy);
}

bool hasTroopChange(const TroopChange& edit)
{
    return edit.count || edit.replace || edit.unit || edit.upgrade || edit.train || edit.experience;
}

static bool sameSlot(const TroopSlot& before, const TroopSlot& now)
{
    return before.role == now.role && before.army == now.army && before.slot == now.slot &&
        before.owner == now.owner && before.generation == now.generation &&
        before.unit == now.unit && before.count == now.count && before.living == now.living &&
        before.level == now.level && before.faction == now.faction &&
        before.experience == now.experience && before.banner == now.banner && before.banners == now.banners;
}

bool matchesArmy(const TroopSlot* slots, const armyGroup& group)
{
    TroopSlot current[armyGroup::ARMY_GROUP_SLOT_COUNT];
    if (!snapshotArmy(current, group))
        return false;
    for (int i=0; i<armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (!sameSlot(slots[i], current[i]))
            return false;
    return true;
}

static bool replacement(const hero& actor, const TroopSlot& from, const TroopChange& edit)
{
    if (!ordinaryUnit(from.unit) || !ordinaryUnit(edit.unit) || edit.unit == from.unit)
        return false;
    if (!edit.upgrade)
        return true;
    const TCreatureType old = TCreatureType(from.unit);
    if (edit.unit == UpgradedCreatureType(old) || edit.unit == gpGame->get_upgraded_creature_type(old))
        return true;
    // A Peasant can train as the first-tier upgrade of its hero's faction.
    return old == eCreaturePeasant && unsigned(actor.hero_class)<kNumHeroClasses &&
        edit.unit == gDwellingType[int(actor.hero_class)/2][kNumCreatureTypesPerTown];
}

static const hero* troopOwner(int heroId, int player)
{
    if (unsigned(heroId) >= kNumHeroes || !hasWallet(player))
        return NULL;
    const hero* actor = gpGame->GetHero(THeroID(heroId));
    return actor && actor->id == heroId && actor->playerOwner == player ? actor : NULL;
}

static bool canResize(const TroopSlot& current, int delta)
{
    const __int64 after = __int64(current.count) + delta;
    return current.count > 0 && after > 0 && after <= INT_MAX;
}

bool canAdjustArmy(int heroId, int player, const TroopSlot* slots, const TroopChange* edits)
{
    const hero* actor = troopOwner(heroId, player);
    if (!actor)
        return false;
    TroopSlot current[armyGroup::ARMY_GROUP_SLOT_COUNT];
    bool checked = false;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const TroopChange& edit = edits[i];
        if (!hasTroopChange(edit))
            continue;
        if (!checked) {
            if (!snapshotArmy(current, *actor))
                return false;
            checked = true;
        }
        const TroopSlot& old = slots[i];
        if (old.count <= 0 || !old.generation || !sameSlot(old, current[i]))
            return false;
        if (edit.replace) {
            if (edit.count || edit.train || edit.experience || !replacement(*actor, old, edit))
                return false;
        } else if (edit.unit || edit.upgrade) {
            return false;
        } else if (edit.train) {
            int cap;
            training(actor->heroArmy, i, cap);
            if (edit.count || !cap || unsigned(edit.experience) > unsigned(cap))
                return false;
        } else if (edit.experience || !canResize(old, edit.count)) {
            return false;
        }
    }
    return true;
}

void PendingArmy::clear()
{
    m_army = -1;
    memset(m_orders, 0, sizeof(m_orders));
}

void PendingArmy::plan(int slot, Edit edit, int unit, int count, int experience)
{
    const Order order = {edit, unit, count, experience};
    m_orders[slot] = order;
}

bool PendingArmy::prepare(int heroId, int player, const TroopSlot* slots, const TroopChange* edits)
{
    clear();
    if (!canAdjustArmy(heroId, player, slots, edits))
        return false;
    for (int i=0; i<7; ++i) {
        const TroopChange& edit = edits[i];
        if (!hasTroopChange(edit))
            continue;
        const Edit kind = edit.train ? Train : edit.upgrade ? Upgrade : edit.replace ? Replace : Resize;
        plan(i, kind, edit.replace ? edit.unit : slots[i].unit, slots[i].count + edit.count, edit.experience);
    }
    m_army = World::armyOf(World::HeldByHero, heroId);
    return true;
}

// A visit may consume a stack and fill its slot with fresh recruits in
// one exchange. A scripted retraining instead carries all XP and banners.
bool PendingArmy::prepare(int heroId, int player, const TroopSlot* slots,
                          const VisitStack* edits, bool acceptedHazard)
{
    clear();
    const hero* actor = troopOwner(heroId, player);
    if (!actor)
        return false;
    int first = 0;
    while (first<7 && edits[first].kind == VisitUnitUnchanged)
        ++first;
    if (first == 7)
        return true;
    // Hazard losses must stand alone. Neither a sale nor a replacement
    // can use the permission to take casualties from a banner stack.
    const bool losses = edits[first].kind == VisitUnitCasualties;
    if (losses && !acceptedHazard)
        return false;
    TroopSlot live[7];
    if (!snapshotArmy(live, *actor))
        return false;
    int total = 0;
    for (int i=0; i<7; ++i) {
        const VisitStack& order = edits[i];
        const TroopSlot& old = slots[i];
        if (live[i].count)
            ++total;
        if (order.kind == VisitUnitUnchanged)
            continue;
        if (losses != (order.kind == VisitUnitCasualties) || !old.generation || !sameSlot(old, live[i]))
            return false;
        int unit = order.unit, count = order.count;
        Edit edit = Fresh;
        switch (order.kind) {
        case VisitUnitAdjust:
            if (!canResize(old, count))
                return false;
            unit = old.unit;
            count += old.count;
            edit = Resize;
            break;
        case VisitUnitRecruit:
            if (old.count || count < 1 || !unitAvailable(unit))
                return false;
            ++total;
            break;
        case VisitUnitConvert:
            if (!old.count || old.banners || !unitAvailable(unit) || count < 0)
                return false;
            if (!count)
                count = old.count;
            break;
        case VisitUnitRetrain:
            if (!old.count || count < 1 || !unitAvailable(unit))
                return false;
            edit = Replace;
            break;
        case VisitUnitCasualties:
            if (unit != old.unit || count <= 0 || count > old.count)
                return false;
            count = old.count - count;
            if (count)
                edit = Resize;
            else {
                unit = eCreatureNone;
                --total;
            }
            break;
        case VisitUnitDismiss:
            if (!old.count || old.banners)
                return false;
            unit = eCreatureNone;
            count = 0;
            --total;
            break;
        default:
            return false;
        }
        plan(i, edit, unit, count);
    }
    if (total <= 0)
        return false;
    m_army = World::armyOf(World::HeldByHero, heroId);
    return true;
}

bool PendingArmy::resize(armyGroup& group, const TroopSlot* slots, const int* deltas)
{
    clear();
    const int army = World::armyNumber(group);
    if (army < 0 || !matchesArmy(slots, group))
        return false;
    for (int i=0; i<7; ++i) {
        if (!deltas[i])
            continue;
        if (!canResize(slots[i], deltas[i]))
            return false;
        plan(i, Resize, slots[i].unit, slots[i].count + deltas[i]);
    }
    m_army = army;
    return true;
}

void PendingArmy::apply()
{
    armyGroup* group = m_army < 0 ? NULL : World::findArmy(m_army);
    m_army = -1;
    for (int i=0; group && i<7; ++i) {
        const Order& order = m_orders[i];
        switch (order.edit) {
        case Keep:
            break;
        case Replace:
            Troops::become(*group, i, order.unit, order.count);
            break;
        case Upgrade:
            Troops::train(*group, i, order.unit);
            group->armies[i] = TCreatureType(order.unit);
            break;
        case Train:
            setTraining(*group, i, order.experience);
            break;
        case Fresh:
            Troops::leave(*group, i);
            // Fall through.
        default:
            Troops::put(*group, i, order.unit, order.count);
            break;
        }
    }
}

} // namespace Era
