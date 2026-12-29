#ifndef HOMM3_ERA_RULE_WORLD_H
#define HOMM3_ERA_RULE_WORLD_H

#include "era_rule_orders.h"
#include "era_changes.h"
#include "era_actor.h"

namespace Era {
namespace Rules {

struct RosterValues {
    int value[UnitStats];
    void read(int unit);
    void write(int unit, unsigned mask) const;
    bool same(int unit, unsigned mask) const;
};

// Evaluate one frozen occurrence, possibly made up of several independent
// bindings. Re-project the legal result against live capacity on acceptance.
class WorldOrder {
    struct Change;
    Decision m_decision;
    const MemoryActor m_actor;
    const int m_player, m_hero;
    const bool m_free;
    int m_encounter;
    int m_price[Resources];
    int m_unit, m_quantity;
    unsigned m_changed;
    RosterValues m_before, m_after;
    TroopSlot m_slots[ArmySize];
    WorldOrder(const WorldOrder&);
    void operator=(const WorldOrder&);
    bool select(const Call& call);
    bool check(Change* changes, const std::vector<Call>& calls, const Wallet& wallet,
               const int* bill, bool encounter) const;
public:
    WorldOrder(int player, int heroId, bool passive = false);
    bool prepare(const std::vector<Call>& calls, const Wallet& wallet,
                 const int* bill = NULL, bool encounter = false);
    bool accept(const std::vector<Call>& calls, const Wallet& wallet,
                const int* bill = NULL, bool encounter = false);
    const int* price() const { return m_price; }
    int encounter() const { return m_encounter; }
    const Decision& decision() const { return m_decision; }
    bool current() const;
    int unit() const { return m_unit; }
    int quantity() const { return m_quantity; }
    int improvementPercent() const;
    std::string terms() const;
};

// Each displayed alternative owns the quote it will accept, including
// the private revision and the full probability distribution.
class Menu {
    int m_player, m_hero;
    bool m_encounters;
    std::vector<Option> m_options;
    std::vector<WorldOrder*> m_orders;
    Menu(const Menu&);
    void operator=(const Menu&);
public:
    Menu(int player, int heroId, bool encounters = false)
        : m_player(player), m_hero(heroId), m_encounters(encounters) {}
    ~Menu();
    void add(const Wallet& wallet, const Call& view);
    int display(const char* question) const;
    const Option& option(int i) const { return m_options[i]; }
    int size() const { return int(m_options.size()); }
    const Decision& offer(int i) const { return m_orders[i]->decision(); }
    const int* price(int i) const { return m_orders[i]->price(); }
    int encounter(int i) const { return m_orders[i]->encounter(); }
    const WorldOrder& order(int i) const { return *m_orders[i]; }
    bool confirmChoice(int i, const hero& who, const Wallet& wallet, const std::string& heading) const;
    bool commit(int i, const Wallet& wallet, const Call& view);
};

bool selectTroops(const Trigger& t, int unit, Call& c);
bool limitTransfer(int player, int* amounts);
void award(hero& who, const int* amounts);
}
}
#endif
