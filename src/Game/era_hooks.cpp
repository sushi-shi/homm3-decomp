#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "mapcell.h"
#include "message.h"
#include "kb.h"
#include "adventureobjecttype.h"
#include "era.h"
#include "era_battle_hooks.h"
#include "era_creature_bank.h"
#include "era_creatures.h"
#include "era_factions.h"
#include "era_gear.h"
#include "creaturetype.h"
#include "cmbtmgr.h"
#include "quickinfowindow.h"
#include "era_hooks.h"
#include "era_map_names.h"
#include "era_occasion.h"
#include "era_repairs.h"
#include "era_world_api.h"
#include "era_world_impl.h"
#include "era_store.h"
#include "era_visits.h"
#include "misc.h"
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

// When a rule can write into the tables of the scenario.
enum TableStage { TablesClosed, TablesConfiguring, TablesPreparing, TablesLoaded };
static TableStage s_tables;
namespace {
class OpenTables {
    TableStage m_before;
public:
    explicit OpenTables(TableStage now) : m_before(s_tables) { s_tables = now; }
    ~OpenTables() { s_tables = m_before; }
};
}
bool beingConfigured() { return s_tables == TablesConfiguring; }
bool beingPrepared() { return s_tables == TablesPreparing; }
bool tablesOpen() { return s_tables != TablesClosed; }

Occasion::Occasion(Event hook, int player, bool first)
    : m_map(MemoryActor::forMap()), m_player(player), m_seat(giCurPlayer), m_first(first),
      m_pending(firstListener(hook, m_next)), m_running(m_map.sameMap())
{
}

bool Occasion::current() const
{
    return m_seat == giCurPlayer &&
           (!m_running || (m_map.sameMap() && (m_player < 0 || !gpGame->playerDead[m_player])));
}

