#ifndef HOMM3_ERA_RULE_WORLD_H
#define HOMM3_ERA_RULE_WORLD_H

#include "era_rule_orders.h"
#include "era_changes.h"
#include "era_actor.h"

namespace Era {
namespace Rules {

// Evaluate one frozen occurrence for a hero, possibly made up of several
// independent bindings. Re-project the legal result against live capacity on
// acceptance.
class HeroOrder {
    struct Change;
    Decision m_decision;
    const MemoryActor m_actor;
    const int m_player, m_hero;
    HeroOrder(const HeroOrder&);
    void operator=(const HeroOrder&);
    bool check(Change* changes, const Wallet& wallet) const;
public:
    HeroOrder(int player, int heroId);
    // Commit the calls at once. Troops without room stay away.
    bool carryOut(const std::vector<Call>& calls, const Wallet& wallet);
};

// The training that the hero's rules offer. Each displayed alternative owns the
// quote it will accept, and only changes the record of its rule.
class Menu {
    std::vector<Option> m_options;
    std::vector<Decision*> m_offers;
    Menu(const Menu&);
    void operator=(const Menu&);
    static Call chosen(const Call& view, int choice);
public:
    Menu() {}
    ~Menu();
    void add(const Call& view);
    const Option& option(int i) const { return m_options[i]; }
    int size() const { return int(m_options.size()); }
    bool commit(int i, const Call& view);
};

void award(hero& who, const int* amounts);
}
}
#endif
