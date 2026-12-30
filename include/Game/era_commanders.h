#ifndef HOMM3_ERA_COMMANDERS_H
#define HOMM3_ERA_COMMANDERS_H
#include "era_choices.h"
#include <string>

#include "fixed_ints.h"
class hero;
namespace Era {
struct Commander;
// The places in the record of a hero's Commander.
enum { CommanderStatus, CommanderFaction, CommanderLevel, CommanderExperience, CommanderAbilities, CommanderLessons,
       CommanderRanks, CommanderGear = CommanderRanks+6, CommanderBattles = CommanderGear+6,
       CommanderSpoils = CommanderBattles+6, CommanderStoneRow, CommanderResistance = CommanderStoneRow+4,
       CommanderFields };
// False for a hero whose record no rule has written.
bool commanderState(const hero* who, Commander& c);
// The numbers of a new one with status 0 for such a hero.
void commanderRecord(const hero* who, Commander& c);
void saveCommander(int heroId, const Commander& c);
}
#endif
