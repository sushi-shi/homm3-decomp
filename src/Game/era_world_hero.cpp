#include "era_world_impl.h"
#include "advmgr.h"
#include "cmbtmgr.h"
#include "creaturetype.h"
#include "era_creatures.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {
namespace World {

// ------------------------------------------------------------------ Hero

int heroId(hero& self, Call& c) { return number(c, self.id); }
int heroName(hero& self, Call& c) { return words(c, self.name); }
int heroOwner(hero& self, Call& c) { return number(c, owner(self.playerOwner)); }
int heroLevel(hero& self, Call& c) { return number(c, self.Level); }
int heroExperience(hero& self, Call& c) { return number(c, self.experience); }
int heroProfession(hero& self, Call& c) { return number(c, self.hero_class); }
int heroMana(hero& self, Call& c) { return number(c, self.mana); }
int heroMovement(hero& self, Call& c) { return number(c, self.currMobility); }

int heroManaSet(hero& self, Call& c)
{
    if (c.args[0] < 0 || c.args[0] > 9999)
        return refuse(c, "mana is 0 to 9999");
    self.mana = short(c.args[0]);
    return Done;
}

int heroMovementSet(hero& self, Call& c)
{
    if (c.args[0] < 0)
        return refuse(c, "movement cannot be negative");
    self.currMobility = c.args[0];
    return Done;
}

int heroPrimary(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "unknown primary skill");
    return number(c, self.GetPrimarySkill(c.args[0]));
}

int heroSkill(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSecSkills)
        return fault(c, "unknown secondary skill");
    return number(c, self.SSLevel[c.args[0]]);
}

int heroAddExperience(hero& self, Call& c)
{
    if (c.args[0] < 0)
        return fault(c, "experience cannot be taken away");
    if (unsigned(self.playerOwner) >= kNumPlayers)
        return refuse(c, "the hero serves nobody");
    self.GiveExperience(c.args[0]);
    return Done;
}

int heroX(hero& self, Call& c) { return number(c, self.mapX); }
int heroY(hero& self, Call& c) { return number(c, self.mapY); }
int heroZ(hero& self, Call& c) { return number(c, self.mapZ); }

// The band is split like monsters that wait on the map. The engine runs the
// whole battle, with its own hooks, before this returns.
int heroFight(hero& self, Call& c)
{
    const int player = self.playerOwner;
    if (!unitAvailable(c.args[0]) || c.args[1] <= 0)
        return fault(c, "a fight needs a creature of this map and a positive count");
    const int square = squareOf(self.mapX, self.mapY, self.mapZ);
    if (!gpAdvManager || unsigned(player) >= kNumPlayers || square < 0 || !self.heroArmy.HasCreatures())
        return refuse(c, "the hero cannot fight here");
    int count = c.args[1];
    const type_point at = squarePoint(square);
    const int winner = gpAdvManager->CombatMonsterEvent(&self, TCreatureType(c.args[0]), &count, gpGame->get_cell(at),
        at, eCreatureNone, 0, 0, eCreatureNone, 0, 0);
    return winner == COMBAT_WINNER_LEFT && self.playerOwner == player ? Done : refuse(c, "the hero did not win");
}

}
}
