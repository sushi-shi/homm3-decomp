#ifndef HOMM3_ERA_COMMANDERS_H
#define HOMM3_ERA_COMMANDERS_H
#include "artifact_type.h"
#include "era_choices.h"
#include <string>

#include "fixed_ints.h"
class hero;
namespace Era {
struct Commander;
enum { CommanderSkills = 6, CommanderStones = 4 };
// Worn by a Commander and by no hero.
inline bool commanderItem(int id) { return id >= eArtifactAxeOfSmashing && id <= CatalogItemSlavasRingOfPower; }
// The places in the record of a hero's Commander.
enum { CommanderStatus, CommanderFaction, CommanderLevel, CommanderExperience, CommanderAbilities, CommanderLessons,
       CommanderRanks, CommanderGear = CommanderRanks+CommanderSkills, CommanderBattles = CommanderGear+CommanderSkills,
       CommanderSpoils = CommanderBattles+CommanderSkills, CommanderStoneRow, CommanderResistance = CommanderStoneRow+CommanderStones };
// False for a hero whose record no rule has written.
bool commanderState(const hero* who, Commander& c);
void saveCommander(int heroId, const Commander& c);
}
#endif
