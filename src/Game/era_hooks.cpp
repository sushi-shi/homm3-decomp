#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "mapcell.h"
#include "message.h"
#include "kb.h"
#include "adventureobjecttype.h"
#include "era.h"
#include "era_battle_hooks.h"
#include "era_creature_bank.h"
#include "era_creatures.h"
#include "creaturetype.h"
#include "era_hooks.h"
#include "era_map_names.h"
#include "era_occasion.h"
#include "era_world_api.h"
#include "era_world_impl.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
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
    case onMapRead: {
        MapRead e;
        MapReadResult r;
        emitOne(m_next, e, r);
        break;
    }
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
        report("this hook has no steps of the game between its rules");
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

void setupReady()
{
    SetupReady e;
    SetupReadyResult r;
    Listener who;
    const World::Questions open;
    for (bool more = firstListener(onSetupReady, who); more; more = nextListener(who)) {
        emitOne(who, e, r);
        World::settle();
    }
}

int weekDrawn(int creature, bool& plainMonth)
{
    WeekDrawn e = { creature };
    WeekDrawnResult r = { creature, true };
    Listener who;
    for (bool more = firstListener(onWeekDrawn, who); more; more = nextListener(who)) {
        emitOne(who, e, r);
        World::settle();
    }
    plainMonth = !r.months;
    return r.creature < 0 || unitAvailable(r.creature) ? r.creature : creature;
}

WeekNews weekAnnounced(int player, const char* text)
{
    WeekNews news;
    news.text = text;
    news.art[0] = 0;
    news.frame = 0;
    WeekAnnounced e;
    if (!handles(onWeekAnnounced) || strlen(text) >= sizeof(e.text))
        return news;
    memset(&e, 0, sizeof(e));
    e.player = player;
    strcpy(e.text, text);
    WeekAnnouncedResult r;
    memset(&r, 0, sizeof(r));
    strcpy(r.text, text);
    if (!emit(e, r))
        return news;
    r.text[sizeof(r.text) - 1] = r.art[sizeof(r.art) - 1] = 0;
    news.text = r.text;
    strcpy(news.art, r.art);
    news.frame = r.frame;
    return news;
}

