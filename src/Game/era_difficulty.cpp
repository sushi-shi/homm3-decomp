#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_difficulty.h"
#include "kbwin.h"
#include "era_window.h"
#include "era_neutral.h"
#include "era_mixed.h"
#include "era_setup.h"
#include "remote.h"
#include "advmgr.h"
#include "philai.h"
#include "era_ranks.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "era_sites.h"
#include "era_skills.h"
#include "era_repairs.h"
#include "era_rules.h"
#include "creature_bank.h"
#include "resourcemanager.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <string.h>

namespace Era {

void challenge(Challenge& options)
{
    options.day=max(1,int(gpGame->get_current_turn()));
}

// The effect of Dimension Door is gone while a computer player moves.
static void closeDoors(bool closed)
{
    static int s_effect[4];
    static bool s_closed;
    if (closed==s_closed)
        return;
    int* effect=const_cast<TSpellTraits&>(akSpellTraits[eSpellDimensionWalk]).m_mastery_bonus;
    for (int i=0;i<4;++i) {
        if (closed)
            s_effect[i]=effect[i];
        effect[i]=closed ? 0 : s_effect[i];
    }
    s_closed=closed;
}

void restoreDimensionDoor()
{
    closeDoors(false);
}

void doorsFor(int player)
{
    closeDoors(!setting(World::SettingRivalDoors) && !gpGame->IsHuman(player));
}
}
