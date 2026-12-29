#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "mapcell.h"
#include "message.h"
#include "adventureobjecttype.h"
#include "era.h"
#include "era_hooks.h"
#include "era_occasion.h"
#include "era_world_api.h"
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

Occasion::Occasion(Event hook, int player, bool first)
    : m_player(player), m_seat(giCurPlayer), m_first(first), m_pending(firstListener(hook, m_next))
{
}

bool Occasion::next(int& priority) const
{
    if (!m_pending || m_seat != giCurPlayer || !activeListener(m_next))
        return false;
    priority = m_next.priority;
    return true;
}

void Occasion::run()
{
    switch (m_next.event) {
    case onMapPrepared: {
        MapPrepared e;
        MapPreparedResult r;
        emitOne(m_next, e, r);
        break;
    }
    case onDayStarted: {
        DayStarted e;
        DayStartedResult r;
        emitOne(m_next, e, r);
        break;
    }
    case onTurnStarted: {
        TurnStarted e = { m_player, m_first };
        TurnStartedResult r;
        emitOne(m_next, e, r);
        break;
    }
    case onTurnEnded: {
        TurnEnded e = { m_player };
        TurnEndedResult r;
        emitOne(m_next, e, r);
        break;
    }
    default:
        break;
    }
    World::settle();
    m_pending = nextListener(m_next);
}

void Occasion::before(int priority)
{
    int waiting;
    while (next(waiting) && waiting > priority)
        run();
}

void Occasion::finish()
{
    int waiting;
    while (next(waiting))
        run();
}

void mapRead()
{
    MapRead e;
    MapReadResult r;
    emit(e, r);
    World::settle();
}

bool stepping(const hero& who, const type_point& ahead)
{
    if (!handles(onStepping) || !inPlay(who) || !ahead.is_valid())
        return true;
    const type_point here = who.get_location();
    if (!here.is_valid())
        return true;
    const int player = who.playerOwner;
    Stepping e = { who.id, square(here), square(ahead) };
    SteppingResult r;
    emit(e, r);
    World::settle();
    return who.playerOwner == player && square(who.get_location()) == square(here);
}

void weekStarted()
{
    WeekStarted e;
    WeekStartedResult r;
    Listener who;
    for (bool more = firstListener(onWeekStarted, who); more; more = nextListener(who)) {
        emitOne(who, e, r);
        World::settle();
    }
}

void playerLost(int player)
{
    PlayerLost e = { player };
    PlayerLostResult r;
    Listener who;
    for (bool more = firstListener(onPlayerLost, who); more; more = nextListener(who)) {
        emitOne(who, e, r);
        World::settle();
    }
}

static int numberOf(const town& site, int what, int id, int base)
{
    if (!handles(onTownNumber))
        return base;
    TownNumber e = { what, site.id, id, base };
    TownNumberResult r = { base };
    return emit(e, r) ? max(0, r.value) : base;
}

int incomeOf(const town& site, int base) { return numberOf(site, TownNumberIncome, 0, base); }
int growthOf(const town& site, int dwelling, int base) { return numberOf(site, TownNumberGrowth, dwelling, base); }

void configuring(bool loading)
{
    if (!handles(onConfiguring))
        return;
    Configuring e = { loading };
    ConfiguringResult r;
    emit(e, r);
}

std::string autosaving(int player)
{
    Autosaving e = { player };
    AutosavingResult r = {{0}};
    if (!handles(onAutosaving) || !emit(e, r))
        return "";
    std::string name = r.name;
    return saveName(name) ? name : std::string();
}

bool visiting(const hero& who, const type_point& at, bool human)
{
    if (!handles(onVisiting) || !inPlay(who))
        return false;
    Visiting e = { who.id, square(at), human };
    VisitingResult r = {0};
    const bool answered = emit(e, r);
    World::settle();
    return answered && r.handled;
}

void visited(const hero& who, const type_point& at, bool human)
{
    if (!handles(onVisited) || !inPlay(who))
        return;
    Visited e = { who.id, square(at), human };
    VisitedResult r;
    emit(e, r);
    World::settle();
}

int weighed(const hero& who, const type_point& at, int value)
{
    if (!handles(onWeighing) || !inPlay(who) || !at.is_valid())
        return value;
    Weighing e = { who.id, square(at), value };
    WeighingResult r = { value };
    return emit(e, r) ? r.value : value;
}

// The number of the entrance, or of the square itself when there is none.
static int entrance(const NewmapCell& cell, const type_point& at)
{
    const std::vector<CObject>& objects = gpGame->worldMap.Objects;
    if (cell.is_trigger || unsigned(cell.object_type_index) >= objects.size())
        return square(at);
    const type_point gate = objects[cell.object_type_index].get_trigger();
    return gate.is_valid() && gpGame->get_cell(gate)->is_trigger ? square(gate) : square(at);
}

bool mapClicked(const type_point& at, bool right, bool shift, bool ctrl, bool alt)
{
    if (!handles(onMapClicked) || unsigned(giCurPlayer) >= kNumPlayers || gpCurPlayer != gpGame->GetLocalPlayer())
        return false;
    NewmapCell* cell = gpGame->get_cell(at);
    NewmapCell* entrance = cell->get_trigger_cell();
    MapClicked e = { giCurPlayer, square(at), -1, right, shift, ctrl, alt };
    if (entrance || cell->type != NOTHING) {
        const int index = int((entrance ? entrance : cell) - gpGame->worldMap.cell(0, 0, 0));
        const int side = gpGame->worldMap.GetMapSize();
        e.object = square(type_point(index % side, index / side % side, index / side / side));
    }
    MapClickedResult r = {0};
    Listener who;
    // The first rule that takes the click keeps it.
    for (bool more = firstListener(onMapClicked, who); more && !r.handled; more = nextListener(who)) {
        r.handled = false;
        emitOne(who, e, r);
        World::settle();
    }
    return r.handled != 0;
}

