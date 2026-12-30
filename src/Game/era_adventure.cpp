#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "townmgr.h"
#include "soundmgr.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "creature_bank_types.h"
#include "sskilltraits.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "cmbtmgr.h"
#include "misc.h"
#include "era.h"
#include "era_arcana.h"
#include "era_actor.h"
#include "module_memory.h"
#include "era_hits.h"
#include "era_officers.h"
#include "era_relics.h"
#include "era_creatures.h"
#include "era_career.h"
#include "era_sorcery.h"
#include "era_window.h"
#include "era_dialog.h"
#include "era_rewards.h"
#include "era_skills.h"
#include "era_repairs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <memory>
#include <string.h>

namespace Era {

static bool active(const hero* h)
{
    return h && unsigned(h->id)<kNumHeroes &&
           unsigned(h->playerOwner)<kNumPlayers && unsigned(h->hero_class)<kNumHeroClasses;
}

// See Hero.lastStep of the rules.
void noteStride(hero* who)
{
    if (plugins() && active(who))
        store(StepStart,who->id,max(0,int(who->currMobility)));
}

// The original's handlers after a battle, in their order.
void spoils(hero* const* sides,const int units[2][7],const int counts[2][7],int winner,bool human)
{
    if (!fieldRewards(FieldRecovery,sides,winner,human,units,counts))
        return;
    if (human) {
        // 8993. Only the accepted fight counts, after the losing hero has lost its owner.
        rememberMagic(sides);
    }
    if (handles(onHitPrize))
        payHits();
    if (!fieldRewards(FieldSpoils,sides,winner,human))
        return;
    if (!fieldRewards(FieldTrophies,sides,winner,human))
        return;
    fieldRewards(FieldSupplies,sides,winner,human);
}
}