bool Occasion::next(int& priority) const
{
    if (!m_pending || !current() || !activeListener(m_next))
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
        const OpenTables open(TablesPreparing);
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

bool Occasion::before(int priority)
{
    int waiting;
    while (next(waiting) && waiting > priority)
        run();
    return current();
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

static int numberOf(const type_point& at, int what, int id, int value, int base, const hero* who = NULL)
{
    if (!handles(onObjectNumber))
        return value;
    ObjectNumber e = { what, square(at), who && inPlay(*who) ? int(who->id) : eHeroNone, id, base };
    ObjectNumberResult r = { value };
    return emit(e, r) ? r.value : value;
}

int yieldOf(const mine& source, int resource, int base)
{
    return max(0, numberOf(type_point(source.mapX, source.mapY, source.mapZ), ObjectNumberYield, resource, base, base));
}

int bandGrowth(const type_point& at, int creature, int grown, int size)
{
    const int value = numberOf(at, ObjectNumberGrowth, creature, size, grown);
    return value > 0 ? value : size;
}

bool standsGround(const NewmapCell& band, const type_point& at)
{
    const int base = band.monster_info.never_flee != 0;
    return numberOf(at, ObjectNumberSteadfast, band.objectIndex, base, base) != 0;
}

bool joinsFree(const NewmapCell& band, const type_point& at, const hero* who)
{
    return !who || band.type != MONSTER || numberOf(at, ObjectNumberJoins, band.objectIndex, true, true, who) != 0;
}

int bandStance(const NewmapCell& band, const type_point& at, const hero* who, int stance)
{
    return !who || band.type != MONSTER ? stance :
           max(0, min(int(TQuickCreatureWindow::JoinPrice), numberOf(at, ObjectNumberStance, band.objectIndex, stance, stance, who)));
}

bool passes(const NewmapCell& gate, const type_point& at, const hero& who)
{
    return numberOf(at, ObjectNumberPasses, gate.objectIndex, true, true, &who) != 0;
}

int adventureExperience(const hero& who, const NewmapCell& cell, const type_point& at)
{
    if (cell.type != TRAINING_GROUNDS || (who.TrainingGroundFlags & (1UL << cell.GetItemId())))
        return 0;
    return min(10000000, max(0, numberOf(at, ObjectNumberExperience, CatalogIdNone, 1000, 1000, &who)));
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

void configuring(bool loading)
{
    if (!handles(onConfiguring))
        return;
    Configuring e = { loading };
    ConfiguringResult r;
    const OpenTables open(TablesConfiguring);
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

// What a rule can handle in place of the game belongs to the first one that
// says so. The others are not asked.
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

bool visiting(const hero& who, const type_point& at, bool human)
{
    if (!handles(onVisiting) || !inPlay(who))
        return false;
    Visiting e = { who.id, square(at), human };
    VisitingResult r = {0};
    const World::Reception reception(human);
    return taken(onVisiting, e, r);
}

bool taking(const hero& who, const type_point& at, bool human)
{
    if (!handles(onTaking) || !inPlay(who))
        return false;
    Taking e = { who.id, square(at), human };
    TakingResult r = {0};
    const World::Reception reception(human);
    return taken(onTaking, e, r);
}

void visited(const hero& who, const type_point& at, bool human)
{
    if (!handles(onVisited) || !inPlay(who))
        return;
    Visited e = { who.id, square(at), human, bandEnd(at) };
    VisitedResult r;
    emit(e, r);
    World::settle();
}

bool crossing(const hero& who, const type_point& gate, const type_point& exit, bool human)
{
    if (!handles(onCrossing) || !inPlay(who) || !gate.is_valid() || !exit.is_valid())
        return true;
    const int player = who.playerOwner;
    const type_point here = who.get_location();
    Crossing e = { who.id, square(gate), square(exit), human };
    CrossingResult r = {0};
    const bool refused = emit(e, r) && r.refused;
    World::settle();
    return !refused && who.playerOwner == player && who.get_location() == here;
}

int victoryExperience(const hero& who, const hero* foe, bool attacker, bool worked, int base)
{
    if (!handles(onVictoryExperience) || !inPlay(who))
        return base;
    VictoryExperience e = { who.id, World::heroHandle(foe), attacker, worked, base };
    VictoryExperienceResult r = { base };
    return emit(e, r) ? r.value : base;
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

static bool s_fightAhead;

bool fightAhead() { return s_fightAhead; }

Glance looking(const NewmapCell* cell, const type_point& at, const hero* who, int player, bool popup,
               char* text, unsigned size)
{
    Glance shown;
    int i;
    for (i = 0; i < Glance::Pictures; ++i) {
        shown.kinds[i] = const_no_resource;
        shown.numbers[i] = 0;
    }
    if (!popup)
        s_fightAhead = false;
    if (!handles(onLooking) || !cell || cell->type == NOTHING || !text || !size || unsigned(player) >= kNumPlayers)
        return shown;
    Looking e = {0};
    LookingResult r = {{0}};
    e.object = entrance(*cell, at);
    e.hero = who && inPlay(*who) ? who->id : eHeroNone;
    e.player = player;
    e.popup = popup;
    e.label = namingMap();
    strncpy(e.text, text, sizeof(e.text) - 1);
    strncpy(r.text, text, sizeof(r.text) - 1);
    for (i = 0; i < Glance::Pictures; ++i)
        r.pictures[i].kind = const_no_resource;
    if (!emit(e, r))
        return shown;
    r.text[sizeof(r.text) - 1] = 0;
    strncpy(text, r.text, size - 1);
    text[size - 1] = 0;
    for (i = 0; i < Glance::Pictures; ++i) {
        shown.kinds[i] = r.pictures[i].kind;
        shown.numbers[i] = r.pictures[i].number;
    }
    if (!popup)
        s_fightAhead = r.fight != 0;
    return shown;
}

Encounter* Encounter::s_current;

Encounter::Encounter(const hero* left, const hero* right, armyGroup* attack, armyGroup* defense, int defender,
                     const type_point& at)
    : m_map(MemoryActor::forMap()), m_object(-1), m_human(false), m_bank(BankFight::active()),
      m_yields(left && attack == &left->heroArmy), m_deputy(NULL), m_outer(s_current)
{
    const hero* leaders[2] = { left, right };
    m_armies[COMBAT_ATTACKER] = attack;
    m_armies[COMBAT_DEFENDER] = defense;
    m_players[COMBAT_ATTACKER] = left ? int(left->playerOwner) : NO_PLAYER;
    m_players[COMBAT_DEFENDER] = defender;
    for (int side = 0; side < 2; ++side) {
        m_standIns[side] = NULL;
        m_came[side] = m_heroes[side] = World::heroHandle(leaders[side]);
        m_mana[side] = leaders[side] ? max(0, int(leaders[side]->mana)) : 0;
        if (m_armies[side])
            m_before[side] = *m_armies[side];
        if (unsigned(m_players[side]) >= kNumPlayers)
            m_players[side] = NO_PLAYER;
        else if (gpGame->IsHuman(m_players[side]))
            m_human = true;
    }
    // A fight that comes to the hero is about nothing on the map.
    const NewmapCell* cell = World::findSquare(square(at));
    if (cell && cell->type != NOTHING && !(left && cell->type == HERO && cell->GetHeroId() == left->id))
        m_object = entrance(*cell, at);
    s_current = this;
}

Encounter::~Encounter()
{
    if (m_deputy && gpCombatManager && gpCombatManager->Heroes[COMBAT_ATTACKER] == m_deputy)
        gpCombatManager->Heroes[COMBAT_ATTACKER] = m_map.sameMap() ? World::findHero(m_came[COMBAT_ATTACKER]) : NULL;
    s_current = m_outer;
    delete m_deputy;
}

// The stranger is a copy, so that the battle finds a position, a boat and a
// player. A hero of the map would take a place in the pool and the taverns.
hero* Encounter::appoint(const hero& who, const hero& likeness, const char* name, int profession, int level, bool female)
{
    Encounter* fight = s_current;
    if (!fight || !fight->m_yields || fight->m_deputy || !fight->m_map.sameMap() ||
        World::findHero(fight->m_came[COMBAT_ATTACKER]) != &who)
        return NULL;
    hero* h = new hero(who);
    emptyHanded(*h);
    h->setPlace(eArtifactSlotWarMachine4, type_artifact(eArtifactCatapult));
    strncpy(h->name, name, sizeof(h->name) - 1);
    h->name[sizeof(h->name) - 1] = 0;
    h->portrait = likeness.id;
    h->hero_class = THeroClass(profession);
    h->m_sex = female ? eSexFemale : eSexMale;
    h->Level = short(level);
    h->experience = hero::GetExperience(level);
    h->flags &= hero::HERO_FLAG_IN_BOAT;
    memset(h->SSLevel, 0, sizeof(h->SSLevel));
    memset(h->SSOrder, 0, sizeof(h->SSOrder));
    h->numSSs = 0;
    fight->m_standIns[COMBAT_ATTACKER] = fight->m_deputy = h;
    return h;
}

hero* Encounter::represented(int side)
{
    return s_current && side == COMBAT_ATTACKER && s_current->m_deputy ? World::findHero(s_current->m_came[side]) : NULL;
}

armyGroup* Encounter::army(int side)
{
    return s_current && unsigned(side) < 2 && s_current->m_map.sameMap() ? s_current->m_armies[side] : NULL;
}

hero* Encounter::standIn(int side)
{
    return s_current && unsigned(side) < 2 ? s_current->m_standIns[side] : NULL;
}

int Encounter::sideOf(const hero* who)
{
    for (int side = 0; side < 2; ++side)
        if (who && who == standIn(side))
            return side;
    return -1;
}

bool Encounter::fighting(int hero)
{
    for (const Encounter* one = s_current; one; one = one->m_outer)
        if (hero >= 0 && (one->m_came[COMBAT_ATTACKER] == hero || one->m_came[COMBAT_DEFENDER] == hero))
            return true;
    return false;
}

// The army of its hero, or one that only this fight knows.
int Encounter::handle(int side) const
{
    const hero* leader = m_standIns[side] ? NULL : World::findHero(m_heroes[side]);
    return leader && m_armies[side] == &leader->heroArmy ? World::armyOf(World::HeldByHero, m_heroes[side]) :
        World::armyOf(World::HeldByFighter, side);
}

// The common fields of HeroFights and HeroFought.
template <class Input>
static void fillFight(Input& e, const int* heroes, const int* players, int side, int object, int foe)
{
    const int other = 1 - side;
    e.hero = heroes[side];
    e.opponent = heroes[other];
    e.player = players[side];
    e.enemy = players[other];
    e.side = side;
    e.object = object;
    e.foe = foe;
}

void Encounter::fights(int side, hero* leader)
{
    m_standIns[side] = leader && World::findHero(leader->id) != leader ? leader : NULL;
    m_heroes[side] = World::heroHandle(leader);
    if (m_standIns[side])
        m_mana[side] = max(0, int(leader->mana));
    if (m_heroes[side] < 0 || !handles(onHeroFights) || !gpGame || !running())
        return;
    HeroFights e;
    HeroFightsResult r;
    fillFight(e, m_heroes, m_players, side, m_object, handle(1 - side));
    e.human = m_human;
    e.bank = m_bank;
    emit(e, r);
    World::settle();
}

void Encounter::leave(int side)
{
    m_standIns[side] = NULL;
    m_heroes[side] = eHeroNone;
}

void Encounter::fought(int side, bool won, bool escaped)
{
    const hero* who = m_map.sameMap() ? World::findHero(m_heroes[side]) : NULL;
    if (!who || !handles(onHeroFought) || !running())
        return;
    HeroFought e;
    HeroFoughtResult r;
    fillFight(e, m_heroes, m_players, side, m_object, handle(1 - side));
    e.human = m_human;
    e.bank = m_bank;
    e.won = won;
    e.escaped = escaped && !won;
    e.mana = m_mana[side];
    const bool own = m_armies[side] == &who->heroArmy;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        const bool filled = own && m_before[side].armies[slot] != eCreatureNone && m_before[side].numTroops[slot] > 0;
        e.army[slot].unit = filled ? int(m_before[side].armies[slot]) : eCreatureNone;
        e.army[slot].count = filled ? int(m_before[side].numTroops[slot]) : 0;
    }
    emit(e, r);
    World::settle();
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
    ExperienceEarned e = { who.id, amount, max(0, kept), Encounter::fighting(who.id) };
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
    const OpenTables open(loading ? TablesLoaded : TablesPreparing);
    if (handles(onReady) && emit(e, r))
        World::settle();
}

// The game also works on copies of a hero. They count as the hero.
static int numbered(const hero& who)
{
    const int side = Encounter::sideOf(&who);
    return side >= 0 ? kNumHeroes + side : unsigned(who.id) < kNumHeroes ? int(who.id) : eHeroNone;
}

int heroNumber(int what, const hero* who, int value, int base, int id, int amount)
{
    if (!handles(onHeroNumber) || !gpGame || !running())
        return value;
    HeroNumber e = { what, who ? numbered(*who) : eHeroNone, id, amount, base };
    HeroNumberResult r = { value };
    return emit(e, r) ? r.value : value;
}

// The computer asks for the same heroes again and again. The answer can only
// change with a saved number, the level or the hero's own skills.
struct KnownCompany {
    unsigned revision;
    int skills, level, worth;
};
static KnownCompany s_company[kNumHeroes];

int companyWorth(int id)
{
    if (unsigned(id) >= kNumHeroes || !gpGame || !handles(onHeroNumber))
        return 0;
    const hero& who = *gpGame->GetHero(THeroID(id));
    const int skills = (who.GetStoredPrimarySkill(ePriSkillAttack) & 255) | (who.GetStoredPrimarySkill(ePriSkillDefense) & 255) << 8;
    KnownCompany& known = s_company[id];
    if (known.revision != Store::revision() || known.skills != skills || known.level != who.Level) {
        known.revision = Store::revision();
        known.skills = skills;
        known.level = who.Level;
        known.worth = max(0, heroNumber(HeroNumberCompany, &who, 0));
    }
    return known.worth;
}

// The path search asks for thousands of squares. The answer stays the same
// until something changes that "step" in era/schema.py names.
enum { StepSurfaces = 13, StepRanks = 4 };
struct Traveler {
    unsigned revision;
    int level, skill, kind, subject;
};
struct Steps {
    Traveler who;
    int cost[StepSurfaces][StepRanks];   // -1 for one that nobody asked for yet
};
static Steps s_steps[kNumHeroes + 1];    // the last ones are nobody's

int stepCost(int surface, int rank, int ordinary, const hero* who)
{
    if (!handles(onHeroNumber) || !gpGame || !running() || unsigned(surface) >= StepSurfaces ||
        unsigned(rank) >= StepRanks)
        return ordinary;
    if (who && unsigned(who->id) >= kNumHeroes)
        who = NULL;
    Traveler now = { Store::revision(), 0, 0, 0, 0 };
    if (who) {
        now.level = who->Level;
        now.skill = who->SSLevel[eSecSkillPathfinding];
        now.kind = akHeroSpecificAbilities[who->id].m_type;
        now.subject = akHeroSpecificAbilities[who->id].m_subject;
    }
    Steps& known = s_steps[who ? int(who->id) : int(kNumHeroes)];
    if (memcmp(&known.who, &now, sizeof(now))) {
        known.who = now;
        memset(known.cost, -1, sizeof(known.cost));
    }
    int& cost = known.cost[surface][rank];
    if (cost < 0) {
        const int value = heroNumber(HeroNumberStep, who, ordinary, ordinary, surface, rank);
        cost = value > 0 ? min(value, 1000) : ordinary;
    }
    return cost;
}

int commandedValue(const armyGroup& group, int creatures)
{
    if (!plugins() || !gpGame)
        return creatures;
    // A town, a detached estimate and a hero's own army can all be queried in
    // any order. Only the exact army of a hero has company.
    const size_t first = reinterpret_cast<size_t>(gpGame->GetHero(THeroID(0)));
    const size_t offset = reinterpret_cast<size_t>(&group) - first;
    if (offset >= kNumHeroes * sizeof(hero))
        return creatures;
    const hero* owner = gpGame->GetHero(THeroID(offset / sizeof(hero)));
    if (&owner->heroArmy != &group)
        return creatures;
    const __int64 value = __int64(creatures) + companyWorth(owner->id);
    // GEM caps creatures alone before this separate overflow fallback.
    return value < 0 || value >= INT_MAX - 500 ? INT_MAX - Random(550, 600) : int(value);
}

static int heroNumber(int what, const hero& who, int value)
{
    return unsigned(who.id) < kNumHeroes ? heroNumber(what, &who, value, value) : value;
}

template <class Input>
static void fill(Input& e, const ScreenPlace& place)
{
    e.screen = place.screen;
    e.player = unsigned(giCurPlayer) < kNumPlayers ? giCurPlayer : NO_PLAYER;
    e.hero = World::heroHandle(place.who);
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

void townScreenClosed(const town* site)
{
    if (!handles(onScreenClosed) || !gpGame || !running() || !site)
        return;
    ScreenClosed e = { ScreenTown, unsigned(giCurPlayer) < kNumPlayers ? giCurPlayer : NO_PLAYER, site->id };
    ScreenClosedResult r;
    emit(e, r);
    World::settle();
}

void equipped(const hero& who, int artifact, int slot, bool on)
{
    const int id = World::heroHandle(&who);
    if (!handles(onEquipped) || !running() || id < 0 || unsigned(artifact) >= kNumArtifactTypes || unsigned(slot) >= kNumArtifactSlots)
        return;
    Equipped e = { id, artifact, slot + 1, on, temporaryEquipment() };
    EquippedResult r;
    emit(e, r);
    World::settle();
}

int battlePower(const hero* who) { return who ? min(249, max(0, heroNumber(HeroNumberBattlePower, who, 0))) : 0; }

bool constructing(const town& site, int building)
{
    if (!handles(onConstructing) || unsigned(site.playerOwner) >= kNumPlayers)
        return true;
    const int player = site.playerOwner;
    Constructing e = { site.id, building };
    ConstructingResult r;
    emit(e, r);
    World::settle();
    return site.playerOwner == player && !site.builtThisTurn;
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

int nightMana(const hero& who, int points)
{
    return min(int(SHRT_MAX), max(0, heroNumber(HeroNumberNightMana, who, points)));
}

int expertRank(const hero& who, int skill)
{
    return min(int(CatalogMasteryGrandmaster), max(int(eMasteryExpert), heroNumber(HeroNumberRank, &who, eMasteryExpert, eMasteryExpert, skill)));
}

int discount(const hero* who) { return who ? min(90, max(0, heroNumber(HeroNumberBargain, who, 0))) : 0; }

static void copyText(char* out, unsigned size, const char* text)
{
    strncpy(out, text, size - 1);
    out[size - 1] = 0;
}

static bool heroText(const hero& who, int what, HeroTextResult& r, int id = eSecSkillNone)
{
    if (!handles(onHeroText) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes)
        return false;
    HeroText e = { what, who.id, id };
    return emit(e, r);
}

void classTitle(const hero& who, char* text, unsigned size)
{
    HeroTextResult r = {{0}};
    copyText(text, size, heroText(who, HeroTextClass, r) ? r.title : "");
}

void specialtyText(const hero& who, char* title, unsigned titleSize, char* text, unsigned textSize)
{
    HeroTextResult r = {{0}};
    copyText(r.title, sizeof(r.title), title);
    copyText(r.text, sizeof(r.text), text);
    if (!heroText(who, HeroTextSpecialty, r))
        return;
    copyText(title, titleSize, r.title);
    copyText(text, textSize, r.text);
}

void specialtyNote(const hero& who, char* text, unsigned size)
{
    HeroTextResult r = {{0}};
    copyText(r.text, sizeof(r.text), text);
    if (heroText(who, HeroTextSpecialtyNote, r))
        copyText(text, size, r.text);
}

void skillLabel(const hero& who, int skill, char* text, unsigned size)
{
    HeroTextResult r = {{0}};
    copyText(r.title, sizeof(r.title), akSSkillTraits[skill].m_name);
    copyText(text, size, heroText(who, HeroTextSkill, r, skill) ? r.title : akSSkillTraits[skill].m_name);
}

bool artifactPopup(const hero& who, int artifact, std::string& text)
{
    char shown[1400];
    if (text.size() >= sizeof(shown))
        return false;
    strcpy(shown, text.c_str());
    ScreenPlace at(HeroScreen, TargetArtifact);
    at.id = artifact;
    at.who = &who;
    if (!describing(at, true, shown, sizeof(shown)))
        return false;
    artifactReworded(text, shown);
    text = shown;
    return true;
}

void bandArrived(const type_point& at, const type_point& destination, int player)
{
    if (!handles(onBandArrived))
        return;
    BandArrived e = { square(at), square(destination), player };
    BandArrivedResult r;
    emit(e, r);
    World::settle();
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
    return taken(onSpellCasting, e, r);
}

static int spellNumber(SpellNumberNames what, const hero& who, int spell, int value)
{
    if (!handles(onSpellNumber) || !gpGame || !running() || unsigned(who.id) >= kNumHeroes || unsigned(spell) >= kNumSpells)
        return value;
    SpellNumber e = { what, numbered(who), spell, value, who.GetPrimarySkill(ePriSkillPower),
                      max(0, min(int(eMasteryExpert), int(const_cast<hero&>(who).get_spell_level(SpellID(spell))))), true };
    SpellNumberResult r = { value };
    return emit(e, r) ? r.value : value;
}

int spellCost(const hero& who, int spell, int points) { return max(0, spellNumber(SpellNumberCost, who, spell, points)); }

// The book of this hero is open.
static const hero* s_reader;
void readBook(const hero* who) { s_reader = who; }

bool pricesListed(const hero& who)
{
    if (&who == s_reader)
        return true;
    const combatManager* battle = battleOpen() ? gpCombatManager : NULL;
    return battle && !battle->InPlacementPhase && (battle->Heroes[COMBAT_ATTACKER] == &who || battle->Heroes[COMBAT_DEFENDER] == &who);
}

int spellPrice(const hero& who, int spell, int points) { return max(0, spellNumber(SpellNumberPrice, who, spell, points)); }

int spellMovement(const hero& who, int spell, int points)
{
    return max(0, spellNumber(SpellNumberMovement, who, spell, points));
}

int spellPayment(const hero& who, int spell, int points)
{
    return max(0, min(max(0, int(who.mana)), spellNumber(SpellNumberPayment, who, spell, points)));
}

int spellExtent(int what, const hero* who, int spell, int value, int base, int power, int rank, bool ordered)
{
    if (!handles(onSpellNumber) || !gpGame || !running() || unsigned(spell) >= kNumSpells || unsigned(rank) > eMasteryExpert)
        return value;
    SpellNumber e = { what, who ? numbered(*who) : eHeroNone, spell, base, power, rank, ordered };
    SpellNumberResult r = { value };
    return emit(e, r) ? r.value : value;
}

int spellStrength(const hero& who, int spell, int damage) { return max(0, spellNumber(SpellNumberStrength, who, spell, damage)); }

int spellSpecialty(const hero& who, int spell, int bonus) { return spellNumber(SpellNumberSpecialty, who, spell, bonus); }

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
