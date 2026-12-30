#include "era_world_impl.h"
#include "era_guild.h"
#include "era_options.h"
#include "era_store.h"
#include "spelldefs.h"
#include "town.h"

#include <string.h>

// The scrolls of a mage guild. A floor 1 to 5 has six places. The Library of a
// Tower shows one more than usual, and that one is drawn even without it:
//
//   floor 1   [1][2][3][4][5](6)      ( ) the scroll of the Library
//   floor 2   [1][2][3][4](5)
//   ...
//   floor 5   [1](2)
namespace Era {

// A bit for each scroll that nobody can learn, see `town:withhold`.
static const char* const withheldScrolls = "town.withheld";

static int bitOf(int row, int column) { return 1 << (row * MAGE_GUILD_COLUMNS + column); }

bool withheldScroll(const town& city, int row, int column)
{
    return running() && unsigned(row) < MAGE_GUILD_LEVELS && unsigned(column) < MAGE_GUILD_COLUMNS &&
        (Store::get(withheldScrolls, Store::ScopeTown, city.id) & bitOf(row, column)) != 0;
}

namespace World {

static bool shelf(const Call& c)
{
    return unsigned(c.args[0] - 1) < MAGE_GUILD_LEVELS && unsigned(c.args[1] - 1) < MAGE_GUILD_COLUMNS;
}

static const char noShelf[] = "a guild has floors 1 to 5 and places 1 to 6";

int townScrolls(town& self, Call& c)
{
    const int row = c.args[0] - 1;
    if (unsigned(row) >= MAGE_GUILD_LEVELS)
        return fault(c, noShelf);
    return number(c, row < self.mageLevel ? self.maxTownSpellAvailable[row] : 0);
}

int townScroll(town& self, Call& c)
{
    if (!shelf(c))
        return fault(c, noShelf);
    const int row = c.args[0] - 1, column = c.args[1] - 1;
    const int spell = column <= gSpellLimits[row] ? int(self.townSpells[row][column]) : int(eSpellNone);
    return number(c, unsigned(spell) < kNumSpells ? spell : eSpellNone);
}

int townSetScroll(town& self, Call& c)
{
    const TSpellTraits* spell = heroSpell(c.args[2]);
    if (!shelf(c) || c.args[1] - 1 > gSpellLimits[c.args[0] - 1])
        return fault(c, noShelf);
    if (!spell || spell->m_level != c.args[0])
        return fault(c, "a floor holds spells of its own level");
    self.townSpells[c.args[0] - 1][c.args[1] - 1] = SpellID(c.args[2]);
    return Done;
}

int townWithhold(town& self, Call& c)
{
    if (!shelf(c))
        return fault(c, noShelf);
    const int bit = bitOf(c.args[0] - 1, c.args[1] - 1), before = Store::get(withheldScrolls, Store::ScopeTown, self.id);
    return Store::set(withheldScrolls, Store::ScopeTown, self.id, c.args[2] ? before | bit : before & ~bit) ? Done
        : refuse(c, "the saved game is full");
}

int townWithheld(town& self, Call& c)
{
    return shelf(c) ? number(c, withheldScroll(self, c.args[0] - 1, c.args[1] - 1)) : fault(c, noShelf);
}

int townDemands(town& self, Call& c)
{
    if (!heroSpell(c.args[0]))
        return fault(c, "unknown spell");
    // Only the towns of the map have a setup, and only until it was saved.
    return number(c, unsigned(self.id) < gpGame->townExtraPool.size() &&
                     gpGame->townExtraPool[self.id].m_fixedSpells[c.args[0]]);
}

int townSuits(town& self, Call& c)
{
    const TSpellTraits* spell = heroSpell(c.args[0]);
    if (!spell)
        return fault(c, "unknown spell");
    return number(c, spell->m_name && unsigned(self.townType) < kNumTownTypes && spell->m_townGetsItChance[self.townType] > 0 &&
                     !gpGame->m_spellDisabledInfo[c.args[0]] && !self.SpellDisabledMask[c.args[0]] && !guildBan(c.args[0]));
}

int townDrawSpells(town& self, Call&)
{
    TownExtra free;
    free.m_fixedSpells.reset();
    self.initialize_spells(&free);
    return Done;
}

int townInstruct(town& self, Call&)
{
    self.GiveSpells(NULL);
    return Done;
}

int townPermit(town& self, Call& c)
{
    if (unsigned(c.args[0]) >= MAX_BUILDING_TYPE || unsigned(self.townType) >= kNumTownTypes)
        return fault(c, "unknown building");
    if (!(gTownEligibleBuildMask[self.townType] & bitNumber[c.args[0]]))
        return refuse(c, "the faction has no such building");
    self.permit(~__int64(0), bitNumber[c.args[0]]);
    return Done;
}

}
}
