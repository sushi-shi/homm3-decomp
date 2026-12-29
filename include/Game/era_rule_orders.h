#ifndef HOMM3_ERA_RULE_ORDERS_H
#define HOMM3_ERA_RULE_ORDERS_H

#include "era_rule_host.h"
#include "bridge.h"
#include <string>

class hero;
class town;
namespace Era {
namespace Rules {

bool snapshotDay(int player, Wallet& wallet, DayView& day);
bool snapshotHero(const hero& actor, Facts& out);
int heroValue(const hero& actor, Source source, int base, int low, int high,
              int object = -1, int subtype = -1, int resource = -1);
void chooseTraining(hero& actor);
bool eligible(const Trigger& trigger, const Facts& facts);
Call delivery(int index, int player, int heroId, unsigned subject, const Facts& view);
Call invoice(int index, const hero& h, unsigned subject, const Facts& view);

// A fixed cost is charged once. Contributions are summed in wide integers
// before checking the result against the live stock and saved row budget.
bool payment(const Wallet& wallet, const Branch& branch, const int* price, ResourceDelta& change,
             bool capAwards = false);
std::string amountList(const int* amounts, bool sign);
struct Option {
    int index, choice, target;
    std::string label;
    Option(int index, int choice, int target, const char* text)
        : index(index), choice(choice), target(target), label(text) {}
};
bool localTurn(int player);
int selectOption(const char* question, const std::vector<Option>& rows);
bool confirm(const std::string& question);
void marketplace(town& site);
void turn(int player, bool opening);

}
}
#endif
