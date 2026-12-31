#ifndef HOMM3_ERA_SERVICES_H
#define HOMM3_ERA_SERVICES_H

#include <string>
#include <vector>

class hero;
namespace Era {
// What rules offer behind the experience icon of a hero, see the hook
// HeroServices. The hero serves the player who has the turn at this computer.
bool servicesOffered(const hero* who);
// Lists the offers and lets the rule of the chosen one go on. False if the
// click has no such meaning for this hero.
bool offerServices(hero& who);
// The person who has the turn picks a row, ten to a page if there are many.
// -1 after Cancel.
int pickRow(const char* question, const std::vector<std::string>& rows);
}
#endif
