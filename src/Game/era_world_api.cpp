#include "era_world_impl.h"
#include "advmgr.h"
#include "cmbtmgr.h"
#include "era_battle_hooks.h"
#include "era_cells.h"
#include "era_hooks.h"
#include "findpath.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

// The game's side of the gate in era/world.py: the helpers every member
// uses, the generated switch that finds the subject of a call, and the
// gate itself.
namespace Era {
namespace World {

int fault(Call& c, const char* why)
{
    strncpy(c.reply, why, sizeof(c.reply) - 1);
    return Fault;
}

int refuse(Call& c, const char* why)
{
    strncpy(c.reply, why, sizeof(c.reply) - 1);
    return Refused;
}

int gone(Call& c, const char* kind)
{
    sprintf(c.reply, "this %s is not in the game", kind);
    return Fault;
}

int number(Call& c, int value)
{
    c.out[0] = value;
    c.outc = 1;
    return Done;
}

int words(Call& c, const char* text)
{
    strncpy(c.reply, text ? text : "", sizeof(c.reply) - 1);
    return Done;
}

// A list of texts arrives as one text with a record separator between the
// rows. A row may hold line breaks.
void splitRows(const char* text, std::vector<std::string>& rows, char separator)
{
    rows.clear();
    if (!text || !*text)
        return;
    for (;;) {
        const char* end = strchr(text, separator);
        rows.push_back(end ? std::string(text, end - text) : std::string(text));
        if (!end)
            return;
        text = end + 1;
    }
}

// The gate reports the count beyond the end.
void append(Call& c, int value)
{
    if (c.outc < int(sizeof(c.out) / sizeof(c.out[0])))
        c.out[c.outc] = value;
    ++c.outc;
}

int handle(Call& c, int id)
{
    return number(c, id < 0 ? CatalogIdNone : id);
}

playerData* findPlayer(int color)
{
    return gpGame && unsigned(color) < kNumPlayers ? &gpGame->player[color] : NULL;
}

// Two more numbers belong to those who only lead a side of this encounter
// or battle and are not in the pool, such as the leader of wild creatures.
hero* findHero(int id)
{
    if (gpGame && unsigned(id) < kNumHeroes)
        return &gpGame->heroPool[id];
    const int side = id - kNumHeroes;
    if (hero* leader = Encounter::standIn(side))
        return leader;
    return unsigned(side) < combatManager::NUM_SIDES && battleOpen() && heroHandle(gpCombatManager->Heroes[side]) == id
        ? gpCombatManager->Heroes[side] : NULL;
}

int heroHandle(const hero* who)
{
    if (!who || !gpGame)
        return eHeroNone;
    if (unsigned(who->id) < kNumHeroes && &gpGame->heroPool[who->id] == who)
        return who->id;
    int side = Encounter::sideOf(who);
    for (int i = 0; side < 0 && battleOpen() && i < combatManager::NUM_SIDES; ++i)
        if (gpCombatManager->Heroes[i] == who)
            side = i;
    return side < 0 ? eHeroNone : kNumHeroes + side;
}

town* findTown(int id)
{
    return gpGame && unsigned(id) < gpGame->townPool.size() ? &gpGame->townPool[id] : NULL;
}

type_point squarePoint(int id)
{
    return type_point(id & SquareMask, (id >> SquareBits) & SquareMask, (id >> LayerShift) & LayerMask);
}

int squareOf(int x, int y, int z)
{
    if (!gpGame || unsigned(x) >= unsigned(MAP_WIDTH) || unsigned(y) >= unsigned(MAP_HEIGHT) ||
        unsigned(z) >= unsigned(gpGame->GetNumMapLevels()) || x > SquareMask || y > SquareMask)
        return CatalogIdNone;
    return x | (y << SquareBits) | (z << LayerShift);
}

NewmapCell* findObject(int id)
{
    if (id < 0 || id > LastSquare)
        return NULL;
    const type_point at = squarePoint(id);
    return squareOf(at.x, at.y, at.z) == id ? gpGame->get_cell(at) : NULL;
}

NewmapCell* findSquare(int id)
{
    return findObject(id);
}

int colorOf(const playerData& self)
{
    return int(&self - gpGame->player);
}

int inTenThousands(double value)
{
    if (value <= 0)
        return 0;
    return value >= INT_MAX / 10000.0 ? INT_MAX : int(value * 10000.0 + 0.5);
}

int owner(int color)
{
    return unsigned(color) < kNumPlayers ? color : NO_PLAYER;
}

static bool s_questions;
Questions::Questions() { s_questions = true; }
Questions::~Questions() { s_questions = false; }

bool watching()
{
    // While a new map is set up, whoever sits here answers for all.
    if (gbInNewGameSetup)
        return (s_questions || !network()) && gpGame->GetLocalPlayer() != NULL;
    return unsigned(giCurPlayer) < kNumPlayers && gpGame->IsLocalHuman(giCurPlayer);
}

static bool s_visitor;
Reception::Reception(bool human) : m_before(s_visitor) { s_visitor = human; }
Reception::~Reception() { s_visitor = m_before; }

bool facing()
{
    if (!watching())
        return false;
    if (s_visitor) {
        s_visitor = false;
        gpAdvManager->OverrideBottomView(advManager::BVTYPE_NONE, advManager::BOTTOM_VIEW_DEFAULT_TIME);
        gpAdvManager->UpdBottomView(false, true, true);
    }
    return true;
}

bool validName(const char* name, unsigned longest)
{
    return name[strspn(name, " \t\r\n")] && strlen(name) <= longest && !strchr(name, '%');
}

static int guest(Call& c) { return refuse(c, "the hero leads this battle only"); }

#include "world_dispatch.inc"

int __cdecl gate(Call* call)
{
    if (!call)
        return Fault;
    call->outc = 0;
    call->reply[0] = 0;
    call->reply[sizeof(call->reply) - 1] = 0;
    if (!gpGame || !running())
        return fault(*call, "no scenario is running");
    const int answer = dispatchMember(*call);
    if (call->outc > int(sizeof(call->out) / sizeof(call->out[0]))) {
        call->outc = 0;
        return fault(*call, "more results than one call can return");
    }
    return answer;
}

}
}
