#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "advmgr.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_changes.h"
#include "era_skills.h"
#include "module_memory.h"
#include "era_ranks.h"
#include "era_factions.h"
#include "era_cells.h"
#include "era_dialog.h"
#include "era_calendar.h"
#include "era_mithril.h"
#include "era_charter.h"
#include "soundmgr.h"
#include "era_sites.h"
#include "era_creatures.h"
#include "era_language.h"
#include "era_window.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
static int s_conqueror = -1;

void treasury(town& site, int newOwner, bool visible)
{
    const int former = site.playerOwner;
    if (newOwner == former)
        return;
    // The rule reads both treasuries and moves the spoils itself.
    TownCaptured e = {0};
    e.town = site.id;
    e.former = unsigned(former) < kNumPlayers ? former : -1;
    e.incoming = unsigned(newOwner) < kNumPlayers ? newOwner : -1;
    e.hero = s_conqueror;
    e.visible = visible;
    e.gift = handover();
    TownCapturedResult r;
    emit(e, r);
}

void claimTown(const hero* who, const town& site)
{
    const int outer = s_conqueror;
    s_conqueror = who->id;
    gpGame->ClaimTown(site.id, giCurPlayer, false, true);
    s_conqueror = outer;
}

}
