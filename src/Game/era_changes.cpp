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

// Wood, mercury, ore, sulfur, crystal or gems.
static bool material(int resource) { return unsigned(resource) < GOLD; }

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
        if (site.playerOwner == player && material(site.type))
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
            trait.m_type == eHeroAbilityResource && material(trait.m_subject))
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

// A read never repairs or creates a saved number. Armies that nobody holds
// have no owner and no generation, even when they match a hero exactly.
bool snapshotArmy(TroopSlot* slots, const armyGroup& group)
{
    const int first = Troops::place(group, 0);
    const int id = first < 0 ? -1 : World::holderIndex(first >> World::SlotBits);
    int owner = NO_PLAYER;
    if (first >= 0) {
        switch (World::holderOf(first >> World::SlotBits)) {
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
        view.unit = eCreatureNone;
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

} // namespace Era
