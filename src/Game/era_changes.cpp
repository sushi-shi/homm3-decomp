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
#include "era_mithril.h"
#include "herospec.h"
#include "artifact.h"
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

// Ponds, the interest of the treasury, weekly crystals and the events of the
// map are windfalls. Gold includes the usual handicap.
void dailyIncome(int player, int* amount)
{
    int i;
    for (i = 0; i <= NUM_RESOURCES; ++i)
        amount[i] = 0;
    amount[GOLD] = gpGame->ComputeDailyGold(player, true);
    for (i = 0; i < gpGame->minePool.size(); ++i) {
        const mine& site = gpGame->minePool[i];
        if (site.playerOwner == player && unsigned(site.type) < GOLD)
            amount[site.type] += mineYield(i, site.type, site.type == WOOD || site.type == ORE ? 2 : 1);
    }
    for (i = 0; i < gpGame->townPool.size(); ++i) {
        const town& city = gpGame->townPool[i];
        if (city.playerOwner == player && city.HasBuilding(MARKETPLACE_SILO_ID, false)) {
            const int* income = city.get_silo_income();
            for (int j = 0; j < GOLD; ++j)
                amount[j] += income[j];
        }
    }
    for (i = 0; i < kNumHeroes; ++i) {
        const THeroSpecificAbility& trait = akHeroSpecificAbilities[i];
        if (gpGame->GetHero(THeroID(i))->playerOwner == player &&
            trait.m_type == eHeroAbilityResource && unsigned(trait.m_subject) < GOLD)
            ++amount[trait.m_subject];
    }
    const playerData& p = gpGame->player[player];
    const int cornucopia = p.NumOfGivenArtifact(eArtifactCornucopia) * 5;
    amount[SULFUR] += p.NumOfGivenArtifact(eArtifactEversmokingRingOfSulfur) + cornucopia;
    amount[MERCURY] += p.NumOfGivenArtifact(eArtifactEverpouringVialOfMercury) + cornucopia;
    amount[GEMS] += p.NumOfGivenArtifact(eArtifactRingOfInfiniteGems) + cornucopia;
    amount[CRYSTAL] += p.NumOfGivenArtifact(eArtifactEverflowingCrystalCloak) + cornucopia;
    amount[WOOD] += p.NumOfGivenArtifact(eArtifactInexhaustableCartOfLumber);
    amount[ORE] += p.NumOfGivenArtifact(eArtifactInexhaustableCartOfOre);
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

// A read never repairs or creates a saved number. Armies that nobody holds
// have no owner and no generation, even when they match a hero exactly.
bool snapshotArmy(TroopSlot* slots, const armyGroup& group)
{
    const int first = Troops::place(group, 0);
    const int id = first < 0 ? -1 : World::holderIndex(first >> 3);
    int owner = -1;
    if (first >= 0) {
        switch (World::holderOf(first >> 3)) {
        case World::HeldByHero: owner = gpGame->heroPool[id].playerOwner; break;
        case World::HeldByTown: owner = gpGame->townPool[id].playerOwner; break;
        case World::HeldByGarrison: owner = gpGame->garrisonPool[id].playerOwner; break;
        case World::HeldByMine: owner = gpGame->minePool[id].playerOwner; break;
        default: break;
        }
    }
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        TroopSlot& view = slots[i];
        view.owner = owner;
        view.generation = Troops::occupant(first < 0 ? -1 : first + i);
        view.unit = -1;
        view.count = 0;
        view.burdened = false;
        view.values.clear();
        if (group.armies[i] < 0 || group.numTroops[i] <= 0)
            continue;
        if (!unitAvailable(group.armies[i]))
            return false;
        view.unit = group.armies[i];
        view.count = group.numTroops[i];
        view.burdened = Troops::burdened(group, i);
        view.values = Troops::look(group, i).values;
    }
    return true;
}

bool TroopSlot::plain() const
{
    for (size_t i = 0; i < values.size(); ++i)
        if (values[i])
            return false;
    return true;
}

static bool sameSlot(const TroopSlot& before, const TroopSlot& now)
{
    return before.owner == now.owner && before.generation == now.generation &&
        before.unit == now.unit && before.count == now.count && before.values == now.values;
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

void PendingArmy::clear()
{
    m_army = -1;
    memset(m_orders, 0, sizeof(m_orders));
}

void PendingArmy::plan(int slot, Edit edit, int unit, int count)
{
    const Order order = {edit, unit, count};
    m_orders[slot] = order;
}

// A visit may consume a stack and fill its slot with fresh recruits in
// one exchange.
bool PendingArmy::prepare(int heroId, int player, const TroopSlot* slots, const VisitStack* edits)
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
        if (!old.generation || !sameSlot(old, live[i]))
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
            if (!old.count || old.burdened || !unitAvailable(unit) || count < 0)
                return false;
            if (!count)
                count = old.count;
            break;
        case VisitUnitDismiss:
            if (!old.count || old.burdened)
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

void PendingArmy::apply()
{
    armyGroup* group = m_army < 0 ? NULL : World::findArmy(m_army);
    m_army = -1;
    for (int i=0; group && i<7; ++i) {
        const Order& order = m_orders[i];
        if (order.edit == Keep)
            continue;
        if (order.edit == Fresh)
            Troops::leave(*group, i);
        Troops::put(*group, i, order.unit, order.count);
    }
}

} // namespace Era
