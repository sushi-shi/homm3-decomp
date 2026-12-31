#ifndef HOMM3_ERA_CHANGES_H
#define HOMM3_ERA_CHANGES_H

#include "era_troops.h"

#include <vector>

class hero;
class armyGroup;
namespace Era {
struct Wallet;
struct ResourceDelta;
// The troops of a place, to see later whether they are still the same.
struct TroopSlot {
    int owner, generation, unit, count;
    bool burdened;              // carries a number that belongs to the stack as a whole
    std::vector<int> values;    // what rules keep with it
    bool plain() const;         // nothing at all
};

// The caller supplies authorized participants. After a dialog or a
// nested event, check every participant again before committing any edits.
bool snapshotWallet(Wallet& out, int player);
// The eight resources that a player earns on an ordinary day. Neither finds
// nor interest count, and nothing of a treasury that rules have a claim to.
void dailyIncome(int player, int* amount);
bool canAdjust(const Wallet& previous, const ResourceDelta& payment);
void applyChange(const Wallet& previous, const ResourceDelta& payment);
// Validate both sides before applying either change. The caller chooses
// the recipient according to the event's own rules.
int walletRows(const Wallet& previous, const ResourceDelta& payment);
bool snapshotArmy(TroopSlot* slots, const armyGroup& group);
}

#endif
