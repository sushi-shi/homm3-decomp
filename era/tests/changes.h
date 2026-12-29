#include "era_changes.h"
#include "../bridge.h"

static void checkChanges()
{
    using namespace Era;
    const int player = 0;
    gpGame->playerDead[player] = 0;
    playerData& p = gpGame->player[player];
    Wallet before;
    ResourceDelta payment = {0};
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        p.resources[i] = 5 + i;
        payment.change[i] = -(5 + i);
    }
    store(Mithril, player, 7);
    payment.change[NUM_RESOURCES] = -8;
    check(!snapshotWallet(before, -1) && !snapshotWallet(before, kNumPlayers) &&
          snapshotWallet(before, player), "the host chooses a live payer");
    check(!canAdjust(before, payment) && p.resources[0] == 5 && read(Mithril, player) == 7,
          "one missing bar prevents the entire purchase");
    payment.change[NUM_RESOURCES] = -7;
    ++p.resources[0];
    check(!canAdjust(before, payment), "a touched balance changed behind the dialog");
    --p.resources[0];
    gpGame->playerDead[player] = 1;
    check(!canAdjust(before, payment), "an eliminated payer cannot commit");
    gpGame->playerDead[player] = 0;
    if (canAdjust(before, payment))
        applyChange(before, payment);
    check(p.resources[0] == 0 && p.resources[GOLD] == 0 && read(Mithril, player) == 0,
          "exact payment includes the eighth resource");
    ResourceDelta reward = {0};
    p.resources[ORE] = 123;
    p.resources[GOLD] = INT_MAX - 2;
    store(Mithril, player, -3);
    snapshotWallet(before, player);
    reward.change[GOLD] = 3;
    check(!canAdjust(before, reward), "a reward cannot wrap the payer's gold");
    reward.change[GOLD] = 2;
    reward.change[NUM_RESOURCES] = -1;
    check(!canAdjust(before, reward), "a purchase cannot deepen a debt");
    reward.change[NUM_RESOURCES] = 2;
    p.resources[ORE] = 124;
    if (canAdjust(before, reward))
        applyChange(before, reward);
    check(p.resources[ORE] == 124 && p.resources[GOLD] == INT_MAX && read(Mithril, player) == -1,
          "rewards reduce existing debt and leave unrelated stock alone");

    hero* who = gpGame->GetHero(THeroID(0));
    who->playerOwner = player;
    armyGroup& army = who->heroArmy;
    army.armies[0] = eCreaturePikeman;
    army.numTroops[0] = 4;
    army.armies[1] = eCreatureHalberdier;
    army.numTroops[1] = INT_MAX - 1;
    army.armies[2] = eCreatureNone;
    army.numTroops[2] = 0;
    TroopSlot slots[7];
    TroopChange edits[7] = {{0}};
    check(snapshotArmy(slots, *who) && slots[2].unit == -1 && slots[2].count == 0,
          "an empty slot has no troop authority");
    edits[2].count = 1;
    check(!canAdjustArmy(0, player, slots, edits), "growth cannot create an occupant");
    edits[2].count = 0;
    edits[0].count = -4;
    check(!canAdjustArmy(0, player, slots, edits), "retain at least one unit per stack");
    edits[0].count = -3;
    edits[1].count = 2;
    check(!canAdjustArmy(0, player, slots, edits) && army.numTroops[0] == 4,
          "an overflowing second stack cancels a valid first edit");
    edits[1].count = 1;
    ++army.numTroops[0];
    check(!canAdjustArmy(0, player, slots, edits), "the occupant count changed");
    --army.numTroops[0];
    army.armies[0] = eCreatureHalberdier;
    check(!canAdjustArmy(0, player, slots, edits), "the occupant changed");
    army.armies[0] = eCreaturePikeman;
    who->playerOwner = 1;
    check(!canAdjustArmy(0, player, slots, edits), "the army now belongs to another player");
    who->playerOwner = player;
    PendingArmy pending;
    check(pending.prepare(0, player, slots, edits) && army.numTroops[0] == 4,
          "a validated army waits for the rest of the transaction");
    pending.apply();
    check(army.numTroops[0] == 1 && army.numTroops[1] == INT_MAX && army.armies[2] == -1,
          "hero zero can adjust two stacks to opposite limits");
}
