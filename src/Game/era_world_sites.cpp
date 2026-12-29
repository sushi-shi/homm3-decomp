#include "era_world_impl.h"
#include "adventureobjecttype.h"
#include "era_cells.h"

// Flags, stock and wares of the places on the map that serve a player.
namespace Era {
namespace World {

static TArtifact* waresAt(const NewmapCell& cell)
{
    return cell.type == BLACK_MARKET && cell.extraInfo < gpGame->BlackMarkets.size()
        ? gpGame->BlackMarkets[cell.extraInfo].artifacts : NULL;
}

int objectWare(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    const TArtifact* wares = waresAt(self);
    return wares ? wareOf(wares, c) : number(c, eArtifactNone);
}

int objectSetWare(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    TArtifact* wares = waresAt(self);
    return wares ? setWareOf(wares, c) : refuse(c, "this is not a black market");
}

}
}
