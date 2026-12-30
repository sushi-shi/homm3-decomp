#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "era.h"
#include "era_career.h"
#include "era_commanders.h"
#include "bridge.h"
#include "era_store.h"

#include <limits.h>
#include <string.h>

namespace Era {

// The skills of a Commander, each with an artifact of its own, and the stones it can carry.

// The rules own this record, see era/rules/heroes/commanders.luau. Only the
// trainer reads and edits it here.
static const Store::Run s_runs[] = {
    {CommanderStatus, 1, "commander.status"}, {CommanderFaction, 1, "commander.faction"},
    {CommanderLevel, 1, "commander.level"}, {CommanderExperience, 1, "commander.experience"},
    {CommanderAbilities, 1, "commander.abilities"}, {CommanderLessons, 1, "commander.lessons"},
    {CommanderRanks, CommanderSkills, "commander.skill"}, {CommanderGear, CommanderSkills, "commander.gear"},
    {CommanderBattles, CommanderSkills, "commander.battles"}, {CommanderSpoils, 1, "commander.spoils"},
    {CommanderStoneRow, CommanderStones, "commander.stone"}, {CommanderResistance, 1, "commander.resistance"},
};
static const Store::Record s_record(s_runs, sizeof(s_runs) / sizeof(s_runs[0]));

static int recorded(int heroId, int place)
{
    return s_record.get(Store::ScopeCareer,heroId,place);
}

static void record(int heroId, int place, int value)
{
    s_record.set(Store::ScopeCareer,heroId,place,value);
}

void saveCommander(int heroId, const Commander& c)
{
    record(heroId,CommanderStatus,c.status+1);
    record(heroId,CommanderFaction,c.faction);
    record(heroId,CommanderLevel,c.level);
    record(heroId,CommanderExperience,c.experience);
    record(heroId,CommanderAbilities,c.abilities);
    record(heroId,CommanderLessons,c.lessons);
    for (int i = 0; i < CommanderSkills; ++i) {
        record(heroId,CommanderRanks+i,c.skills[i]);
        record(heroId,CommanderGear+i,c.equipment[i]+1);
        record(heroId,CommanderBattles+i,c.battles[i]);
    }
    for (int j = 0; j < CommanderStones; ++j)
        record(heroId,CommanderStoneRow+j,c.stones[j]);
    record(heroId,CommanderSpoils,c.spoils);
    record(heroId,CommanderResistance,c.resistanceRank);
}

bool commanderState(const hero* who, Commander& c)
{
    if (!plugins() || !who || unsigned(who->id) >= kNumHeroes)
        return false;
    const int id = who->id;
    const int status = recorded(id,CommanderStatus);
    if (!status)
        return false;
    c.status = status-1;
    c.faction = recorded(id,CommanderFaction);
    c.level = recorded(id,CommanderLevel);
    c.experience = recorded(id,CommanderExperience);
    c.abilities = recorded(id,CommanderAbilities);
    c.lessons = recorded(id,CommanderLessons);
    for (int i = 0; i < CommanderSkills; ++i) {
        c.skills[i] = recorded(id,CommanderRanks+i);
        c.equipment[i] = recorded(id,CommanderGear+i)-1;
        c.battles[i] = recorded(id,CommanderBattles+i);
        if (unsigned(c.skills[i]) > CatalogMasteryGrandmaster || c.equipment[i] < eArtifactNone ||
            (c.equipment[i] >= 0 && (c.equipment[i] < eArtifactAxeOfSmashing || c.equipment[i] > CatalogItemSlavasRingOfPower)) ||
            unsigned(c.battles[i]) > SHRT_MAX)
            return false;
    }
    for (int j = 0; j < CommanderStones; ++j) {
        c.stones[j] = recorded(id,CommanderStoneRow+j);
        if (unsigned(c.stones[j]) > 100000)
            return false;
    }
    c.spoils = recorded(id,CommanderSpoils) != 0;
    c.resistanceRank = recorded(id,CommanderResistance);
    return unsigned(c.status) <= CommanderStatusDead && unsigned(c.faction) < kNumTownTypes &&
        unsigned(c.level) <= HighestLevel && c.experience >= -INT_MAX && unsigned(c.abilities) <= 32767 &&
        unsigned(c.resistanceRank) <= CatalogMasteryGrandmaster;
}
}
