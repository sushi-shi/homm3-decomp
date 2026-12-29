// The Spell Market, 0x1002BCC0 to 0x1002CC70 of RMG_CustomizeObjectProperties.era.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "mapcell.h"
#include "misc.h"
#include "armygrp.h"
#include "spelldefs.h"
#include "philai.h"
#include "kb.h"
#include "winmgr.h"
#include "town.h"
#include "era_dialog.h"
#include "era.h"
#include "era_abyss.h"
#include "era_generation.h"
#include "era_lang.h"
#include "era_spell_market.h"
#include "bridge.h"
#include "state.h"

#include <string>
#include <vector>

namespace Era {
namespace {
enum { Shelves = 2, SoldLevel = 4 };

void putSpell(const NewmapCell* cell, int shelf, int spell)
{
    store(MarketSpell, cell->extraInfo * Shelves + shelf, spell + 1);
}

}

int marketSpell(const NewmapCell* cell, int shelf)
{
    return read(MarketSpell, cell->extraInfo * Shelves + shelf) - 1;
}

bool visitedMarket(const NewmapCell* cell, const hero* who)
{
    return read(MarketVisit, abyssVisitKey(*cell, who->id)) != 0;
}

const char* marketName(const NewmapCell* cell)
{
    const char* name = placeName(cell->type, cell->objectIndex);
    return name ? name : modText(placeKey(cell->type, cell->objectIndex) + ".name");
}

const char* marketHint(const NewmapCell* cell)
{
    return modText(placeKey(cell->type, cell->objectIndex) + ".text.hint");
}

// RMG_CustomizeObjectProperties +2C9A0 seeds its own generator from the last
// SRand argument, independent of how many draws the game has made since.
void stockMarket(const NewmapCell* cell)
{
    for (int id = 0; id < kNumHeroes; ++id)
        store(MarketVisit, abyssVisitKey(*cell, id), 0);
    std::vector<int> spells;
    for (int spell = 0; spell < kNumSpells; ++spell)
        if (akSpellTraits[spell].m_flags && akSpellTraits[spell].m_level == SoldLevel && !gpGame->m_spellDisabledInfo[spell])
            spells.push_back(spell);
    // At 0x1002CA1E the shuffle goes through the very last spell. The
    // Generation Settings dice continue from there, even on a later map.
    if (spells.size() > Shelves) {
        g_generationRandom.seed(lastSeed());
        std::vector<int> shuffled;
        while (!spells.empty()) {
            const int place = g_generationRandom.choose(spells.size());
            shuffled.push_back(spells[place]);
            spells[place] = spells.back();
            spells.pop_back();
        }
        spells.swap(shuffled);
    }
    for (int shelf = 0; shelf < Shelves; ++shelf)
        putSpell(cell, shelf, shelf < int(spells.size()) ? spells[shelf] : eSpellNone);
}

}
