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

}
