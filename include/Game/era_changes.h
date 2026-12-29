#ifndef HOMM3_ERA_CHANGES_H
#define HOMM3_ERA_CHANGES_H

#include "era_ranks.h"

class hero;
class armyGroup;
namespace Era {
struct Wallet;
struct ResourceDelta;
struct TroopSlot;
struct TroopChange;
struct VisitStack;

// The caller supplies authorized participants. After a dialog or a
// nested event, check every participant again before committing any edits.
bool snapshotWallet(Wallet& out, int player);
bool canAdjust(const Wallet& previous, const ResourceDelta& payment);
void applyChange(const Wallet& previous, const ResourceDelta& payment);
// Validate both sides before applying either change. The caller chooses
// the recipient according to the event's own rules.
bool canTransfer(const Wallet& sender, const Wallet& receiver, const int* amount,
                 ResourceDelta& debit, ResourceDelta& credit);
int walletRows(const Wallet& previous, const ResourceDelta& payment);
bool snapshotArmy(TroopSlot* slots, const hero& actor);
bool snapshotArmy(TroopSlot* slots, const armyGroup& group);
bool matchesArmy(const TroopSlot* slots, const armyGroup& group);
bool hasTroopChange(const TroopChange& edit);
bool canAdjustArmy(int heroId, int player, const TroopSlot* slots, const TroopChange* edits);

// Prepare after the last modal. Only the offered slots can change. Validation
// and projection precede memory reservation and applying never runs a script.
class PendingArmy {
    enum Edit { Resize, Replace, Upgrade, Train, Fresh };
    Formation m_after[7];
    int m_army, m_rows, m_touched, m_replaced;
    PendingArmy(const PendingArmy&);
    void operator=(const PendingArmy&);
    void clear();
    bool project(int armyId, int slot, const TroopSlot& before,
                 Edit edit, int unit, int count, int experience = 0);
public:
    PendingArmy() { clear(); }
    bool prepare(int heroId, int player, const TroopSlot* slots, const TroopChange* edits);
    bool prepare(int heroId, int player, const TroopSlot* slots, const VisitStack* edits,
                 bool acceptedHazard = false);
    // Counts may grow or shrink in a live hero, town, garrison or mine.
    // The caller supplies the authorized pool entry and signed deltas.
    bool resize(armyGroup& group, const TroopSlot* slots, const int* deltas);
    int rows() const { return m_army < 0 ? 0 : m_rows; }
    void apply();
};
}

#endif