int yieldOf(const mine& source, int resource, int base)
{
    if (!handles(onMineYield))
        return base;
    MineYield e = { square(type_point(source.mapX, source.mapY, source.mapZ)), resource, base };
    MineYieldResult r = { base };
    return emit(e, r) ? r.value : base;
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
int conquestOf(const town& site, const hero& who, int base) { return numberOf(site, TownNumberConquest, who.id, base); }

static bool s_configuring;
bool beingConfigured() { return s_configuring; }

void configuring(bool loading)
{
    if (!handles(onConfiguring))
        return;
    Configuring e = { loading };
    ConfiguringResult r;
    s_configuring = true;
    emit(e, r);
    s_configuring = false;
}

void gameLoaded()
{
    if (!handles(onGameLoaded))
        return;
    GameLoaded e;
    GameLoadedResult r;
    emit(e, r);
    World::settle();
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

bool taking(const hero& who, const type_point& at, bool human)
{
    if (!handles(onTaking) || !inPlay(who))
        return false;
    Taking e = { who.id, square(at), human };
    TakingResult r = {0};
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

int victoryExperience(const hero& who, const hero* foe, bool attacker, bool worked, int base)
{
    if (!handles(onVictoryExperience) || !inPlay(who))
        return base;
    VictoryExperience e = { who.id, World::heroHandle(foe), attacker, worked, base };
    VictoryExperienceResult r = { base };
    return emit(e, r) ? r.value : base;
}

int bandGrowth(const type_point& at, int grown, int size)
{
    if (!handles(onBandGrowth))
        return size;
    BandGrowth e = { square(at), grown };
    BandGrowthResult r = { size };
    return emit(e, r) && r.value > 0 ? r.value : size;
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
    e.label = namingMap();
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

static Encounter* s_encounter;

Encounter::Encounter() : m_map(MemoryActor::forMap()), m_object(-1), m_human(false), m_open(false), m_outer(NULL)
{
    for (int side = 0; side < 2; ++side) {
        m_armies[side] = NULL;
        m_standIns[side] = NULL;
        m_heroes[side] = m_handles[side] = -1;
    }
}

Encounter::~Encounter()
{
    if (m_open)
        s_encounter = m_outer;
}

armyGroup* Encounter::army(int side)
{
    return s_encounter && unsigned(side) < 2 && s_encounter->m_map.sameMap() ? s_encounter->m_armies[side] : NULL;
}

hero* Encounter::standIn(int side)
{
    return s_encounter && unsigned(side) < 2 ? s_encounter->m_standIns[side] : NULL;
}

int Encounter::sideOf(const hero* who)
{
    for (int side = 0; side < 2; ++side)
        if (who && who == standIn(side))
            return side;
    return -1;
}

void Encounter::meet(hero* who, hero* rival, armyGroup* army, armyGroup* foe, const type_point& at, bool human)
{
    if (!gpGame || !running() || m_open || !army || !foe)
        return;
    hero* leaders[2] = { who, rival };
    armyGroup* armies[2] = { army, foe };
    for (int side = 0; side < 2; ++side) {
        hero* leader = leaders[side];
        m_armies[side] = armies[side];
        m_standIns[side] = leader && World::findHero(leader->id) != leader ? leader : NULL;
        m_handles[side] = leader && !m_standIns[side] && armies[side] == &leader->heroArmy ?
            World::armyOf(World::HeldByHero, leader->id) : World::armyOf(World::HeldByFighter, side);
    }
    const NewmapCell* cell = gpGame->get_cell(at);
    m_object = cell && cell->type != NOTHING ? entrance(*cell, at) : -1;
    m_human = human;
    m_map = MemoryActor::forMap();
    m_open = true;
    m_outer = s_encounter;
    s_encounter = this;
    for (int i = 0; i < 2; ++i)
        m_heroes[i] = World::heroHandle(leaders[i]);
    if (!handles(onArmiesMeet))
        return;
    ArmiesMeet e;
    ArmiesMeetResult r;
    fill(e);
    emit(e, r);
    World::settle();
}

void Encounter::part(int winner)
{
    if (!m_open)
        return;
    if (m_map.sameMap() && handles(onArmiesPart)) {
        ArmiesPart e;
        ArmiesPartResult r;
        fill(e);
        e.winner = winner;
        emit(e, r);
        World::settle();
    }
    s_encounter = m_outer;
    m_open = false;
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

void heroesMet(const hero& who, const hero& other, bool human)
{
    if (!handles(onHeroesMet) || !inPlay(who) || !inPlay(other) || who.id == other.id)
        return;
    HeroesMet e = { who.id, other.id, human };
    HeroesMetResult r;
    emit(e, r);
    World::settle();
}

void experienceEarned(const hero& who, int amount, int kept)
{
    if (amount <= 0 || !handles(onExperienceEarned) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes)
        return;
    ExperienceEarned e = { who.id, amount, max(0, kept), BattleSides::fights(who.id) };
    ExperienceEarnedResult r;
    emit(e, r);
    World::settle();
}

void gained(const hero& who, int amount)
{
    if (!amount || !handles(onLearned) || !gpGame || &who != gpGame->GetHero(THeroID(who.id)))
        return;
    const __int64 sum = __int64(read(UnsettledExperience, who.id)) + amount;
    store(UnsettledExperience, who.id, sum > INT_MAX ? INT_MAX : sum < -INT_MAX ? -INT_MAX : int(sum));
}

void learned(const hero& who)
{
    if (!handles(onLearned) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes ||
        &who != gpGame->GetHero(THeroID(who.id)))
        return;
    Learned e = { who.id, read(UnsettledExperience, who.id), gbInNewGameSetup != 0 };
    store(UnsettledExperience, who.id, 0);
    LearnedResult r;
    emit(e, r);
    World::settle();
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

bool described(const NewmapCell* cell, const type_point& at, const hero* who, int player)
{
    char text[sizeof(((LookingResult*)0)->text)] = "";
    looking(cell, at, who, player, true, text, sizeof(text));
    if (!*text)
        return false;
    NormalDialog(text, NORMAL_DIALOG_POPUP);
    return true;
}

void scenarioReady(bool loading)
{
    Ready e = {loading};
    ReadyResult r;
    if (handles(onReady))
        emit(e, r);
}

// The game also works on copies of a hero. They count as the hero.
static int numbered(const hero& who)
{
    const int side = Encounter::sideOf(&who);
    return side >= 0 ? kNumHeroes + side : unsigned(who.id) < kNumHeroes ? int(who.id) : -1;
}

int heroNumber(int what, const hero* who, int value, int base, int id, int amount)
{
    if (!handles(onHeroNumber) || !gpGame || !running())
        return value;
    HeroNumber e = { what, who ? numbered(*who) : -1, id, amount, base };
    HeroNumberResult r = { value };
    return emit(e, r) ? r.value : value;
}

static int heroNumber(int what, const hero& who, int value)
{
    return unsigned(who.id) < kNumHeroes ? heroNumber(what, &who, value, value) : value;
}

// A click or a key belongs to the first rule that wants it.
template <class Input, class Result>
static bool taken(Event hook, const Input& e, Result& r)
{
    Listener who;
    for (bool more = firstListener(hook, who); more; more = nextListener(who)) {
        r.handled = false;
        const bool wanted = emitOne(who, e, r) && r.handled;
        World::settle();
        if (wanted)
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
    e.square = e.object = -1;
    if (at) {
        const NewmapCell& cell = *gpGame->get_cell(*at);
        const int gate = entrance(cell, *at);
        e.square = square(*at);
        // Every part of an object stands for the square of its entrance.
        if (gate != e.square || cell.type != NOTHING)
            e.object = gate;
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
    e.id = place.id;
    e.amount = place.amount;
    e.popup = popup;
    strncpy(e.text, text, sizeof(e.text) - 1);
    strcpy(r.text, e.text);
    if (!emit(e, r) || !strcmp(r.text, e.text))
        return false;
    strncpy(text, r.text, size - 1);
    text[size - 1] = 0;
    return true;
}

void constructed(const town& site, int building)
{
    if (!handles(onConstructed) || building == DOCK_WITH_BOAT_ID || unsigned(site.playerOwner) >= kNumPlayers)
        return;
    Constructed e = { site.id, building };
    ConstructedResult r;
    emit(e, r);
    World::settle();
}

bool buildingUsed(const town& site, int building)
{
    if (!handles(onBuildingUsed) || unsigned(building) >= MAX_BUILDING_TYPE || !site.HasBuilding(building, false))
        return false;
    const int visitor = site.occupyingHero;
    BuildingUsed e = { site.id, unsigned(visitor) < kNumHeroes ? visitor : -1, building };
    BuildingUsedResult r = {0};
    const bool answered = emit(e, r);
    World::settle();
    return answered && r.handled;
}

bool mustering(const town& site)
{
    if (!handles(onMustering) || !gpGame || !running() || site.playerOwner != giCurPlayer ||
        !gpGame->IsLocalHuman(site.playerOwner))
        return false;
    Mustering e = { site.id };
    MusteringResult r = {0};
    return emit(e, r) && r.handled;
}

int dailyMovement(const hero& who, bool sailing, int points)
{
    return heroNumber(sailing ? HeroNumberSailing : HeroNumberMovement, who, points);
}

int manaLimit(const hero& who, int points) { return max(0, heroNumber(HeroNumberMaxMana, who, points)); }

int castingRank(const hero& who, int school)
{
    const int rank = who.SSLevel[school];
    return max(0, min(int(eMasteryExpert), heroNumber(HeroNumberMastery, &who, rank, rank, school)));
}

int nightMana(const hero& who, int points) { return max(0, heroNumber(HeroNumberNightMana, who, points)); }

void classTitle(const hero& who, char* text, unsigned size)
{
    text[0] = 0;
    if (!handles(onClassTitle) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes)
        return;
    ClassTitle e = { who.id };
    ClassTitleResult r = {{0}};
    if (!emit(e, r))
        return;
    strncpy(text, r.text, size - 1);
    text[size - 1] = 0;
}

static void copyText(char* out, unsigned size, const char* text)
{
    strncpy(out, text, size - 1);
    out[size - 1] = 0;
}

void specialtyText(const hero& who, char* title, unsigned titleSize, char* text, unsigned textSize)
{
    if (!handles(onSpecialtyText) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes)
        return;
    SpecialtyText e = { who.id };
    SpecialtyTextResult r = {{0}};
    copyText(r.title, sizeof(r.title), title);
    copyText(r.text, sizeof(r.text), text);
    if (!emit(e, r))
        return;
    copyText(title, titleSize, r.title);
    copyText(text, textSize, r.text);
}

void bandStrikes(const type_point& at, const hero& prey, bool human)
{
    if (!handles(onBandStrikes) || !inPlay(prey))
        return;
    BandStrikes e = { square(at), prey.id, human };
    BandStrikesResult r;
    emit(e, r);
    World::settle();
}

void heroBeaten(const hero& who, int player, const hero* victor, int winner, const town* site, bool escaped, bool human)
{
    if (!handles(onHeroBeaten) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes || who.playerOwner >= 0)
        return;
    const type_point at = who.get_location();
    HeroBeaten e = { who.id, unsigned(player) < kNumPlayers ? player : -1, victor && inPlay(*victor) ? int(victor->id) : -1,
                     unsigned(winner) < kNumPlayers ? winner : -1, World::squareOf(at.x, at.y, at.z),
                     site ? int(site->id) : -1, escaped, human };
    HeroBeatenResult r;
    emit(e, r);
    World::settle();
}

void heroOffered(const hero& who, int player)
{
    if (!handles(onHeroOffered) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes)
        return;
    HeroOffered e = { who.id, player };
    HeroOfferedResult r;
    emit(e, r);
    World::settle();
}

void heroLeft(const hero& who, int player, bool fled)
{
    if (!handles(onHeroLeft) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes)
        return;
    HeroLeft e = { who.id, player, fled };
    HeroLeftResult r;
    emit(e, r);
    World::settle();
}

bool spellCasting(const hero& who, int spell)
{
    if (!handles(onSpellCasting) || !inPlay(who) || unsigned(spell) >= kNumSpells)
        return false;
    SpellCasting e = { who.id, spell };
    SpellCastingResult r = {0};
    const bool handled = emit(e, r) && r.handled;
    World::settle();
    return handled;
}

static int spellNumber(SpellNumberNames what, const hero& who, int spell, int value)
{
    if (!handles(onSpellNumber) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes || unsigned(spell) >= kNumSpells)
        return value;
    SpellNumber e = { what, numbered(who), spell, value };
    SpellNumberResult r = { value };
    return emit(e, r) ? r.value : value;
}

int spellCost(const hero& who, int spell, int points) { return max(0, spellNumber(SpellNumberCost, who, spell, points)); }

int spellMovement(const hero& who, int spell, int points)
{
    return max(0, spellNumber(SpellNumberMovement, who, spell, points));
}

int spellDamage(const hero& who, int spell, int damage) { return max(0, spellNumber(SpellNumberDamage, who, spell, damage)); }

int diplomacy(const hero& who)
{
    return min(int(eMasteryExpert), max(0, heroNumber(HeroNumberDiplomacy, who, who.SSLevel[eSecSkillDiplomacy])));
}

int renown(const hero& who, int strength) { return heroNumber(HeroNumberRenown, who, strength); }

bool troopStats(const hero& who, int creature, bool specialty, bool battle, TCreatureTypeTraits& stats)
{
    if (!handles(onTroopStats) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes || !unitAvailable(creature))
        return false;
    TroopStats e = { numbered(who), creature, specialty, battle };
    TroopStatsResult r = { stats.attackSkill, stats.defenseSkill, stats.speed, stats.hitPoints,
                           stats.damageLowBound, stats.damageHighBound };
    if (!emit(e, r))
        return false;
    stats.attackSkill = max(0, r.attack);
    stats.defenseSkill = max(0, r.defense);
    stats.speed = max(0, r.speed);
    stats.hitPoints = max(1, r.health);
    stats.damageLowBound = max(0, r.low);
    stats.damageHighBound = max(stats.damageLowBound, i32(r.high));
    return r.replaced != 0;
}

int navigationBonus(const hero& who, int percent) { return max(0, heroNumber(HeroNumberNavigation, who, percent)); }
int boardingMovement(const hero& who) { return max(0, heroNumber(HeroNumberBoarding, who, 0)); }

}
