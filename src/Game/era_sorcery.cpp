#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "mapcell.h"
#include "era.h"
#include "era_sorcery.h"
#include "era_landmarks.h"
#include "state.h"

namespace Era {

int pileSize(const NewmapCell* c)
{
    const int bars = cachedMithril(c);
    if (bars)
        return bars;
    if (c->type == CAMPFIRE)
        return c->GetCampfireSize();
    return c->IsCustomized() ? c->custom_resource_info.qty : c->extraInfo;
}

void setPile(NewmapCell* c, int amount)
{
    // ERM FR:B and AR:V change the same quantity that the hero picks
    // up and EraseObj records. Keep Mithril's separate award in sync.
    if (c->type == CAMPFIRE)
        c->extraInfo = (amount << 4) | (c->extraInfo & 15);
    else if (c->IsCustomized()) {
        amount = min(amount, (1 << 19) - 1);
        c->custom_resource_info.qty = amount;
    } else
        c->extraInfo = amount;
    if (cachedMithril(c))
        store(MithrilCache, c->object_type_index, amount);
}
}
