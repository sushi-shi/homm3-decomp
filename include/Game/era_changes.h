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
// What a visit does with a stack. Adjust is a signed change, recruits fill an
// empty slot, and a conversion starts with fresh training.
enum VisitUnit { VisitUnitUnchanged, VisitUnitAdjust, VisitUnitRecruit, VisitUnitConvert, VisitUnitDismiss };
struct VisitStack { int kind, unit, count; };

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
bool snapshotArmy(TroopSlot* slots, const hero& actor);
bool snapshotArmy(TroopSlot* slots, const armyGroup& group);
bool matchesArmy(const TroopSlot* slots, const armyGroup& group);

// Prepare after the last modal. Only the offered slots can change. Validation
// precedes memory reservation and applying never runs a script.
class PendingArmy {
    enum Edit { Keep, Resize, Fresh };
    struct Order {
        Edit edit;
        int unit, count;
    };
    Order m_orders[7];
    int m_army;
    PendingArmy(const PendingArmy&);
    void operator=(const PendingArmy&);
    void clear();
    void plan(int slot, Edit edit, int unit, int count);
public:
    PendingArmy() { clear(); }
    bool prepare(int heroId, int player, const TroopSlot* slots, const VisitStack* edits);
    void apply();
};
}

#endif
