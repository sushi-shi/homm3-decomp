#ifndef HOMM3_ERA_RULE_COMBAT_H
#define HOMM3_ERA_RULE_COMBAT_H

#include "era_rule_orders.h"
#include "era_rule_battle.h"

namespace Era {
namespace Rules {

struct ExperienceAccount {
    int heroKey, player, increments[Tracks];
};

struct Attempt {
    unsigned session;
    int round, deployed, opened;
    unsigned flags[BothSides];
    ExperienceAccount earned[2];
    int companion[2];
    int generated;
    int openingGun, openingMultiplier;
};
Attempt* attempt();
bool companions();
void settleProgress(const Attempt& battle);
bool susceptible(const army& target, Condition id);
void apply(army& target, Condition id);
void applyConditions(army& a, unsigned mask);
void grantOrder(army& bearer, Ability id, bool opening);
void notice(const army& target, const char* change);
int slot(const army* a);
bool permanent(const army& a);
bool companion(const army& a);
bool onField(const Trigger& t, const army* bearer, const army* other);
const hero* leader(const combatManager& board, const army* bearer);
bool attach(std::vector<Call>& calls, int index, const hero* h, const army* bearer,
            const army* other, unsigned subject, Facts facts);

}
}
#endif