Glance looking(const NewmapCell* cell, const type_point& at, const hero* who, int player, bool popup,
               char* text, unsigned size)
{
    Glance shown = { -1, 0 };
    if (!handles(onLooking) || !cell || cell->type == NOTHING || !text || !size || unsigned(player) >= kNumPlayers)
        return shown;
    Looking e = {0};
    LookingResult r = {{0}};
    e.object = entrance(*cell, at);
    e.hero = who && inPlay(*who) ? who->id : -1;
    e.player = player;
    e.popup = popup;
    strncpy(e.text, text, sizeof(e.text) - 1);
    strncpy(r.text, text, sizeof(r.text) - 1);
    r.picture = -1;
    if (!emit(e, r))
        return shown;
    r.text[sizeof(r.text) - 1] = 0;
    strncpy(text, r.text, size - 1);
    text[size - 1] = 0;
    shown.picture = r.picture;
    shown.number = r.number;
    return shown;
}

bool heroesMeet(const hero& who, const hero& other, bool human)
{
    if (!handles(onHeroesMeet) || !inPlay(who) || !inPlay(other) || who.id == other.id)
        return true;
    const int first = who.playerOwner, second = other.playerOwner;
    HeroesMeet e = { who.id, other.id, human };
    HeroesMeetResult r;
    emit(e, r);
    World::settle();
    return who.playerOwner == first && other.playerOwner == second;
}

void levelGained(const hero& who, char* note, unsigned size)
{
    if (!handles(onLevelGained) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes)
        return;
    LevelGained e = { who.id, who.Level, gbInNewGameSetup != 0 };
    LevelGainedResult r = {{0}};
    const bool answered = emit(e, r);
    World::settle();
    if (!answered || !r.note[0])
        return;
    strncpy(note, r.note, size - 1);
    note[size - 1] = 0;
}

int heroNumber(int what, const hero* who, int value, int base, int id, int amount)
{
    if (!handles(onHeroNumber) || !gpGame || !running())
        return value;
    HeroNumber e = { what, who ? int(who->id) : -1, id, amount, base };
    HeroNumberResult r = { value };
    return emit(e, r) ? r.value : value;
}

// A click or a key belongs to the first rule that wants it.
template <class Input, class Result>
static bool taken(Event hook, const Input& e, Result& r)
{
    Listener who;
    for (bool more = firstListener(hook, who); more; more = nextListener(who)) {
        r.handled = false;
        if (emitOne(who, e, r) && r.handled)
            return true;
    }
    return false;
}

template <class Input>
static void fill(Input& e, const ScreenPlace& place)
{
    e.screen = place.screen;
    e.player = unsigned(giCurPlayer) < kNumPlayers ? giCurPlayer : -1;
    e.hero = place.who ? place.who->id : -1;
    e.town = place.where ? place.where->id : -1;
}

template <class Input>
static void fillModifiers(Input& e, int modifiers)
{
    e.shift = (modifiers & MESSAGE_MODIFIER_SHIFT_KEYS) != 0;
    e.ctrl = (modifiers & MESSAGE_MODIFIER_CONTROL_KEYS) != 0;
    e.alt = (modifiers & MESSAGE_MODIFIER_ALT) != 0;
}

bool clicked(const ScreenPlace& place, bool right, int modifiers, const type_point* at)
{
    if (!handles(onClicked) || !gpGame || !running())
        return false;
    Clicked e = {0};
    ClickedResult r = {0};
    fill(e, place);
    fillModifiers(e, modifiers);
    e.item = place.item;
    e.slot = place.slot;
    strncpy(e.button, place.button, sizeof(e.button) - 1);
    e.right = right;
    e.object = e.x = e.y = e.z = -1;
    if (at) {
        e.x = at->x;
        e.y = at->y;
        e.z = at->z;
        if (gpGame->get_cell(*at)->type != NOTHING)
            e.object = square(*at);
    }
    return taken(onClicked, e, r);
}

bool keyPressed(const ScreenPlace& place, int key, int modifiers)
{
    if (!handles(onKeyPressed) || !gpGame || !running() || key <= 0)
        return false;
    KeyPressed e = {0};
    KeyPressedResult r = {0};
    fill(e, place);
    fillModifiers(e, modifiers);
    e.key = key;
    return taken(onKeyPressed, e, r);
}

bool describing(const ScreenPlace& place, bool popup, char* text, unsigned size)
{
    if (!handles(onDescribing) || !gpGame || !running() || !size)
        return false;
    Describing e = {0};
    DescribingResult r = {{0}};
    fill(e, place);
    e.item = place.item;
    e.slot = place.slot;
    e.popup = popup;
    strncpy(e.text, text, sizeof(e.text) - 1);
    strcpy(r.text, e.text);
    if (!emit(e, r) || !strcmp(r.text, e.text))
        return false;
    strncpy(text, r.text, size - 1);
    text[size - 1] = 0;
    return true;
}

}
