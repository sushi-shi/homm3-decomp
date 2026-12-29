#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "mapcell.h"
#include "adventureobjecttype.h"
#include "era.h"
#include "era_hooks.h"
#include "bridge.h"

#include <string.h>

// The general hook points of the rules. A function here fills in who and
// what, with numbers the rules turn into handles, and hands over.
namespace Era {
namespace {

// A map object is named by its square: x + y * 256 + z * 65536.
int square(const type_point& at)
{
    return at.x | (at.y << 8) | (at.z << 16);
}

bool inPlay(const hero& who)
{
    return gpGame && running() && unsigned(who.id) < kNumHeroes && unsigned(who.playerOwner) < kNumPlayers;
}

}

bool visiting(const hero& who, const type_point& at, bool human)
{
    if (!handles(onVisiting) || !inPlay(who))
        return false;
    Visiting e = { who.id, square(at), human };
    VisitingResult r = {0};
    return emit(e, r) && r.handled;
}

void visited(const hero& who, const type_point& at, bool human)
{
    if (!handles(onVisited) || !inPlay(who))
        return;
    Visited e = { who.id, square(at), human };
    VisitedResult r;
    emit(e, r);
}

void looking(const NewmapCell* cell, const type_point& at, const hero* who, int player, bool popup,
             char* text, unsigned size)
{
    if (!handles(onLooking) || !cell || cell->type == NOTHING || !text || !size || unsigned(player) >= kNumPlayers)
        return;
    Looking e = {0};
    LookingResult r = {{0}};
    e.object = square(at);
    e.hero = who && inPlay(*who) ? who->id : -1;
    e.player = player;
    e.popup = popup;
    strncpy(e.text, text, sizeof(e.text) - 1);
    strncpy(r.text, text, sizeof(r.text) - 1);
    if (!emit(e, r))
        return;
    r.text[sizeof(r.text) - 1] = 0;
    strncpy(text, r.text, size - 1);
    text[size - 1] = 0;
}

}
