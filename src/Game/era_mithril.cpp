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
#include "advmgr.h"
#include "era.h"
#include "era_actor.h"
#include "era_dwelling_types.h"
#include "era_charter.h"
#include "era_choice.h"
#include "era_cells.h"
#include "era_creatures.h"
#include "era_dialog.h"
#include "era_frame.h"
#include "era_window.h"
#include "era_calendar.h"
#include "era_hooks.h"
#include "era_mithril.h"
#include "era_buttons.h"
#include "era_options.h"
#include "era_sites.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {

// The ERA resource cheat includes Mithril even without script 42.
// A full balance should not prevent the other grants.
void cheatResources(int player)
{
    if (!plugins() || cheatsDisabled() || unsigned(player) >= kNumPlayers)
        return;
    for (int i = 0; i <= NUM_RESOURCES; ++i) {
        const int bonus = i == GOLD ? CHEAT_GOLD_BONUS : CHEAT_RESOURCE_BONUS;
        const int stock = i == NUM_RESOURCES ? read(Mithril, player) : gpGame->player[player].resources[i];
        const int total = stock > INT_MAX - bonus ? INT_MAX : stock + bonus;
        if (i == NUM_RESOURCES)
            store(Mithril, player, total);
        else
            gpGame->player[player].resources[i] = total;
    }
}

int mineYield(int id, int resource, int amount)
{
    return yieldOf(gpGame->minePool[id],resource,amount);
}

void dropBars(const NewmapCell& cell)
{
    if (cell.object_type_index >= 0)
        store(MithrilCache,cell.object_type_index,0);
}

// The picture of the bars comes after the others.
bool showMithril(const char* text, int bars, std::vector<type_dialog_resource> pictures, bool ask)
{
    addPicture(pictures,ABANDONED,bars);
    return showPictures(text,pictures,ask);
}
}
